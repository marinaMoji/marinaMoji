# Linux packaging

## Distro packaging tracks

| Track | Location | Role |
| --- | --- | --- |
| Third-party `.deb` + apt | this directory | GitHub Releases / Pages (amd64 + arm64) |
| Arch | [`../arch/`](../arch/) | PKGBUILDs (source + `-bin`) |
| Fedora | [`../fedora/`](../fedora/) | CI-built RPMs; COPR → official Fedora later |
| Debian archive | [`../debian/`](../debian/) | Offline source package / NEW readiness |

## `.deb` packages

Three packages ship from two Bazel zips:

| Package | Bazel target | Zip | Contents |
| --- | --- | --- | --- |
| `marinamoji-common` | `//unix:package` | `mozc.zip` | Server, tools, OpenCC tables, icons, Emacs helper (no IBus) |
| `marinamoji` | `//unix:package` | `mozc.zip` | IBus engine and component file (Depends on `marinamoji-common` + `ibus`) |
| `marinamoji-fcitx5` | `//unix:fcitx5_package` | `fcitx5.zip` | Fcitx5 addon + floating GTK toolbar (Depends on `marinamoji-common` + `fcitx5`; shlibs include GTK3/librsvg) |

`build_deb.sh --package marinamoji-common|marinamoji|marinamoji-fcitx5` wraps
them. The release workflow builds all three for amd64 and arm64.

Up to 0.0.21 `marinamoji` held the common files too, so `marinamoji-common`
declares `Breaks`/`Replaces` on `marinamoji (<< 0.0.22~)`. `apt upgrade` and
`apt full-upgrade` install the new package; plain `apt-get upgrade` holds
`marinamoji` back because it never adds packages.
GitHub tags and the About dialog keep SemVer prereleases (`0.0.19-rc3`). The
`.deb` **Version** uses Debian’s tilde form (`0.0.19~rc3`) via
`debian_version.sh`, so apt treats the final `0.0.19` as newer than its
release candidates. Plain `-rcN` in the package Version would sort *after* the
final and block upgrades for unstable-channel testers.

### Installing a locally built `.deb`

For testing only: users install from the apt repository or from source.

`dpkg -i` never fetches dependencies; it only unpacks and then fails
configuration if something is missing. Use apt, which resolves them:

```bash
# IBus:
sudo apt install ./marinamoji-common_*.deb ./marinamoji_*.deb
# Fcitx5:
sudo apt install ./marinamoji-common_*.deb ./marinamoji-fcitx5_*.deb
```

(If `dpkg -i` was already run and left the package unconfigured,
`sudo apt -f install` finishes the job.) Installing from the apt repository
below resolves dependencies the same way.

### Desktop metadata

`data/` holds the files that make the package presentable to GNOME Software /
Ubuntu App Center / KDE Discover and to application menus.
`install_desktop_metadata.sh --root <tree> --version <v>` stages them into an
install tree; `build_deb.sh` (for `marinamoji`) and the Arch PKGBUILDs
(`packaging/arch/marinamoji{,-bin}`) call it, so every IBus Linux package
presents itself identically. The Fcitx5 packages do not ship desktop entries.

| Source | Installed as |
| --- | --- |
| `io.github.marinamoji.marinaMoji.desktop` | `/usr/share/applications/` (settings) |
| `io.github.marinamoji.marinaMoji.Dictionary.desktop` | `/usr/share/applications/` (dictionary tool) |
| `io.github.marinamoji.marinaMoji.metainfo.xml.in` | `/usr/share/metainfo/…metainfo.xml` (`@VERSION@` / `@DATE@` substituted) |
| `copyright` | `/usr/share/doc/marinamoji/copyright` (`.deb` only; Arch uses `/usr/share/licenses`) |
| `usr/share/icons/marinamoji/mozc.{png,svg}` from the zip | `/usr/share/icons/hicolor/{128x128,scalable}/apps/io.github.marinamoji.marinaMoji.{png,svg}` |

The AppStream metainfo is what supplies the publisher name, licence, summary,
description and release date in software centres; the hicolor copies are what
make the icon resolve (an `Icon=` name is looked up in icon *themes*, and
`/usr/share/icons/marinamoji` is not one). When the build host has
`desktop-file-validate` or `appstreamcli`, the script validates the files.

Keep `<release>` and the `.desktop` `Exec=` paths in step with any change to
the install layout in `src/unix/build_package.py`.

`marinamoji-bin` repacks the release zip, which contains only the install
tree, so it fetches `install_desktop_metadata.sh` and `data/*` from the release
tag over raw.githubusercontent. Those four extra `source=()` entries need real
`sha256sums` before an AUR upload (`makepkg -g`), like the rest.

The metainfo has no `<screenshots>` yet — software centres rank and display
entries much better with them, but they must be served from stable URLs (the
gh-pages site). Tracked as a GitHub issue under the
[`debian packaging`](https://github.com/marinaMoji/marinaMoji/issues?q=is%3Aissue+label%3A%22debian+packaging%22)
label (and on the Docs Wiki Deployment list).

### Maintainer scripts

`data/postinst` and `data/postrm` run `ibus write-cache` when `ibus` is
available (install/upgrade and remove/purge). They never call `ibus restart`
and never fail the package if IBus is missing or the cache refresh fails.
Users may still need `ibus restart` or a re-login before the engine appears
in the input-source list.

`data/postinst-fcitx5` / `postrm-fcitx5` only print a reminder to restart
Fcitx5; they never restart it from the maintainer scripts.

## Install smoke checklist (packaging)

Packaging-only checks after building or downloading a `.deb`. For IME
behaviour, use the project’s WP7 testing checklist.

1. Install with `sudo apt install ./marinamoji-common_*.deb ./marinamoji_*.deb`
   (or from the apt repo).
   apt should pull in `wl-clipboard` (Wayland selection via `wl-paste`).
2. Confirm `/usr/share/ibus/component/marinamoji.xml` exists.
3. If marinaMoji is missing from input sources, run `ibus write-cache` and
   `ibus restart` (or re-login), then add **marinaMoji** in Settings.
4. Type in a text field and confirm conversion works.
5. (Optional) `sudo apt install ./marinamoji-common_*.deb
   ./marinamoji-fcitx5_*.deb`, fully restart
   Fcitx5 (`killall fcitx5; fcitx5 -d`), enable marinaMoji in
   `fcitx5-configtool`, and confirm the floating toolbar appears in a
   focused text field.
6. Install a newer `.deb` over the old one (upgrade path).
7. `sudo apt remove marinamoji-fcitx5 marinamoji` — engines gone after cache
   refresh; user config under `~/.config/marinamoji/` should remain.
8. Reinstall, then `sudo apt purge …` — same as remove for these packages
   (no purge-specific config deletion).

## Known gaps

This packaging path is a **binary `.deb`** repack of `mozc.zip`, plus a
signed third-party apt repo on GitHub Pages. It is **not** an official
Debian/Ubuntu archive source package.

- Build uses Bazel and needs network access for modules and some archives.
- **IBus** is the main package (`marinamoji`); **Fcitx5** is a separate
  package (`marinamoji-fcitx5`, Suggests from `marinamoji`). The `.so` is
  relocated to the multiarch Fcitx dir by
  [`place_fcitx5_addon.sh`](place_fcitx5_addon.sh). Dev notes:
  [`docs/FCITX5_SPIKE.md`](../../docs/FCITX5_SPIKE.md).
- Maintainer scripts refresh the IBus component cache only (Fcitx5 scripts
  only remind the user to restart).
- Archive readiness lives in [`../debian/`](../debian/) (source package,
  offline vendor mode, QA smoke, `+ds1` / `orig-vendor` layout — see
  [`../debian/DFSG.md`](../debian/DFSG.md)). Optional follow-ups:
  AppStream screenshots (#58), sponsorship (#61).
  Parent: [#161](https://github.com/marinaMoji/marinaMoji/issues/161).

## Product version (About / update checks)

`src/marina_product_version.txt` holds the GitHub-facing version string
(e.g. `0.0.18-rc7`, no leading `v`). You do **not** need to bump this file
for a tagged release: `.github/workflows/release.yaml` overwrites it from the
`v*` tag on every macOS / Windows / Linux job before `bazel build`, then runs
`src/build_tools/verify_product_version.sh` so the generated
`product_version_def.h` (and `mozc_tool` on Linux/Windows) must contain that
same string. If the overwrite is skipped or the build still embeds a stale
value, the job fails instead of shipping a wrong About dialog.

Local / non-tag builds still use whatever is in the tree (useful for
day-to-day development). The Mozc four-part engine version in `version.bzl`
stays separate (IPC / installer PE metadata).

## Release gates

A release is published only if, on the files being published, `lintian` reports
no errors or warnings and
[`install_test_deb.sh`](install_test_deb.sh) passes on Ubuntu 24.04 and Debian
trixie (amd64 and arm64), and the Fedora and Arch builds and install tests pass.
The same systems must also pass
[`upgrade_test_deb.sh`](upgrade_test_deb.sh): upgrading from 0.0.21 works, and a
user-dictionary word and a changed setting survive.
Unit tests run in `linux.yaml` and do not block publishing. Neither does
[`activation_test_deb.sh`](activation_test_deb.sh), which `linux.yaml` runs on
the same systems: it types Japanese through IBus and through Fcitx5.

## Fedora and Arch packages

[`distro.yaml`](../../.github/workflows/distro.yaml) builds them from source and
install-tests them in a clean container: on packaging or Linux code changes,
weekly, and for every release tag, which attaches them to the GitHub release.
No Fedora or Arch repository is published yet.

The same scripts run in any throwaway container, given a `git archive` tarball
with the prefix `marinaMoji-<version>/`:
[`../fedora/build_rpm.sh`](../fedora/build_rpm.sh),
[`../arch/build_pkg.sh`](../arch/build_pkg.sh) and
[`install_test_distro.sh`](install_test_distro.sh).

Before tagging a release, set its version in the spec and PKGBUILDs and commit:

```bash
packaging/linux/bump_version.py 0.0.22-rc1
```

Once the GitHub release is published, record the checksums and commit again:

```bash
packaging/linux/bump_version.py 0.0.22-rc1 --checksums
```

## Apt repository

`build_apt_repo.sh` builds a signed `dists/` + `pool/` tree from one or more
`.deb` files. On each `v*` tag, `.github/workflows/release.yaml` collects every
`.deb` attached to GitHub Releases, rebuilds the repository, signs the indexes
with the CI GPG subkey, and deploys the tree to the `gh-pages` branch (GitHub
Pages).

Two suites are published from one shared pool, each with its own signed
`Release` / `InRelease` / `Release.gpg`:

- **`stable`** — final releases only. A package whose Version ends in `-rcN` or
  `~rcN` is excluded.
- **`unstable`** — everything, including release candidates.

On each rebuild, `.deb` assets still tagged with SemVer `-rcN` in their
control Version are rewritten to `~rcN` in the published pool. If a final
`X.Y.Z` shares the pool with those historical hyphen-form RCs, it is
published as `X.Y.Z+1` so machines that already installed `X.Y.Z-rcN` can
`apt upgrade` onto the final (hyphen-rc sorts newer than a plain final). New
builds from `build_deb.sh` already emit `~rcN` and need no bump.

Consequences of that migration:

- A machine that installed a hyphen-form RC (`0.0.19-rc1`) will not be offered
  later tilde-form RCs through apt: `0.0.19~rc3` sorts *older* than the
  installed `0.0.19-rc1`. It moves forward only when the final is published.
- While any hyphen-form RC of `X.Y.Z` is still attached to a GitHub release,
  the final is always published as `X.Y.Z+1`. Someone who installed the plain
  `X.Y.Z` from apt before this change gets a no-op upgrade to the same
  contents.

Both are built in a single run (the `gh-pages` deploy uses `force_orphan`, so
they must be), and the build fails if a suite would be empty.

### One-time GitHub setup

1. **Pages:** Settings → Pages → Build and deployment → Source: **Deploy from a
   branch** → Branch: `gh-pages` / `/ (root)`. Without this, `publish_apt` can
   push a complete `gh-pages` tree while
   `https://marinamoji.github.io/marinaMoji` still returns **404** (“Site not
   found”). The release workflow now fails the apt job if Pages is not enabled.
2. **Repository secrets** (already named this way in the marinaMoji repo):
   - `APT_GPG_PRIVATE_KEY` — ASCII-armored private key material for the
     **CI signing subkey**
     (`A1DF B08F D78B 8A8F 941E  AD5F E4A4 FB8B 462A 09F5`). Export only that
     subkey (plus the stub of the primary) for Actions; keep the primary and
     maintainer subkey offline. See [SECURITY.md](../../SECURITY.md).
     Base64-wrapped key material is also accepted.
   - `APT_GPG_PASSPHRASE` — passphrase for that private key (omit or leave
     empty if the key is unprotected).

The public key already lives in-repo as
[`marinaMoji-release-public-key.asc`](../../marinaMoji-release-public-key.asc)
and is copied into the published apt root.

### Local dry-run (unsigned)

```bash
bash packaging/linux/build_apt_repo.sh \
  --deb-dir /path/to/debs \
  --output-dir /tmp/marinamoji-apt \
  --public-key marinaMoji-release-public-key.asc
```

Add `--gpg-key-id A1DFB08FD78B8A8F941EAD5FE4A4FB8B462A09F5` after importing the
private key into your GnuPG home to produce `InRelease` / `Release.gpg`. Repeat
`--suite` to choose suites (default: `unstable` and `stable`).
