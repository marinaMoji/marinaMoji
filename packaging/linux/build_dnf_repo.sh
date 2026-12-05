#!/usr/bin/env bash
# Write dnf repository metadata that points at RPMs hosted elsewhere, such as on
# a GitHub release. Only the metadata goes in OUTDIR; the RPMs are not copied.
#
#   build_dnf_repo.sh RPMDIR OUTDIR BASEURL [GPG_KEY_ID]
#
# RPMDIR holds one release's RPMs for one Fedora version, under the file names
# they have at BASEURL. Writes OUTDIR/<arch>/repodata, signed if a key is given.
# Packages must already be signed: signing changes the file.
# Requires createrepo_c, and gnupg when signing.
set -euo pipefail

[ $# -ge 3 ] && [ $# -le 4 ] || {
  echo "usage: $0 RPMDIR OUTDIR BASEURL [GPG_KEY_ID]" >&2
  exit 2
}
rpmdir=$1 outdir=$2 baseurl=${3%/} key=${4:-}

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
found=0
for arch in x86_64 aarch64; do
  mkdir "$work/$arch"
  for rpm in "$rpmdir"/*."$arch".rpm; do
    [ -e "$rpm" ] || continue
    cp "$rpm" "$work/$arch/"
    found=1
  done
  [ -n "$(ls -A "$work/$arch")" ] || continue
  createrepo_c --quiet --general-compress-type=gz --baseurl "$baseurl/" "$work/$arch"
  mkdir -p "$outdir/$arch"
  rm -rf "$outdir/$arch/repodata"
  cp -R "$work/$arch/repodata" "$outdir/$arch/"
  if [ -n "$key" ]; then
    gpg --batch --yes --local-user "$key" --armor --detach-sign \
      "$outdir/$arch/repodata/repomd.xml"
  fi
done
[ "$found" = 1 ] || { echo "no x86_64 or aarch64 RPMs in $rpmdir" >&2; exit 1; }
