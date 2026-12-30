#!/bin/sh
set -eu
destination=${1:?Usage: sh macOS/build.sh /absolute/path/to/output-directory}
cd "$(dirname "$0")/.."

app="$destination/Shallow Partition.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Library/LaunchAgents" "$app/Contents/Resources"
cp macOS/Resources/AppIcon.icns "$app/Contents/Resources/"
cp macOS/Info.plist "$app/Contents/"
cp macOS/local.shallow-partition.cleaner.plist "$app/Contents/Library/LaunchAgents/"

sdk=$(xcrun --sdk macosx --show-sdk-path)
build=$(mktemp -d)
trap 'rm "$build"/ui-arm64 "$build"/ui-x86_64 "$build"/cleaner-arm64 "$build"/cleaner-x86_64 2>/dev/null || true; rmdir "$build"' EXIT
for arch in arm64 x86_64; do
    xcrun swiftc -parse-as-library -O -sdk "$sdk" -target "$arch-apple-macos13.0" \
        macOS/ShallowPartition.swift -o "$build/ui-$arch"
    xcrun clang -O2 -Wall -Wno-deprecated-declarations -arch "$arch" -mmacosx-version-min=13.0 \
        -framework DiskArbitration -framework CoreServices -framework CoreFoundation \
        ExFATClean.c -o "$build/cleaner-$arch"
done
lipo -create "$build/ui-arm64" "$build/ui-x86_64" -output "$app/Contents/MacOS/ShallowPartition"
lipo -create "$build/cleaner-arm64" "$build/cleaner-x86_64" -output "$app/Contents/MacOS/cleaner"
codesign --force --sign - "$app/Contents/MacOS/cleaner"
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"
