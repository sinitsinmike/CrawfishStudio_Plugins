#!/bin/bash
set -eu
cd "$(dirname "$0")"
for arch in "${@:-arm64}"; do
 case "$arch" in
  arm64) target=11.0 ;;
  x86_64) target=10.13 ;;
  *) echo "Use arm64 or x86_64"; exit 2 ;;
 esac
 dir=build/$arch-SynthAU
 cmake -S . -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="$arch" -DCMAKE_OSX_DEPLOYMENT_TARGET="$target" -DCMAKE_CXX_FLAGS_RELEASE="-O2 -DNDEBUG"
 cmake --build "$dir" -j "${JOBS:-5}" --target Scope_AU PRA32U_AU PRA32U_Standalone PicoSynth_AU PicoSynth_Standalone Analog_AU Analog_Standalone Wavetable_AU Wavetable_Standalone Granular_AU Granular_Standalone GranularV2_AU GranularV2_Standalone
 mkdir -p "out/$arch"
 for unit in "$dir"/SynthAU/*_artefacts/Release/AU/*.component "$dir"/SynthAU/*_artefacts/Release/Standalone/*.app; do
  dest="out/$arch/$(basename "$unit")"
  ditto "$unit" "$dest"
  codesign --force --sign - "$dest"
  codesign --verify --strict "$dest"
 done
done
