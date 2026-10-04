#!/usr/bin/env bash
# Install metroskrew and point tools/mwccarm at it.
#
# metroskrew runs the Metrowerks compilers natively, so this replaces the
# mwccarm_dsi_1.1.zip + wine setup described in INSTALL.md. Run it from the
# project root.

set -euo pipefail

SKREW_VER="${SKREW_VER:-0.1.3}"
SKREW_DIR="tools/metroskrew"
SKREW_URL="https://github.com/mid-kid/metroskrew/releases/download/$SKREW_VER/metroskrew-linux.tar.xz"

# Black links against TWL-SDK 1.1, which CodeWarrior calls dsi/1.1.
VERSIONS="dsi/1.1"

if [[ ! -x "$SKREW_DIR/bin/mwccarm" ]]; then
    echo "Fetching metroskrew $SKREW_VER"
    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT
    curl -fL --progress-bar -o "$tmp/metroskrew.tar.xz" "$SKREW_URL"
    tar xf "$tmp/metroskrew.tar.xz" -C "$tmp"
    rm -rf "$SKREW_DIR"
    mv "$tmp/metroskrew" "$SKREW_DIR"
fi

for version in $VERSIONS; do
    mkdir -p "tools/mwccarm/$version"
    depth="../../.."
    for tool in mwccarm mwasmarm mwldarm; do
        cat > "tools/mwccarm/$version/$tool.exe" <<EOF
#!/bin/sh
# Run the Metrowerks $tool for SDK $version through metroskrew's native loader.
exec "\$(dirname "\$0")/$depth/metroskrew/bin/$tool" -wrap:sdk $version "\$@"
EOF
        chmod +x "tools/mwccarm/$version/$tool.exe"
    done
done

echo "tools/mwccarm now runs $SKREW_DIR"
