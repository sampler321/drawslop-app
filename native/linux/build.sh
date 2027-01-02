#!/bin/sh
# Builds native Linux Drawslop binary at target/linux/drawslop using standard Linux tools.
# Usage: ./native/linux/build.sh
#
# Dependencies:
#   - Blood compiler (`blood` on PATH, or BLOOD=/path/to/blood)
#   - Debian/Ubuntu:
#       clang lld pkg-config wayland-scanner wayland-protocols glslang-tools spirv-cross
#       libwayland-dev libxkbcommon-dev libegl-dev libgles-dev
#       libfreetype-dev libfontconfig-dev libpng-dev libjpeg-dev libx11-dev libxi-dev
#   - Fedora:
#       clang lld pkgconf-pkg-config wayland-devel wayland-protocols-devel glslang spirv-cross-cli
#       libxkbcommon-devel mesa-libEGL-devel mesa-libGLES-devel
#       freetype-devel fontconfig-devel libpng-devel libjpeg-turbo-devel libX11-devel libXi-devel
#   - Arch:
#       clang lld pkgconf wayland wayland-protocols glslang spirv-cross
#       libxkbcommon libglvnd freetype2 fontconfig libpng libjpeg-turbo libx11 libxi
set -eu

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUT="$ROOT/target/linux"
SHADERS="$OUT/shaders"
WL_OUT="$OUT/wl"
IR_OUT="$OUT/ir"
APP_OBJ="$OUT/app_obj"
C_OBJ="$OUT/c_obj"
CC=${CC:-clang}
CXX=${CXX:-clang++}
BLOOD=${BLOOD:-blood}
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 8)}

mkdir -p "$OUT" "$SHADERS" "$WL_OUT" "$APP_OBJ" "$C_OBJ"

# 1. Compile shared HLSL -> GLSL ES 3.20 (target/linux/shaders/glsl.h)
if [ ! -s "$SHADERS/glsl.h" ] || [ "$ROOT/native/shaders.hlsl.h" -nt "$SHADERS/glsl.h" ]; then
    echo "[linux] compiling shaders -> target/linux/shaders/glsl.h"
    SH_BIN="$SHADERS/bin"
    rm -rf "$SH_BIN"
    mkdir -p "$SH_BIN"
    if ! command -v glslang >/dev/null 2>&1; then
        if GLSLANG_VAL=$(command -v glslangValidator 2>/dev/null); then
            # Not a link: Blood stops at links anywhere in the package.
            printf '#!/bin/sh\nexec "%s" "$@"\n' "$GLSLANG_VAL" > "$SH_BIN/glslang"
            chmod +x "$SH_BIN/glslang"
        else
            echo "error: glslang (or glslangValidator) not found on PATH" >&2
            exit 1
        fi
    fi
    if ! command -v spirv-cross >/dev/null 2>&1; then
        echo "error: spirv-cross not found on PATH" >&2
        exit 1
    fi
    if [ "$CXX" != "clang++" ] || ! command -v clang++ >/dev/null 2>&1; then
        CXX_BIN=$(command -v "$CXX" 2>/dev/null || printf '%s' "$CXX")
        printf '#!/bin/sh\nexec "%s" "$@"\n' "$CXX_BIN" > "$SH_BIN/clang++"
        chmod +x "$SH_BIN/clang++"
    fi
    PATH="$SH_BIN:$PATH" JOBS="$JOBS" sh "$ROOT/native/android/shaders.sh" "$SHADERS"
fi

# 2. Generate Wayland extension protocol bindings via wayland-scanner
WL_PROTO=${WAYLAND_PROTOCOLS_DIR:-}
if [ -z "$WL_PROTO" ]; then
    WL_PROTO=$(pkg-config --variable=pkgdatadir wayland-protocols 2>/dev/null || true)
fi
if [ -z "$WL_PROTO" ] || [ ! -d "$WL_PROTO" ]; then
    for d in /usr/share/wayland-protocols /usr/local/share/wayland-protocols; do
        if [ -d "$d" ]; then WL_PROTO="$d"; break; fi
    done
fi
if [ -z "$WL_PROTO" ] || [ ! -d "$WL_PROTO" ]; then
    echo "error: wayland-protocols not found; install wayland-protocols or set WAYLAND_PROTOCOLS_DIR" >&2
    exit 1
fi

gen_wl() {
    xml="$WL_PROTO/$1"
    base="$2"
    if [ ! -f "$xml" ]; then
        echo "error: missing Wayland protocol XML: $xml" >&2
        exit 1
    fi
    if [ ! -s "$WL_OUT/$base-protocol.c" ] || [ "$xml" -nt "$WL_OUT/$base-protocol.c" ]; then
        wayland-scanner private-code "$xml" "$WL_OUT/$base-protocol.c"
    fi
    if [ ! -s "$WL_OUT/$base-client-protocol.h" ] || [ "$xml" -nt "$WL_OUT/$base-client-protocol.h" ]; then
        wayland-scanner client-header "$xml" "$WL_OUT/$base-client-protocol.h"
    fi
}
gen_wl "stable/xdg-shell/xdg-shell.xml" "xdg-shell"
gen_wl "unstable/tablet/tablet-unstable-v2.xml" "tablet-v2"
gen_wl "unstable/pointer-gestures/pointer-gestures-unstable-v1.xml" "pointer-gestures"
gen_wl "unstable/text-input/text-input-unstable-v3.xml" "text-input"
gen_wl "stable/viewporter/viewporter.xml" "viewporter"
gen_wl "staging/fractional-scale/fractional-scale-v1.xml" "fractional-scale-v1"
gen_wl "unstable/xdg-decoration/xdg-decoration-unstable-v1.xml" "xdg-decoration"

# 3. Query system libraries via pkg-config
PKGS="wayland-client wayland-egl wayland-cursor egl glesv2 xkbcommon freetype2 fontconfig libpng libjpeg"
PKG_CFLAGS=$(pkg-config --cflags $PKGS)
PKG_LIBS=$(pkg-config --libs $PKGS)
# PORTABLE=1: libjpeg has another name on every distribution, so it goes inside, with libpng and zlib. So does the C++ library: that of Red Hat 9 and the likes is older than the one
# this is made with, and there it did not start. For package.sh.
LINK_STD=
if [ -n "${PORTABLE:-}" ]; then
    LINK_STD="-static-libstdc++" # not -static-libgcc: every system has that one, and the part that finds its way after an error would ask for a C library of 2022
    PKG_LIBS="-Wl,--exclude-libs,ALL -Wl,-Bstatic -lpng16 -ljpeg -lz -Wl,-Bdynamic $(pkg-config --libs wayland-client wayland-egl wayland-cursor egl glesv2 xkbcommon freetype2 fontconfig)"
fi

# 4. Compile Wayland protocols, wl_shim.c, and shared host_win.cpp engine
echo "[linux] compiling Wayland protocols + host_win.cpp"
for f in "$WL_OUT"/*.c; do
    base=$(basename "$f" .c)
    # shellcheck disable=SC2086
    "$CC" -O2 -fPIC $PKG_CFLAGS -I"$WL_OUT" -c "$f" -o "$C_OBJ/$base.o"
done
# shellcheck disable=SC2086
"$CC" -O2 -fPIC -Wall -Wextra $PKG_CFLAGS -I"$ROOT/native" -I"$WL_OUT" \
    -c "$ROOT/native/linux/wl_shim.c" -o "$C_OBJ/wl_shim.o"
rm -f "$C_OBJ/older.o"
[ -z "${PORTABLE:-}" ] || "$CC" -O2 -fPIC -Wall -c "$ROOT/native/linux/older.c" -o "$C_OBJ/older.o"
# shellcheck disable=SC2086
"$CXX" -std=c++17 -O2 -fPIC -Wno-missing-field-initializers "-DDS_VERSION=\"${VERSION:-}\"" $PKG_CFLAGS \
    -I"$SHADERS" -I"$WL_OUT" -I"$ROOT/native" \
    -c "$ROOT/native/host_win.cpp" -o "$C_OBJ/host_win.o"

# 5. Build drawslop Blood app LLVM IR and compile shards
echo "[linux] emitting drawslop Blood IR"
rm -rf "$IR_OUT"
(cd "$ROOT" && "$BLOOD" build drawslop.main --emit ir -o "$IR_OUT")
IR_CFLAGS=$(sed -n 's/^cflags: //p' "$IR_OUT/MANIFEST.txt")
rm -f "$APP_OBJ"/*.o
echo "[linux] compiling drawslop LLVM IR shards (jobs=$JOBS)"
export CC IR_CFLAGS APP_OBJ
(cd "$IR_OUT" && ls ./*.ll | xargs -P "$JOBS" -n 1 sh -c \
    '"$CC" -c $IR_CFLAGS "$1" -o "$APP_OBJ/$(basename "$1" .ll).o"' _)

# 6. Link final native Linux binary
echo "[linux] linking target/linux/drawslop"
# shellcheck disable=SC2086
"$CXX" -O2 \
    "$APP_OBJ"/*.o \
    "$C_OBJ"/*.o \
    $LINK_STD $PKG_LIBS -lm -lpthread -ldl \
    -o "$OUT/drawslop"

echo "[linux] built $OUT/drawslop ($(du -h "$OUT/drawslop" | cut -f1))"
