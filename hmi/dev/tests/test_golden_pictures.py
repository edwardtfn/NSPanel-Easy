"""Compares each display page, as nxwright's simulator draws it, with its
golden picture in `goldens/<case>/`.

The page states come from `hmi/dev/manuals_screenshots.md`, the same
instructions used for the documentation screenshots, so a page is described
in one place only. For each `## <page>` section, the first `nextion` block
opens and fills the page; a block under a bold label (`**US units:**`,
`**US portrait:**`) is added for the cases that list that label below.
A `waveform` block fills waveforms with the points of data files, after the
page's own block (see _waveforms).
Copies of a page (buttonpage02, ...) are compared with the first page's
picture, without their page index.

A test fails when a page looks different from its golden picture, for
example after a merge brought back an old picture, or after a change moved
a component. When a page is meant to look different, write its pictures
again and look at them before committing:

    bash hmi/dev/scripts/hmi_goldens.sh --update

A failed test writes the screen, and a copy with the changed pixels in
magenta, into `differences/<case>/` (not tracked).

Run with `nxwright test hmi/dev/tests`, or through hmi_goldens.sh, which
installs the pinned nxwright first."""
from pathlib import Path
import contextlib
import hashlib
import os
import re
import shutil
import tempfile
import unittest

from nxwright.testing import AppSimulation

HERE = Path(__file__).resolve().parent
HMI_DIR = HERE.parent.parent
SRC_ROOT = HMI_DIR / "src"
FONTS_DIR = HMI_DIR / "dev" / "fonts"
INSTRUCTIONS = HMI_DIR / "dev" / "manuals_screenshots.md"
GOLDENS = HERE / "goldens"
DIFFERENCES = HERE / "differences"

# Cases to compare, each with its golden pictures in goldens/<case>/:
#   - "project": the source folder in hmi/src;
#   - "prelude": instructions sent after the session setup;
#   - "labels": the labelled blocks added after a page's own block;
#   - "only_with": when set, only pages with a block of that label are compared.
# The left-hand landscape build (nspanel_landscape_left) is the same project
# rotated, so it is not compared separately.
CASES = {
    "nspanel_landscape": {                               # EU landscape
        "project": "nspanel_landscape",
        "prelude": (),
        "labels": (),
        "only_with": None,
    },
    "nspanel_landscape_us": {                            # US landscape
        "project": "nspanel_landscape",
        "prelude": ("display_mode=3",),
        "labels": ("US units",),
        "only_with": "US units",
    },
    "nspanel_portrait": {                                # US portrait
        "project": "nspanel_portrait",
        "prelude": (),
        "labels": ("US units", "US portrait"),
        "only_with": None,
    },
}

# Pages built as copies of a section's page: each is opened with the same
# block (the first page's name replaced by its own) and compared with the
# first page's golden picture, leaving out the page index dots, the only
# part that differs between the copies.
COPIES = {
    "Buttons page": ("buttonpage01", ("buttonpage02", "buttonpage03", "buttonpage04")),
    "Entities page": ("entitypage01", ("entitypage02", "entitypage03", "entitypage04")),
    "Weather page": ("weather01", ("weather02", "weather03", "weather04", "weather05")),
}
COPY_LEFT_OUT = ["page_index"]

# Set by `nxwright test --update-goldens` (or by hand) to rewrite the golden pictures.
UPDATE_VARIABLE = "NXWRIGHT_UPDATE_GOLDENS"

# Pages of the source that are not compared, with the reason. Every other page
# must be opened by a section of manuals_screenshots.md, or be a copy listed in
# COPIES: a new page fails the suite until it gets a section or a line here.
# Remove a line once its page has a section.
NOT_COMPARED = {}

# The screen's clock, so nothing drawn depends on when the test runs:
# 12:34 on Wednesday 25 November 2026, as in the instructions.
CLOCK = {"rtc0": 2026, "rtc1": 11, "rtc2": 25, "rtc3": 12, "rtc4": 34, "rtc5": 0}

# Time for the display's own code (timers, page events) to settle, in seconds.
SETTLE = 1.0

SETUP_SECTION = "Session setup"


def _slug(title: str) -> str:
    """File name of a page's golden picture, from its section title."""
    return re.sub(r"[^a-z0-9]+", "_", title.lower()).strip("_")


def _instructions(block: str) -> list:
    """The non-empty lines of a `nextion` block."""
    return [line.strip() for line in block.splitlines() if line.strip()]


def _sections() -> dict:
    """Parses the instructions into {title: {label: lines}}.

    The label of a section's first block is "" (the page itself); later
    blocks take the bold label just above them, such as "US units"."""
    text = INSTRUCTIONS.read_text(encoding="utf-8")
    sections = {}
    for chunk in re.split(r"^## ", text, flags=re.MULTILINE)[1:]:
        title, _, body = chunk.partition("\n")
        blocks = {}
        label = ""
        for match in re.finditer(r"^\*\*(.+?):\*\*\s*$|^```nextion\n(.*?)^```",
                                 body, flags=re.MULTILINE | re.DOTALL):
            if match.group(1) is not None:
                label = match.group(1)
            else:
                # A block with no label of its own (other than the first) is not used
                if label is not None and label not in blocks:
                    blocks[label] = _instructions(match.group(2))
                # end if new label
                label = None
            # end if label or block
        # end for match
        if "" in blocks:
            sections[title.strip()] = blocks
        # end if page block
    # end for chunk
    return sections


def _waveforms() -> dict:
    """Parses the `waveform` blocks into {title: [(page, waveform, channel, points)]}.

    Each line of a block is `page.waveform channel file`, the file relative to
    the instructions' folder, with one point (a whole number from 0 to 255) per
    line. A section has at most one such block, sent after the page's own block.
    Raises ValueError for a line or a file that does not follow this, so a
    mistake fails the whole suite instead of leaving a curve out."""
    text = INSTRUCTIONS.read_text(encoding="utf-8")
    waveforms = {}
    for chunk in re.split(r"^## ", text, flags=re.MULTILINE)[1:]:
        title, _, body = chunk.partition("\n")
        blocks = re.findall(r"^```waveform\n(.*?)^```", body, flags=re.MULTILINE | re.DOTALL)
        if not blocks:
            continue
        # end if no waveform block
        if len(blocks) > 1:
            raise ValueError("%s: section '%s' has more than one waveform block" % (INSTRUCTIONS.name, title.strip()))
        # end if several blocks
        fills = []
        for line in _instructions(blocks[0]):
            fields = line.split()
            if len(fields) != 3 or fields[0].count(".") != 1 or not fields[1].isdigit():
                raise ValueError("%s: section '%s': expected `page.waveform channel file`, got `%s`"
                                 % (INSTRUCTIONS.name, title.strip(), line))
            # end if malformed line
            target, channel, data = fields
            page, waveform = target.split(".")
            values = (INSTRUCTIONS.parent / data).read_text(encoding="utf-8").split()
            if not all(value.isdigit() and int(value) <= 255 for value in values):
                raise ValueError("%s: points must be whole numbers from 0 to 255" % data)
            # end if bad point
            fills.append((page, waveform, int(channel), [int(value) for value in values]))
        # end for line
        waveforms[title.strip()] = fills
    # end for chunk
    return waveforms


def _fonts_by_hash() -> dict:
    """Maps each font's SHA-256 to its file in hmi/dev/fonts."""
    return {hashlib.sha256(path.read_bytes()).hexdigest(): path
            for path in FONTS_DIR.glob("*.zi")}


def _stage(project: str, staging: Path, fonts: dict) -> Path:
    """Copies a source folder and puts its fonts back, as hmi_build.sh does."""
    folder = staging / project
    shutil.copytree(SRC_ROOT / project, folder)
    manifest = folder / "fonts.sha256"
    if manifest.exists():
        for line in manifest.read_text(encoding="utf-8").splitlines():
            if not line.strip():
                continue
            # end if blank line
            digest, path = line.split(None, 1)
            if digest not in fonts:
                raise FileNotFoundError("%s: no font in %s matches %s (%s)"
                                        % (project, FONTS_DIR, path, digest))
            # end if font missing
            target = folder / path
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(fonts[digest], target)
        # end for line
        manifest.unlink()
    # end if manifest
    return folder


@contextlib.contextmanager
def _goldens_not_updated():
    """Turns off the rewriting of golden pictures (NXWRIGHT_UPDATE_GOLDENS) for a block."""
    saved = os.environ.pop(UPDATE_VARIABLE, None)
    try:
        yield
    finally:
        if saved is not None:
            os.environ[UPDATE_VARIABLE] = saved
        # end if was set


class GoldenPicturesTest(unittest.TestCase):
    """One test per case and page, added below the class."""

    staging = None
    folders = {}

    @classmethod
    def setUpClass(cls):
        cls.staging = tempfile.TemporaryDirectory(prefix="nspanel_goldens_")
        fonts = _fonts_by_hash()
        projects = sorted({case["project"] for case in CASES.values()})
        cls.folders = {project: _stage(project, Path(cls.staging.name), fonts)
                       for project in projects}

    @classmethod
    def tearDownClass(cls):
        cls.staging.cleanup()

    def _run(self, app: AppSimulation, lines):
        """Sends `lines`, letting the display settle after each page change and at the end."""
        for line in lines:
            app.send(line)
            if line.startswith("page "):
                app.wait(SETTLE)
            # end if page change
        # end for line
        app.wait(SETTLE)

    def check_page(self, case: str, title: str, copy: str = None):
        """Opens the page `title` for `case` and compares it with its golden picture.

        With `copy`, opens that copy of the section's page instead, and compares
        it with the same golden picture, leaving out the page index."""
        settings = CASES[case]
        blocks = SECTIONS[title]
        app = AppSimulation(self.folders[settings["project"]])
        self._run(app, ["%s=%d" % (name, value) for name, value in CLOCK.items()])
        self._run(app, SECTIONS[SETUP_SECTION][""])
        self._run(app, settings["prelude"])
        labels = ("",) + tuple(label for label in settings["labels"] if label in blocks)
        for label in labels:
            lines = blocks[label]
            if copy is not None:
                first = COPIES[title][0]
                # Also renames the page flags, such as is_buttonpage01 (no word boundary after "_")
                lines = [re.sub(r"%s\b" % first, copy, line) for line in lines]
            # end if copy
            self._run(app, lines)
            if label == "":
                # The page is shown now, so a fill of another page fails instead of waiting
                for page, waveform, channel, points in WAVEFORMS.get(title, ()):
                    app.fill_waveform(page, waveform, channel, points)
                # end for fill
                if title in WAVEFORMS:
                    app.wait(SETTLE)
                # end if filled
            # end if page block
        # end for label
        golden = GOLDENS / case / ("%s.png" % _slug(title))
        if copy is None:
            comparison = app.compare_screen(golden, differences=DIFFERENCES / case)
        else:
            # A copy only compares: the golden picture belongs to the first page,
            # so it must not be rewritten from a copy, even with --update-goldens.
            with _goldens_not_updated():
                comparison = app.compare_screen(golden, differences=DIFFERENCES / case / copy,
                                                left_out=COPY_LEFT_OUT)
            # end with
        # end if copy
        self.assertTrue(comparison.passed, comparison.summary)

    def test_every_golden_has_a_page(self):
        """Fails for a golden picture whose page state is gone from the instructions,
        so a page removed from manuals_screenshots.md does not silently stop being compared."""
        expected = {(case, _slug(title)) for case, title in _compared()}
        orphans = sorted("%s/%s" % (path.parent.name, path.name)
                         for path in GOLDENS.glob("*/*.png")
                         if (path.parent.name, path.stem) not in expected)
        self.assertEqual(orphans, [], "golden pictures with no page state in %s (restore the page's"
                         " section, or delete the picture if the page is gone)" % INSTRUCTIONS.name)

    def test_every_page_is_compared(self):
        """Fails for a page of the source that no section opens and that is not a
        listed copy or in NOT_COMPARED, so a new page cannot silently go unchecked.
        Also fails for a NOT_COMPARED line that is no longer needed."""
        opened = {line.split()[1] for blocks in SECTIONS.values() for lines in blocks.values()
                  for line in lines if line.startswith("page ") and len(line.split()) == 2}
        copies = {copy for _, names in COPIES.values() for copy in names}
        for project in sorted({case["project"] for case in CASES.values()}):
            pages = {path.stem for path in (SRC_ROOT / project / "pages").glob("*.nx")}
            with self.subTest(project=project):
                self.assertEqual(sorted(pages - opened - copies - set(NOT_COMPARED)), [],
                                 "pages with no section in %s: add one, or a NOT_COMPARED line" % INSTRUCTIONS.name)
                self.assertEqual(sorted(set(NOT_COMPARED) & (opened | copies)), [],
                                 "NOT_COMPARED pages that are compared now: remove their lines")
                self.assertEqual(sorted(set(NOT_COMPARED) - pages), [],
                                 "NOT_COMPARED pages that are not in %s: remove their lines" % project)
            # end with project
        # end for project


SECTIONS = _sections()
WAVEFORMS = _waveforms()


def _compared():
    """The (case, section title) pairs to compare."""
    if SETUP_SECTION not in SECTIONS:
        raise ValueError("%s has no '## %s' section" % (INSTRUCTIONS, SETUP_SECTION))
    # end if no setup
    pairs = []
    for case, settings in CASES.items():
        for title, blocks in SECTIONS.items():
            if title == SETUP_SECTION:
                continue
            # end if setup
            if settings["only_with"] is not None and settings["only_with"] not in blocks:
                continue
            # end if not for this case
            pairs.append((case, title))
        # end for title
    # end for case
    return pairs


def _add_test(name: str, doc: str, *args):
    def test(self):
        self.check_page(*args)
    test.__doc__ = doc
    setattr(GoldenPicturesTest, name, test)


def _add_tests():
    """Adds test_<case>_<page> for every page, and test_<case>_<page>__<copy> for its copies.
    unittest runs the tests in the order of their names, and a copy's name starts with its page's,
    so each page runs before its copies: with --update-goldens, the golden picture of the page is
    updated before its copies are compared with it, in one run."""
    for case, title in _compared():
        name = "test_%s_%s" % (case, _slug(title))
        _add_test(name, "%s: %s" % (case, title), case, title)
        for copy in COPIES.get(title, (None, ()))[1]:
            _add_test("%s__%s" % (name, copy), "%s: %s (%s)" % (case, title, copy),
                      case, title, copy)
        # end for copy
    # end for pair


_add_tests()


if __name__ == "__main__":
    unittest.main()
