#!/usr/bin/env bash
# Move the staged Fcitx5 addon .so from the fcitx5.zip layout
#   usr/lib/marinamoji/fcitx5/fcitx5-marinamoji.so
# into the distro-specific Fcitx addon directory under $ROOT.
#
# Usage:
#   place_fcitx5_addon.sh --root <install-tree> --style debian|arch|fedora \
#       [--arch amd64|arm64|x86_64|aarch64] [--libdir usr/lib64]
#
# debian: /usr/lib/<triplet>/fcitx5/  (multiarch)
# arch:   /usr/lib/fcitx5/
# fedora: /usr/lib64/fcitx5/ on 64-bit (rpm %{_libdir}/fcitx5)
set -euo pipefail

ROOT='' STYLE='' ARCH='' LIBDIR=''
while [[ $# -gt 0 ]]; do
  case "$1" in
    --root) ROOT="$2"; shift 2 ;;
    --style) STYLE="$2"; shift 2 ;;
    --arch) ARCH="$2"; shift 2 ;;
    --libdir) LIBDIR="$2"; shift 2 ;;
    *)
      echo "usage: $0 --root <dir> --style debian|arch|fedora [--arch …] [--libdir usr/lib64]" >&2
      exit 1
      ;;
  esac
done
[[ -n "$ROOT" && -n "$STYLE" ]] || {
  echo "usage: $0 --root <dir> --style debian|arch|fedora [--arch …] [--libdir usr/lib64]" >&2
  exit 1
}

STAGED="$ROOT/usr/lib/marinamoji/fcitx5/fcitx5-marinamoji.so"
if [[ ! -f "$STAGED" ]]; then
  echo "place_fcitx5_addon.sh: no staged addon at $STAGED (skipping)" >&2
  exit 0
fi

case "$STYLE" in
  debian)
    case "${ARCH}" in
      amd64|x86_64) MULTIARCH=x86_64-linux-gnu ;;
      arm64|aarch64) MULTIARCH=aarch64-linux-gnu ;;
      '')
        if command -v dpkg-architecture >/dev/null 2>&1; then
          MULTIARCH="$(dpkg-architecture -qDEB_HOST_MULTIARCH)"
        else
          echo "place_fcitx5_addon.sh: --arch required when dpkg-architecture is missing" >&2
          exit 1
        fi
        ;;
      *)
        echo "place_fcitx5_addon.sh: unsupported --arch '$ARCH'" >&2
        exit 1
        ;;
    esac
    DEST_DIR="$ROOT/usr/lib/${MULTIARCH}/fcitx5"
    ;;
  arch)
    DEST_DIR="$ROOT/usr/lib/fcitx5"
    ;;
  fedora)
    # Fedora/RHEL: Fcitx addons live under %{_libdir}/fcitx5 (lib64 on x86_64/aarch64).
    if [[ -n "$LIBDIR" ]]; then
      LIBDIR="${LIBDIR#/}"
      DEST_DIR="$ROOT/${LIBDIR}/fcitx5"
    elif command -v rpm >/dev/null 2>&1; then
      rpm_libdir="$(rpm --eval '%{_libdir}')"
      DEST_DIR="$ROOT${rpm_libdir}/fcitx5"
    else
      case "${ARCH}" in
        i686|armv7hl|armhfp) DEST_DIR="$ROOT/usr/lib/fcitx5" ;;
        *) DEST_DIR="$ROOT/usr/lib64/fcitx5" ;;
      esac
    fi
    ;;
  *)
    echo "place_fcitx5_addon.sh: --style must be debian, arch, or fedora" >&2
    exit 1
    ;;
esac

install -d "$DEST_DIR"
install -m 755 "$STAGED" "$DEST_DIR/fcitx5-marinamoji.so"
rm -f "$STAGED"
rmdir "$ROOT/usr/lib/marinamoji/fcitx5" 2>/dev/null || true
# fcitx5.zip only staged the .so under marinamoji/; drop the empty parents.
rmdir "$ROOT/usr/lib/marinamoji" 2>/dev/null || true
echo "place_fcitx5_addon.sh: installed $DEST_DIR/fcitx5-marinamoji.so"
