#!/bin/sh
# Build the MinGW Windows executable and a portable zip.
# The zip contains the program, the READMEs, the changelog, LICENSE and THIRD_PARTY_NOTICES.md. It does not
# contain a data folder. BurnDot 极速版 creates burndot-jisu-data only after the
# person running it chooses portable mode or a folder.
set -eu
cd "$(dirname "$0")/.."
cmake -S . -B build-mingw -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-toolchain.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-mingw --parallel
mkdir -p dist/burndot-jisu
cp build-mingw/burndot-jisu.exe dist/burndot-jisu/burndot-jisu.exe
cp build-mingw/burndot-jisu-cli.exe dist/burndot-jisu/burndot-jisu-cli.exe
cp README.md README_CN.md CHANGELOG.md LICENSE THIRD_PARTY_NOTICES.md dist/burndot-jisu/
version=$(sed -n 's/.*kProductVersion = "\([^"]*\)".*/\1/p' include/jisu/product.hpp)
test -n "$version"
name="BurnDot-Jisu-$version-windows-x64"
rm -f "dist/$name.zip"
( cd dist/burndot-jisu && zip -r -X "../$name.zip" . )
rm -rf dist/burndot-jisu
( cd dist && sha256sum "$name.zip" > SHA256SUMS.txt )
echo "wrote dist/$name.zip"
