#!/usr/bin/env bash
# Build a throwaway-signed repository from release packages, serve it locally,
# and install from it. With NEWDIR, then publish those and update. Run as root in
# a clean Fedora or Arch container, with the build_*_repo.sh scripts alongside.
#
#   repo_test_distro.sh fedora|arch PKGDIR [NEWDIR]
set -euo pipefail

[ $# -ge 2 ] && [ $# -le 3 ] || { echo "usage: $0 fedora|arch PKGDIR [NEWDIR]" >&2; exit 2; }
distro=$1 first=$(cd "$2" && pwd) second=${3:+$(cd "$3" && pwd)}
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
url=http://127.0.0.1:8000
work=$(mktemp -d)
www=$work/www
mkdir -p "$www"
step() { printf '\n=== %s\n' "$*"; }
fail() { echo "FAIL: $*" >&2; exit 1; }

make_key() {
  gpg --batch --quiet --passphrase '' --quick-generate-key 'repo test <test@invalid>' rsa3072 sign never
  key=$(gpg --list-keys --with-colons | awk -F: '/^fpr/{print $10; exit}')
  gpg --armor --export "$key" >"$work/key.asc"
}
serve() {
  python3 -m http.server 8000 --bind 127.0.0.1 --directory "$www" >"$work/http.log" 2>&1 &
  sleep 2
}

case "$distro" in
  fedora)
    dnf -y -q install createrepo_c rpm-sign gnupg2 python3 >/dev/null
    make_key
    arch=$(uname -m)
    publish() {
      rm -rf "$www"/*
      mkdir "$www/pkgs"
      cp "$1"/*."$arch".rpm "$www/pkgs/"
      rpmsign --define "_gpg_name $key" --addsign "$www"/pkgs/*.rpm >/dev/null
      bash "$here/build_dnf_repo.sh" "$www/pkgs" "$www/repo" "$url/pkgs" "$key"
    }
    configure() {
      rpm --import "$work/key.asc"
      printf '[marinamoji]\nname=marinaMoji\nbaseurl=%s/repo/$basearch\nenabled=1\ngpgcheck=1\nrepo_gpgcheck=1\ngpgkey=file://%s\n' \
        "$url" "$work/key.asc" >/etc/yum.repos.d/marinamoji.repo
    }
    install() { dnf -y -q install "$@"; }
    update() { dnf -y -q upgrade --refresh 'marinamoji*'; }
    remove() { dnf -y -q remove marinamoji-common; }
    version_of() { rpm -q --qf '%{version}' "$1" 2>/dev/null; }
    installed() { rpm -q "$1" >/dev/null 2>&1; }
    ;;
  arch)
    pacman() { command pacman --noconfirm --disable-sandbox "$@"; }
    pacman -Syu --needed python gnupg >/dev/null
    make_key
    publish() {
      rm -rf "$www"/*
      bash "$here/build_pacman_repo.sh" "$1" "$www" "$key"
    }
    configure() {
      pacman-key --init >/dev/null 2>&1
      pacman-key --add "$work/key.asc" >/dev/null 2>&1
      pacman-key --lsign-key "$key" >/dev/null 2>&1
      printf '\n[marinamoji]\nSigLevel = Required DatabaseRequired\nServer = %s\n' "$url" >>/etc/pacman.conf
    }
    install() { pacman -Sy --needed "$@" >/dev/null; }
    update() { pacman -Syu >/dev/null; }
    remove() { pacman -Rs marinamoji-common "$@" >/dev/null; }
    version_of() { command pacman -Q "$1" 2>/dev/null | awk '{print $2}'; }
    installed() { command pacman -Q "$1" >/dev/null 2>&1; }
    ;;
  *) fail "unknown distribution: $distro" ;;
esac

publish "$first"
serve
configure

step "Fcitx5 from the repository, without IBus"
install marinamoji-fcitx5
installed marinamoji-common || fail "the common package was not pulled in"
if installed ibus; then fail "the Fcitx5 packages pulled in ibus"; fi
if [ "$distro" = arch ]; then remove marinamoji-fcitx5; else remove; fi

step "IBus from the repository"
install marinamoji
installed marinamoji-common || fail "the common package was not pulled in"
test -x /usr/lib/ibus-marinamoji/ibus-engine-marinamoji
old=$(version_of marinamoji)
echo "installed $old"

if [ -n "$second" ]; then
  step "Update through the repository"
  publish "$second"
  update
  new=$(version_of marinamoji)
  [ "$new" != "$old" ] || fail "still at $old after updating"
  [ "$(version_of marinamoji-common)" = "$new" ] || fail "common and IBus versions differ"
  echo "updated $old to $new"
fi

step "Repository test passed ($distro, $(uname -m))"
