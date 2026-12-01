#!/usr/bin/env bash
# Update a file on the metrics branch and push it, retrying on top of the branch if it moved.
#
# The metrics branch holds data kept by CI between runs, such as the sizes of the ESPHome builds of dev and main
# (esphome_build_sizes/<branch>.json). It is never merged and has no workflows, so its commits do not touch dev or
# main, and do not leave a pull request's newest commit without its checks.
#
# Usage (from a checkout of this repository, with push access):
#   metrics_branch_update.sh FILE MESSAGE COMMAND [ARGS...]
#
#   FILE     path of the file on the metrics branch, e.g. esphome_build_sizes/dev.json
#   MESSAGE  commit message
#   COMMAND  updates FILE, given as its last argument the path of the file in a work tree of the branch
#            (created when missing); it leaves the file unchanged when there is nothing to update
#
# The branch is created, without history, when it does not exist yet.

set -euo pipefail

file="$1"
message="$2"
shift 2

branch="metrics"
worktree="$(mktemp -d)"
rmdir "$worktree"

git config user.name "github-actions[bot]"
git config user.email "41898282+github-actions[bot]@users.noreply.github.com"

# $1: attempt number, so a branch created in a failed attempt does not clash with the next one
checkout_branch() {
  git worktree remove --force "$worktree" 2>/dev/null || true
  if git fetch --no-tags --depth=1 origin "$branch" 2>/dev/null; then
    git worktree add --force --detach "$worktree" FETCH_HEAD
  else
    echo "No ${branch} branch yet: creating it"
    git worktree add --force --detach "$worktree"
    git -C "$worktree" checkout --orphan "${branch}-new-$1"
    git -C "$worktree" rm -rf --quiet . 2>/dev/null || true
  fi  # if the branch exists
}

for attempt in 1 2 3; do
  checkout_branch "$attempt"
  mkdir -p "$(dirname "$worktree/$file")"
  "$@" "$worktree/$file"
  if [ -z "$(git -C "$worktree" status --porcelain -- "$file")" ]; then
    echo "Nothing to commit"
    exit 0
  fi  # if unchanged
  git -C "$worktree" add -- "$file"
  git -C "$worktree" commit --quiet -m "$message"
  if git -C "$worktree" push origin "HEAD:refs/heads/${branch}"; then
    echo "Pushed ${file} to ${branch}"
    exit 0
  fi  # if pushed
  echo "::notice::${branch} moved; updating ${file} on top of it (attempt ${attempt})"
done
echo "::error::Could not push ${file} to ${branch}"
exit 1
