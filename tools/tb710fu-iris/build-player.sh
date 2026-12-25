#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
target="${1:?provide an unused absolute output path ending in .app}"
[[ $target == /*.app && ! -e $target && ! -L $target ]] || exit 1
mkdir -p "$target/Contents/MacOS"
cat > "$target/Contents/Info.plist" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>org.unixnu.tb710fu.IrisPlayer</string>
<key>CFBundleName</key><string>Iris Player</string>
<key>CFBundleExecutable</key><string>IrisPlayer</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>1</string>
<key>CFBundleDocumentTypes</key><array><dict>
<key>CFBundleTypeRole</key><string>Viewer</string>
<key>LSHandlerRank</key><string>Alternate</string>
<key>LSItemContentTypes</key><array><string>public.movie</string></array>
</dict></array></dict></plist>
EOF
xcrun clang -O2 -fobjc-arc -framework Cocoa -framework AVKit -framework AVFoundation \
    -framework CoreMedia -framework WebKit -framework UniformTypeIdentifiers IrisPlayer.m -o "$target/Contents/MacOS/IrisPlayer"
codesign -s - "$target"
codesign --verify --strict "$target"
