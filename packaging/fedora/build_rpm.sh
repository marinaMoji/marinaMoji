#!/usr/bin/env bash
# Build the three marinaMoji RPMs. Run as root in a throwaway Fedora container.
#
#   build_rpm.sh SOURCE.tar.gz VERSION OUTDIR
#
# SOURCE.tar.gz holds the tree under marinaMoji-VERSION/ (git archive --prefix).
# VERSION is the product version, such as 0.0.22 or 0.0.22-rc1.
set -euo pipefail

[ $# -eq 3 ] || { echo "usage: $0 SOURCE.tar.gz VERSION OUTDIR" >&2; exit 2; }
tarball=$1 version=$2 outdir=$3
rpm_version=${version/-/\~}

dnf -y -q install rpm-build 'dnf5-command(builddep)'
work=$(mktemp -d)
tar -xzf "$tarball" -C "$work" "marinaMoji-$version/packaging/fedora/marinamoji.spec"
spec="$work/marinaMoji-$version/packaging/fedora/marinamoji.spec"
sed -i "s/^Version: .*/Version:        $rpm_version/" "$spec"
dnf -y -q builddep "$spec"

mkdir -p "$HOME/rpmbuild/SOURCES" "$outdir"
cp "$tarball" "$HOME/rpmbuild/SOURCES/marinamoji-$version.tar.gz"
rpmbuild -bb "$spec"

# GitHub release assets cannot keep "~" in their names.
for rpm in "$HOME"/rpmbuild/RPMS/*/*.rpm; do
  name=$(basename "$rpm")
  cp "$rpm" "$outdir/${name//\~/-}"
done
ls -l "$outdir"
