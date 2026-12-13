#!/bin/bash
# Installs House of Sounds for the current user (VST3 + AU) and clears the macOS download quarantine.
# The piano samples are inside each plugin, so nothing else needs installing.
cd "$(dirname "$0")"
V3=~/Library/Audio/Plug-Ins/VST3; AU=~/Library/Audio/Plug-Ins/Components
mkdir -p "$V3" "$AU"
rm -rf "$V3/House of Sounds.vst3" "$AU/House of Sounds.component"
cp -R "House of Sounds.vst3" "$V3/" && cp -R "House of Sounds.component" "$AU/"
xattr -dr com.apple.quarantine "$V3/House of Sounds.vst3" "$AU/House of Sounds.component" 2>/dev/null
echo ""
echo "House of Sounds installed:"
echo "  $V3/House of Sounds.vst3"
echo "  $AU/House of Sounds.component"
echo ""
echo "FL Studio: Options > Manage plugins > Find installed plugins, then tick House of Sounds."
