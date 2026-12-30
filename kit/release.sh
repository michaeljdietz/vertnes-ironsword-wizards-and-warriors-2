#!/bin/sh
# Builds the ready-made downloads for every system into downloads/.
#
#   sh kit/release.sh <program name> <source files>       (HOWTO.txt goes into each one)
#
# Needs zip, llvm-lipo and: python3 -m pip install ziglang
set -e
name=$1; shift
zig="${ZIG:-python3 -m ziglang}"
lipo="${LIPO:-$(command -v llvm-lipo || command -v llvm-lipo-18)}"
work=build/release
rm -rf "$work" "downloads/$name-"*; mkdir -p "$work" downloads

compile() {     # <target> <output> [options] -- <sources>
    target=$1; output=$work/$2; shift 2
    mkdir -p "$(dirname "$output")"
    $zig cc -target "$target" -O2 -s -Ibuild -o "$output" "$@"
}
compile x86_64-windows-gnu   "windows/$name.exe" "$@"
compile x86_64-macos.11.0    mac-intel "$@"
compile aarch64-macos.11.0   mac-apple "$@"
compile x86_64-linux-musl    "linux-pc/$name" "$@"
compile aarch64-linux-musl   "linux-arm64/$name" "$@"
compile arm-linux-musleabihf "retropie/$name" -mcpu=arm1176jzf_s "$@"      # every Raspberry Pi
mkdir "$work/mac"
"$lipo" -create "$work/mac-intel" "$work/mac-apple" -output "$work/mac/$name"

# the C library inside the Linux programs wants its license along
musl=$(python3 -c 'import os, ziglang; print(os.path.join(os.path.dirname(ziglang.__file__), "lib/libc/musl/COPYRIGHT"))')
for system in windows mac linux-pc linux-arm64 retropie; do
    folder=$work/$system
    cp HOWTO.txt "$folder/"; chmod +x "$folder/$name"*
    rm -f "$folder"/*.pdb
    case $system in
        windows|mac) (cd "$folder" && zip -qX "../../../downloads/$name-$system.zip" *) ;;
        *) cp "$musl" "$folder/LICENSE-musl.txt"
           tar czf "downloads/$name-$system.tar.gz" --owner=0 --group=0 -C "$folder" . ;;
    esac
done
rm -rf "$work"
(cd downloads && sha256sum "$name-"* > SHA256SUMS)
