cask "rclone-explorer" do
  version "6.0.1"
  sha256 "479d0bdb2f314318e712bc68cdd4f77f76f18ad1423af0a541a093302087c6c5"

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
