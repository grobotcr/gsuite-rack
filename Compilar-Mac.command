#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export PATH="/Applications/CMake.app/Contents/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"
if [[ "$(uname -s)" != "Darwin" ]]; then
  echo "Este comando necesita macOS."
  exit 1
fi
if ! xcode-select -p >/dev/null 2>&1; then
  echo "Instala las herramientas de Apple con: xcode-select --install"
  exit 1
fi
if ! command -v cmake >/dev/null 2>&1; then
  echo "Instala CMake desde https://cmake.org/download/ o con: brew install cmake"
  exit 1
fi
if ! command -v git >/dev/null 2>&1; then
  echo "Falta git. Instala las herramientas de Apple: xcode-select --install"
  exit 1
fi
echo "GSUITE RACK - compilación universal (Apple Silicon + Intel)"
echo "La primera ejecución descarga JUCE desde su repositorio oficial."
cmake -S . -B build-mac -DCMAKE_BUILD_TYPE=Release \
  '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build-mac --config Release --parallel 2
ctest --test-dir build-mac -C Release --output-on-failure
APP="build-mac/GSuiteRack_artefacts/Release/GSUITE RACK.app"
if [[ ! -d "$APP" ]]; then
  echo "No se encontró la aplicación. Revisa los errores anteriores."
  exit 1
fi
# Ad-hoc signing for local testing; this is not Apple notarization.
codesign --force --deep --sign - "$APP"
mkdir -p dist
ditto -c -k --sequesterRsrc --keepParent "$APP" "dist/GSUITE-RACK-mac-universal.zip"
echo "Aplicación creada en: $PWD/$APP"
echo "Paquete creado en: $PWD/dist/GSUITE-RACK-mac-universal.zip"
if [[ "${CI:-}" != "true" ]]; then
  open -R "$APP"
fi
