#!/usr/bin/env bash
# Install the .deb packages, start IBus and then Fcitx5 on a virtual display,
# and type Japanese through each. Run as root in a throwaway Debian or Ubuntu
# container.
#
#   activation_test_deb.sh DIR
#
# DIR holds one .deb of each package. activation_test_client.py must be next to
# this script.
set -euo pipefail

[ $# -eq 1 ] || { echo "usage: $0 DIR" >&2; exit 2; }
dist=$(cd "$1" && pwd)
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
export DEBIAN_FRONTEND=noninteractive

apt-get update -qq
apt-get install -y -qq "$dist"/*.deb ibus fcitx5 gir1.2-ibus-1.0 python3-gi \
  dbus xvfb xauth >/dev/null

work=$(mktemp -d)
chmod 755 "$work"
install -m 755 "$here/activation_test_client.py" "$work/client.py"
# mozc_server refuses to run as root.
useradd -m tester

# One session per framework: a fresh D-Bus, display and home directory.
run() {
  local framework=$1 start=$2 home="$work/$1"
  install -d -o tester "$home"
  install -d -o tester -m 700 "$home/run"
  printf '\n=== %s\n' "$framework"
  if ! runuser -u tester -- env HOME="$home" XDG_RUNTIME_DIR="$home/run" LANG=C.UTF-8 \
    xvfb-run -a dbus-run-session -- sh -c "
      $start >'$home/framework.log' 2>&1 &
      pid=\$!
      python3 '$work/client.py' $framework
      status=\$?
      kill \$pid 2>/dev/null
      pkill -u tester -x mozc_server 2>/dev/null
      exit \$status"; then
    tail -40 "$home/framework.log" >&2
    exit 1
  fi
}

run ibus 'ibus-daemon --xim --panel=disable'
# What a user does in fcitx5-configtool: add marinaMoji to the input method group.
install -d -o tester "$work/fcitx5" "$work/fcitx5/.config" "$work/fcitx5/.config/fcitx5"
printf '%s\n' '[Groups/0]' 'Name=Default' 'Default Layout=us' 'DefaultIM=marinamoji' \
  '[Groups/0/Items/0]' 'Name=keyboard-us' '[Groups/0/Items/1]' 'Name=marinamoji' \
  '[GroupOrder]' '0=Default' >"$work/fcitx5/.config/fcitx5/profile"
chown tester "$work/fcitx5/.config/fcitx5/profile"
run fcitx5 'fcitx5 --disable=wayland'

printf '\n=== Activation test passed\n'
