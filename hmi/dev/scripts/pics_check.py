#!/usr/bin/env python3
"""Checks that the generated pictures match the pictures of the display source.

hmi/dev/pics/generate_images.sh builds every picture of the display from the
sources in hmi/dev/pics, as mapped in hmi/dev/pics/mapping.yaml. Community
tools rebuild the TFT files with custom backgrounds through it, so a picture
changed in the display source but not in its generator (or the other way
round) would be silently reverted in their builds.

Run generate_images.sh for each orientation first. Each generated slot is then
compared with hmi/src/<project>/pictures/picture-<slot>.png. ImageMagick
versions round a few colour values differently, so differences up to
TOLERANCE in a channel (colours and alpha) are accepted.

Usage:
    pics_check.py [--update] [orientation ...]   (default: landscape portrait)

With --update, the source pictures that differ are replaced by the generated
ones, so a change in the generator can be brought into the display source.
Each keeps its image mode when that mode can hold the generated picture
(e.g. a grayscale picture stays grayscale), and becomes RGB or RGBA otherwise
(e.g. a custom coloured picture replacing a grayscale one).
"""
import argparse
import os
import sys

from PIL import Image, ImageChops

# Largest difference accepted in a channel (ImageMagick rounding)
TOLERANCE = 2

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
PICS_DIR = os.path.join(ROOT, "hmi", "dev", "pics")
SRC_DIR = os.path.join(ROOT, "hmi", "src")

# Display source project of each orientation
PROJECTS = {
    "landscape": "nspanel_landscape",
    "portrait": "nspanel_portrait",
}


def compare(generated_path: str, source_path: str) -> str:
    """Returns why the two pictures differ, or an empty string when they match."""
    # RGBA, as the TFT keeps the transparency of a picture, not only its colours
    with Image.open(generated_path) as generated_file, Image.open(source_path) as source_file:
        generated = generated_file.convert("RGBA")
        source = source_file.convert("RGBA")
    if generated.size != source.size:
        return f"size {generated.size[0]}x{generated.size[1]}, source has {source.size[0]}x{source.size[1]}"
    # end if size
    difference = ImageChops.difference(generated, source)
    largest = max(high for _low, high in difference.getextrema())
    if largest > TOLERANCE:
        return f"content differs by up to {largest} in {difference.getbbox(alpha_only=False)}"
    # end if content
    return ""


def update(generated_path: str, source_path: str) -> None:
    """Replaces the source picture with the generated one, in the source picture's mode,
    unless that mode cannot hold it: then in RGBA (with transparency) or RGB.
    E.g. a custom coloured picture replacing a grayscale one keeps its colours."""
    with Image.open(source_path) as source_file:
        mode = source_file.mode
    with Image.open(generated_path) as generated_file:
        generated = generated_file.convert("RGBA")
    converted = generated.convert(mode)
    lost = max(high for _low, high in ImageChops.difference(converted.convert("RGBA"), generated).getextrema())
    if lost > TOLERANCE:
        mode = "RGBA" if generated.getchannel("A").getextrema()[0] < 255 else "RGB"
        converted = generated.convert(mode)
    # end if the source mode loses content
    converted.save(source_path)


def check(orientation: str, apply: bool) -> tuple:
    """Compares every slot of one orientation.

    Returns (differences, unfixable): every difference found, and those --update
    cannot repair (a slot not generated, a generated picture without a slot).
    """
    generated_dir = os.path.join(PICS_DIR, orientation)
    pictures_dir = os.path.join(SRC_DIR, PROJECTS[orientation], "pictures")
    sources = sorted(name for name in os.listdir(pictures_dir) if name.endswith(".png"))
    problems = 0
    unfixable = 0

    for name in sources:
        slot = int(name[len("picture-"):-len(".png")])
        source_path = os.path.join(pictures_dir, name)
        generated_path = os.path.join(generated_dir, f"{slot}.png")
        if not os.path.isfile(generated_path):
            print(f"{orientation} {slot}: not generated")
            problems += 1
            unfixable += 1
            continue
        # end if not generated
        reason = compare(generated_path, source_path)
        if not reason:
            continue
        # end if match
        problems += 1
        if apply:
            update(generated_path, source_path)
            print(f"{orientation} {slot}: {reason}; source updated")
        else:
            print(f"{orientation} {slot}: {reason}")
        # end if apply
    # end for name

    # Generated slots the display does not have would never reach a TFT
    extra = len([name for name in os.listdir(generated_dir) if name.endswith(".png")]) - len(sources)
    if extra > 0:
        print(f"{orientation}: {extra} generated picture(s) without a slot in the display source")
        problems += 1
        unfixable += 1
    # end if extra
    return problems, unfixable


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--update", action="store_true",
                        help="replace the differing source pictures with the generated ones")
    parser.add_argument("orientations", nargs="*", metavar="orientation",
                        help=f"one of {', '.join(sorted(PROJECTS))} (default: all)")
    args = parser.parse_args()
    orientations = args.orientations or sorted(PROJECTS)
    for orientation in orientations:
        if orientation not in PROJECTS:
            parser.error(f"unknown orientation '{orientation}'")
        # end if unknown
    # end for orientation

    results = [check(orientation, args.update) for orientation in orientations]
    problems = sum(result[0] for result in results)
    unfixable = sum(result[1] for result in results)

    if not problems:
        print("The generated pictures match the display source.")
        return 0
    # end if no problems
    if args.update:
        print(f"Updated {problems - unfixable} source picture(s).")
        if unfixable:
            print(f"ERROR: {unfixable} difference(s) cannot be updated: the slots of the display source and "
                  "mapping.yaml do not match.", file=sys.stderr)
            return 1
        # end if unfixable
        return 0
    # end if update
    print(f"ERROR: {problems} picture(s) differ between hmi/dev/pics and the display source. "
          "Fix the generator sources or mapping.yaml, or bring the change into the display "
          "source with hmi/dev/scripts/pics_check.py --update.", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
# end if main
