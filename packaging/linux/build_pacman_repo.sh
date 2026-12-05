#!/usr/bin/env bash
# Build a flat pacman repository, ready to upload as the assets of one GitHub
# release (arch-stable or arch-unstable).
#
#   build_pacman_repo.sh PKGDIR OUTDIR [GPG_KEY_ID]
#
# With a key, signs every package and the database. Run on Arch as any user
# (repo-add, and gnupg when signing).
set -euo pipefail

[ $# -ge 2 ] && [ $# -le 3 ] || {
  echo "usage: $0 PKGDIR OUTDIR [GPG_KEY_ID]" >&2
  exit 2
}
pkgdir=$1 outdir=$2 key=${3:-}
name=marinamoji

mkdir -p "$outdir"
rm -f "$outdir/$name".{db,files}* "$outdir"/*.pkg.tar.zst{,.sig}
cp "$pkgdir"/*.pkg.tar.zst "$outdir/"
sign=()
if [ -n "$key" ]; then
  for pkg in "$outdir"/*.pkg.tar.zst; do
    gpg --batch --yes --local-user "$key" --detach-sign "$pkg"
  done
  sign=(--sign --key "$key")
fi
repo-add --quiet "${sign[@]}" "$outdir/$name.db.tar.gz" "$outdir"/*.pkg.tar.zst

# repo-add makes marinamoji.db a symlink; release assets must be real files.
for link in "$outdir/$name".{db,files}{,.sig}; do
  [ -L "$link" ] || continue
  cp --remove-destination "$(readlink -f "$link")" "$link"
done
rm -f "$outdir/$name".{db,files}.tar.gz{,.sig,.old,.old.sig}
