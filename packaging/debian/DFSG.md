# DFSG / orig-tarball layout (#52 / #53)

How marinaMoji becomes a Debian source package that builds offline. Not yet
uploaded; see "Open before an upload". None of this affects the third-party
`.deb` in `packaging/linux/`.

## Version naming

| Meaning | Example |
| --- | --- |
| Product / GitHub tag | `0.0.21` / `v0.0.21` |
| Repacked upstream (`Files-Excluded`) | `0.0.21+ds1` |
| Binary package | `0.0.21+ds1-1` |

Release candidates use a tilde (`0.0.21~rc11`). `+ds1` means "Debian source
repack 1" (unused Windows trees removed), following Debian mozc.

## Two upstream components

| File | Unpacks as | Contents |
| --- | --- | --- |
| `marinamoji_${V}+ds1.orig.tar.xz` | source root | Upstream git tree after `Files-Excluded` |
| `marinamoji_${V}+ds1.orig-thirdparty.tar.xz` | `thirdparty/` | Material icons, Japanese usage dictionary, Japan Post postal codes |

The second holds what `src/MODULE.bazel` would otherwise download, with the
same URLs and checksums (`fetch_thirdparty.py`). It contains no libraries or
toolchains. The icons include upstream's PNG renderings next to their SVG
sources.

## Files-Excluded (main orig)

Recorded in `debian/copyright`: `src/win32/`, `src/renderer/win32/` and the
Windows `.rc` resource scripts. macOS sources, docs and Arch packaging stay.

`build_source_package.sh` makes the main orig with `git archive`, so only
committed files can end up in it. Options: `--output-dir DIR`,
`--ref GIT_REF` and `--with-dpkg-source`.

## How the build works

Upstream builds with Bazel 9 and downloads its dependencies. Debian's build
instead uses `bazel-bootstrap` (7.7) and `-dev` packages, the approach of
Debian's mozc package:

* each Bazel module is replaced by a stand-in in `third_party/`
  (`--override_module`);
* each downloaded repository points into `thirdparty/`
  (`--override_repository`);
* downloads are disabled (`--repository_disable_download`);
* dpkg-buildflags are passed through `--copt` and friends.

The code has to keep compiling against Debian's protobuf (3.21, while upstream
pins 34) and Abseil. Ported upstream changes can break this.

## Differences from the release `.deb`

* **Emacs.** Debian's `emacs-mozc` owns `mozc_emacs_helper` and
  `emacs-mozc/mozc.el`, so this package installs `marinamoji_emacs_helper` and
  `marinamoji/marinamoji.el` (`(require 'marinamoji)`), both in
  `marinamoji-common`. `debian/rules` renames
  them at install time; the source is unchanged. The Lisp symbols keep their
  `mozc-` names, so one Emacs session should load only one of the two clients.
* **Update checks** need no change: that code is only built into the Windows and
  macOS settings window.

## Open before an upload

* **Tests** are not run during the package build.
* **Finer package split:** `marinamoji-common` holds data, server, renderer and
  GUI together, unlike Debian mozc. The split into common, IBus and Fcitx5
  matches the upstream packages.
* **Sponsor and NEW** (#61).
