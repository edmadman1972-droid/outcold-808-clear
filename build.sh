#!/bin/bash
# Builds OutCold 808 Clear and installs it to ~/Library/Audio/Plug-Ins/VST3
set -e
cd "$(dirname "$0")"

if ! xcode-select -p >/dev/null 2>&1; then
  echo "Installing Apple's free developer tools (a window will pop up)..."
  xcode-select --install || true
  echo "When that install finishes, run this script again."
  exit 1
fi

if ! command -v cmake >/dev/null 2>&1; then
  if command -v brew >/dev/null 2>&1; then
    brew install cmake
  else
    echo "CMake is needed. Install it from https://cmake.org/download/"
    echo "(or install Homebrew from https://brew.sh and run this again)."
    exit 1
  fi
fi

echo "Building OutCold 808 Clear (first build downloads JUCE and takes a few minutes)..."
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j 8

bash make_installer.sh || true

echo ""
echo "Done! OutCold 808 Clear is installed in ~/Library/Audio/Plug-Ins/VST3"
echo "Restart Reason (or rescan plugins) and look for it under OutCold."
