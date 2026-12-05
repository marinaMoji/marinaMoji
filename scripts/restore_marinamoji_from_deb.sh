#!/usr/bin/env bash
# Put the packaged binaries back so the IBus engine and mozc_server match again.
set -euo pipefail
# Pass every .deb that holds a binary: since the package split that is both
# marinamoji-common_*.deb and marinamoji_*.deb.
if [[ $# -eq 0 ]]; then
  echo "Usage: $0 /path/to/marinamoji-common_*.deb /path/to/marinamoji_*.deb"
  exit 1
fi
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
for deb in "$@"; do
  dpkg-deb -x "${deb}" "${TMP}"
done

echo "Stopping IBus / marinaMoji processes..."
ibus exit || true
pkill -f 'ibus-engine-marinamoji|mozc_server|mozc_renderer|mozc_tool' 2>/dev/null || true
sleep 0.5

install_one() {
  local src=$1 dest=$2
  echo "Restoring ${dest}"
  sudo cp -a "${src}" "${dest}.new"
  sudo chmod 755 "${dest}.new"
  sudo mv -f "${dest}.new" "${dest}"
}

install_one "${TMP}/usr/lib/ibus-marinamoji/ibus-engine-marinamoji" \
  /usr/lib/ibus-marinamoji/ibus-engine-marinamoji
install_one "${TMP}/usr/lib/marinamoji/mozc_server" /usr/lib/marinamoji/mozc_server
install_one "${TMP}/usr/lib/marinamoji/mozc_renderer" /usr/lib/marinamoji/mozc_renderer
install_one "${TMP}/usr/lib/marinamoji/mozc_tool" /usr/lib/marinamoji/mozc_tool

echo "Starting IBus..."
ibus-daemon -drx || true
echo "Restored from $*. marinaMoji should work again (package versions)."
