#!/usr/bin/env bash
set -euo pipefail

REPO="abhaykrishnan44/obs-lgx"
ASSET="obs-lgx-macos-arm64.zip"
PLUGINS_DIR="$HOME/Library/Application Support/obs-studio/plugins"

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "This installer is for macOS only."
    exit 1
fi

if [[ "$(uname -m)" != "arm64" ]]; then
    echo "Warning: prebuilt obs-lgx.plugin targets Apple Silicon (arm64)."
fi

TMP_DIR="$(mktemp -d)"
cleanup() { rm -rf "$TMP_DIR"; }
trap cleanup EXIT

echo "Downloading latest $ASSET from $REPO..."
curl -fsSL -L "https://github.com/$REPO/releases/latest/download/$ASSET" -o "$TMP_DIR/$ASSET"

echo "Extracting to $PLUGINS_DIR..."
mkdir -p "$PLUGINS_DIR"
ditto -xk "$TMP_DIR/$ASSET" "$TMP_DIR/extracted"
rm -rf "$PLUGINS_DIR/obs-lgx.plugin"
cp -R "$TMP_DIR/extracted/obs-lgx.plugin" "$PLUGINS_DIR/obs-lgx.plugin"

echo "Clearing macOS quarantine flag..."
xattr -dr com.apple.quarantine "$PLUGINS_DIR/obs-lgx.plugin"

echo "Done! Restart OBS Studio and add: Sources -> + -> AVerMedia LGX / LGX2 Capture"
