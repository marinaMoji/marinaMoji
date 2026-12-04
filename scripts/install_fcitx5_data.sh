#!/usr/bin/env bash
# Install marinaMoji Fcitx5 addon metadata (no shared library).
# Run from marinaMoji/src (so unix/fcitx5/... paths resolve).
set -euo pipefail

PREFIX="${PREFIX:-/usr}"

install -D -m 644 unix/fcitx5/marinamoji-addon.conf \
  "${PREFIX}/share/fcitx5/addon/marinamoji.conf"
install -D -m 644 unix/fcitx5/marinamoji.conf \
  "${PREFIX}/share/fcitx5/inputmethod/marinamoji.conf"

# AppStream metainfo (optional; skip if msgfmt --xml unavailable).
META_IN="unix/fcitx5/org.fcitx.Fcitx5.Addon.marinaMoji.metainfo.xml.in"
META_OUT="unix/fcitx5/org.fcitx.Fcitx5.Addon.marinaMoji.metainfo.xml"
if command -v msgfmt >/dev/null 2>&1 && [[ -f "$META_IN" ]]; then
  if msgfmt --xml -d unix/fcitx5/po/ --template "$META_IN" -o "$META_OUT" 2>/dev/null; then
    install -Dm644 "$META_OUT" \
      "${PREFIX}/share/metainfo/org.fcitx.Fcitx5.Addon.marinaMoji.metainfo.xml"
    rm -f "$META_OUT"
  else
    # Template is valid XML even without translations.
    install -Dm644 "$META_IN" \
      "${PREFIX}/share/metainfo/org.fcitx.Fcitx5.Addon.marinaMoji.metainfo.xml"
  fi
fi

echo "install_fcitx5_data.sh: installed addon + IM conf under ${PREFIX}"
