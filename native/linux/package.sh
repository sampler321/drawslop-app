#!/bin/sh
# package.sh VERSION RUNTIME : target/linux/out/Drawslop-<processor>.tar.gz and .AppImage, from the program build.sh made with PORTABLE=1.
# RUNTIME is the runtime of https://github.com/AppImage/type2-runtime for this processor. Needs mksquashfs.
set -eu
V=${1:?package.sh VERSION RUNTIME}; RT=${2:?package.sh VERSION RUNTIME}
ROOT=$(cd "$(dirname "$0")/../.." && pwd); L="$ROOT/native/linux"; T="$ROOT/target/linux"; A=$(uname -m)
[ -x "$T/drawslop" ] || { echo "build it first: PORTABLE=1 native/linux/build.sh" >&2; exit 1; }
if ldd "$T/drawslop" | grep -E 'libjpeg|libstdc|not found'; then echo "not made with PORTABLE=1, or a library is missing" >&2; exit 1; fi
# Red Hat 9 has version 2.34 of the C library: with anything newer in it the app does not start there.
n=$(LC_ALL=C grep -aoE 'GLIBC_2\.[0-9]+' "$T/drawslop" | sort -Vu | tail -1); [ "${n#GLIBC_2.}" -le 34 ] || { echo "needs $n: too new for older systems" >&2; exit 1; }
rm -rf "$T/pack" "$T/out"; P="$T/pack/drawslop"; D="$T/pack/AppDir"; mkdir -p "$P/licenses" "$D/usr/bin" "$T/out"
"${STRIP:-llvm-strip}" --strip-all -o "$P/drawslop" "$T/drawslop"; chmod 755 "$P/drawslop"
cp "$L/drawslop.desktop" "$L/drawslop.xml" "$L/install.sh" "$P/"; chmod 755 "$P/install.sh"
cp "$ROOT/assets/icon.svg" "$P/drawslop.svg"; cp "$ROOT/assets/icon-512.png" "$P/drawslop.png"
cp "$ROOT/LICENSE" "$ROOT/THIRD-PARTY.md" "$P/licenses/"
# The three libraries that are inside the program.
for l in libpng-dev libjpeg62-turbo-dev zlib1g-dev; do cp "/usr/share/doc/$l/copyright" "$P/licenses/$l.txt"; done
echo "$V" > "$P/VERSION"
tar -C "$T/pack" --owner=0 --group=0 --sort=name -czf "$T/out/Drawslop-$A.tar.gz" drawslop

cp "$P/drawslop" "$D/usr/bin/"; cp -r "$P/licenses" "$D/"; cp "$P/drawslop.png" "$P/drawslop.svg" "$D/"; ln -s drawslop.png "$D/.DirIcon"
sed "s/^Terminal=/X-AppImage-Version=$V\nTerminal=/" "$L/drawslop.desktop" > "$D/drawslop.desktop"
ln -s usr/bin/drawslop "$D/AppRun"
mksquashfs "$D" "$T/pack/fs" -root-owned -noappend -comp zstd -quiet -no-progress
cat "$RT" "$T/pack/fs" > "$T/out/Drawslop-$A.AppImage"; chmod 755 "$T/out/Drawslop-$A.AppImage"
(cd "$T/out" && sha256sum ./* && ls -l)
