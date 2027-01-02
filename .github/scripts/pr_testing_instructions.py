#!/usr/bin/env python3
"""Write the instructions to test a pull request on a panel, for its testing comment.

The instructions depend on the parts the PR changes: firmware, TFT and Blueprint. They
use the PR's own Git reference (pull/<number>/head), so they are the same for branches of
this repository and of forks, and always give the newest commit of the PR.

Everything is read from the GitHub API: no code of the PR is checked out or run. The text
only gets numbers, commit hashes and links built here, never the title, the description or
the branch name of the PR (untrusted text).

Usage:
  pr_testing_instructions.py --output-dir DIR

  --output-dir DIR  where to write:
                      pr_number   number of the PR (for upsert_pr_comment.py)
                      comment.md  Markdown body of the comment

Environment:
  GH_TOKEN           token with actions: read and pull-requests: read
  GITHUB_REPOSITORY  owner/repo (set by GitHub Actions)
  GITHUB_OUTPUT      file of the step outputs (set by GitHub Actions):
                       found        true when there is an open PR to comment on
                       head_sha     head commit the instructions were written for
                       update_only  true when the PR changes nothing to test on a panel
  PR_NUMBER          number of the PR, or empty to find it by its branch:
  HEAD_REPO          owner/repo of the PR's branch
  HEAD_BRANCH        name of the PR's branch
"""

import argparse
import os
import re
import sys
from fnmatch import fnmatchcase
from pathlib import Path
from urllib.parse import quote

from upsert_pr_comment import api

BLUEPRINT_FILE = "nspanel_easy_blueprint.yaml"

# Files that change what runs on each part ("*" also matches "/"). Documentation is ignored.
# Unlike the areas of .github/labeler.yml, the TFT also depends on its fonts and on the HMI files.
PART_PATTERNS = {
    "firmware": ("esphome/*", "components/*", "nspanel_esphome*.yaml"),
    "tft": ("hmi/src/*", "hmi/*.hmi", "hmi/dev/fonts/*.zi"),
    "blueprint": (BLUEPRINT_FILE,),
}
PART_NAMES = {"firmware": "firmware", "tft": "TFT", "blueprint": "Blueprint"}

HMI_WORKFLOW = "hmi_build.yml"
HMI_ARTIFACT = "display-files"


def api_list(path):
    """Return all items of a paginated list of the GitHub REST API."""
    items = []
    page = 1
    while True:
        batch = api("GET", f"{path}{'&' if '?' in path else '?'}per_page=100&page={page}")
        items.extend(batch)
        if len(batch) < 100:
            return items
        page += 1


def find_pr(repo):
    """Return the open PR given by the environment, or None."""
    number = os.environ.get("PR_NUMBER", "")
    if number:
        if not re.fullmatch(r"[1-9][0-9]{0,9}", number):
            raise ValueError("invalid PR number")
        pr = api("GET", f"repos/{repo}/pulls/{number}")
        return pr if pr["state"] == "open" else None

    head_repo = os.environ["HEAD_REPO"]
    head_branch = os.environ["HEAD_BRANCH"]
    head = quote(f"{head_repo.split('/')[0]}:{head_branch}", safe="")
    for pr in api_list(f"repos/{repo}/pulls?state=open&head={head}"):
        if pr["head"]["repo"] and pr["head"]["repo"]["full_name"] == head_repo and pr["head"]["ref"] == head_branch:
            return pr
    return None


def changed_parts(repo, number):
    """Return the parts of the project changed by the PR, in the order of PART_PATTERNS."""
    paths = set()
    for file in api_list(f"repos/{repo}/pulls/{number}/files"):
        paths.add(file["filename"])
        paths.add(file.get("previous_filename", file["filename"]))
    paths = [path for path in paths if not path.endswith(".md")]
    return [
        part
        for part, patterns in PART_PATTERNS.items()
        if any(fnmatchcase(path, pattern) for path in paths for pattern in patterns)
    ]


def find_tft_build(repo, pr):
    """Return the newest TFT files built by CI for the PR (link, commit and expiry date), or None.

    The commit can be older than the PR's head: while a newer build runs, and after CI imports an
    HMI file into the source, as its commit starts no new build.
    """
    if not pr["head"]["repo"]:  # The fork was deleted
        return None
    branch = quote(pr["head"]["ref"], safe="")
    runs = api("GET", f"repos/{repo}/actions/workflows/{HMI_WORKFLOW}/runs?event=pull_request&branch={branch}&per_page=30")
    for run in runs["workflow_runs"]:
        # The same branch name can exist in several forks, or have been used by an older PR
        if (run["head_repository"] or {}).get("id") != pr["head"]["repo"]["id"] or run["created_at"] < pr["created_at"]:
            continue
        artifacts = api("GET", f"repos/{repo}/actions/runs/{run['id']}/artifacts?name={HMI_ARTIFACT}")["artifacts"]
        for artifact in artifacts:
            if not artifact["expired"]:
                return {
                    "url": f"https://github.com/{repo}/actions/runs/{run['id']}/artifacts/{artifact['id']}",
                    "commit": run["head_sha"][:7],
                    "expires": artifact["expires_at"][:10],
                }
    return None


def panel_section(repo, pr, tft_from_artifact, tft_build):
    """Return the steps to install the firmware and the TFT of the PR."""
    number = pr["number"]
    ref = f"pull/{number}/head"
    lines = []
    if tft_from_artifact:
        folder = f"nspanel-easy-pr-{number}"
        base_url = f"http://homeassistant.local:8123/local/{folder}"
        if tft_build:
            lines += [
                f"1. Download the [TFT files of this PR]({tft_build['url']}) (you must be signed in to GitHub), "
                f"built from commit {tft_build['commit']} and available until {tft_build['expires']}.",
            ]
            if tft_build["commit"] != pr["head"]["sha"][:7]:
                # Also normal after CI commits the HMI file it imported, as that commit starts no new build
                lines += [
                    f"   **Note:** the PR's latest commit is {pr['head']['sha'][:7]}. If it changed the display after "
                    f"{tft_build['commit']}, these TFT files don't have that change yet: wait for the "
                    f"[Build HMI](https://github.com/{repo}/actions/workflows/{HMI_WORKFLOW}) workflow to finish, "
                    "and this comment is updated with the new files.",
                ]
        else:
            lines += [
                "1. Download the TFT files of this PR. **They are not available yet:** the link is added here when "
                f"the [Build HMI](https://github.com/{repo}/actions/workflows/{HMI_WORKFLOW}) workflow finishes building them.",
            ]
        lines += [
            f"2. Extract the `.tft` files to `/config/www/{folder}/` on your Home Assistant. "
            "If you just created the `www` folder, restart Home Assistant.",
            "3. In your panel's ESPHome YAML, change these settings and keep everything else, including your `files:` list. "
            "Replace `homeassistant.local:8123` with the address of your Home Assistant if yours is different:",
        ]
    else:
        base_url = f"https://raw.githubusercontent.com/{repo}/{ref}/hmi"
        lines += [
            "1. In your panel's ESPHome YAML, change these settings and keep everything else, including your `files:` list:",
        ]
    step = 4 if tft_from_artifact else 2
    lines += [
        "",
        "   ```yaml",
        "   substitutions:",
        f"     ref_name: {ref}",
        # The external component comes from `ref_url`: also set, so a fork's own `ref_url` cannot point it elsewhere
        f"     ref_url: https://github.com/{repo}",
        f"     nextion_update_base_url: {base_url}",
        "",
        "   packages:",
        "     remote_package:",
        f"       url: https://github.com/{repo}",
        f"       ref: {ref}",
        "       refresh: 300s",
        "   ```",
        "",
        "   If your YAML sets `nextion_update_url`, remove it while testing.",
        f"{step}. Install the firmware.",
        f"{step + 1}. When the panel is back online, press **Display update** on its device page in Home Assistant.",
    ]
    return lines


def blueprint_import_url(repo, ref):
    """Return the link that opens Home Assistant to import the Blueprint of a Git reference."""
    raw_url = f"https://raw.githubusercontent.com/{repo}/{ref}/{BLUEPRINT_FILE}"
    return f"https://my.home-assistant.io/redirect/blueprint_import/?blueprint_url={quote(raw_url, safe='')}"


def blueprint_section(repo, pr):
    """Return the steps to install the Blueprint of the PR."""
    import_url = blueprint_import_url(repo, f"pull/{pr['number']}/head")
    return [
        f"1. [Import the Blueprint of this PR]({import_url}) and confirm that it replaces the one you have. "
        "Your automations and their settings are kept.",
    ]


def write_comment(repo, pr, parts, tft_build):
    """Return the Markdown body of the comment."""
    docs_url = f"https://github.com/{repo}/blob/main/docs"
    head_repo = (pr["head"]["repo"] or {}).get("full_name")
    lines = ["### How to test this PR", ""]
    if not parts:
        lines += ["This PR no longer changes the firmware, the TFT or the Blueprint, so there is nothing to test on a panel."]
        return "\n".join(lines) + "\n"

    # dev and test/** carry the TFT files built from their source; other branches only have them in the build's artifact
    branch_has_tft = head_repo == repo and (pr["head"]["ref"] == "dev" or pr["head"]["ref"].startswith("test/"))
    tft_from_artifact = "tft" in parts and not branch_has_tft
    panel = panel_section(repo, pr, tft_from_artifact, tft_build)
    blueprint = blueprint_section(repo, pr)
    panel_changed = "firmware" in parts or "tft" in parts

    lines += [f"Changed by this PR: **{', '.join(PART_NAMES[part] for part in parts)}**.", ""]
    if head_repo != repo:
        lines += [
            "> [!WARNING]",
            "> This PR comes from a fork. Its code runs on your panel, on your Home Assistant and on the computer that "
            "builds the firmware, so only test it after a maintainer has reviewed it.",
            "",
        ]
    if panel_changed:
        lines += ["#### Firmware and TFT", "", *panel, ""]
    if "blueprint" in parts:
        lines += ["#### Blueprint", "", *blueprint, ""]

    # The parts must match each other, and a PR is usually ahead of the latest release in all of them
    if not panel_changed:
        lines += [
            "<details><summary>Is your panel running a release? Install the firmware and the TFT too</summary>", "",
            "This PR does not change them, but its Blueprint may need changes that are not released yet.", "",
            *panel, "", "</details>", "",
        ]
    elif "blueprint" not in parts:
        lines += [
            "<details><summary>Is your Blueprint from a release? Import the Blueprint too</summary>", "",
            "This PR does not change it, but its firmware may need changes that are not released yet.", "",
            *blueprint, "", "</details>", "",
        ]

    lines += [
        "#### What to report", "",
        "A quick try is already helpful. The description of the PR says what changed and what to look at. In a comment, please tell:", "",
        "- What you tried, and whether it worked. \"No problems seen\" is useful too.",
        f"- Your display model, and the versions shown on the panel's [status page]({docs_url}/error_initializing.md).",
        "- If something went wrong: the ESPHome logs from the start of the panel until the problem, "
        "and a picture of the screen if it is visible there. Remove passwords and other private data first.",
        "",
        "<details><summary>Newer commits, and going back to the release</summary>", "",
        "- **Newer commits:** wait 5 minutes after the push, then install the firmware again"
        + (" (download the TFT files again first)" if tft_from_artifact else "")
        + ", press **Display update** and re-import the Blueprint, for the parts you are testing.",
        f"- **Going back:** follow [Going back to a release]({docs_url}/different_version.md#going-back-to-a-release). "
        f"For the Blueprint, just [import the one of the latest release]({blueprint_import_url(repo, 'refs/tags/latest')}).",
        "",
        "</details>",
        "",
        f"Commit {pr['head']['sha'][:7]}. This comment is written by CI and updated on every push.",
    ]
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description="Write the instructions to test a pull request.")
    parser.add_argument("--output-dir", type=Path)
    parser.add_argument("--find-only", action="store_true", help="Only find the PR, and write its number to the outputs")
    args = parser.parse_args()
    if not args.find_only and args.output_dir is None:
        parser.error("--output-dir is required without --find-only")
    repo = os.environ["GITHUB_REPOSITORY"]

    outputs = {"found": "false"}
    pr = find_pr(repo)
    if pr is None:
        print("No open PR: nothing to do")
    elif args.find_only:
        print(f"PR #{pr['number']}")
        outputs = {"found": "true", "pr_number": str(pr["number"])}
    else:
        parts = changed_parts(repo, pr["number"])
        print(f"PR #{pr['number']} changes: {', '.join(parts) or 'nothing to test on a panel'}")
        tft_build = find_tft_build(repo, pr) if "tft" in parts else None
        args.output_dir.mkdir(parents=True, exist_ok=True)
        (args.output_dir / "pr_number").write_text(f"{pr['number']}\n", encoding="utf-8")
        (args.output_dir / "comment.md").write_text(write_comment(repo, pr, parts, tft_build), encoding="utf-8")
        outputs = {
            "found": "true",
            "head_sha": pr["head"]["sha"],
            "update_only": "false" if parts else "true",
        }

    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as f:
        f.writelines(f"{name}={value}\n" for name, value in outputs.items())
    return 0


if __name__ == "__main__":
    sys.exit(main())
