#!/usr/bin/env bash
# Install-test the RPMs or Arch packages. Run as root in a clean container.
#
#   install_test_distro.sh fedora|arch PACKAGE_DIR
set -euo pipefail

[ $# -eq 2 ] || { echo "usage: $0 fedora|arch PACKAGE_DIR" >&2; exit 2; }
distro=$1 dir=$2

case "$distro" in
  fedora)
    install() { dnf -y -q install "$@"; }
    installed() { rpm -q "$1" >/dev/null 2>&1; }
    remove() { dnf -y -q remove marinamoji-fcitx5 marinamoji marinamoji-common; }
    common=("$dir"/marinamoji-common-*.rpm)
    fcitx5=("$dir"/marinamoji-fcitx5-*.rpm)
    all=("$dir"/*.rpm)
    addon=/usr/lib64/fcitx5/fcitx5-marinamoji.so
    ;;
  arch)
    pacman -Syu --noconfirm --disable-sandbox >/dev/null
    install() { pacman -U --noconfirm --disable-sandbox "$@"; }
    installed() { pacman -Q "$1" >/dev/null 2>&1; }
    remove() { pacman -R --noconfirm --disable-sandbox marinamoji-fcitx5 marinamoji marinamoji-common; }
    common=("$dir"/marinamoji-common-*.pkg.tar.zst)
    fcitx5=("$dir"/marinamoji-fcitx5-*.pkg.tar.zst)
    all=("$dir"/*.pkg.tar.zst)
    addon=/usr/lib/fcitx5/fcitx5-marinamoji.so
    ;;
  *) echo "unknown distribution: $distro" >&2; exit 2 ;;
esac

# Fcitx5 users must not need IBus: install that pair first.
install "${common[@]}" "${fcitx5[@]}"
if installed ibus; then echo "the Fcitx5 packages pulled in ibus" >&2; exit 1; fi

install "${all[@]}"
for f in /usr/lib/marinamoji/mozc_server /usr/lib/marinamoji/mozc_tool \
         /usr/lib/marinamoji/mozc_renderer /usr/lib/marinamoji/mozc_sync \
         /usr/lib/ibus-marinamoji/ibus-engine-marinamoji \
         /usr/bin/mozc_emacs_helper /usr/lib/marinamoji/marinamoji_toolbar \
         "$addon"; do
  test -f "$f"
  if ldd "$f" | grep "not found"; then echo "missing libs: $f" >&2; exit 1; fi
done
# GTK belongs to the toolbar process, not to fcitx5.
test -x /usr/lib/marinamoji/marinamoji_toolbar
if ldd "$addon" | grep -E "libgtk|librsvg"; then
  echo "the Fcitx5 addon links GTK" >&2; exit 1
fi

remove
echo "install test passed"
