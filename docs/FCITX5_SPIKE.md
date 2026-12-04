# Fcitx5 build-only spike

**Status:** succeeded (compile + link only; no runtime install).

## Goal

Prove that marinaMoji can build a Fcitx5 addon shared library against the marina engine tree.

## What worked

From the marinaMoji repo root on macOS (Docker Desktop):

```bash
bash packaging/linux/docker_fcitx5_spike.sh
```

Inside Ubuntu 24.04 (`linux/arm64` on Apple Silicon), from `src/`:

```bash
export CC=clang CXX=clang++
bazelisk build -c opt --copt=-fPIC --config=oss_linux \
  //unix/fcitx5:fcitx5-marinamoji.so
```

Artifact:

- `bazel-bin/unix/fcitx5/fcitx5-marinamoji.so` (~5.7 MB)

## Docker / packages required

Image: `ubuntu:24.04`

Beyond the usual marina Linux build deps (`compiling_instructions_for_marina.md`), the spike needs:

| Package | Why |
|--------|-----|
| `libfcitx5core-dev` | `Fcitx5Core` headers / pkg-config |
| `libfcitx5utils-dev` | Fcitx utils headers |
| `fcitx5-modules-dev` | provides `Fcitx5Module.pc` |

Verified pkg-config on Ubuntu 24.04: Fcitx5 **5.1.7**.

## Branding renames (collision safety)

| Stock Mozc / fcitx fork | marinaMoji spike |
|-------------------------|------------------|
| `fcitx5-mozc.so` | `fcitx5-marinamoji.so` |
| Addon id `mozc` | `marinamoji` |
| Display name `Mozc` | `marinaMoji` |
| gettext domain `fcitx5-mozc` | `fcitx5-marinamoji` |
| `mozc-addon.conf` / `mozc.conf` | `marinamoji-addon.conf` / `marinamoji.conf` |
| `conf/mozc.conf` (runtime ini) | `conf/marinamoji.conf` |

Icons still use stock `fcitx_mozc*` names (placeholders only).

Server path remains marina’s existing `LINUX_MOZC_SERVER_DIR` (`/usr/lib/marinamoji`) via the shared client library — not exercised in this spike.

## API / compatibility fixes applied

1. **Manyōshū composition mode** — marina’s `commands.proto` has `MANYOSHU` / `NUM_OF_COMPOSITIONS = 7`. Added a matching entry to `kPropCompositionModes` so the Fcitx frontend’s `static_assert` passes.
2. **`CandidateWord::setComment`** — not present in Ubuntu 24.04 Fcitx5 5.1.x. Fold annotation comments into the candidate text label instead.

Sources live under [`src/unix/fcitx5/`](../src/unix/fcitx5/), imported from the `fcitx-marinamoji` fork of `fcitx/mozc` and wired via `@fcitx5` in [`src/MODULE.bazel`](../src/MODULE.bazel).

## Explicit non-goals (this spike)

- No install into `/usr`
- No selecting marinaMoji in Fcitx5 config
- No typing / conversion runtime test
- No IBus marina toolbar / shin–kyū UI / odoriji / number-row shortcuts
- Not added to `//unix:package` or Debian packaging
- Fcitx4 not touched

## Suggested next step

Install smoke test on a real Linux Fcitx5 session:

1. Install `fcitx5-marinamoji.so` + addon/IM conf under Fcitx5 paths
2. Point IPC at marina’s `mozc_server` under `/usr/lib/marinamoji`
3. Type a short conversion in a GTK/Qt app
4. Then port marina-specific UI/commands from `unix/ibus/`
