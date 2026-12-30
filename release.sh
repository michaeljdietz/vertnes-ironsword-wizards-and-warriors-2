#!/bin/sh
# Builds the downloads for every system into downloads/. Needs: pip install ziglang, llvm-lipo, zip.
set -e
cd "$(dirname "$0")"
ZIG="${ZIG:-python3 -m ziglang}"; LIPO="${LIPO:-$(command -v llvm-lipo || command -v llvm-lipo-18)}"
N=vertnes-ironsword; rm -rf downloads/vertnes-* build/rel; mkdir -p downloads build/rel
b() { t=$1; o=$2; shift 2; mkdir -p "$(dirname "build/rel/$o")"; $ZIG cc -target "$t" -O2 -s "$@" -o "build/rel/$o" ironsword_transform.c sha1.c; }
b x86_64-windows-gnu   windows/$N.exe
b x86_64-macos.11.0    m-x64
b aarch64-macos.11.0   m-arm
b x86_64-linux-musl    linux-pc/$N
b arm-linux-musleabihf retropie/$N -mcpu=arm1176jzf_s
b aarch64-linux-musl   linux-arm64/$N
mkdir build/rel/mac; "$LIPO" -create build/rel/m-x64 build/rel/m-arm -output build/rel/mac/$N
for s in windows mac linux-pc retropie linux-arm64; do
  cp HOWTO.txt build/rel/$s/; chmod +x build/rel/$s/$N*
  case $s in
    windows|mac) (cd build/rel/$s && zip -qX ../../../downloads/$N-$s.zip *) ;;
    *) tar czf downloads/$N-$s.tar.gz --owner=0 --group=0 -C build/rel/$s . ;;
  esac
done
rm -rf build/rel; (cd downloads && sha256sum vertnes-* > SHA256SUMS); ls -l downloads
