#!/usr/bin/env bash
# Signs a cloud-built APK with the real release key (on the laptop) and swaps it into the GitHub release,
# so it can update copies people already have installed.
#
#   android/sign-release.sh v1.5.0
#
# Needs: the Android build-tools (apksigner), the key in ~/.config/neon-rift/, and the GitHub CLI (gh) logged in.
set -euo pipefail
TAG=${1:?usage: android/sign-release.sh vX.Y.Z}
V=${TAG#v}
ANDROID_HOME=${ANDROID_HOME:-$HOME/Android/Sdk}
BT=${BUILD_TOOLS:-$(ls -d "$ANDROID_HOME"/build-tools/* | sort -V | tail -1)}
KEYDIR=$HOME/.config/neon-rift
[ -f "$KEYDIR/release.keystore" ] || { echo "no release key in $KEYDIR: run this on the laptop that signs releases" >&2; exit 1; }
cd "$(dirname "$0")"
mkdir -p build/sign && cd build/sign
rm -f ./*.apk
gh release download "$TAG" -p "NeonRift-$V-unsigned.apk"
"$BT/apksigner" sign --ks "$KEYDIR/release.keystore" --ks-pass "file:$KEYDIR/keystore.pass" --ks-key-alias neonrift \
    --out "NeonRift-$V.apk" "NeonRift-$V-unsigned.apk"
rm -f "NeonRift-$V.apk.idsig"
"$BT/apksigner" verify "NeonRift-$V.apk"
gh release upload "$TAG" "NeonRift-$V.apk" --clobber
echo "Done: the release now has NeonRift-$V.apk signed with your key."
