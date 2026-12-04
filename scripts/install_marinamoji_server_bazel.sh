#!/usr/bin/env bash
# Install marina mozc_server next to the IBus layout (/usr/lib/marinamoji).
# Run from marinaMoji/src after building //server:mozc_server.
set -euo pipefail

PREFIX="${PREFIX:-/usr}"
SERVER_DIR="${SERVER_DIR:-${PREFIX}/lib/marinamoji}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC="${ROOT}/src"
BIN="${SRC}/bazel-bin/server/mozc_server"
if [[ ! -f "$BIN" && -f "${ROOT}/packaging/linux/.fcitx5-smoke-artifacts/mozc_server" ]]; then
  BIN="${ROOT}/packaging/linux/.fcitx5-smoke-artifacts/mozc_server"
fi

if [[ ! -f "$BIN" ]]; then
  echo "install_marinamoji_server_bazel.sh: missing $BIN — build //server:mozc_server first" >&2
  exit 1
fi

install -D -m 755 "$BIN" "${SERVER_DIR}/mozc_server"
echo "install_marinamoji_server_bazel.sh: installed ${SERVER_DIR}/mozc_server"
