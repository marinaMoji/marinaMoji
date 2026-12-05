# Fedora packaging (COPR → official)

**Status:** CI builds the RPMs from this spec and install-tests them in a
container; they have not been tried on a desktop. No COPR project yet.  
**Not** in the official Fedora repositories yet.

This directory mirrors the three-package split used by Debian apt / Arch:

| RPM | Role |
| --- | --- |
| `marinamoji-common` | Server, tools, OpenCC tables, icons, Emacs helper |
| `marinamoji` | IBus engine (Depends on `marinamoji-common`) |
| `marinamoji-fcitx5` | Fcitx5 addon under `%{_libdir}/fcitx5/` (Depends on `marinamoji-common`) |

Spec: [`marinamoji.spec`](marinamoji.spec). Shared helpers: [`../linux/place_fcitx5_addon.sh`](../linux/place_fcitx5_addon.sh) (`--style fedora`), [`../linux/install_desktop_metadata.sh`](../linux/install_desktop_metadata.sh).

Offline / archive lessons from Debian: [`../debian/`](../debian/), especially [`../debian/DFSG.md`](../debian/DFSG.md). Official Fedora review will need a similar no-network Bazel story; **COPR builds may use network Bazel for now** (same as Arch PKGBUILDs and GitHub Actions).

---

## Human prerequisites (one-time)

1. **Fedora Account System (FAS)**  
   Create an account at <https://accounts.fedoraproject.org/> if you do not have one. COPR and Package Review both use FAS.

2. **COPR project**  
   Log in at <https://copr.fedorainfracloud.org/> with FAS, then create a project (suggested name: `marinamoji`).

   In the project settings, **enable internet access during builds**: Bazel and
   its modules are downloaded while building.

   Recommended chroots:

   - `fedora-rawhide-x86_64`
   - `fedora-rawhide-aarch64`
   - current stable Fedora `x86_64` and `aarch64` (the `fedora-<release>-*` chroots)

   If the UI offers **fedora-review** for the project, enable it so each build runs the review tool.

3. **Upstream maintainer**  
   You are the marinaMoji upstream maintainer — say so when filing a Package Review later (helps sponsorship).

Do **not** open a Bugzilla Package Review ticket until a Rawhide SRPM builds cleanly and `fedora-review` is mostly green.

---

## Local SRPM / mock notes

On a Fedora host (or toolbox):

```bash
sudo dnf install rpm-build rpmdevtools bazelisk clang lld gcc-c++ git-core python3 unzip zip \
  pkgconf gettext desktop-file-utils \
  qt6-qtbase-devel ibus-devel fcitx5-devel gtk3-devel librsvg2-devel opencc-devel

# From a release tarball matching Version: in the spec:
spectool -g -R packaging/fedora/marinamoji.spec   # if Source0 is fetchable
# Or: place marinaMoji-<ver>.tar.gz in ~/rpmbuild/SOURCES/

rpmbuild -ba packaging/fedora/marinamoji.spec
```

Bazel will download modules during `%build` on this interim path. Expect a long first build and network access in the buildroot (COPR allows this; Fedora builders for official packages will not).

Install from local RPMs:

```bash
sudo dnf install ./marinamoji-common-*.rpm ./marinamoji-*.rpm
# and/or
sudo dnf install ./marinamoji-common-*.rpm ./marinamoji-fcitx5-*.rpm
```

After IBus install: `ibus write-cache` and restart IBus / re-login.  
After Fcitx5 install: restart Fcitx5 and enable marinaMoji in `fcitx5-configtool` (Kimpanel UI on KDE).

---

## COPR upload

Upload the SRPM (or point COPR at this GitHub repo + `packaging/fedora/marinamoji.spec`). Prefer Rawhide + current stable, both arches.

Packit (see [`.packit.yaml`](../../.packit.yaml) at the repo root) can drive COPR from PRs once:

1. the Packit GitHub App is installed on the marinaMoji org,
2. FAS is linked in Packit, and
3. you set `owner: <your-FAS-username>` and `project: marinamoji` in `.packit.yaml`.

Until `owner`/`project` are set, Packit may still smoke-build in its default COPR namespace.

---

## Later: Fedora Package Review blockers

Clear these before filing review:

| Item | Notes |
| --- | --- |
| Offline Bazel | Port Debian vendor / system-lib approach; no network in `%build` |
| Bundled libraries | Declare `Provides: bundled(...)` where needed (see Fedora `fcitx5-mozc`) |
| SPDX `License:` | Already started in the spec; verify against `LICENSE` + credits |
| AppStream | Metainfo ships via `install_desktop_metadata.sh` / fcitx5 zip |
| Naming | Must not conflict with `mozc` / `ibus-mozc` / `fcitx5-mozc` Provides |
| `fedora-review` | Mostly clean on Rawhide x86_64 (and aarch64) |

Then: Bugzilla review form → sponsorship → dist-git → Bodhi. EPEL only after Fedora exists.

---

## Related

- Third-party `.deb` / apt: [`../linux/README.md`](../linux/README.md)
- Arch PKGBUILDs: [`../arch/`](../arch/)
- Debian archive readiness: [`../debian/README.md`](../debian/README.md)
