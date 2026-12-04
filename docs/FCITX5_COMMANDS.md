# Fcitx5 marina commands

Command surface for [`src/unix/fcitx5/`](../src/unix/fcitx5/), matching IBus including the floating toolbar (Symbols Palette and Character Composer; no Shortcuts button). Desktop QA: see [FCITX5_SPIKE.md](FCITX5_SPIKE.md). Toolbar details: [GTK_TOOLBAR.md](GTK_TOOLBAR.md).

## Number-row (shared bindings)

Defaults come from [`session/marina_number_row_bindings_util`](../src/session/marina_number_row_bindings_util.cc) (same Settings as IBus/Windows). Physical slots use X11/XKB keycodes (evdev + 8) via [`fcitx_physical_slot.cc`](../src/unix/fcitx5/fcitx_physical_slot.cc).

| Action | Default chord | SessionCommand |
|--------|---------------|----------------|
| Hiragana ↔ Direct | Ctrl+Shift+5 | `TURN_ON_IME` / `TURN_OFF_IME` |
| Katakana ↔ Hiragana | Ctrl+Shift+4 | `SWITCH_COMPOSITION_MODE` (internal `MANYOSHU`) |
| Insert default odoriji | Ctrl+Shift+1 | `INSERT_ODORIJI_DEFAULT` |
| Show odoriji palette | Ctrl+Shift+2 | `SHOW_ODORIJI_PALETTE` |
| Traditional kanji (shin/kyū) | Ctrl+Shift+3 | `TOGGLE_TRADITIONAL_KANJI` |
| Live conversion | Ctrl+Shift+6 | `TOGGLE_LIVE_CONVERSION` |
| Related characters | Ctrl+Shift+7 | `REQUEST_CONVERT_RELATED` → callback |
| Component search | Ctrl+Shift+8 | `REQUEST_CONVERT_COMPONENTS` → callback |
| Add word | Ctrl+Shift+0 | `LAUNCH_WORD_REGISTER_DIALOG` |

Hook: [`MozcState::ProcessKeyEvent`](../src/unix/fcitx5/mozc_state.cc) → [`DispatchMarinaNumberRowShortcut`](../src/unix/fcitx5/marina_number_row_dispatcher.cc).

Autorepeat: prefer Fcitx `KeyState::Repeat` (≥5.0.4); otherwise same-key presses within ~300ms are debounced. After a chord is consumed, the key handler calls `Clear()` so a following Shift-up is not mistaken for a Left-Shift tap (that bug made Direct look broken).

Shin/kyū needs OpenCC tables at `/usr/lib/marinamoji/opencc/` (installed by `install_marinamoji_server_bazel.sh` / the `marinamoji` package). The toggle shows a short aux cue; conversion changes appear on the **next** Space conversion. Restart `mozc_server` after first installing the tables.

## Shift taps (session-level)

Not SessionCommands — the Fcitx translator tags `LEFT_SHIFT` / `RIGHT_SHIFT`, and `KeyEventHandler` sends them on key-up (IBus parity). Allowed through even in Direct mode.

| Gesture | Behavior |
|---------|----------|
| Left Shift tap | Direct ↔ Hiragana |
| Right Shift tap | Katakana / macron dead key (context-dependent; session mode `MANYOSHU`) |
| Ctrl+Alt+Right Shift | Katakana lock |

Avoid binding Fcitx **AltTriggerKeys** to `Shift_L` if you want Left-Shift mode switching (Fcitx would steal the tap).

## Floating toolbar

Shown when marinaMoji is active in a focused text field (GTK; icons from `/usr/share/ibus-marinamoji/`). Order:

| Control | Behavior |
|---------|----------|
| Logo | Drag handle |
| Mode cell (あ / ア / A …) | Popup: Direct, Hiragana, **Katakana**, Latin, Wide Latin, Half-width katakana |
| Shin/kyū | Toggle traditional kanji |
| Live conversion | Toggle |
| Symbols | Opens the Symbols Palette (Odoriji / Kaeriten / Symbols / User tabs) |
| Dictionary | Left-click Add Word; right-click Dictionary Tool |
| Character Composer | Spawns `mozc_tool --mode=character_composer`; inserts on return to the field |

Katakana in the menu remaps to internal `MANYOSHU` (same as IBus). Shortcuts are **not** on the toolbar.

## Status area (macOS-style flat menu)

On **KDE**, enable the **Kimpanel** Fcitx5 UI addon (Fcitx5 config → Addons / UI). Kimpanel draws each `StatusArea` action as a panel control when marinaMoji is active. Order matches the **macOS IME menu** (flat — no Tools submenu):

| Panel / menu item | Behavior |
|-------------------|----------|
| **Mode** (label/icon tracks あ / ア / A …) | Submenu: Direct, Hiragana, **Katakana**, Half/Full ASCII, Half Katakana |
| **Traditional kanji (Kyūjitai)** | Checkable shin/kyū toggle |
| **Odoriji (iteration marks)** | Opens the session odoriji candidate list |
| **Live conversion** | Checkable toggle |
| **Privacy mode** | Checkable toggle |
| **Reconversion** | Convert selected surrounding text |
| **Preferences...** | `mozc_tool` config dialog |
| **Add a word...** | Word register dialog |
| **Dictionary Tool...** | Dictionary tool |

On non-KDE desktops the same flat list appears in the Fcitx **tray** menu. UI “Katakana” always activates `MANYOSHU`.

## Selection callbacks

[`ExecuteCallback`](../src/unix/fcitx5/mozc_response_parser.cc) fills selection text for:

- `CONVERT_REVERSE` (reconversion; deletes selection immediately)
- `CONVERT_RELATED` / `CONVERT_COMPONENTS` (keeps source until commit)

Uses Fcitx surrounding text only (no AT-SPI fallback). Mode sync prefers `status.activated` when present (Direct vs comeback mode).

## Rebuild / install

```bash
# From marinaMoji repo root (Docker)
bash packaging/linux/docker_fcitx5_smoke.sh
# or after artifacts exist:
MARINAMOJI_SKIP_BUILD=1 bash packaging/linux/docker_fcitx5_smoke.sh
```

On a Debian/Ubuntu machine with a built tree:

```bash
cd src
export CC=clang CXX=clang++
bazelisk build -c opt --copt=-fPIC --config=oss_linux \
  //unix/fcitx5:fcitx5-marinamoji.so //server:mozc_server
cd ..
sudo bash scripts/install_fcitx5_bazel.sh
sudo bash scripts/install_marinamoji_server_bazel.sh
killall fcitx5; fcitx5 -d
killall mozc_server   # if OpenCC tables were just added
```

`install_fcitx5_bazel.sh` also refreshes `~/.local/lib/fcitx5/fcitx5-marinamoji.so` when that override exists (Fcitx loads it in preference to `/usr`).

## Packages

```bash
bazelisk build //unix:package //unix:fcitx5_package --config=oss_linux -c opt
bash packaging/linux/build_deb.sh --zip src/bazel-bin/unix/mozc.zip \
  --version 0.1.0 --arch amd64 --package marinamoji --output-dir dist
bash packaging/linux/build_deb.sh --zip src/bazel-bin/unix/fcitx5.zip \
  --version 0.1.0 --arch amd64 --package marinamoji-fcitx5 --output-dir dist
sudo apt install ./dist/marinamoji_*.deb ./dist/marinamoji-fcitx5_*.deb
```
