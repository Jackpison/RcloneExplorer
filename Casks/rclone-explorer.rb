cask "rclone-explorer" do
  version "6.0.0"
  sha256 "25be0afaf1bc63e72645e91c8db81ec69b186f547a1dda2b9b38207cb64c6d37"

  url "https://github.com/Jackpison/RcloneExplorer/releases/download/v#{version}/RcloneExplorer-#{version}-macos-universal.dmg"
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
