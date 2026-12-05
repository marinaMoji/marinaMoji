#!/usr/bin/env bash
# Source-package smoke test in Docker (#55): build the orig tarballs, then in a
# clean debian:sid container make the source package, install its declared
# Build-Depends, disconnect the network, dpkg-buildpackage, install, purge and
# run lintian.
#
# Usage (repo root, Docker running):
#   bash packaging/debian/qa/docker_qa.sh
# Builds the committed tree (git archive): commit your changes first.
# MARINAMOJI_JOBS sets the Bazel job count (default 4).
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
IMAGE="${MARINAMOJI_DOCKER_IMAGE:-debian:sid}"
JOBS="${MARINAMOJI_JOBS:-4}"
NAME="marinamoji-debian-qa"
OUT="$REPO_ROOT/dist/debian-qa"

cd "$REPO_ROOT"
rm -rf "$OUT"
bash packaging/debian/build_source_package.sh --output-dir "$OUT"

docker rm -f "$NAME" >/dev/null 2>&1 || true
docker run -d --name "$NAME" -e DEBIAN_FRONTEND=noninteractive "$IMAGE" \
  sleep infinity >/dev/null
trap 'docker rm -f "$NAME" >/dev/null 2>&1 || true' EXIT
docker exec "$NAME" mkdir -p /build
for f in "$OUT"/*.orig*.tar.xz; do docker cp "$f" "$NAME:/build/"; done

run() { docker exec "$NAME" bash -euo pipefail -c "$1"; }

echo "=== source package and Build-Depends ==="
run 'apt-get update -qq
apt-get install -y -qq build-essential fakeroot dpkg-dev devscripts equivs lintian >/dev/null
mkdir /build/src && cd /build
tar -C src --strip-components=1 -xJf marinamoji_*+ds1.orig.tar.xz
tar -C src -xJf marinamoji_*.orig-thirdparty.tar.xz
cp -a src/packaging/debian src/debian
(cd src && dpkg-source -b .)
rm -rf src
dpkg-source -x marinamoji_*.dsc src
cd /tmp
mk-build-deps -i -r -t "apt-get -y -qq --no-install-recommends" /build/src/debian/control >/dev/null'

echo "=== build without network ==="
docker network disconnect bridge "$NAME"
run "cd /build/src && DEB_BUILD_OPTIONS=parallel=$JOBS dpkg-buildpackage -us -uc"
docker network connect bridge "$NAME"

echo "=== lintian (informational) ==="
run 'lintian -i /build/marinamoji_*.changes || true'

# Copy the packages only, not the build tree and its Bazel output.
run 'mkdir /out && find /build -maxdepth 1 -type f -exec cp -t /out {} +'
docker cp "$NAME:/out" "$OUT/built"

echo "=== install / purge ==="
# A fresh container, so only the declared dependencies are present. Removing
# the build container first also frees its several GB.
docker rm -f "$NAME" >/dev/null
docker run -d --name "$NAME" "$IMAGE" sleep infinity >/dev/null
mkdir "$OUT/install"
cp "$OUT"/built/marinamoji*.deb "$OUT/install/"
rm -f "$OUT"/install/*dbgsym*
docker cp "$OUT/install" "$NAME:/debs"
docker cp "$REPO_ROOT/packaging/linux/install_test_deb.sh" "$NAME:/install_test.sh"
docker exec "$NAME" bash /install_test.sh /debs
echo "=== done: $OUT/built ==="
