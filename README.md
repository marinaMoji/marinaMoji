<img src="src/unix/ibus/toolbar_icons/logo_long_light.svg" title="" alt="" width="303">

A Japanese IME for historical and pre-modern Japanese text.

[Marina Pandolfino](https://www.crcao.fr/membre/marina-pandolfino/) (EPHE) | [Daniel Patrick Morgan](https://www.crcao.fr/membre/daniel-patrick-morgan/) (CNRS)

marinaMoji is a fork of [Mozc](https://github.com/google/mozc), tuned for scholarly workflows with kyūjitai/shinjitai conversion, historical kana, kaeriten, macron vowels, and encrypted cross-device sync.

===================================

## CI

[![Linux CI](https://github.com/marinaMoji/marinaMoji/actions/workflows/linux.yaml/badge.svg)](https://github.com/marinaMoji/marinaMoji/actions/workflows/linux.yaml)
[![macOS CI](https://github.com/marinaMoji/marinaMoji/actions/workflows/macos.yaml/badge.svg)](https://github.com/marinaMoji/marinaMoji/actions/workflows/macos.yaml)
[![Windows CI](https://github.com/marinaMoji/marinaMoji/actions/workflows/windows.yaml/badge.svg)](https://github.com/marinaMoji/marinaMoji/actions/workflows/windows.yaml)

## Features

marinaMoji provides the following features for scholarly Japanese text input:

1. **Kyūjitai/Shinjitai conversion:** Automatic conversion between modern and traditional characters via OpenCC (! currently improving conversion tables !).
2. **Historical kana input:** Direct input of historical kana forms (ゐ, ゑ, and historical distinctions)
3. **Full katakana mode:** convert katakana into kanji, as in hiragana mode; quickly switch between the two with `shift_R`.
4. **Historical marks palette:** Set default repetition mark (々, 〻, 〱, ゝ, ヽ, ヾ, ゞ, ヶ, etc.) via input palette (`ctrl+shift+2`) and insert via `ctrl+shift+1`. 
5. **Kaeriten input:** directly type ㆑㆒㆓, etc., via `;r`, `;1`, `;2`, etc., to produce superscript unicode kaeriten. These can be retained or systematically replaced with the desired code in XML, LaTeX, etc. Our [plugin](https://github.com/marinaMoji/plugin) for LibreOffice and OnlyOffice handles page-setting for your word processor (testing).  
6. **Floating toolbar** - Visual mode indicator showing current input mode, shin/kyu,  with quick access to historical marks
7. **Macron vowels** - Input of macron vowels (ā, ē, ī, ō, ū) for scholarly transliteration in ASCII mode
8. **Quick dictionary injection:** type `ctrl+shift+0` in compose mode (or `ctrl+shift+9` on Windows; or click the toolbar's Add Word button) to open the user-dictionary entry pre-filled with the phrase you just typed and its pronunciation.
9. **Encrypted cross-device sync:** sync your user dictionary and learning history via one encrypted file in a folder you choose (Nextcloud, Syncthing, iCloud Drive, etc.). Opt-in; see [How sync works](docs/HOW_SYNC_WORKS.md).

## Support

- Bugs and reproducible issues: [Issues](https://github.com/marinaMoji/marinaMoji/issues)
- Questions, ideas, and discussion: [Discussions](https://github.com/marinaMoji/marinaMoji/discussions)
- Vocabulary policy: [VOCABULARY_POLICY.md](VOCABULARY_POLICY.md)

## Synchronisation

marinaMoji stores sync configuration in a local sidecar file (`sync.conf`), not in the main IME database. You pick a path for a single encrypted bundle (e.g. `marinamoji_sync.mmz.enc`) inside a cloud-synced folder and share a **sync key** between devices.

- **User guide:** [docs/HOW_SYNC_WORKS.md](docs/HOW_SYNC_WORKS.md) — enable sync, generate/copy key, Sync now, auto-sync intervals.
- **Developer reference:** [docs/SYNC_PLAN.md](docs/SYNC_PLAN.md) — bundle format, merge rules, IPC commands.
- **Manual QA checklist:** [docs/SYNC_MANUAL_QA.md](docs/SYNC_MANUAL_QA.md) — two-device verification steps.

Sync uses [libsodium](https://github.com/jedisct1/libsodium) and [miniz](https://github.com/richgel999/miniz); see Acknowledgements in the About dialog.

## Planned features

1. Toggle historical kana orthography
2. Integrate Jim Breen dictionaries
3. Build additional dictionary modules
4. Character composer

For policies on vocabulary and conversion results, see
[Vocabulary Policy](VOCABULARY_POLICY.md).

## Installation

Prebuilt installers for macOS and Windows are attached to each
[release](https://github.com/marinaMoji/marinaMoji/releases/latest); for Linux,
see [below](#linux). All
release assets can be verified as described in [SECURITY.md](SECURITY.md).

### macOS

Download the `.pkg` for your machine — `arm64` (Apple silicon), `intel64`,
or `universal` (both, larger download) — and run it. The Intel package is
**experimental**: it is built and published with every release, but there is no
Intel Mac to test it on, so it has never been installed. Apple silicon is the
supported Mac platform. The packages are
signed and notarized, so Gatekeeper accepts them without warnings. Log out
and back in, then add marinaMoji in
System Settings → Keyboard → Input Sources.

In **Preferences → Misc**, marinaMoji can check GitHub Releases for you:

- **Automatically check for updates (once a day)** is on by default. When you
  switch to marinaMoji (or open Preferences), it looks for a newer notarized
  `.pkg`, then offers **Download & Install…** (opens the macOS Installer; you
  still approve with your password).
- **Check for updates…** runs the same check immediately.
- By default only final (non-rc) releases are offered; enable **Include
  unstable (rc) releases…** to consider `-rc` / prerelease tags.

### Windows

There are two ways to install marinaMoji on Windows; both use the same signed
installer for your machine (`x64` or `arm64`).

- **Microsoft Store:** the
  [Store listing](https://apps.microsoft.com/detail/xpdm29n64d0t42) installs the
  signed `.msi`. The Store submission is updated by hand, so it can trail the
  latest release.
- **Direct download:** the signed `.msi` for every release is on the
  [Releases page](https://github.com/marinaMoji/marinaMoji/releases). Use this if
  the Store is unavailable (managed or institutional computers can disable it) or
  you want the newest version. The installer is Authenticode-signed (from
  v0.0.7; earlier releases are unsigned); Windows shows the publisher as "Open
  Source Developer Daniel Patrick Morgan". SmartScreen may still warn while the
  certificate builds reputation — choose "More info" → "Run anyway".

The signed installers are also mirrored at stable, direct URLs
(`https://marinamoji.github.io/downloads/windows/<tag>/`); the Store listing
installs from there.

**Updates:** the Store does not update MSI-based apps, so every Windows install,
from the Store or direct, updates itself. In **Settings → Misc**, use **Check for
updates…** the same way as on macOS (stable-only by default; optional
unstable/rc channel). Whether a Store install and a direct install upgrade one
another has not been tested yet.

### Linux

Fedora, Arch, IBus and Fcitx 5 setup, troubleshooting and uninstalling:
[Linux installation guide](docs/LINUX_INSTALL.md).

**Register the apt repository and install (Debian/Ubuntu, amd64 or arm64)**

Two channels are published: **stable** (final releases only, recommended) and
**unstable** (every release, including rc tags). Indexes are GPG-signed; see
[SECURITY.md](SECURITY.md).

```bash
# 1. Install the archive signing key
curl -fsSL https://marinamoji.github.io/marinaMoji/marinaMoji-release-public-key.asc \
  | sudo gpg --dearmor --yes -o /usr/share/keyrings/marinamoji-archive-keyring.gpg

# 2. Register the repository
echo "deb [signed-by=/usr/share/keyrings/marinamoji-archive-keyring.gpg] https://marinamoji.github.io/marinaMoji stable main" \
  | sudo tee /etc/apt/sources.list.d/marinamoji.list
# (use "unstable" instead of "stable" to also receive release candidates)

# 3. Install
sudo apt update
sudo apt install marinamoji
ibus restart   # or log out and back in
```

Then add "marinaMoji" in your desktop's input-source settings (or with
`ibus-setup`). Packaging details:
[packaging/linux/README.md](packaging/linux/README.md).

**Fcitx5** (releases after v0.0.21): after registering the repository, install
the addon, restart Fcitx5, then add "marinaMoji" in `fcitx5-configtool`. This
also installs `marinamoji-common` (the conversion server and tools); IBus and
the `marinamoji` package are not needed.

```bash
sudo apt install marinamoji-fcitx5
killall fcitx5; fcitx5 -d   # or log out and back in
```

**Fedora, Arch and other distributions:** build from source, as described in the
[Linux installation guide](docs/LINUX_INSTALL.md#install). There is no COPR or
AUR repository yet.

On Linux, install from the apt repository or from source only. The package files
and `.zip` archives on the release page are not meant to be installed by hand.

## Build and Install

For release builds and installation steps, use the platform guides:

- Linux day-to-day build and install: [Compiling marinaMoji on Ubuntu](docs/compiling_instructions_for_marina.md)
- Linux Bazel reference: [How to build marinaMoji for Linux](docs/build_marinamoji_for_linux.md)
- macOS build and porting: [macOS port plan](docs/MACOS_PORT_PLAN.md)
- macOS Bazel reference: [How to build marinaMoji on macOS](docs/build_marinamoji_on_macos.md)
- Android reference build: [How to build marinaMoji for Android](docs/build_marinamoji_for_android.md)
- Windows reference build: [How to build marinaMoji on Windows](docs/build_marinamoji_on_windows.md)
- Docker and legacy notes: [How to build marinaMoji in Docker](docs/build_marinamoji_in_docker.md)
- Branding and install paths: [Install branding and paths](docs/MARINAMOJI.md)

License
-------

All Mozc code written by Google is released under
[The BSD 3-Clause License](http://opensource.org/licenses/BSD-3-Clause).
For third party code under [src/third_party](src/third_party) directory,
see each sub directory to find the copyright notice.  Note also that
outside [src/third_party](src/third_party) following directories contain
third party code.

### [src/data/dictionary_oss/](src/data/dictionary_oss)

Mixed.
See [src/data/dictionary_oss/README.txt](src/data/dictionary_oss/README.txt)

### [src/data/test/dictionary/](src/data/test/dictionary)

The same as [src/data/dictionary_oss/](src/data/dictionary_oss).
See [src/data/dictionary_oss/README.txt](src/data/dictionary_oss/README.txt)

### [src/data/test/stress_test/](src/data/test/stress_test)

Public Domain.  See the comment in
[src/data/test/stress_test/sentences.txt](src/data/test/stress_test/sentences.txt)

### Artwork

The marinaMoji logos, icons and illustrations are Copyright 2024-2026 Marina
Pandolfino and Daniel Patrick Morgan, licensed under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Icons inherited from
Mozc keep Mozc's licence. The file list is in
[packaging/debian/copyright](packaging/debian/copyright).

### JMdict and JMnedict

The optional "experimental vocabulary", "additional words from JMdict" and
"historical names and book titles" dictionaries
([dictionary_experimental.tsv](src/data/dictionary_oss/dictionary_experimental.tsv),
[dictionary_jmdict_words.tsv](src/data/dictionary_oss/dictionary_jmdict_words.tsv),
[dictionary_jmnedict_historical.tsv](src/data/dictionary_oss/dictionary_jmnedict_historical.tsv))
include words and readings derived from
[JMdict](https://www.edrdg.org/wiki/index.php/JMdict-EDICT_Dictionary_Project)
and [JMnedict](https://www.edrdg.org/enamdict/enamdict_doc.html), the property
of James William Breen and the Electronic Dictionary Research and Development
Group, used in conformance with the Group's
[licence](https://www.edrdg.org/edrdg/licence.html) (CC BY-SA 4.0).

### Web NDL Authorities

The "historical names" dictionary also includes names and readings from
[Web NDL Authorities](https://id.ndl.go.jp/auth/ndla/) (National Diet Library,
国立国会図書館), reused with attribution under their
[terms](https://id.ndl.go.jp/information/use_en/).

### Japanese Wikipedia

The "historical names" dictionary also includes titles and readings of old books
and calendar systems, and the experimental dictionary includes era names,
emperors and court titles, from [Japanese Wikipedia](https://ja.wikipedia.org/),
written by its contributors and licensed under
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).

### [src/kage/](src/kage)

GPL-3.0-or-later. A C++ port of the KAGE glyph engine; the character composer
links it to draw a structure with no Unicode character as one glyph. A program
that links it is distributed under the GPL, which here means `mozc_tool`,
`mozc_renderer` (the candidate window) and the standalone character composer.
The conversion server and the IBus engine do not link it.
See [src/kage/README.md](src/kage/README.md).

### [src/data/character_composer/](src/data/character_composer) and [src/data/kage/](src/data/kage)

Data read by the character composer at run time, never linked: the IDS tables
(GPL-2.0-or-later, from CHISE) and GlyphWiki's stroke data (a free licence, no
attribution required). See the README in each directory.

## Notes

- Release verification instructions are available in [SECURITY.md](SECURITY.md).
