#!/usr/bin/env bash
# Build a Debian package from an install-tree zip produced by Bazel:
#   marinamoji         ← bazelisk build //unix:package          (mozc.zip)
#   marinamoji-fcitx5  ← bazelisk build //unix:fcitx5_package   (fcitx5.zip)
#
# The zip already mirrors the filesystem layout (usr/...), so this script
# stages it, normalizes permissions, computes shared-library dependencies
# with dpkg-shlibdeps (the same mechanism debhelper uses), and wraps the
# result with dpkg-deb.
#
# Requires: unzip, dpkg-dev, binutils (strip).
set -euo pipefail

usage() {
  echo "usage: $0 --zip <mozc.zip|fcitx5.zip> --version <x.y.z> --arch <amd64|arm64> --output-dir <dir> [--package marinamoji|marinamoji-fcitx5]" >&2
  exit 1
}

ZIP='' VERSION='' ARCH='' OUTDIR='' PKG=''
while [[ $# -gt 0 ]]; do
  case "$1" in
    --zip) ZIP="$2"; shift 2 ;;
    --version) VERSION="$2"; shift 2 ;;
    --arch) ARCH="$2"; shift 2 ;;
    --output-dir) OUTDIR="$2"; shift 2 ;;
    --package) PKG="$2"; shift 2 ;;
    *) usage ;;
  esac
done
[[ -n "$ZIP" && -n "$VERSION" && -n "$ARCH" && -n "$OUTDIR" ]] || usage

# Infer package from zip basename when --package is omitted.
if [[ -z "$PKG" ]]; then
  base="$(basename "$ZIP")"
  case "$base" in
    *fcitx5*) PKG=marinamoji-fcitx5 ;;
    *) PKG=marinamoji ;;
  esac
fi
case "$PKG" in
  marinamoji|marinamoji-fcitx5) ;;
  *)
    echo "error: --package must be marinamoji or marinamoji-fcitx5 (got '$PKG')" >&2
    exit 1
    ;;
esac

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=debian_version.sh
source "$HERE/debian_version.sh"

# GitHub / About dialog keep SemVer "-rcN"; the .deb Version must use "~rcN"
# so apt ranks the final release newer than its release candidates.
PRODUCT_VERSION="$VERSION"
DEB_VERSION="$(debian_package_version "$PRODUCT_VERSION")"

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
ROOT="$WORK/root"
mkdir -p "$ROOT"
unzip -q "$ZIP" -d "$ROOT"
# tmp/icons.zip is a staging artifact of build_package.py, not an installed file.
rm -rf "$ROOT/tmp"

t64_alts() {
  # CI builds on Ubuntu 24.04 (noble), where the 64-bit time_t transition
  # left packages like libqt6gui6t64 with a "t64" suffix. Releases where the
  # transition has completed drop the suffix again (libqt6gui6), so pin
  # dpkg-shlibdeps' t64 names as alternatives rather than hard requirements.
  echo "$1" | awk -F', ' '{
    for (i = 1; i <= NF; i++) {
      dep = $i
      n = split(dep, parts, " ")
      pkg = parts[1]
      if (pkg ~ /t64$/) {
        alt = pkg
        sub(/t64$/, "", alt)
        dep = dep " | " alt
      }
      printf "%s%s", dep, (i < NF ? ", " : "")
    }
  }'
}

CHANGELOG_DATE="$(date -R ${SOURCE_DATE_EPOCH:+-d "@$SOURCE_DATE_EPOCH"})"

if [[ "$PKG" == "marinamoji" ]]; then
  # Desktop entries, hicolor icons and AppStream metadata (shared with the Arch
  # packages), plus the Debian copyright file and man page.
  bash "$HERE/install_desktop_metadata.sh" --root "$ROOT" --version "$PRODUCT_VERSION"
  install -d "$ROOT/usr/share/doc/marinamoji"
  install -m 644 "$HERE/data/copyright" "$ROOT/usr/share/doc/marinamoji/copyright"
  install -d "$ROOT/usr/share/man/man1"
  gzip -9n < "$HERE/data/mozc_emacs_helper.1" \
    > "$ROOT/usr/share/man/man1/mozc_emacs_helper.1.gz"

  cat <<EOF | gzip -9n > "$ROOT/usr/share/doc/marinamoji/changelog.gz"
marinamoji ($DEB_VERSION) unstable; urgency=medium

  * Release $PRODUCT_VERSION. See CHANGELOG.md in the source tree:
    https://github.com/marinaMoji/marinaMoji/blob/master/CHANGELOG.md

 -- Daniel Patrick Morgan <daniel.morgan@college-de-france.fr>  $CHANGELOG_DATE
EOF

  find "$ROOT" -type d -exec chmod 755 {} +
  find "$ROOT" -type f -exec chmod 644 {} +
  BINARIES=(
    usr/lib/marinamoji/mozc_server
    usr/lib/marinamoji/mozc_tool
    usr/lib/marinamoji/mozc_renderer
    usr/lib/marinamoji/mozc_sync
    usr/lib/ibus-marinamoji/ibus-engine-marinamoji
    usr/bin/mozc_emacs_helper
  )
  for bin in "${BINARIES[@]}"; do
    chmod 755 "$ROOT/$bin"
    strip --remove-section=.comment --remove-section=.note --strip-unneeded \
      "$ROOT/$bin"
  done

  mkdir -p "$ROOT/debian"
  touch "$ROOT/debian/control"
  SHLIB_DEPS="$(cd "$ROOT" && dpkg-shlibdeps -O --ignore-missing-info "${BINARIES[@]}" | sed 's/^shlibs:Depends=//')"
  rm -rf "$ROOT/debian"
  SHLIB_DEPS="$(t64_alts "$SHLIB_DEPS")"

  # ibus, hicolor-icon-theme, wl-clipboard, libqt6svg6: see prior comments in
  # git history. shlibs:Depends from the binaries above.
  DEPS="ibus (>= 1.5.0), hicolor-icon-theme, wl-clipboard, libqt6svg6${SHLIB_DEPS:+, $SHLIB_DEPS}"
  INSTALLED_SIZE="$(du -sk "$ROOT" | cut -f1)"

  mkdir -p "$ROOT/DEBIAN"
  cat > "$ROOT/DEBIAN/control" <<EOF
Package: marinamoji
Version: $DEB_VERSION
Section: utils
Priority: optional
Architecture: $ARCH
Maintainer: Daniel Patrick Morgan <daniel.morgan@college-de-france.fr>
Installed-Size: $INSTALLED_SIZE
Depends: $DEPS
Recommends: fonts-jigmo | fonts-babelstone-han | fonts-hanazono
Suggests: marinamoji-fcitx5
Conflicts: emacs-mozc, emacs-mozc-bin
Replaces: emacs-mozc, emacs-mozc-bin
Homepage: https://marinamoji.crcao.fr
Description: Japanese input method for classical and literary Japanese (IBus)
 marinaMoji is a fork of Mozc focused on classical, literary, and
 pre-reform Japanese. This package provides the IBus engine, converter
 server, GUI tools, and Emacs helper. For Fcitx5, install marinamoji-fcitx5.
EOF

  install -m 755 "$HERE/data/postinst" "$ROOT/DEBIAN/postinst"
  install -m 755 "$HERE/data/postrm" "$ROOT/DEBIAN/postrm"

else
  # --- marinamoji-fcitx5 ---
  bash "$HERE/place_fcitx5_addon.sh" --root "$ROOT" --style debian --arch "$ARCH"

  install -d "$ROOT/usr/share/doc/marinamoji-fcitx5"
  install -m 644 "$HERE/data/copyright" "$ROOT/usr/share/doc/marinamoji-fcitx5/copyright"
  cat <<EOF | gzip -9n > "$ROOT/usr/share/doc/marinamoji-fcitx5/changelog.gz"
marinamoji-fcitx5 ($DEB_VERSION) unstable; urgency=medium

  * Release $PRODUCT_VERSION. See CHANGELOG.md in the source tree:
    https://github.com/marinaMoji/marinaMoji/blob/master/CHANGELOG.md

 -- Daniel Patrick Morgan <daniel.morgan@college-de-france.fr>  $CHANGELOG_DATE
EOF

  find "$ROOT" -type d -exec chmod 755 {} +
  find "$ROOT" -type f -exec chmod 644 {} +

  FCITX_SO=""
  case "$ARCH" in
    amd64) FCITX_SO="usr/lib/x86_64-linux-gnu/fcitx5/fcitx5-marinamoji.so" ;;
    arm64) FCITX_SO="usr/lib/aarch64-linux-gnu/fcitx5/fcitx5-marinamoji.so" ;;
  esac
  if [[ -z "$FCITX_SO" || ! -f "$ROOT/$FCITX_SO" ]]; then
    echo "error: Fcitx5 addon .so missing after place_fcitx5_addon.sh" >&2
    exit 1
  fi
  chmod 755 "$ROOT/$FCITX_SO"
  strip --remove-section=.comment --remove-section=.note --strip-unneeded \
    "$ROOT/$FCITX_SO"

  mkdir -p "$ROOT/debian"
  touch "$ROOT/debian/control"
  SHLIB_DEPS="$(cd "$ROOT" && dpkg-shlibdeps -O --ignore-missing-info "$FCITX_SO" | sed 's/^shlibs:Depends=//')"
  rm -rf "$ROOT/debian"
  SHLIB_DEPS="$(t64_alts "$SHLIB_DEPS")"

  # Same release version as marinamoji so server + OpenCC tables match the addon.
  DEPS="marinamoji (= $DEB_VERSION), fcitx5${SHLIB_DEPS:+, $SHLIB_DEPS}"
  INSTALLED_SIZE="$(du -sk "$ROOT" | cut -f1)"

  mkdir -p "$ROOT/DEBIAN"
  cat > "$ROOT/DEBIAN/control" <<EOF
Package: marinamoji-fcitx5
Version: $DEB_VERSION
Section: utils
Priority: optional
Architecture: $ARCH
Maintainer: Daniel Patrick Morgan <daniel.morgan@college-de-france.fr>
Installed-Size: $INSTALLED_SIZE
Depends: $DEPS
Homepage: https://marinamoji.crcao.fr
Description: Fcitx5 addon for marinaMoji
 Fcitx5 input-method addon for marinaMoji. Requires the marinamoji package
 for mozc_server and shin/kyū OpenCC tables. Enable marinaMoji in
 fcitx5-configtool after install (restart Fcitx5 if needed).
EOF

  install -m 755 "$HERE/data/postinst-fcitx5" "$ROOT/DEBIAN/postinst"
  install -m 755 "$HERE/data/postrm-fcitx5" "$ROOT/DEBIAN/postrm"
fi

(cd "$ROOT" && find . -path ./DEBIAN -prune -o -type f -printf '%P\0' \
  | LC_ALL=C sort -z | xargs -0 md5sum) > "$ROOT/DEBIAN/md5sums"
chmod 644 "$ROOT/DEBIAN/md5sums"

mkdir -p "$OUTDIR"
dpkg-deb --build --root-owner-group -Zxz "$ROOT" \
  "$OUTDIR/${PKG}_${DEB_VERSION}_${ARCH}.deb"
if [[ "$DEB_VERSION" != "$PRODUCT_VERSION" ]]; then
  echo "Debian Version $DEB_VERSION (product $PRODUCT_VERSION)"
fi
