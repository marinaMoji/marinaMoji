# marinaMoji GTK Toolbar

Floating GTK toolbar in **marinaMoji style**: white (or dark) rounded panel, **bottom-right** of the primary monitor where possible, **draggable** by clicking on the background (not on buttons). It avoids grabbing focus to reduce flashing/vibration.

**Frontends:** IBus (`src/unix/ibus/mozc_toolbar.cc`) and Fcitx5 (`src/unix/fcitx5/mozc_toolbar.cc` + `mozc_symbols_palette.cc`). Both load SVG icons from `/usr/share/ibus-marinamoji/` (shipped in the main `marinamoji` package). Fcitx5 pumps GTK from a Fcitx timer because its event loop is not GLib.

## Behaviour

- **Logo** – marinaMoji-style long logo (`logo_long_light.svg`) on the left; loaded from the same icon dir as the toolbar icons.
- **Position** – Window is **TOPLEVEL** with **UTILITY** / **DOCK** type hint so the compositor does not show it in the dock/taskbar; **keep_above** keeps it on top without focus grab. Position:
  - **X11**: Bottom-right of the primary monitor’s work area (margin from edges). Applied in `configure-event` once the window has a real size.
  - **Wayland + gtk-layer-shell** (optional, IBus): Anchored bottom-right via layer-shell; `KEYBOARD_MODE_NONE`. If you build with layer-shell, it is used; otherwise the next case applies.
  - **Wayland without layer-shell** (e.g. GNOME): Bottom-right via `MoveToBottomRight()` in `configure-event` or `map-event`, same as marinaMoji. User can drag; position is restored on next show (window is reused).
- **Schema (input mode)** – Click opens a mode menu: Direct, Hiragana, **Katakana**, Latin, Wide Latin, Half-width katakana. Icons: あ (Hiragana), ア (Katakana — session mode `MANYOSHU`), _A / Ａ (half/full ASCII), _ｱ (half Katakana), A (Direct). UI never says “Manyōshū”; that name is internal only.
- **Shin/Kyū** – Toggle traditional (kyūjitai) / modern (shinjitai) kanji. Checked = traditional.
- **Live conversion** – Toggle.
- **Symbols** – Opens the tabbed Symbols palette (Odoriji / Kaeriten / Symbols / User). See [SYMBOLS_PALETTE.md](SYMBOLS_PALETTE.md). Odoriji live in the palette’s first tab (and in the Fcitx status/Kimpanel menu).
- **Dictionary** – Left-click Add Word; right-click Dictionary Tool.
- **Character Composer** – Launches `mozc_tool --mode=character_composer` and inserts the chosen character when focus returns.

The toolbar is shown when the engine has focus and hidden on focus loss. State is updated from engine output after each command. Shortcuts are **not** on the toolbar (Preferences / other platforms).

## Styling

- Transparent window background with RGBA visual for rounded corners.
- Content area: `border-radius: 10px`, white background `rgba(255,255,255,0.97)`, navy text `#203758`, light border.
- Buttons use transparent background (no theme shadows).

## Build

On Linux the toolbar is **enabled by default** for both IBus and Fcitx5 (`MOZC_HAVE_GTK_TOOLBAR`; GTK3 + librsvg). Install `libgtk-3-dev` and `librsvg2-dev`. Toolbar SVG icons in `src/unix/ibus/toolbar_icons/*.svg` ship in the main `marinamoji` package under `/usr/share/ibus-marinamoji/`. The Fcitx5 `.deb` Depends on that package (and pulls GTK via `dpkg-shlibdeps`).

### Optional: Wayland layer-shell

For **Wayland** (Hyprland, Sway, etc.), pinned bottom-right and no focus issues require **gtk-layer-shell**. To enable:

1. Install the development package so the header and library are available:
   - **Arch / CachyOS:** `sudo pacman -S gtk-layer-shell`
   - **Debian / Ubuntu:** `sudo apt install libgtk-layer-shell-dev`
   - Or use pkg-config name `gtk-layer-shell-0` to find the package on your distro.
2. From the mozc **src** directory, build with (use `--config=linux` so the build uses C++20 and the Linux toolchain):  
   `bazel build --config=linux --define=gtk_layer_shell=1 //unix/ibus:ibus_mozc`  
   (If your workspace root is different, use the path that matches your `//unix/ibus` package.)

If you **do not** install gtk-layer-shell, build **without** the define (toolbar still works on X11 and on Wayland with compositor-defined position):
   `bazel build --config=linux //unix/ibus:ibus_mozc`

Without `gtk_layer_shell`, the toolbar uses the same strategy as marinaMoji on Wayland: TOPLEVEL + DOCK + explicit bottom-right positioning, so it works the same with or without layer-shell.

## Implementation

### IBus

- **`unix/ibus/mozc_toolbar.{h,cc}`** – GTK **TOPLEVEL** window, type hint **UTILITY**, accept_focus/focus_on_map/can_focus false. Runtime detection: **IsWayland()** / **IsX11()**. **X11 and Wayland (no layer-shell)**: `configure-event` or `map-event` → `MoveToBottomRight()`. **Wayland with layer-shell**: `SetupLayerShellBottomRight()`. Drag: `begin_move_drag` or manual grab. Logo/icons from `GetIconPath()`; `MozcToolbarUpdate(output)` syncs state.
- **`unix/ibus/mozc_engine.{h,cc}`** – `MozcToolbarShow` / `Hide` / `Update`, `SendToolbarSessionCommand`, `CommitToolbarText`, composer flush helpers.

### Fcitx5

- **`unix/fcitx5/mozc_toolbar.{h,cc}`** – Same visual language; GTK pumped from a Fcitx `EventSourceTime` (sd-event ≠ GLib).
- **`unix/fcitx5/mozc_symbols_palette.{h,cc}`** – Symbols Palette (shared prefs/user symbols path with IBus under `~/.config/ibus/marinamoji/`).
- **`unix/fcitx5/mozc_engine.{h,cc}`** – `CommitToolbarText` / `QueueToolbarTextUntilFocusIn` / `TryFlushPendingToolbarCommit` for Symbols and Character Composer.
