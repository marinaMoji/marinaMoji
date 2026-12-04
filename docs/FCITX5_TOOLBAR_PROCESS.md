# Moving the Fcitx5 toolbar into its own process

**Status:** proposal, not started. Tracked in
[issue 185](https://github.com/marinaMoji/marinaMoji/issues/185).

## Why

The floating toolbar and Symbols Palette are GTK 3 code loaded into the fcitx5
process. When GTK loses its X connection (for example when XWayland restarts)
GDK ends the process, so the user loses the whole input method. A crash in the
toolbar code does the same. A separate helper process can die without taking
typing with it, and can be started again.

## Shape

- `marinamoji_toolbar`: a GTK program holding today's `mozc_toolbar.cc` and
  `mozc_symbols_palette.cc` drawing code.
- The addon starts it on first use and talks to it over the child's stdin and
  stdout, one message per line. No D-Bus name, socket or permissions to manage,
  and the helper exits when its stdin closes.
- The addon keeps every `InputContext`. The helper never sees one: it says what
  was clicked, and the addon applies it to the focused window it already
  tracks.

## Messages

Addon to helper:

| Message | Meaning |
| --- | --- |
| `show`, `hide` | Toolbar visibility, following input method activation |
| `state` | Composition mode, left Shift lock, traditional kanji, live conversion |

Helper to addon:

| Message | Meaning |
| --- | --- |
| `mode <name>` | Mode menu choice |
| `toggle traditional`, `toggle live` | Toolbar toggles |
| `insert <text>` | Symbol from the palette |
| `odoriji <index>` | Odoriji tab |
| `composer open`, `composer result <text>` | Lets the addon note the target window when the composer opens and deliver the result there |

Add Word, the Dictionary Tool and the Character Composer are started by the
helper itself.

The addon must treat what it reads as untrusted input: bounded line length,
valid UTF-8, known commands only.

## What it removes from the addon

- GTK and librsvg linkage (they move to the helper in the same package).
- The GTK event pump: the helper runs an ordinary GTK main loop.
- The temporary `GDK_BACKEND` override: the helper sets it for itself.

## Failure handling

If the helper exits, the addon starts it again at the next activation, at most a
few times a minute, then gives up until fcitx5 restarts. Typing, the status area
and keyboard shortcuts do not depend on it.

## Steps

1. Define the messages and a parser with unit tests (no GTK needed).
2. Build the helper from the existing drawing code, replacing direct engine
   calls with messages.
3. Replace `MozcToolbarShow`, `Hide` and `Update` in the addon with a small
   client that manages the child process on the fcitx5 event loop.
4. Package the helper (`build_deb.sh`, Arch PKGBUILDs) and drop the GTK pump.
5. Test on KDE and GNOME, including killing the helper and restarting XWayland.

## Open questions

- Share the helper with the IBus engine later? Its toolbar has the same drawing
  code but runs inside the engine process, which IBus restarts on its own, so
  the need there is smaller.
