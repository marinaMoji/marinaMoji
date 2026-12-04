# Fcitx5 spike (build + install smoke)

**Status:** succeeded — builds, installs, and loads under Fcitx5 in Ubuntu Docker. No interactive typing test yet.

## Goals

1. Compile `fcitx5-marinamoji.so` against the marinaMoji engine tree.
2. Install the addon + `mozc_server` and prove Fcitx5 loads `marinamoji` (and starts the server).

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

Inside Linux, from `src/` (after deps are installed):

```bash
export CC=clang CXX=clang++
bazelisk build -c opt --copt=-fPIC --config=oss_linux \
  //unix/fcitx5:fcitx5-marinamoji.so //server:mozc_server
```

Install helpers (run from repo root after a successful build, or with smoke artifacts present):

```bash
bash scripts/install_fcitx5_bazel.sh          # .so + addon/IM conf
bash scripts/install_marinamoji_server_bazel.sh
```

## What the smoke test proves

On Ubuntu 24.04 (arm64 in Docker):

- Addon installed to **multiarch** libdir, e.g.  
  `/usr/lib/aarch64-linux-gnu/fcitx5/fcitx5-marinamoji.so`  
  (plain `/usr/lib/fcitx5/` is **not** enough on Debian/Ubuntu).
- Metadata:  
  `/usr/share/fcitx5/addon/marinamoji.conf`  
  `/usr/share/fcitx5/inputmethod/marinamoji.conf`
- Server: `/usr/lib/marinamoji/mozc_server`
- Fcitx5 log contains `Loaded addon marinamoji`
- `mozc_server` is running (client launched it over IPC)

## Lessons learned (important)

| Issue | Fix |
|------|-----|
| `Could not locate library fcitx5-marinamoji.so` | Install under `$(pkg-config --variable=libdir Fcitx5Core)/fcitx5/` |
| `Do not execute Mozc server as high authority` | Run Fcitx5 / smoke as a **non-root** user (`mozc_server` refuses root) |
| D-Bus / Wayland noise in Docker | `dbus-run-session` + `fcitx5 --disable=wayland` + Xvfb |
| Bazel `bazel-bin` vanishes with the container | Smoke copies artifacts to `packaging/linux/.fcitx5-smoke-artifacts/` and uses a persistent `--output_base` |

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

Verified: Fcitx5 **5.1.7** on Ubuntu 24.04.

## Branding renames

| Stock Mozc / fcitx fork | marinaMoji |
|-------------------------|------------|
| `fcitx5-mozc.so` | `fcitx5-marinamoji.so` |
| Addon id `mozc` | `marinamoji` |
| Display name `Mozc` | `marinaMoji` |
| gettext domain `fcitx5-mozc` | `fcitx5-marinamoji` |
| `mozc-addon.conf` / `mozc.conf` | `marinamoji-addon.conf` / `marinamoji.conf` |

Icons still use stock `fcitx_mozc*` placeholders.

## API / compatibility fixes (build)

1. **Manyōshū mode** — added to `kPropCompositionModes` (`NUM_OF_COMPOSITIONS == 7`).
2. **`CandidateWord::setComment`** — missing on Fcitx 5.1.x; comments folded into candidate text.

Sources: [`src/unix/fcitx5/`](../src/unix/fcitx5/), `@fcitx5` in [`src/MODULE.bazel`](../src/MODULE.bazel).

## Still out of scope

- Interactive typing / conversion QA in a real desktop session
- IBus marina toolbar / shin–kyū UI / odoriji / number-row shortcuts on Fcitx
- Debian package / `//unix:package` integration
- Fcitx4

## Commands (follow-up)

Number-row chords + status-menu marina actions are wired; see
[FCITX5_COMMANDS.md](FCITX5_COMMANDS.md). Toolbar / Symbols Palette chrome is still out of scope.

## Suggested next step

On a real Linux Fcitx5 desktop:

1. Reinstall the rebuilt `fcitx5-marinamoji.so`.
2. Confirm Ctrl+Shift+3 (shin/kyū), Ctrl+Shift+4 (Manyōshū), Ctrl+Shift+1 (odoriji).
3. Optionally design Fcitx-native chrome for toolbar/palette later.
