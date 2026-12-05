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
| Fedora (x86_64, arm64), Arch (x86_64) | CI builds, installs and removes the packages in a container. **Not yet tried on a desktop** |
| Other desktops and distributions | Not systematically tested |

Reports are welcome on the
[issue tracker](https://github.com/marinaMoji/marinaMoji/issues).

**Version note:** the three-package split, Fcitx 5 in the apt repository and the
instructions for Fedora and Arch apply from 0.0.22.

## Install

There are two ways to install marinaMoji on Linux:

- **Debian, Ubuntu and derivatives:** from our apt repository, or from source.
- **Fedora, Arch and others:** from source. There is no COPR or AUR repository
  yet.

The package files and `.zip` archives on the release page are not an
installation route: marinaMoji is split into several packages that depend on
each other. Use one of the methods below.

### Debian, Ubuntu and derivatives: apt repository (amd64, arm64)

Add the repository once:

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

### Debian and Ubuntu: from source

For IBus, follow
[Compiling marinaMoji on Ubuntu](compiling_instructions_for_marina.md). For
Fcitx 5, see [FCITX5_SPIKE.md](FCITX5_SPIKE.md).

### Fedora: from source (x86_64, aarch64)

This builds the RPMs inside a temporary container, so the build tools are not
installed on your system. It needs `git`, `podman`, several GB of free disk
space and a network connection. In a clone of the repository:

```bash
git archive --prefix=marinaMoji-0.0.22/ -o marinaMoji-src.tar.gz HEAD
```

```bash
podman run --rm -v "$PWD:/src:Z" fedora:latest bash /src/packaging/fedora/build_rpm.sh /src/marinaMoji-src.tar.gz 0.0.22 /src/rpms
```

Then install the common package with **one** front end:

```bash
sudo dnf install rpms/marinamoji-common-*.rpm rpms/marinamoji-0*.rpm
```

```bash
sudo dnf install rpms/marinamoji-common-*.rpm rpms/marinamoji-fcitx5-*.rpm
```

### Arch Linux: from source (x86_64, aarch64)

The PKGBUILDs in [`packaging/arch`](../packaging/arch) build the tagged release
they name. In a clone of the repository, for IBus:

```bash
cd packaging/arch/marinamoji && makepkg -si
```

For Fcitx 5, build in `packaging/arch/marinamoji` with `makepkg -s`, install the
`marinamoji-common` package it produces with `sudo pacman -U`, then run
`makepkg -si` in `packaging/arch/marinamoji-fcitx5`.

### Updates

The apt repository updates with the rest of your system. After building from
source, update by fetching the new source and building again.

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

- With Fcitx 5 the toolbar and Symbols Palette run as their own program,
  `marinamoji_toolbar`. If it stops, for instance because XWayland restarted,
  typing carries on and the toolbar comes back the next time marinaMoji is
  activated (at most three times a minute).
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
