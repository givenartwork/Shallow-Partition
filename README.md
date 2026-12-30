# ExFATClean

ExFATClean is a macOS background utility that detects writable external exFAT volumes and removes AppleDouble metadata files whose names start with `._`. It scans existing files when it starts or detects a new volume, then watches for changes. macOS can still create these files briefly before cleanup.

ExFATClean checks the AppleDouble signature before deleting a file, so ordinary files with the same prefix are kept. AppleDouble files can contain resource forks, Finder tags, and other Mac metadata. Use the utility on drives where you do not need that metadata.

## Install

Run these commands from the repository root on a Mac with the Xcode Command Line Tools installed:

```sh
(
  set -e
  dest="$HOME/Library/Application Support/ExFATClean"
  agent="$HOME/Library/LaunchAgents/local.exfatclean.plist"
  domain="gui/$(id -u)"

  mkdir -p "$dest" "$HOME/Library/LaunchAgents"
  clang -O2 -Wall -Wno-deprecated-declarations \
    -framework DiskArbitration -framework CoreServices -framework CoreFoundation \
    ExFATClean.c -o "$dest/ExFATClean.new"
  mv "$dest/ExFATClean.new" "$dest/ExFATClean"

  launchctl bootout "$domain/local.exfatclean" 2>/dev/null || true
  plutil -create xml1 "$agent"
  plutil -insert Label -string local.exfatclean "$agent"
  plutil -insert ProgramArguments -array "$agent"
  plutil -insert ProgramArguments.0 -string "$dest/ExFATClean" "$agent"
  plutil -insert RunAtLoad -bool YES "$agent"
  plutil -insert KeepAlive -bool YES "$agent"
  launchctl bootstrap "$domain" "$agent"
)
```

It starts immediately and runs whenever you log in. No separate drive registration is needed. Check its status with `launchctl print "gui/$(id -u)/local.exfatclean"`.

To uninstall, run `launchctl bootout "gui/$(id -u)/local.exfatclean"`, then move `~/Library/LaunchAgents/local.exfatclean.plist` and `~/Library/Application Support/ExFATClean` to Trash.
