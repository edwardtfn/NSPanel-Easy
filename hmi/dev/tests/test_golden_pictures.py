"""Compares each display page, as nxwright's simulator draws it, with its
golden picture in `goldens/<project>/`.

The page states come from `hmi/dev/manuals_screenshots.md`, the same
instructions used for the documentation screenshots, so a page is described
in one place only. For each `## <page>` section, the first `nextion` block
opens and fills the page; a block under a bold label (`**US units:**`,
`**US portrait:**`) is added for the projects that list that label below.

A test fails when a page looks different from its golden picture, for
example after a merge brought back an old picture, or after a change moved
a component. When a page is meant to look different, write its pictures
again and look at them before committing:

    bash hmi/dev/scripts/hmi_goldens.sh --update

A failed test writes the screen, and a copy with the changed pixels in
magenta, into `differences/<project>/` (not tracked).

Run with `nxwright test hmi/dev/tests`, or through hmi_goldens.sh, which
installs the pinned nxwright first."""
from pathlib import Path
import hashlib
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

# Projects to compare, with the labelled blocks each one adds after a page's
# own block. The landscape variant (nspanel_landscape_left) is the same
# project rotated, so it is not compared separately.
PROJECTS = {
    "nspanel_landscape": (),                             # EU landscape
    "nspanel_portrait": ("US units", "US portrait"),     # US portrait
}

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


class GoldenPicturesTest(unittest.TestCase):
    """One test per project and page, added below the class."""

    staging = None
    folders = {}

    @classmethod
    def setUpClass(cls):
        cls.staging = tempfile.TemporaryDirectory(prefix="nspanel_goldens_")
        fonts = _fonts_by_hash()
        cls.folders = {project: _stage(project, Path(cls.staging.name), fonts)
                       for project in PROJECTS}

    @classmethod
    def tearDownClass(cls):
        cls.staging.cleanup()

    def _run(self, app: AppSimulation, lines: list):
        for line in lines:
            app.send(line)
        # end for line
        app.wait(SETTLE)

    def check_page(self, project: str, title: str):
        """Opens the page `title` on `project` and compares it with its golden picture."""
        sections = SECTIONS
        app = AppSimulation(self.folders[project])
        self._run(app, ["%s=%d" % (name, value) for name, value in CLOCK.items()])
        self._run(app, sections[SETUP_SECTION][""])
        blocks = sections[title]
        self._run(app, blocks[""])
        for label in PROJECTS[project]:
            if label in blocks:
                self._run(app, blocks[label])
            # end if labelled block
        # end for label
        comparison = app.compare_screen(GOLDENS / project / ("%s.png" % _slug(title)),
                                        differences=DIFFERENCES / project)
        self.assertTrue(comparison.passed, comparison.summary)


SECTIONS = _sections()


def _add_tests():
    """Adds test_<project>_<page> for every page section."""
    if SETUP_SECTION not in SECTIONS:
        raise ValueError("%s has no '## %s' section" % (INSTRUCTIONS, SETUP_SECTION))
    # end if no setup
    for project in PROJECTS:
        for title in SECTIONS:
            if title == SETUP_SECTION:
                continue
            # end if setup

            def test(self, project=project, title=title):
                self.check_page(project, title)
            test.__doc__ = "%s: %s" % (project, title)
            setattr(GoldenPicturesTest, "test_%s_%s" % (project, _slug(title)), test)
        # end for title
    # end for project


_add_tests()


if __name__ == "__main__":
    unittest.main()
