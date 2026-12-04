#!/usr/bin/env bash
# Build-only Fcitx5 spike: compile //unix/fcitx5:fcitx5-marinamoji.so in Ubuntu.
#
# Usage (from marinaMoji repo root, Docker Desktop running):
#   bash packaging/linux/docker_fcitx5_spike.sh
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$HERE/../.." && pwd)"
IMAGE="${MARINAMOJI_DOCKER_IMAGE:-ubuntu:24.04}"
CONTAINER_NAME="marinamoji-fcitx5-spike"
BAZELISK_VERSION="${MARINAMOJI_BAZELISK_VERSION:-v1.30.0}"

if ! command -v docker >/dev/null 2>&1; then
  echo "docker_fcitx5_spike.sh: docker not found" >&2
  exit 1
fi
if ! docker info >/dev/null 2>&1; then
  echo "docker_fcitx5_spike.sh: cannot talk to Docker daemon (is Desktop running?)" >&2
  exit 1
fi

ARCH="$(uname -m)"
case "$ARCH" in
  arm64|aarch64) BAZELISK_ASSET="bazelisk-linux-arm64" ;;
  x86_64|amd64) BAZELISK_ASSET="bazelisk-linux-amd64" ;;
  *)
    echo "docker_fcitx5_spike.sh: unsupported host arch: $ARCH" >&2
    exit 1
    ;;
esac

# Hide Darwin-only third_party/ndk from the Linux container.
EMPTY_NDK="$(mktemp -d "${TMPDIR:-/tmp}/marinamoji-empty-ndk.XXXXXX")"

docker rm -f "$CONTAINER_NAME" >/dev/null 2>&1 || true

echo "=== Fcitx5 spike: start $IMAGE ($BAZELISK_ASSET) ==="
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

echo "=== Install build deps + Fcitx5 headers ==="
docker exec "$CONTAINER_NAME" bash -lc '
set -euo pipefail
apt-get update -qq
apt-get install -y -qq \
  ca-certificates curl \
  build-essential clang git unzip zip \
  openjdk-17-jdk python3 pkgconf \
  libibus-1.0-dev qt6-base-dev libgtk-3-dev librsvg2-dev libopencc-dev \
  libfcitx5core-dev libfcitx5utils-dev fcitx5-modules-dev \
  >/dev/null
update-ca-certificates >/dev/null 2>&1 || true
pkg-config --exists Fcitx5Core
pkg-config --exists Fcitx5Module
pkg-config --modversion Fcitx5Core
pkg-config --modversion Fcitx5Module
'

echo "=== Install Bazelisk ==="
docker exec "$CONTAINER_NAME" bash -lc "
set -euo pipefail
curl -fsSL -o /usr/local/bin/bazelisk \
  https://github.com/bazelbuild/bazelisk/releases/download/${BAZELISK_VERSION}/${BAZELISK_ASSET}
chmod +x /usr/local/bin/bazelisk
cd /src/src && bazelisk version
"

echo "=== Build //unix/fcitx5:fcitx5-marinamoji.so ==="
docker exec -e ANDROID_NDK_HOME= "$CONTAINER_NAME" bash -lc '
set -euo pipefail
unset ANDROID_NDK_HOME || true
cd /src/src
export CC=clang CXX=clang++
bazelisk build -c opt --copt=-fPIC --config=oss_linux \
  //unix/fcitx5:fcitx5-marinamoji.so
ls -lh bazel-bin/unix/fcitx5/fcitx5-marinamoji.so
readelf -h bazel-bin/unix/fcitx5/fcitx5-marinamoji.so | sed -n "1,15p"
'

echo "=== SUCCESS: fcitx5-marinamoji.so built ==="
