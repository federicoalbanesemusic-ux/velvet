#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0
cmake --build build --config Release --target Velvet_VST3 --parallel 3
root="$PWD/staging"
rm -rf "$root"
mkdir -p "$root/Library/Audio/Plug-Ins/VST3"
cp -R "$PWD/build/Velvet_artefacts/Release/VST3/VELVET.vst3" "$root/Library/Audio/Plug-Ins/VST3/"
plugin="$root/Library/Audio/Plug-Ins/VST3/VELVET.vst3"
exe="$plugin/Contents/MacOS/VELVET"
codesign --force --deep --sign - "$plugin"
lipo -info "$exe"
lipo "$exe" -verify_arch arm64 x86_64
codesign --verify --deep --strict --verbose=2 "$plugin"
pkgbuild --root "$root" --identifier com.castleaudio.velvet.installer --version 0.2.0 --install-location / VELVET-Universal.pkg
