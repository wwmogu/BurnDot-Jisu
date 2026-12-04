#!/bin/sh
# Build a portable Windows GUI release with MinGW.
set -eu
cd "$(dirname "$0")/.."
cmake -S . -B build-mingw -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-toolchain.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-mingw --target burndot-jisu --parallel
version=$(sed -n 's/.*kProductVersion = "\([^"]*\)".*/\1/p' include/jisu/product.hpp)
test -n "$version"
name="BurnDot-Jisu-$version-windows-x64"
mkdir -p dist
archive=$(mktemp dist/.burndot-jisu-zip.XXXXXXXX)
trap 'rm -f "$archive"' EXIT
python3 - "$archive" <<'PY'
import sys
from zipfile import ZIP_DEFLATED, ZipFile

with ZipFile(sys.argv[1], "w", compression=ZIP_DEFLATED) as package:
    package.write("build-mingw/burndot-jisu.exe", "burndot-jisu.exe")
    for name in ("README.md", "README_CN.md", "CHANGELOG.md", "LICENSE", "THIRD_PARTY_NOTICES.md"):
        package.write(name)
PY
mv -f "$archive" "dist/$name.zip"
( cd dist && sha256sum "$name.zip" > SHA256SUMS.txt )
echo "wrote dist/$name.zip"
