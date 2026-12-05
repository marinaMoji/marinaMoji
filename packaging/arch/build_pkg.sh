#!/usr/bin/env bash
# Build the three marinaMoji Arch packages from source. Run as root in a
# throwaway archlinux:base-devel container.
#
#   build_pkg.sh SOURCE.tar.gz VERSION OUTDIR
#
# SOURCE.tar.gz holds the tree under marinaMoji-VERSION/ (git archive --prefix).
# VERSION is the product version, such as 0.0.22 or 0.0.22-rc1.
# With BAZEL_CACHE_URL and BAZEL_CACHE_TOKEN set, also uses that remote cache.
set -euo pipefail

[ $# -eq 3 ] || { echo "usage: $0 SOURCE.tar.gz VERSION OUTDIR" >&2; exit 2; }
tarball=$1 version=$2 outdir=$3
pkgver=${version/-/}

# --disable-sandbox: pacman's sandbox cannot start under emulation.
pac() { pacman --noconfirm --disable-sandbox "$@"; }

work=$(mktemp -d)
tar -xzf "$tarball" -C "$work" "marinaMoji-$version/packaging/arch"
recipes="$work/marinaMoji-$version/packaging/arch"

pac -Syu --needed base-devel
# makepkg refuses to run as root.
id builder >/dev/null 2>&1 || useradd -m builder
chmod 755 "$work"
mkdir -p "$outdir"

# The two recipes build separately but share most of their code, so give Bazel
# one disk cache for both.
bazelrc=/home/builder/.bazelrc
install -o builder -m 600 /dev/null "$bazelrc"
echo 'common --disk_cache=/home/builder/.cache/bazel-disk' >>"$bazelrc"
if [ -n "${BAZEL_CACHE_URL:-}" ]; then
  {
    echo "common --remote_cache=$BAZEL_CACHE_URL"
    echo "common --remote_header=\"Authorization=Bearer ${BAZEL_CACHE_TOKEN:-}\""
    echo 'common --remote_timeout=120'
    echo 'common --remote_download_outputs=all'
  } >>"$bazelrc"
fi

first=1
for recipe in marinamoji marinamoji-fcitx5; do
  dir="$recipes/$recipe"
  sed -i "s/^pkgver=.*/pkgver=$pkgver/" "$dir/PKGBUILD"
  cp "$tarball" "$dir/marinaMoji-$version.tar.gz"
  chown -R builder "$dir"
  # Our own packages are installed from the files built here.
  mapfile -t deps < <(cd "$dir" && su builder -c 'makepkg --printsrcinfo' |
    sed -n -E 's/^\t(make)?depends = //p' | grep -v '^marinamoji' | sort -u)
  pac -S --needed "${deps[@]}"
  if [ "$first" = 1 ]; then
    first=0
    # Bazel does not track the system compiler or headers, which change often on
    # Arch. Put their versions in every cache key so stale results never match.
    toolchain=$(pacman -Q clang lld gcc glibc linux-api-headers qt6-base gtk3 |
      sha256sum | cut -c1-16)
    printf 'common --action_env=MM_TOOLCHAIN=%s\ncommon --host_action_env=MM_TOOLCHAIN=%s\n' \
      "$toolchain" "$toolchain" >>"$bazelrc"
  fi
  # The local tarball is not the tag's, so its checksum cannot match.
  (cd "$dir" && su builder -c 'makepkg --skipchecksums')
  cp "$dir"/*.pkg.tar.zst "$outdir/"
  if [ "$recipe" = marinamoji ]; then
    pac -U "$dir"/marinamoji-common-*.pkg.tar.zst
  fi
done
ls -l "$outdir"
