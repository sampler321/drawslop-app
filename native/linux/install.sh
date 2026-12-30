#!/bin/sh
# Puts Drawslop in ~/.local, for you alone; no password needed. "./install.sh remove" takes it out again. Drawings are never touched.
set -eu
cd "$(dirname "$0")"
B="$HOME/.local/bin"; S="${XDG_DATA_HOME:-$HOME/.local/share}"
if [ "${1:-}" = remove ]; then
    rm -f "$B/drawslop" "$S/applications/drawslop.desktop" "$S/icons/hicolor/512x512/apps/drawslop.png" "$S/icons/hicolor/scalable/apps/drawslop.svg" "$S/mime/packages/drawslop.xml"
    SAY="Drawslop is removed. Your drawings are still there."
else
    mkdir -p "$B" "$S/applications" "$S/icons/hicolor/512x512/apps" "$S/icons/hicolor/scalable/apps" "$S/mime/packages"
    # A copy next to it and then a move: this works while Drawslop is open.
    cp drawslop "$B/.drawslop.new"; chmod 755 "$B/.drawslop.new"; mv "$B/.drawslop.new" "$B/drawslop"
    sed "s|^Exec=drawslop|Exec=\"$B/drawslop\"|" drawslop.desktop > "$S/applications/drawslop.desktop"
    cp drawslop.png "$S/icons/hicolor/512x512/apps/"; cp drawslop.svg "$S/icons/hicolor/scalable/apps/"
    cp drawslop.xml "$S/mime/packages/"
    SAY="Drawslop is installed. Find it in your menu, or run $B/drawslop"
fi
update-desktop-database "$S/applications" 2>/dev/null || true
update-mime-database "$S/mime" 2>/dev/null || true
echo "$SAY"
