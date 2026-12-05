#!/usr/bin/env bash
# Build the three marinaMoji Arch packages from source. Run as root in a
# throwaway archlinux:base-devel container.
#
#   build_pkg.sh SOURCE.tar.gz VERSION OUTDIR
#
# SOURCE.tar.gz holds the tree under marinaMoji-VERSION/ (git archive --prefix).
# VERSION is the product version, such as 0.0.22 or 0.0.22-rc1.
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

for recipe in marinamoji marinamoji-fcitx5; do
  dir="$recipes/$recipe"
  sed -i "s/^pkgver=.*/pkgver=$pkgver/" "$dir/PKGBUILD"
  cp "$tarball" "$dir/marinaMoji-$version.tar.gz"
  chown -R builder "$dir"
  # Our own packages are installed from the files built here.
  mapfile -t deps < <(cd "$dir" && su builder -c 'makepkg --printsrcinfo' |
    sed -n -E 's/^\t(make)?depends = //p' | grep -v '^marinamoji' | sort -u)
  pac -S --needed "${deps[@]}"
  # The local tarball is not the tag's, so its checksum cannot match.
  (cd "$dir" && su builder -c 'makepkg --skipchecksums')
  cp "$dir"/*.pkg.tar.zst "$outdir/"
  if [ "$recipe" = marinamoji ]; then
    pac -U "$dir"/marinamoji-common-*.pkg.tar.zst
  fi
done
ls -l "$outdir"
