#!/usr/bin/env bash
# Fcitx5 install smoke test in Ubuntu Docker:
#   1) build fcitx5-marinamoji.so + mozc_server
#   2) install addon (multiarch libdir) + server
#   3) start Xvfb + dbus + fcitx5 as a *non-root* user
#   4) require "Loaded addon marinamoji" and a live mozc_server
#
# Usage (from marinaMoji repo root, Docker Desktop running):
#   bash packaging/linux/docker_fcitx5_smoke.sh
#
# Optional:
#   MARINAMOJI_SKIP_BUILD=1  reuse packaging/linux/.fcitx5-smoke-artifacts/
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$HERE/../.." && pwd)"
IMAGE="${MARINAMOJI_DOCKER_IMAGE:-ubuntu:24.04}"
CONTAINER_NAME="marinamoji-fcitx5-smoke"
BAZELISK_VERSION="${MARINAMOJI_BAZELISK_VERSION:-v1.30.0}"
ARTIFACTS_HOST="$HERE/.fcitx5-smoke-artifacts"
BAZEL_OUT_HOST="$HERE/.fcitx5-smoke-bazel"

if ! command -v docker >/dev/null 2>&1; then
  echo "docker_fcitx5_smoke.sh: docker not found" >&2
  exit 1
fi
if ! docker info >/dev/null 2>&1; then
  echo "docker_fcitx5_smoke.sh: cannot talk to Docker daemon (is Desktop running?)" >&2
  exit 1
fi

ARCH="$(uname -m)"
case "$ARCH" in
  arm64|aarch64) BAZELISK_ASSET="bazelisk-linux-arm64" ;;
  x86_64|amd64) BAZELISK_ASSET="bazelisk-linux-amd64" ;;
  *)
    echo "docker_fcitx5_smoke.sh: unsupported host arch: $ARCH" >&2
    exit 1
    ;;
esac

mkdir -p "$ARTIFACTS_HOST" "$BAZEL_OUT_HOST"
EMPTY_NDK="$(mktemp -d "${TMPDIR:-/tmp}/marinamoji-empty-ndk.XXXXXX")"
docker rm -f "$CONTAINER_NAME" >/dev/null 2>&1 || true

echo "=== Fcitx5 smoke: start $IMAGE ($BAZELISK_ASSET) ==="
docker run -d --name "$CONTAINER_NAME" \
  -v "$REPO_ROOT:/src:rw" \
  -v "$EMPTY_NDK:/src/src/third_party/ndk:ro" \
  -e DEBIAN_FRONTEND=noninteractive \
  -e ANDROID_NDK_HOME= \
  -w /src \
  "$IMAGE" \
  sleep infinity

cleanup() {
  docker rm -f "$CONTAINER_NAME" >/dev/null 2>&1 || true
  rm -rf "$EMPTY_NDK"
}
trap cleanup EXIT

echo "=== Install build + Fcitx5 runtime deps ==="
docker exec "$CONTAINER_NAME" bash -lc '
set -euo pipefail
apt-get update -qq
apt-get install -y -qq \
  ca-certificates curl \
  build-essential clang git unzip zip \
  openjdk-17-jdk python3 pkgconf gettext \
  libibus-1.0-dev qt6-base-dev libgtk-3-dev librsvg2-dev libopencc-dev \
  libfcitx5core-dev libfcitx5utils-dev fcitx5-modules-dev \
  fcitx5 fcitx5-modules dbus-x11 xvfb \
  >/dev/null
update-ca-certificates >/dev/null 2>&1 || true
pkg-config --exists Fcitx5Core
pkg-config --exists Fcitx5Module
'

echo "=== Install Bazelisk ==="
docker exec "$CONTAINER_NAME" bash -lc "
set -euo pipefail
curl -fsSL -o /usr/local/bin/bazelisk \
  https://github.com/bazelbuild/bazelisk/releases/download/${BAZELISK_VERSION}/${BAZELISK_ASSET}
chmod +x /usr/local/bin/bazelisk
cd /src/src && bazelisk version >/dev/null
"

ARTIFACTS_OK=0
if [[ "${MARINAMOJI_SKIP_BUILD:-0}" == "1" ]] \
  && [[ -f "$ARTIFACTS_HOST/fcitx5-marinamoji.so" ]] \
  && [[ -f "$ARTIFACTS_HOST/marinamoji_toolbar" ]] \
  && [[ -f "$ARTIFACTS_HOST/mozc_server" ]]; then
  ARTIFACTS_OK=1
fi

if [[ "$ARTIFACTS_OK" -eq 1 ]]; then
  echo "=== Skip build (MARINAMOJI_SKIP_BUILD=1; artifacts present) ==="
  ls -lh "$ARTIFACTS_HOST/fcitx5-marinamoji.so" "$ARTIFACTS_HOST/mozc_server"
else
  echo "=== Build addon + server (persistent output_base) ==="
  docker exec -e ANDROID_NDK_HOME= "$CONTAINER_NAME" bash -lc '
set -euo pipefail
unset ANDROID_NDK_HOME || true
cd /src/src
export CC=clang CXX=clang++
OUT=/src/packaging/linux/.fcitx5-smoke-bazel
ARTIFACTS=/src/packaging/linux/.fcitx5-smoke-artifacts
mkdir -p "$OUT" "$ARTIFACTS"
bazelisk --output_base="$OUT" build -c opt --copt=-fPIC --config=oss_linux \
  //unix/fcitx5:fcitx5-marinamoji.so \
  //unix/fcitx5:marinamoji_toolbar \
  //server:mozc_server
cp -f bazel-bin/unix/fcitx5/fcitx5-marinamoji.so "$ARTIFACTS/"
cp -f bazel-bin/unix/fcitx5/marinamoji_toolbar "$ARTIFACTS/"
cp -f bazel-bin/server/mozc_server "$ARTIFACTS/"
ls -lh "$ARTIFACTS"
'
fi

echo "=== Install into /usr (multiarch fcitx5 libdir) ==="
docker exec "$CONTAINER_NAME" bash -lc '
set -euo pipefail
cd /src
bash scripts/install_fcitx5_bazel.sh
bash scripts/install_marinamoji_server_bazel.sh
# Eager load for smoke (production conf can stay OnDemand=True).
sed -i "s/^OnDemand=.*/OnDemand=False/" /usr/share/fcitx5/addon/marinamoji.conf
LIB="$(pkg-config --variable=libdir Fcitx5Core)/fcitx5/fcitx5-marinamoji.so"
test -x "$LIB"
test -f /usr/share/fcitx5/addon/marinamoji.conf
test -f /usr/share/fcitx5/inputmethod/marinamoji.conf
test -x /usr/lib/marinamoji/mozc_server
ldd "$LIB" | tee /tmp/marinamoji-ldd.txt
if grep -E "not found" /tmp/marinamoji-ldd.txt; then
  echo "docker_fcitx5_smoke.sh: unresolved shared libs" >&2
  exit 1
fi
'

echo "=== Start Xvfb + dbus + fcitx5 as non-root; require Loaded addon marinamoji ==="
docker exec "$CONTAINER_NAME" bash -lc '
set -euo pipefail
# mozc_server refuses to run as root ("high authority").
id smoke >/dev/null 2>&1 || useradd -m -s /bin/bash smoke
SMOKE_UID="$(id -u smoke)"
install -d -o smoke -g smoke "/run/user/${SMOKE_UID}"
install -d -o smoke -g smoke /home/smoke/.config/fcitx5 /home/smoke/.config/marinamoji

cat > /home/smoke/.config/fcitx5/profile <<EOF
[Groups/0]
Name=Default
Default Layout=us
DefaultIM=marinamoji

[Groups/0/Items/0]
Name=keyboard-us
Layout=

[Groups/0/Items/1]
Name=marinamoji
Layout=

[GroupOrder]
0=Default
EOF
cat > /home/smoke/.config/fcitx5/config <<EOF
[Hotkey]
TriggerKeys=
EOF
chown -R smoke:smoke /home/smoke/.config

pkill -9 fcitx5 2>/dev/null || true
pkill -9 mozc_server 2>/dev/null || true
pkill -9 Xvfb 2>/dev/null || true
rm -f /tmp/fcitx5-smoke.log /tmp/.X99-lock
Xvfb :99 -screen 0 1280x800x24 >/tmp/xvfb.log 2>&1 &
sleep 1
touch /tmp/fcitx5-smoke.log
chown smoke:smoke /tmp/fcitx5-smoke.log

runuser -u smoke -- env \
  DISPLAY=:99 \
  XDG_RUNTIME_DIR="/run/user/${SMOKE_UID}" \
  HOME=/home/smoke \
  dbus-run-session -- bash -lc "
    set -e
    fcitx5 --disable=wayland --verbose=3 >/tmp/fcitx5-smoke.log 2>&1 &
    for i in \$(seq 1 50); do
      if grep -q \"Loaded addon marinamoji\" /tmp/fcitx5-smoke.log; then
        # Give the client a moment to spawn mozc_server.
        for j in \$(seq 1 20); do
          if pgrep -x mozc_server >/dev/null; then
            echo LOADED_AND_SERVER_UP
            exit 0
          fi
          sleep 0.25
        done
        echo LOADED_BUT_NO_SERVER
        exit 5
      fi
      if grep -Eiq \"Could not locate library.*marinamoji|Could not load addon marinamoji|Failed to create addon: marinamoji|undefined symbol|high authority\" /tmp/fcitx5-smoke.log; then
        echo FAIL
        exit 2
      fi
      sleep 0.2
    done
    echo TIMEOUT
    exit 4
  "

echo "----- conf -----"
grep -E "Name=|Library=|Addon=|OnDemand=" \
  /usr/share/fcitx5/addon/marinamoji.conf \
  /usr/share/fcitx5/inputmethod/marinamoji.conf
echo "----- related log lines -----"
grep -Ei "marinamoji|mozc_server|high authority|session.ipc" /tmp/fcitx5-smoke.log | head -40 || true
pgrep -a mozc_server || true
echo "=== SUCCESS: Fcitx5 loaded addon marinamoji and mozc_server is running ==="
'

echo "=== ALL SMOKE CHECKS PASSED ==="
