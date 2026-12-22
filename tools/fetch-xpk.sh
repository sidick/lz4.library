#!/bin/sh
# Fetch the XPK 5.2 developer headers and xpkmaster.library from Aminet into
# third_party/xpk. They are freely distributable but not ours, so they are not
# in this repository: the headers build xpkLZ04.library, the master tests it.
set -eu
cd "$(dirname "$0")/.."
DIR=third_party/xpk
fetch() {   # name sha256 members...
    name=$1 sha=$2; shift 2
    curl -fsSL --retry 3 -o "$TMP/$name.lha" "https://aminet.net/util/pack/$name.lha"
    got=$( (sha256sum "$TMP/$name.lha" 2>/dev/null || shasum -a 256 "$TMP/$name.lha") | cut -d' ' -f1)
    [ "$got" = "$sha" ] || { echo "$name.lha: SHA-256 is $got, expected $sha" >&2; exit 1; }
    (cd "$TMP" && lha xq "$name.lha" "$@")
}
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
fetch xpk_Develop b1fb63ef7f28aff805be5e003e160296704ae7acf0503269e75919e6b4225a33 'xpk_Develop/Include/C/*'
fetch xpk_User ec48c2820e45e64e1c1970592f06dc32c64546a6c7d545b39c79b469012879f3 \
    xpk_User/Libs/xpkmaster.library xpk_User/C/xPack xpk_User/C/xQuery
rm -rf "$DIR"
mkdir -p "$DIR/C"
mv "$TMP/xpk_Develop/Include/C" "$DIR/include"
mv "$TMP/xpk_User/Libs/xpkmaster.library" "$DIR/"
mv "$TMP/xpk_User/C/xPack" "$TMP/xpk_User/C/xQuery" "$DIR/C/"
echo "$DIR ready"
