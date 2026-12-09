#!/usr/bin/env bash
# Assemble the release bundle for one architecture from its .deb
# (scripts/build-pi.sh --arch ARCH --zeroplay DIR --package):
#   dist/zeropfin-<version>-<arch>.zip  = zeropfin-<version>/{zeropfin_<version>_<arch>.deb,
#                                         setup.sh, INSTALL.md, SHA256SUMS}
#   dist/zeropfin_<version>_<arch>.deb  (also published on its own)
#   dist/SHA256SUMS                     (checksums of the files above)
#
#   scripts/package.sh [armhf|arm64]    # default armhf
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ARCH="${1:-armhf}"
case "$ARCH" in
  armhf) SRC="$ROOT/dist/armv6" ;;
  arm64) SRC="$ROOT/dist/arm64" ;;
  *) echo "usage: $0 [armhf|arm64]" >&2; exit 2 ;;
esac
DEB="$(ls "$SRC"/zeropfin_*_"$ARCH".deb 2>/dev/null | head -1)"
[ -n "$DEB" ] || { echo "no .deb in $SRC (run scripts/build-pi.sh --arch $ARCH --zeroplay DIR --package)" >&2; exit 1; }
VERSION="$(basename "$DEB" | sed -E "s/^zeropfin_(.*)_${ARCH}\.deb\$/\1/")"
NAME="zeropfin-${VERSION}"
STAGE="$ROOT/dist/$NAME-$ARCH"
ZIP="$ROOT/dist/$NAME-$ARCH.zip"
rm -rf "$STAGE" "$ZIP"
mkdir -p "$STAGE/$NAME"
cp "$DEB" "$STAGE/$NAME/"
install -m0755 "$ROOT/packaging/setup.sh" "$STAGE/$NAME/setup.sh"
install -m0644 "$ROOT/packaging/INSTALL.md" "$STAGE/$NAME/INSTALL.md"
(cd "$STAGE/$NAME" && sha256sum "$(basename "$DEB")" INSTALL.md setup.sh > SHA256SUMS)
(cd "$STAGE" && zip -qr -X "$ZIP" "$NAME")
rm -rf "$STAGE"
cp "$DEB" "$ROOT/dist/"
(cd "$ROOT/dist" && sha256sum "$(basename "$ZIP")" "$(basename "$DEB")" > SHA256SUMS)
"$ROOT/scripts/check-release.sh" "$ZIP"
cat "$ROOT/dist/SHA256SUMS"
