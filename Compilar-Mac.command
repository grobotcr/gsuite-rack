#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
cmake -S . -B build-mac -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 -DBUILD_TESTING=ON
cmake --build build-mac --config Release --parallel 3
ctest --test-dir build-mac -C Release --output-on-failure
app="build-mac/GSuiteRack_artefacts/Release/GSUITE RACK.app"
if [ ! -d "$app" ]; then
  echo "No se encontró la aplicación: $app" >&2
  exit 1
fi
mkdir -p dist
ditto -c -k --sequesterRsrc --keepParent "$app" "dist/GSUITE-RACK-Mac-Universal-Prueba.zip"
echo "Archivo preparado: dist/GSUITE-RACK-Mac-Universal-Prueba.zip"