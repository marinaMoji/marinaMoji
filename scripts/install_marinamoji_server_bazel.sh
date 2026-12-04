#!/usr/bin/env bash
# Install marina mozc_server next to the IBus layout (/usr/lib/marinamoji),
# plus shin→kyū OpenCC tables (opencc/ beside the server).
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

# OpenccRewriter loads GetServerDirectory()/opencc/marinaShin2Kyu.json once at
# first use. Without these files, Ctrl+Shift+3 toggles the flag but never
# rewrites candidates (Fcitx/IBus Bazel installs previously omitted them).
OPENCC_SRC="${SRC}/data/marina_opencc"
OPENCC_DST="${SERVER_DIR}/opencc"
if [[ -f "${OPENCC_SRC}/marinaShin2Kyu.json" ]]; then
  install -d "${OPENCC_DST}"
  for f in marinaShin2Kyu.json marinaShin2KyuCharacters.ocd2 \
           marinaShin2KyuPhrases.ocd2 marinaShin2KyuVariants.ocd2; do
    install -m 644 "${OPENCC_SRC}/${f}" "${OPENCC_DST}/${f}"
  done
  echo "install_marinamoji_server_bazel.sh: installed OpenCC tables under ${OPENCC_DST}"
else
  echo "install_marinamoji_server_bazel.sh: warning: no ${OPENCC_SRC}/marinaShin2Kyu.json — kyūjitai inert" >&2
fi

echo "install_marinamoji_server_bazel.sh: installed ${SERVER_DIR}/mozc_server"
