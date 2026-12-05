# marinaMoji on Linux: installation and troubleshooting

marinaMoji works with **IBus** or **Fcitx 5**. Install the one your desktop
already uses. GNOME and most Ubuntu-based desktops use IBus by default; KDE
Plasma users usually choose Fcitx 5.

| Package | What it is |
| --- | --- |
| `marinamoji` | IBus engine |
| `marinamoji-fcitx5` | Fcitx 5 addon |
| `marinamoji-common` | Conversion server and tools; installed for either one |

IBus is not needed for Fcitx 5. marinaMoji installs alongside stock Mozc and
keeps its own settings.

## What has been tested

| System | Status |
| --- | --- |
| Debian 13 arm64, Fcitx 5, KDE (X11) and GNOME | Used on a real desktop |
| Fedora (x86_64, arm64), Arch (x86_64) | Builds, installs and removes in a container. **Not yet tried on a desktop** |
| Other desktops and distributions | Not systematically tested |

Reports are welcome on the
[issue tracker](https://github.com/marinaMoji/marinaMoji/issues).

**Version note:** the three-package split, the Fcitx 5 package and the Fedora
and Arch packages start with 0.0.22. Release 0.0.21 has only the IBus
`marinamoji` `.deb` and the `.zip` archives.

## Install

### Debian, Ubuntu and derivatives (amd64, arm64)

Add the apt repository once:

```bash
curl -fsSL https://marinamoji.github.io/marinaMoji/marinaMoji-release-public-key.asc \
  | sudo gpg --dearmor --yes -o /usr/share/keyrings/marinamoji-archive-keyring.gpg
```

```bash
echo "deb [signed-by=/usr/share/keyrings/marinamoji-archive-keyring.gpg] https://marinamoji.github.io/marinaMoji stable main" \
  | sudo tee /etc/apt/sources.list.d/marinamoji.list
```

Use `unstable` instead of `stable` to receive release candidates too. Then
install **one** of:

```bash
sudo apt update && sudo apt install marinamoji
```

```bash
sudo apt update && sudo apt install marinamoji-fcitx5
```

**Upgrading from 0.0.21:** use `sudo apt upgrade`. `apt-get upgrade` holds
`marinamoji` back, because it never installs the new `marinamoji-common`.

To install downloaded `.deb` files, give apt both of them (use `apt`, not
`dpkg -i`, which does not fetch dependencies):

```bash
sudo apt install ./marinamoji-common_*.deb ./marinamoji_*.deb
```

### Fedora (x86_64, aarch64)

There is no package repository yet. Download the RPMs from the
[release page](https://github.com/marinaMoji/marinaMoji/releases) into an empty
folder: `marinamoji-common` plus `marinamoji` or `marinamoji-fcitx5`, matching
your processor. They are built for the Fedora release current at the time.

```bash
sudo dnf install ./marinamoji*.rpm
```

### Arch Linux

There is no AUR package yet. For x86_64, download `marinamoji-common` plus
`marinamoji` or `marinamoji-fcitx5` (`.pkg.tar.zst`) from the
[release page](https://github.com/marinaMoji/marinaMoji/releases) into an empty
folder:

```bash
sudo pacman -U ./marinamoji*.pkg.tar.zst
```

To build from source instead, including on other architectures, use the
PKGBUILDs in [`packaging/arch`](../packaging/arch). Build `marinamoji` first;
`marinamoji-fcitx5` depends on the `marinamoji-common` it produces.

### Updates on Fedora and Arch

Without a repository, you update by downloading and installing the newer files.

## Set up IBus

1. Restart IBus (or log out and back in):

   ```bash
   ibus write-cache && ibus restart
   ```

2. Add **marinaMoji** in your desktop's keyboard or input-source settings, or
   with `ibus-setup`. On GNOME: Settings → Keyboard → Input Sources.
3. Switch to it (usually Super+Space) and type in any text field.

If your desktop does not start IBus itself (common outside GNOME), select it
with your distribution's input-method tool (`im-config` on Debian and Ubuntu),
then log in again.

## Set up Fcitx 5

1. Make Fcitx 5 your input method if it is not already (`im-config -n fcitx5` on
   Debian and Ubuntu), and log in again.
2. Restart Fcitx 5 completely. Reloading its configuration does not find a newly
   installed addon.

   ```bash
   killall fcitx5; fcitx5 -d
   ```

3. Run `fcitx5-configtool`, add **marinaMoji** to your input method group, and
   apply.

**KDE Plasma on Wayland:** select Fcitx 5 under System Settings → Keyboard →
Virtual Keyboard. Enable the **Kimpanel** addon to get marinaMoji's controls in
the panel.

For desktop-specific environment variables and Wayland setup, follow the
[Fcitx 5 documentation](https://fcitx-im.org/wiki/Setup_Fcitx_5).

## Settings and tools

Preferences:

```bash
/usr/lib/marinamoji/mozc_tool --mode=config_dialog
```

Dictionary tool:

```bash
/usr/lib/marinamoji/mozc_tool --mode=dictionary_tool
```

Your settings, user dictionary and history are in `~/.config/marinamoji/` (or
under `$XDG_CONFIG_HOME` if you set it).

## X11 and Wayland

- The floating toolbar has to position its own window, which Wayland does not
  allow. The Fcitx 5 toolbar therefore runs through XWayland, as does the IBus
  toolbar on GNOME. If XWayland is disabled, expect the toolbar not to appear or
  not to be positioned properly.
- On other Wayland desktops, the compositor may decide where the IBus toolbar
  goes. You can drag it.
- Features that read selected text depend on the application. With IBus,
  `wl-clipboard` is installed to help on Wayland.
- With IBus on Wayland, marinaMoji's own candidate window is used only on
  desktops listed in `compatible_wayland_desktop_names` in
  `~/.config/marinamoji/ibus_config.textproto` (GNOME by default); elsewhere the
  IBus candidate window is used.

## Troubleshooting

### marinaMoji is not in the list of input methods

- IBus: run `ibus write-cache && ibus restart`, or log out and back in. Check
  that `/usr/share/ibus/component/marinamoji.xml` exists.
- Fcitx 5: quit it completely and start it again. If you once installed a build
  by hand, remove `~/.local/lib/fcitx5/fcitx5-marinamoji.so`: it takes priority
  over the packaged one.

### Typing gives no conversion

The conversion server may be stuck or left over from an older version. Stop it;
it starts again when you type:

```bash
killall mozc_server
```

Do not run your input method as root: the server refuses to start.

### No floating toolbar

It appears only while marinaMoji is active in a focused text field. See also
[X11 and Wayland](#x11-and-wayland).

### Characters show as boxes

Your fonts do not cover them. Install a CJK font with wide coverage, such as
Jigmo, BabelStone Han or Hanazono Mincho.

## Reporting a problem

Include:

- the marinaMoji version and how you installed it
- distribution and desktop, with versions
- IBus or Fcitx 5, and its version
- X11 or Wayland: `echo $XDG_SESSION_TYPE`
- the application you were typing in
- what you did, what you expected and what happened

**Logs can contain what you typed.** Read them before sharing, and reproduce the
problem with text you do not mind publishing: the issue tracker is public.

Released builds do not write their own log files (only debug builds write
`*.log` files, in `~/.config/marinamoji/`). Check whether the server and engine
are running, and look for crashes:

```bash
pgrep -af 'mozc_|marinamoji|ibus-daemon|fcitx5'
```

```bash
journalctl --user --since "1 hour ago" | grep -i -E 'marinamoji|mozc|fcitx|ibus'
```

Messages from the input method framework itself, run from a terminal:

```bash
# Fcitx 5, verbose
fcitx5 -r --verbose='*=5' 2>&1 | tee ~/fcitx5.log
```

```bash
# IBus
ibus-daemon -rx --verbose 2>&1 | tee ~/ibus.log
```

Reproduce the problem, then press Ctrl+C. Log out and back in afterwards to
return to the normal setup.

For missing or repeated keys with IBus, there is a detailed key log:
[LINUX_IBUS_DEBUG.md](LINUX_IBUS_DEBUG.md).

## Uninstall

```bash
# Debian, Ubuntu
sudo apt remove marinamoji marinamoji-fcitx5 marinamoji-common
```

```bash
# Fedora
sudo dnf remove marinamoji-common
```

```bash
# Arch: list only what you installed
sudo pacman -R marinamoji marinamoji-common
```

Remove marinaMoji from your input method list and restart IBus or Fcitx 5. Your
data in `~/.config/marinamoji/` is kept; delete that folder only if you no
longer want your settings and user dictionary.
