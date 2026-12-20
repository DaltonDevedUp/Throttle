#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
app=Throttle.app/Contents
mkdir -p "$app/MacOS"
cat > "$app/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Throttle</string>
<key>CFBundleIdentifier</key><string>local.throttle.desktop</string>
<key>CFBundleName</key><string>Throttle</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.5</string>
<key>CFBundleVersion</key><string>5</string>
<key>LSMinimumSystemVersion</key><string>14.0</string>
</dict></plist>
PLIST
swiftc -target arm64-apple-macosx14.0 -parse-as-library -O Sources/Desktop.swift -o "$app/MacOS/Throttle"
codesign --force --sign - Throttle.app
codesign --verify --strict Throttle.app
