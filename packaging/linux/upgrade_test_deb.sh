#!/usr/bin/env bash
# Upgrade from a released single-package marinaMoji to newly built .deb files,
# and check that user data survives. Run as root in a throwaway Debian or Ubuntu
# container.
#
#   upgrade_test_deb.sh DIR
#
# DIR holds one new .deb of each package. OLD_VERSION (default 0.0.21, the last
# unsplit release) is downloaded from GitHub, or OLD_DEB names a local file.
# upgrade_test_client.py must be next to this script.
set -euo pipefail

[ $# -eq 1 ] || { echo "usage: $0 DIR" >&2; exit 2; }
dist=$(cd "$1" && pwd)
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
old_version=${OLD_VERSION:-0.0.21}
arch=$(dpkg --print-architecture)
export DEBIAN_FRONTEND=noninteractive
step() { printf '\n=== %s\n' "$*"; }
fail() { echo "FAIL: $*" >&2; exit 1; }
version_of() { dpkg-query -W -f='${db:Status-Abbrev}${Version}' "$1" 2>/dev/null | sed -n 's/^ii //p'; }

apt-get update -qq
apt-get install -y -qq apt-utils ca-certificates curl python3 >/dev/null

work=$(mktemp -d)
chmod 755 "$work"
install -m 755 "$here/upgrade_test_client.py" "$work/client.py"
old=$work/marinamoji_${old_version}_${arch}.deb
if [ -n "${OLD_DEB:-}" ]; then
  cp "$OLD_DEB" "$old"
else
  curl -fsSL -o "$old" "https://github.com/marinaMoji/marinaMoji/releases/download/v${old_version}/$(basename "$old")"
fi

# The new packages go in a local repository, so that apt resolves the upgrade as
# it does for users.
mkdir "$work/repo"
cp "$dist"/*.deb "$work/repo/"
(cd "$work/repo" && apt-ftparchive packages . >Packages)
new_version=$(dpkg-deb -f "$work"/repo/marinamoji-common_*.deb Version)
dpkg --compare-versions "$new_version" gt "$old_version" ||
  fail "new version $new_version is not newer than $old_version: not an upgrade"

useradd -m tester
as_tester() { runuser -u tester -- env HOME=/home/tester "$@"; }
client() { as_tester python3 "$work/client.py" "$1"; }
start_server() {
  as_tester sh -c 'nohup /usr/lib/marinamoji/mozc_server >/dev/null 2>&1 &'
}
user_files() { (cd /home/tester/.config/marinamoji && sha256sum user_dictionary.db); }
check_system() {
  [ -z "$(dpkg --audit)" ] || { dpkg --audit; fail "dpkg reports broken packages"; }
  apt-get check -qq
  for p in "$@"; do
    [ "$(version_of "$p")" = "$new_version" ] || fail "$p is at '$(version_of "$p")', not $new_version"
    # dpkg --verify prints files that differ from what the package shipped, but
    # container images leave out documentation and translations, so ignore
    # missing files there.
    if dpkg --verify "$p" | grep -v '^missing .*/usr/share/\(doc\|man\|locale\)/'; then
      fail "$p has missing or changed files"
    fi
  done
}
add_new_repo() { echo "deb [trusted=yes] file:$work/repo ./" >/etc/apt/sources.list.d/zz-upgrade-test.list; apt-get update -qq; }
remove_new_repo() { rm /etc/apt/sources.list.d/zz-upgrade-test.list; apt-get update -qq; }
purge_all() {
  apt-get purge -y -qq 'marinamoji*' >/dev/null
  [ -z "$(version_of marinamoji)$(version_of marinamoji-common)" ] || fail "packages left after purge"
}

step "Install $old_version and create user data"
apt-get install -y -qq "$old" >/dev/null
client write-dictionary
start_server
client set-config
client check
client shutdown
before=$(user_files)

step "apt-get upgrade holds the package back and leaves it working"
add_new_repo
apt-get upgrade -y -qq >/dev/null
[ "$(version_of marinamoji)" = "$old_version" ] || fail "expected marinamoji to be held at $old_version"
[ -z "$(dpkg --audit)" ] || fail "dpkg reports broken packages"

step "apt upgrade to $new_version"
apt upgrade -y -qq >/dev/null
check_system marinamoji marinamoji-common
[ -z "$(version_of marinamoji-fcitx5)" ] || fail "the upgrade added the Fcitx5 addon"
[ "$(user_files)" = "$before" ] || fail "the user dictionary file changed during the upgrade"
start_server
client check
client shutdown

step "Remove and purge; user data stays"
purge_all
[ "$(user_files)" = "$before" ] || fail "the user dictionary changed on removal"
remove_new_repo

step "Add the Fcitx5 package on top of $old_version"
apt-get install -y -qq "$old" >/dev/null
add_new_repo
apt-get install -y -qq marinamoji-fcitx5 >/dev/null
check_system marinamoji marinamoji-common marinamoji-fcitx5
start_server
client check
client shutdown
purge_all

step "Upgrade test passed ($old_version to $new_version, $arch)"
