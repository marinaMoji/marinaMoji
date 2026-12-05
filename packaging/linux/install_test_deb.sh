#!/usr/bin/env bash
# Install, check and purge the three marinaMoji .deb packages. Run as root in a
# throwaway Debian or Ubuntu container.
#
#   install_test_deb.sh DIR
#
# DIR holds one .deb of each package. Used by linux.yaml, release.yaml and packaging/debian/qa/docker_qa.sh.
set -euxo pipefail

[ $# -eq 1 ] || { echo "usage: $0 DIR" >&2; exit 2; }
dist=$(cd "$1" && pwd)
export DEBIAN_FRONTEND=noninteractive

apt-get update -qq
# apt resolves the Depends from the distribution archive.
# Fcitx5 users must not need IBus: install that pair first.
apt-get install -y -qq "$dist"/marinamoji-common_*.deb "$dist"/marinamoji-fcitx5_*.deb
dpkg -s marinamoji-fcitx5 | grep -q "^Status: install ok installed"
if dpkg-query -W -f='${Status}\n' ibus 2>/dev/null | grep -q "ok installed"; then
  echo "the Fcitx5 packages pulled in ibus"
  exit 1
fi
# Then everything together.
apt-get install -y -qq "$dist"/*.deb
dpkg -s marinamoji | grep -q "^Status: install ok installed"
dpkg -s marinamoji-common | grep -q "^Status: install ok installed"
dpkg -s marinamoji-fcitx5 | grep -q "^Status: install ok installed"
# Every shipped binary must find all its shared libraries.
so="$(dpkg -L marinamoji-fcitx5 | grep "fcitx5-marinamoji\.so$" || true)"
test -n "$so"
# The Debian source package renames the helper, so ask dpkg where it is.
helper="$(dpkg -L marinamoji-common | grep "^/usr/bin/.*emacs_helper$" || true)"
test -n "$helper"
for f in /usr/lib/marinamoji/mozc_server /usr/lib/marinamoji/mozc_tool \
  /usr/lib/marinamoji/mozc_renderer /usr/lib/marinamoji/mozc_sync \
  /usr/lib/ibus-marinamoji/ibus-engine-marinamoji \
  "$helper" "$so"; do
  test -f "$f"
  if ldd "$f" | grep "not found"; then
    echo "missing libs: $f"
    exit 1
  fi
done
# Removal must also work (frontends before the common package).
apt-get purge -y -qq marinamoji-fcitx5 marinamoji marinamoji-common
