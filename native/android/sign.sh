#!/bin/sh
# sign.sh UNSIGNED.apk OUT KEYS : signs what the build service made (.github/workflows/android.yml) and makes the F-Droid repository around it. OUT/get/Drawslop.apk, OUT/fdroid/repo, OUT/fdroid.txt. Uploads nothing.
# KEYS is a folder with drawslop.keystore, drawslop.pass, drawslop-fdroid.keystore and drawslop-fdroid.pass. Needs apksigner, aapt, a JDK and fdroidserver; meant for a container without network (see release.sh for how a Mac does it all).
#   SITE=https://..  the website; WAS=the apk that is out now: the new one must have its name and key and a higher number
set -eu; umask 022
A=$(realpath "$1"); mkdir -p "$2"; OUT=$(realpath "$2"); K=$(realpath "$3"); H=$(cd "$(dirname "$0")"; pwd); SITE=${SITE:-https://drawslop.pages.dev}; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
says() { aapt dump badging "$1" | sed -n "1s/.*name='\([^']*\)' versionCode='\([^']*\)' versionName='\([^']*\)'.*/\1 \2 \3/p"; }; key() { apksigner verify --print-certs "$1" | sed -n 's/.*certificate SHA-256 digest: //p'; }
set -- $(says "$A"); ID=$1 CODE=$2 V=$3; N=Drawslop-$V.apk; [ "$ID" = app.drawslop ] && [ "$V" = "0.1.$CODE" ] || { echo "wrong name or version: $ID $CODE $V"; exit 1; }
! aapt dump badging "$A" | grep -q application-debuggable || { echo "it can be debugged"; exit 1; }
apksigner sign --ks "$K/drawslop.keystore" --ks-pass "file:$K/drawslop.pass" --out "$T/$N" "$A"; python3 "$H/align.py" -c "$T/$N"
if [ -n "${WAS:-}" ]; then [ "$(key "$T/$N")" = "$(key "$WAS")" ] || { echo "another key than what is out"; exit 1; }; set -- $(says "$WAS"); [ "$CODE" -gt "$2" ] || { echo "not newer than $3"; exit 1; }; fi
W=$T/w; mkdir -p "$W/repo" "$W/metadata"; cp "$T/$N" "$W/repo/"; cp "$H/fdroid/app.drawslop.yml" "$W/metadata/"; cp "$H/../../assets/icon-512.png" "$W/icon.png"
export FDROID_KEY_STORE_PASS="$(cat "$K/drawslop-fdroid.pass")"; export FDROID_KEY_PASS=$FDROID_KEY_STORE_PASS
(umask 077; cat > "$W/config.yml" <<Y
repo_url: $SITE/fdroid/repo
repo_name: Drawslop
repo_description: Drawslop for Android tablets.
repo_icon: icon.png
archive_older: 0
keystore: $K/drawslop-fdroid.keystore
repo_keyalias: drawslop
keydname: CN=Drawslop
keystorepass: {env: FDROID_KEY_STORE_PASS}
keypass: {env: FDROID_KEY_PASS}
Y
)
(cd "$W"; fdroid update --nosign && fdroid signindex) > "$T/log" 2>&1 || { grep -E 'ERROR|CRITICAL|Error' "$T/log" | tail -5; echo "fdroidserver failed"; exit 1; }
rm -rf "$W/repo/status"; for f in index-v1.jar index-v2.json entry.jar "$N"; do [ -s "$W/repo/$f" ] || { echo "the repository lacks $f"; exit 1; }; done
jarsigner -verify "$W/repo/entry.jar" | grep -q 'jar verified' || { echo "entry.jar is not signed"; exit 1; }
MARK=$(keytool -list -v -keystore "$K/drawslop-fdroid.keystore" -storepass:env FDROID_KEY_STORE_PASS 2>/dev/null | sed -n 's/.*SHA256: //p' | head -1 | tr -d ':')
python3 - "$W/repo" "$N" "$CODE" <<'P'
import hashlib, json, sys, zipfile
r, n, code = sys.argv[1:]; sha = lambda p: hashlib.sha256(open(p, 'rb').read()).hexdigest()
e = json.loads(zipfile.ZipFile(r + '/entry.jar').read('entry.json')); i = json.load(open(r + '/index-v2.json'))
assert e['index']['sha256'] == sha(r + '/index-v2.json'), 'entry and index do not belong together'
a = i['packages']['app.drawslop']; v = list(a['versions'].values()); assert len(v) == 1 and v[0]['manifest']['versionCode'] == int(code) and v[0]['file']['sha256'] == sha(r + '/' + n), 'the index names another app'
assert not [k for k in a['metadata'] if k.startswith('author') or k in ('webSite', 'issueTracker')], 'a person or website is named'
P
python3 "$H/privacy.py" "$T/$N"; python3 "$H/privacy.py" "$W/repo"
rm -rf "$OUT/fdroid" "$OUT/get"; mkdir -p "$OUT/fdroid" "$OUT/get"; cp -R "$W/repo" "$OUT/fdroid/repo"; cp "$T/$N" "$OUT/get/Drawslop.apk"; echo "$SITE/fdroid/repo?fingerprint=$MARK" > "$OUT/fdroid.txt"
echo "ready: $V, $(wc -c < "$OUT/get/Drawslop.apk") bytes"
