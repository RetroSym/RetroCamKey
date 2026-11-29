#!/bin/sh
# Builds RetroCamKey (FP1 binary ships; FP2 compiled as check) and packs dist/RetroCamKey.sis.
set -e
cd "$(dirname "$0")"
NOKIA=$(cd ../.. && pwd)
SDK=${SDK:-$NOKIA/symbian-sdk}
TC=${TC:-$NOKIA/symbian-s60v3-toolchain}
TOOLS=${TOOLS:-$NOKIA/retrosend/tools}
PY=${PY:-$TOOLS/mamba/py27/bin/python2}
ENS=${ENS:-$TOOLS/ensymble/src/ensymble.py}
VERSION=$(sed -n 's/^#define CK_VERSION "\([0-9.]*\)".*/\1/p' inc/retrocamkey.hrh)
echo "RetroCamKey $VERSION"

build_with() {   # label epocroot pathprefix
  label=$1
  rm -rf "build/$label"; mkdir -p "build/$label"
  cp -r group inc src data "build/$label/"
  (
    export EPOCROOT=$2
    export PATH=$3:$PATH
    cd "build/$label/group"
    bldmake bldfiles >../build.log 2>&1
    abld build gcce urel >>../build.log 2>&1
  ) || true
  rel="$2epoc32/release/gcce/urel"; z="$2epoc32/data/z"
  if grep -qE "\*\*\*|error:|Error:|undefined reference" "build/$label/build.log" || [ ! -f "$rel/retrocamkey.exe" ]; then
    echo "$label build failed:"; grep -E "\*\*\*|error|Error|undefined" "build/$label/build.log" | head -60; exit 1
  fi
  mkdir -p "build/$label/out"
  cp "$rel/retrocamkey.exe" "$z/resource/apps/retrocamkey.rsc" \
     "$z/private/10003a3f/import/apps/retrocamkey_reg.rsc" "build/$label/out/"
  echo "$label: $(ls -l build/$label/out/retrocamkey.exe | awk '{print $5}') bytes"
}
build_with fp1 "$TC/s60_31/" "$TC/gnupoc-bin:$TC/csl-gcc/bin"
build_with fp2 "$SDK/s60_32/" "$SDK/gnupoc-bin:$SDK/csl-gcc/bin"

mkdir -p cert
if [ ! -f cert/key.pem ]; then
  openssl req -x509 -newkey rsa:1024 -sha1 -nodes -not_before 20080101000000Z -not_after 20371231000000Z \
    -subj "/CN=RetroCamKey/O=RetroCamKey" -keyout cert/key.pem -out cert/cert.pem 2>/dev/null
  openssl rsa -in cert/key.pem -traditional -out cert/key.pem 2>/dev/null
fi
rm -rf build/sis && mkdir -p build/sis/sys/bin build/sis/resource/apps build/sis/private/10003a3f/import/apps
cp build/fp1/out/retrocamkey.exe build/sis/sys/bin/
cp build/fp1/out/retrocamkey.rsc build/sis/resource/apps/
cp build/fp1/out/retrocamkey_reg.rsc build/sis/private/10003a3f/import/apps/
mkdir -p dist
"$PY" "$ENS" simplesis --uid=0xE7A3D5F1 --version="$VERSION" --caption="RetroCamKey" --vendor="RetroCamKey" \
  --cert=cert/cert.pem --privkey=cert/key.pem build/sis dist/RetroCamKey.sis </dev/null >build/simplesis.log 2>&1 || { cat build/simplesis.log; exit 1; }
ls -la dist
