#!/bin/bash
# The quick checks: what the build machines run, the package files and the
# website, without building the app. Takes seconds, so a slip in a script shows
# before the long builds.
#   needs: shellcheck, ruby, python3 (all on GitHub's Ubuntu machines)
set -euo pipefail
cd "$(dirname "$0")/../.."
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT

# actionlint reads the workflows, and the commands in them with shellcheck
version=1.7.12 sum=8aca8db96f1b94770f1b0d72b6dddcb1ebb8123cb3712530b08cc387b349a3d8
curl --retry 5 --retry-all-errors -fsSLo "$work/lint.tgz" \
  "https://github.com/rhysd/actionlint/releases/download/v$version/actionlint_${version}_linux_amd64.tar.gz"
echo "$sum  $work/lint.tgz" | sha256sum -c - >/dev/null
tar -xzf "$work/lint.tgz" -C "$work" actionlint
"$work/actionlint"
echo "workflows: fine"

git ls-files -z '*.sh' | xargs -0 shellcheck -S warning
echo "shell scripts: fine"

# every action is pinned to a commit
if grep -rnE '^\s*(- )?uses: ' .github | grep -vE 'uses: (\./|[^ @]+@[0-9a-f]{40} # )'; then
  echo "::error::these actions are not pinned to a commit"; exit 1
fi

git ls-files -z '*.py' | xargs -0 python3 -c 'import sys
for f in sys.argv[1:]: compile(open(f, encoding="utf-8").read(), f, "exec")'

# the files for the package managers, as a release writes them
ver=$(tr -d '[:space:]' < VERSION)
sum=$(printf '%064d' 1)
for cpu in x86_64 aarch64; do echo "$sum  RcloneExplorer-$ver-$cpu.deb"; done > "$work/sums"
python3 packaging/aur/make_pkgbuild.py "$ver" "$work/sums" "$work/aur"
bash -n "$work/aur/PKGBUILD"
python3 packaging/homebrew/make_cask.py "$ver" "$sum" "$work/tap"
ruby -c "$work/tap/Casks/rclone-explorer.rb" >/dev/null
python3 packaging/chocolatey/make_package.py "$ver" "$sum" "$work/choco"
python3 -c 'import sys, xml.dom.minidom as x; x.parse(sys.argv[1])' "$work/choco/rclone-explorer.nuspec"
python3 packaging/release_notes.py "$ver" "$work/notes.md"
echo "package files: fine"

tools/checks/site.sh "$work/site"
