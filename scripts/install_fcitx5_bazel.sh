#!/usr/bin/env bash
# Install fcitx5-marinamoji.so + metadata. Run from marinaMoji/src after:
#   bazelisk build -c opt --copt=-fPIC --config=oss_linux //unix/fcitx5:fcitx5-marinamoji.so //unix/fcitx5:marinamoji_toolbar
set -euo pipefail

PREFIX="${PREFIX:-/usr}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC="${ROOT}/src"

SO="${SRC}/bazel-bin/unix/fcitx5/fcitx5-marinamoji.so"
# Prefer pre-copied smoke artifacts if present.
if [[ ! -f "$SO" && -f "${ROOT}/packaging/linux/.fcitx5-smoke-artifacts/fcitx5-marinamoji.so" ]]; then
  SO="${ROOT}/packaging/linux/.fcitx5-smoke-artifacts/fcitx5-marinamoji.so"
fi
if [[ ! -f "$SO" ]]; then
  echo "install_fcitx5_bazel.sh: missing $SO — build the target first" >&2
  exit 1
fi

# Debian/Ubuntu use multiarch libdir (e.g. /usr/lib/aarch64-linux-gnu/fcitx5).
FCITX_LIBDIR="${FCITX_LIBDIR:-}"
if [[ -z "$FCITX_LIBDIR" ]] && command -v pkg-config >/dev/null 2>&1; then
  FCITX_LIBDIR="$(pkg-config --variable=libdir Fcitx5Core 2>/dev/null || true)"
fi
if [[ -z "$FCITX_LIBDIR" ]]; then
  FCITX_LIBDIR="${PREFIX}/lib"
fi
install -D -m 755 "$SO" "${FCITX_LIBDIR}/fcitx5/fcitx5-marinamoji.so"

# Fcitx prefers ~/.local/lib/fcitx5 over the system libdir. If a local copy
# exists (e.g. from an earlier spike), refresh it so sudo install is not
# masked. When run under sudo, HOME points to /root, so also check SUDO_USER.
LOCAL_SOS=("${HOME}/.local/lib/fcitx5/fcitx5-marinamoji.so")
if [[ -n "${SUDO_USER:-}" ]]; then
  SUDO_HOME="$(getent passwd "$SUDO_USER" | cut -d: -f6 || true)"
  if [[ -n "$SUDO_HOME" && "$SUDO_HOME" != "$HOME" ]]; then
    LOCAL_SOS+=("${SUDO_HOME}/.local/lib/fcitx5/fcitx5-marinamoji.so")
  fi
fi
for LOCAL_SO in "${LOCAL_SOS[@]}"; do
  if [[ -e "$LOCAL_SO" ]]; then
    install -D -m 755 "$SO" "$LOCAL_SO"
    echo "install_fcitx5_bazel.sh: also refreshed $LOCAL_SO (overrides system)"
  fi
done

HELPER="${SRC}/bazel-bin/unix/fcitx5/marinamoji_toolbar"
if [[ ! -f "$HELPER" ]]; then
  HELPER="${ROOT}/packaging/linux/.fcitx5-smoke-artifacts/marinamoji_toolbar"
fi
install -D -m 755 "$HELPER" "${PREFIX}/lib/marinamoji/marinamoji_toolbar"

(
  cd "$SRC"
  PREFIX="$PREFIX" bash "${ROOT}/scripts/install_fcitx5_data.sh"
)

echo "install_fcitx5_bazel.sh: installed ${FCITX_LIBDIR}/fcitx5/fcitx5-marinamoji.so"
