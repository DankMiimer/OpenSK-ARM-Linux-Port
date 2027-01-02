#!/bin/bash
# Builds OpenSK-Vita's own renderer and program for ARM64 handhelds (see gles/). SYSROOT: include/{EGL,GLES3,KHR,SDL2}, lib/libSDL2.so
# FFMPEG: the source from ffmpeg.org, unpacked (7.1.1): its decoders of WMA (voices, music) and Bink (the film before the title) and nothing else go into the program (LGPL 2.1)
set -euo pipefail
if [[ $# != 4 ]]; then
    echo "Usage: bash build_gles.sh UPSTREAM SYSROOT FFMPEG OUT" >&2
    exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
flags="-mcpu=cortex-a53"
ffmpeg=$(realpath "$3")
set -- "$1" "$2" "$4"
mkdir -p "$3/wma"
wma=$(realpath "$3/wma")
mkdir -p "$3/licenses" && cp "$ffmpeg/COPYING.LGPLv2.1" "$3/licenses/LICENSE.ffmpeg"
if [[ ! -f $wma/libavcodec/libavcodec.a ]] || ! grep -q 'define CONFIG_BINK_DECODER 1' "$wma/config_components.h"; then
    (cd "$wma"
    "$ffmpeg/configure" --arch=aarch64 --cpu=cortex-a53 --target-os=linux --enable-cross-compile --cross-prefix=aarch64-linux-gnu- --pkg-config=false \
        --disable-everything --disable-autodetect --disable-doc --disable-programs --disable-network --disable-avdevice --disable-avformat --disable-avfilter \
        --disable-swscale --disable-swresample --disable-postproc --disable-debug --disable-pthreads --enable-static --disable-shared --enable-decoder=wmav2,bink,binkaudio_dct,binkaudio_rdft
    echo "CFLAGS += -include $here/gles/kes_glibc.h -ffunction-sections -fdata-sections -ffile-prefix-map=$ffmpeg=ffmpeg -ffile-prefix-map=$here/gles=gles" >> ffbuild/config.mak
    make -j "${JOBS:-8}" && aarch64-linux-gnu-strip -g libav*/*.a) > "$wma.log" 2>&1 || { tail -n 20 "$wma.log" >&2; exit 1; }
fi
cmake -S "$here/gles" -B "$3" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 -DCMAKE_C_COMPILER=aarch64-linux-gnu-gcc \
    -DCMAKE_SKIP_RPATH=ON -DCMAKE_C_FLAGS="$flags" -DCMAKE_C_FLAGS_RELEASE="" \
    -DOSK="$(realpath "$1")" -DSYS="$(realpath "$2")" -DWMA="$ffmpeg" -DWMA_LIB="$wma"
cmake --build "$3" -j "${JOBS:-8}" -- -k 0

# One program for every firmware: it may ask for nothing newer than the oldest one has (ArkOS: glibc 2.30)
newest=$(aarch64-linux-gnu-objdump -T "$3/opensk" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -n 1)
echo "opensk needs glibc ${newest#GLIBC_} and $(aarch64-linux-gnu-readelf -d "$3/opensk" | sed -n 's/.*NEEDED.*\[\(.*\)\]/\1/p' | tr '\n' ' ')"
if [[ $(printf '%s\n' "$newest" GLIBC_2.27 | sort -V | tail -n 1) != GLIBC_2.27 ]]; then
    echo "That is too new: see gles/kes_glibc.h" >&2
    exit 1
fi
