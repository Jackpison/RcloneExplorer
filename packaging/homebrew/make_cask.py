#!/usr/bin/env python3
"""Writes Casks/rclone-explorer.rb, what Homebrew installs on a Mac, for one
release.

    python3 packaging/homebrew/make_cask.py <version> <sha256-of-dmg> [folder]

Run by the release job after a release is published. The repository itself is
the Homebrew tap:

    brew tap jackpison/rclone-explorer https://github.com/Jackpison/RcloneExplorer
    brew install --cask jackpison/rclone-explorer/rclone-explorer
"""
import os
import re
import sys

ver, sha = sys.argv[1], sys.argv[2].lower()
if not re.fullmatch(r"\d+\.\d+\.\d+", ver) or not re.fullmatch(r"[0-9a-f]{64}", sha):
    sys.exit("usage: make_cask.py <x.y.z> <sha256> [folder]")
top = sys.argv[3] if len(sys.argv) > 3 else os.path.join(os.path.dirname(__file__), "..", "..")

# zap (only with `brew uninstall --zap`) leaves the remotes alone: they are
# rclone's own file, ~/.config/rclone/rclone.conf
cask = f'''cask "rclone-explorer" do
  version "{ver}"
  sha256 "{sha}"

  url "https://github.com/Jackpison/RcloneExplorer/releases/download/v#{{version}}/RcloneExplorer-#{{version}}-macos-universal.dmg"
  name "Rclone Explorer"
  desc "Browse, transfer and sync files on cloud storage with rclone"
  homepage "https://jackpison.github.io/RcloneExplorer/"

  livecheck do
    url :url
    strategy :github_latest
  end

  depends_on macos: :sonoma

  app "Rclone Explorer.app"

  uninstall quit: "io.github.jackpison.RcloneExplorer"

  zap trash: [
    "~/Library/Application Support/rclone-browser/rclone-browser",
    "~/Library/Caches/rclone-browser/rclone-browser",
    "~/Library/Preferences/com.rclone-browser.rclone-browser.plist",
  ]

  caveats <<~EOS
    Apple has not checked this app, so macOS blocks the first start of each
    version. Open it once, then allow it in System Settings > Privacy &
    Security with "Open Anyway". It needs macOS 14.4 or later.
  EOS
end
'''
out = os.path.join(top, "Casks", "rclone-explorer.rb")
os.makedirs(os.path.dirname(out), exist_ok=True)
with open(out, "w", encoding="utf-8", newline="\n") as f:
    f.write(cask)
print("wrote Casks/rclone-explorer.rb for", ver)
