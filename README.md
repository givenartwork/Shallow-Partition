# Shallow Partition

Shallow Partition is a macOS app that automatically removes AppleDouble metadata files (`._*`) from writable external exFAT drives. It scans each drive when it connects and watches for new metadata while it stays connected. Files can briefly appear before cleanup.

It checks the AppleDouble signature so ordinary files with names starting with `._` are kept. AppleDouble files can contain resource forks, Finder tags, and other Mac metadata. Use Shallow Partition on drives where you do not need that metadata.

## Install on macOS 13 or newer

1. Download **Shallow-Partition-1.0.0.zip** from [GitHub Releases](https://github.com/givenartwork/ExFATClean/releases/latest). Sign in with an account that can access the private repository.
2. Extract the ZIP and move **Shallow Partition.app** to **Applications**.
3. Open the app and click **Start Cleaning**. If macOS asks, allow access to removable volumes and enable its background activity in **System Settings → General → Login Items**.

The app includes Apple silicon and Intel builds. Once enabled, the cleaner starts when you log in and keeps running when you close the app window. Open the app again and click **Stop Cleaning** to turn it off. Stop cleaning before moving the app to Trash to uninstall.

The release is signed ad hoc and is not notarized by Apple. macOS Gatekeeper may block the first launch. See [Apple’s guidance on opening apps from unidentified developers](https://support.apple.com/guide/mac-help/open-a-mac-app-from-an-unidentified-developer-mh40616/mac).

## Replace the old ExFATClean service

If you previously installed ExFATClean as a LaunchAgent, unload it before starting Shallow Partition:

```sh
launchctl bootout "gui/$(id -u)/local.exfatclean"
```

Move `~/Library/LaunchAgents/local.exfatclean.plist` to Trash so the old service does not start at the next login.

## Build from source

With Xcode Command Line Tools installed, run:

```sh
sh macOS/build.sh "$PWD/build"
```

The app will be in `build/Shallow Partition.app`.
