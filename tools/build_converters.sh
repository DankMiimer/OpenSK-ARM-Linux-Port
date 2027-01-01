#!/bin/bash
# The programs that make the game's data, with this port's changes (patch_oskc.py), into OUT: for the PC, or for handhelds.
#   bash tools/build_converters.sh ENGINE ETCPAK OUT                 for this PC; needs zlib's headers
#   bash tools/build_converters.sh ENGINE ETCPAK OUT ZLIB_SOURCE     for ARM64, each program with everything in it
# ENGINE: OpenSK-Vita's checkout, it stays as it is. ETCPAK: a checkout of github.com/wolfpld/etcpak. The source from
# zlib.net, unpacked (tried with 1.3.1). OUT/install is then what tools/package.sh and install.py want.
set -euo pipefail
[ $# = 3 ] || [ $# = 4 ] || { sed -n '2,7s/^# //p' "$0"; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
osk=$(realpath "$1") etc=$(realpath "$2")
[ $# = 4 ] && zlib=$(realpath "$4")
mkdir -p "$3"; out=$(realpath "$3") n=$(nproc)
version=$(git -C "$osk" describe --tags 2>/dev/null || echo unknown)

rm -rf "$out/src" "$out/install" "$out/build"  # (the sources have the dates of their commit: a build that is there would take changed ones for old ones)
mkdir -p "$out/src" "$out/install/bin" "$out/install/scripts" "$out/install/tools/oskc"
git -C "$osk" archive HEAD | tar x -C "$out/src"
python3 "$here/patch_oskc.py" "$out/src"
cp "$here/osk_hangs.cpp" "$out/src/tools/oskc/main_hangs.cpp"
cp "$here/osk_atsolid.cpp" "$out/src/tools/oskc/main_atsolid.cpp"
cp "$here"/osk_{etc2.cpp,etc2.h,inflate.h} "$out/src/tools/oskc/"
mkdir -p "$out/src/tools/gles" && cp "$here/../gles/kes_hang.h" "$out/src/tools/gles/"

if [ $# = 4 ]; then
  x=aarch64-linux-gnu- F="-mcpu=cortex-a53 -fsigned-char -ffp-contract=off"
  if [ ! -f "$out/zlib/libz.a" ]; then
    mkdir -p "$out/zlib"
    (cd "$out/zlib" && CC=${x}gcc AR=${x}ar RANLIB=${x}ranlib CFLAGS="-O3 -mcpu=cortex-a53" "$zlib/configure" --static && make -j"$n" libz.a) > "$out/zlib.log"
  fi
  how=(-DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 -DCMAKE_C_COMPILER=${x}gcc -DCMAKE_CXX_COMPILER=${x}g++ -DCMAKE_ASM_COMPILER=${x}gcc
    "-DCMAKE_C_FLAGS=$F" "-DCMAKE_CXX_FLAGS=$F" -DCMAKE_EXE_LINKER_FLAGS=-static -DZLIB_INCLUDE_DIR="$zlib" -DZLIB_LIBRARY="$out/zlib/libz.a")
  cp "$out/zlib/zconf.h" "$zlib/zconf.h" 2>/dev/null || true
else
  x=
  how=(-DETCPAK_FLAGS=-march=native)
fi
cmake -S "$out/src" -B "$out/build" -G Ninja "-DETCPAK=$etc" -DCMAKE_BUILD_TYPE=Release -DCMAKE_SKIP_RPATH=ON -DOSK_SHIP_VERSION="${version#v}" "${how[@]}" > "$out/cmake.log" 2>&1 || { tail -20 "$out/cmake.log"; exit 1; }
cd "$out/build"
ninja $(ninja -t targets all | grep -oE '^tools/(oskc/)?osk-[a-z0-9]+:' | tr -d : | sort -u) > "$out/build.log" 2>&1 || { tail -30 "$out/build.log"; exit 1; }

i=$out/install
cp "$here/install.py" "$here/gait_clips.txt" "$i/"
cp "$out"/build/tools/oskc/osk-* "$i/bin/"
rm -f "$i"/bin/*.exe
${x}strip "$i"/bin/*
cp "$out"/src/scripts/{convert_all,pak_missing,pak_merge}.py "$i/scripts/"
cp -r "$out/src/tools/oskc/lists" "$i/tools/oskc/"
mkdir -p "$out/licenses"
cp "$out/src/third_party/meshoptimizer/LICENSE.md" "$out/licenses/LICENSE.meshoptimizer"
cp "$out/src/third_party/stb/LICENSE.txt" "$out/licenses/LICENSE.stb_truetype"
cp "$etc/LICENSE.txt" "$out/licenses/LICENSE.etcpak"
sed -n '/^\/\* LICENSE:/,$p' "$etc/bcdec.h" > "$out/licenses/LICENSE.bcdec"
[ $# = 4 ] && cp "$zlib/LICENSE" "$out/licenses/LICENSE.zlib"
echo "OpenSK-Vita $version" > "$i/bin/BUILD_ID"
python3 "$i/install.py" format > "$i/format"
echo "$i: $(ls "$i/bin" | wc -l) programs, $(du -sh "$i" | cut -f1)"