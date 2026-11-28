#!/bin/bash
# Packs the built plugin into a double-click macOS installer (.pkg) in the "dist" folder.
set -e
cd "$(dirname "$0")"

VST=$(find build -type d -name "OutCold 808 Clear.vst3" -path "*_artefacts*" | head -n1)
if [ -z "$VST" ]; then echo "Build the plugin first (run build.sh)."; exit 1; fi

rm -rf pkgroot dist
mkdir -p "pkgroot/Library/Audio/Plug-Ins/VST3" dist
cp -R "$VST" "pkgroot/Library/Audio/Plug-Ins/VST3/"
codesign --force --deep -s - "pkgroot/Library/Audio/Plug-Ins/VST3/OutCold 808 Clear.vst3" || true

pkgbuild --root pkgroot \
         --identifier com.outcold.808clear \
         --version 1.0.0 \
         --install-location / \
         "dist/OutCold 808 Clear Installer.pkg"
rm -rf pkgroot
echo "Installer ready: dist/OutCold 808 Clear Installer.pkg"
