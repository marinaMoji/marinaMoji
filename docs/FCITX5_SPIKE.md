# Fcitx5 (build, install, desktop QA)

**Status:** usable on a real Fcitx5 desktop. Builds and loads in Ubuntu Docker smoke; verified interactively on Debian 13 (Trixie) arm64 with KDE/X11 — conversion, number-row commands, Shift taps, Direct, Manyōshū, odoriji, and shin→kyū (OpenCC) all work. Shipped as a separate package: `//unix:fcitx5_package` → `fcitx5.zip` → `marinamoji-fcitx5` (Depends on `marinamoji` + `fcitx5`). The main `marinamoji` package is IBus-only and Suggests `marinamoji-fcitx5`.

Command reference: [FCITX5_COMMANDS.md](FCITX5_COMMANDS.md).

## Goals (met)

1. Compile `fcitx5-marinamoji.so` against the marinaMoji engine tree.
2. Install the addon + `mozc_server` (+ OpenCC tables) and prove Fcitx5 loads `marinamoji`.
3. Exercise marina keyboard commands and shin/kyū on a real session.

## Quick commands

From the marinaMoji repo root on macOS (Docker Desktop):

```bash
# Build-only
bash packaging/linux/docker_fcitx5_spike.sh

# Build + install + load smoke (non-root user, Xvfb)
bash packaging/linux/docker_fcitx5_smoke.sh

# Reuse last smoke artifacts (skip Bazel)
MARINAMOJI_SKIP_BUILD=1 bash packaging/linux/docker_fcitx5_smoke.sh
```

On a Linux host (Debian/Ubuntu), from `src/` after deps are installed:

```bash
export CC=clang CXX=clang++
# Debian 13+: use openjdk-21-jdk (openjdk-17-jdk is gone). Ubuntu 24.04 still has 17.
export JAVA_HOME=/usr/lib/jvm/java-21-openjdk-arm64   # or amd64 / java-17-… as appropriate
bazelisk build -c opt --copt=-fPIC --config=oss_linux \
  //unix/fcitx5:fcitx5-marinamoji.so //server:mozc_server
```

Install helpers (from repo root, needs write access under `/usr` — typically `sudo`):

```bash
sudo bash scripts/install_fcitx5_bazel.sh            # .so + addon/IM conf
sudo bash scripts/install_marinamoji_server_bazel.sh # server + opencc/ shin→kyū tables
killall fcitx5; fcitx5 -d                            # full restart (see below)
killall mozc_server                                  # after OpenCC table install
```

Then add **marinaMoji** in `fcitx5-configtool` (Japanese) if it is not already in your group.

## What gets installed

| Path | Role |
|------|------|
| `$(pkg-config --variable=libdir Fcitx5Core)/fcitx5/fcitx5-marinamoji.so` | Addon (e.g. `/usr/lib/aarch64-linux-gnu/fcitx5/…`) |
| `/usr/share/fcitx5/addon/marinamoji.conf` | Addon metadata |
| `/usr/share/fcitx5/inputmethod/marinamoji.conf` | Input method entry |
| `/usr/lib/marinamoji/mozc_server` | Engine process |
| `/usr/lib/marinamoji/opencc/marinaShin2Kyu*.{json,ocd2}` | Shin→kyū tables (`OpenccRewriter`) |

Plain `/usr/lib/fcitx5/` is **not** enough on Debian/Ubuntu multiarch.

## Lessons learned (important)

| Issue | Fix |
|------|-----|
| `Could not locate library fcitx5-marinamoji.so` | Install under `$(pkg-config --variable=libdir Fcitx5Core)/fcitx5/` |
| New install / IM not listed after `fcitx5-remote -r` | **Fully restart** Fcitx (`killall fcitx5; fcitx5 -d`). Reload alone often does not rescan addons. |
| `sudo` install seems ignored; old behavior remains | Fcitx prefers `~/.local/lib/fcitx5/fcitx5-marinamoji.so` over `/usr`. Remove it or let `install_fcitx5_bazel.sh` refresh it when present. |
| `Do not execute Mozc server as high authority` | Run Fcitx5 / smoke as a **non-root** user (`mozc_server` refuses root) |
| Ctrl+Shift+5 (Direct) looks like a no-op | Number-row dispatch runs *before* `KeyEventHandler`; must `Clear()` pending modifiers so Shift-up is not treated as a Left-Shift tap that undoes Direct. |
| Ctrl+Shift+3 toggles cue but candidates stay shin | Install OpenCC tables under `/usr/lib/marinamoji/opencc/`, then `killall mozc_server` (converter path is cached on first use). |
| D-Bus / Wayland noise in Docker | `dbus-run-session` + `fcitx5 --disable=wayland` + Xvfb |
| Bazel `bazel-bin` vanishes with the container | Smoke copies artifacts to `packaging/linux/.fcitx5-smoke-artifacts/` and uses a persistent `--output_base` |
| `E: Unable to locate package openjdk-17-jdk` on Debian 13 | Use `openjdk-21-jdk` (or `default-jdk`) |

## Docker / packages

Image: `ubuntu:24.04`

Beyond usual marina Linux build deps, need:

| Package | Why |
|--------|-----|
| `libfcitx5core-dev` | `Fcitx5Core` |
| `libfcitx5utils-dev` | utils headers |
| `fcitx5-modules-dev` | `Fcitx5Module.pc` |
| `fcitx5` `fcitx5-modules` | runtime load smoke |
| `dbus-x11` `xvfb` | headless session |
| `libopencc-dev` | link `OpenccRewriter` (tables still installed separately) |
| `gettext` | `msgfmt`, compiles the translations |

Verified: Fcitx5 **5.1.7** on Ubuntu 24.04 (Docker); **5.1.12** on Debian 13 desktop.

## Branding renames

| Stock Mozc / fcitx fork | marinaMoji |
|-------------------------|------------|
| `fcitx5-mozc.so` | `fcitx5-marinamoji.so` |
| Addon id `mozc` | `marinamoji` |
| Display name `Mozc` | `marinaMoji` |
| gettext domain `fcitx5-mozc` | `fcitx5-marinamoji` |
| `mozc-addon.conf` / `mozc.conf` | `marinamoji-addon.conf` / `marinamoji.conf` |

Icons are installed into hicolor as `fcitx_marinamoji*`.

## API / compatibility fixes (build)

1. **Manyōshū mode** — added to `kPropCompositionModes` (`NUM_OF_COMPOSITIONS == 7`).
2. **`CandidateWord::setComment`** — missing on Fcitx 5.1.x; comments folded into candidate text.

Sources: [`src/unix/fcitx5/`](../src/unix/fcitx5/), `@fcitx5` in [`src/MODULE.bazel`](../src/MODULE.bazel).

## Package layout (`//unix:fcitx5_package` → `fcitx5.zip` → `marinamoji-fcitx5`)

| In `fcitx5.zip` | After `build_deb.sh` / Arch `place_fcitx5_addon.sh` |
|-----------------|------------------------------------------------------|
| `usr/lib/marinamoji/fcitx5/fcitx5-marinamoji.so` | Debian: `usr/lib/<triplet>/fcitx5/…`; Arch: `usr/lib/fcitx5/…` |
| `usr/share/fcitx5/addon/marinamoji.conf` | unchanged |
| `usr/share/fcitx5/inputmethod/marinamoji.conf` | unchanged |

OpenCC tables and `mozc_server` live in the main `marinamoji` package (`//unix:package`). `marinamoji-fcitx5` Depends on `marinamoji (= same version)` so the addon always matches the server.

Build both packages:

```bash
bazelisk build //unix:package //unix:fcitx5_package --config release_build
bash packaging/linux/build_deb.sh --zip src/bazel-bin/unix/mozc.zip \
  --version 0.1.0 --arch amd64 --package marinamoji --output-dir dist
bash packaging/linux/build_deb.sh --zip src/bazel-bin/unix/fcitx5.zip \
  --version 0.1.0 --arch amd64 --package marinamoji-fcitx5 --output-dir dist
sudo apt install ./dist/marinamoji_*.deb ./dist/marinamoji-fcitx5_*.deb
```

## Still out of scope

- Floating toolbar / Symbols Palette / Shortcuts viewer / Character Composer (IBus chrome)
- Fcitx4

## KDE chrome

No floating toolbar. KDE uses Fcitx **Kimpanel** + a flat macOS-style `StatusArea` (mode, traditional kanji, odoriji, live conversion, privacy, reconversion, preferences / dictionary / add word / about). See [FCITX5_COMMANDS.md](FCITX5_COMMANDS.md).
