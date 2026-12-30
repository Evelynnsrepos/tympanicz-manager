# Homebrew cask for the macOS build. Bump `version` with CMakeLists.txt (scripts/check-rules.sh checks).
cask "tympanicz" do
  version "0.11.1"
  sha256 :no_check

  url "https://github.com/Evelynnsrepos/tympanicz-manager/releases/latest/download/tympanicz-macos.dmg"
  name "Tympanicz"
  desc "Audiobookshelf client for audiobooks, podcasts, ebooks and music"
  homepage "https://github.com/Evelynnsrepos/tympanicz-manager"

  depends_on arch: :arm64

  app "tympanicz.app"

  caveats <<~EOS
    Tympanicz isn't notarized by Apple yet. If macOS refuses to open it, go to
    System Settings > Privacy & Security and choose Open Anyway.
  EOS
end
