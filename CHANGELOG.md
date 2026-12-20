# Changelog

Notable marinaMoji-specific changes, kept by hand. This is not upstream
Mozc's release history (see [`docs/release_history.md`](docs/release_history.md)
for that) — it tracks work specific to this fork, most usefully the parts
that touch more than one file or aren't obvious from a commit subject line.

Format: newest entry first, grouped by date. Each entry should say what
changed and, where it isn't obvious, why.

## Unreleased (2026-12-20)

### Character composer: more Kangxi radicals among the common components

- **尢 屮 巛 彐 爻 爿 禸 癶 豸 鬯 now show in the Components tab by default.**
  They are Kangxi radicals but were listed only among the difficult
  components from zi.tools' table, which stay hidden unless View → Difficult
  components is checked (癶 was the reported case: missing under 5 strokes).
  They moved to the common rows, in radical order, at the stroke counts of
  `stroke_counts.tsv`: 尢 屮 巛 彐 3, 爻 爿 禸 4, 癶 5, 豸 7, 鬯 10. 禸 stays
  under 4 (Unihan) rather than its Kangxi count of 5.
- Common components take their first stroke from `IdsTable::LeadingStroke`
  rather than zi.tools' grouping, so 屮 爿 鬯 (乛) and 禸 (丨) were added to
  `kLeadingStrokeGroups` with the classes zi.tools gave them; without that,
  爿 and 鬯 would have vanished whenever a first-stroke button was on.

### Linux candidate window: kyūjitai that need a variation selector

- **The candidate list now shows the kyūjitai it commits.** In kyūjitai mode,
  65 characters map to the same code point plus an ideographic variation
  selector rather than to a code point of their own (遣 → 遣󠄁 U+9063 U+E0101,
  most of the 辶 family, 主 全 前 尊 要 …). The committed text was right, but
  the Qt candidate window showed the shinjitai form: Qt's HarfBuzz glyph
  callback ignores variation selectors (a TODO in `qharfbuzzng.cpp`, still
  open upstream), so no choice of font could fix it. Characters with a code
  point of their own (来 → 來) were never affected.
- **How:** `glyph_coverage` reads each installed font's `cmap` format 14
  table, picks a family that maps the candidate's sequences (the UI font's
  own families first), and `VariationGlyphIndexes()` returns the variant
  glyphs. The Qt renderer's delegate draws such candidates as a glyph run
  from that font, and falls back to normal text when the font lacks any
  character. Emoji selectors (U+FE0E, U+FE0F) are left alone. New
  `glyph_coverage_test.cc` for the table parser.

## Unreleased (2026-12-13)

### Character composer: 羊 finds 盖, and two kinds of 阝

- **羊 and its top forms are one component.** The IDS data writes 盖, 美, 義,
  養 … with 𦍌 (U+2634C), the 羊 top form, so "Find by components" with 羊
  皿 did not find 盖. 羊 𦍌 ⺶ ⺷ ⺸ 𦍋 are now one radical family
  (`radical_families.json`, `radical_forms.tsv` rebuilt with
  `build_ids_data.py`), so any of them finds what the others build.
- **こざとへん and おおざと are told apart.** The data writes 阝 for both (防
  ⿰阝方, 郡 ⿰君阝). The composer now reads it by position, from the `@`
  lines of `radical_forms.tsv`: on the left of ⿰ it is 阜, on the right of ⿰
  or ⿲ it is 邑 (anywhere else 阜). ⻖ or 阜 finds 防 and not 郡; ⻏ or 邑 finds
  郡 and not 防; 阝 typed on its own still finds both. The Components table
  shows ⻖ and ⻏ in the 3-stroke row instead of one 阝, with a tooltip naming
  each, and composing with them finds the character recorded with 阝 (⿰君⻏
  gives 郡, not 𨛦 ⿰君邑). New tests in `ids_table_test.cc`,
  `ids_table_real_data_test.cc` and `character_composer_dialog_test.cc`; the
  `.qm` catalogs were regenerated for the two new tooltips.

## Unreleased (2026-12-08)

### Character composer: inserting into Word

A drawing now goes to Word's cursor in footnotes, endnotes, headers and text
boxes too (before, it landed somewhere in the body text). If it cannot be
inserted at all, the composer says so instead of closing silently.

## Unreleased (2026-12-07)

### Character composer: easier to drive from the keyboard

The composer opens with the cursor in a blank IDS box, and Tab / Shift+Tab go
round three fields: IDS, Decompose a character, Find by components.

## Unreleased (2026-12-05)

### Optional dictionary: additional words from JMdict

About 114,400 words from JMdict (7 December 2026) that the stock dictionary
lacks: mostly nouns, with suru nouns, na-adjectives, adverbs, about 3,600 verbs
and 500 i-adjectives. **Off by default**; turn it on in Preferences under
Dictionaries. Words JMdict marks mainly as vulgar, derogatory or X-rated are left
out. How common most of its words are is judged from Japanese Wikipedia.
With it on, passing quality regression cases go from 524 to 535 of 683 (12 fixed,
1 broken), and the engine data grows by about 1.8 MB.

### Optional dictionary: historical names and book titles

About 7,000 entries the stock dictionary lacks: people from before 1868 (about
820 from JMnedict and 4,370 from the National Diet Library's authority data, the
latter limited to people with a Wikidata entry), about 1,700 titles of old books
and calendar systems from Japanese Wikipedia, 94 older works from JMnedict and 66
deities and legends. **Off by default**, with its own box under Dictionaries.

### Dictionary weight sliders

Each optional dictionary has a slider next to its checkbox, from "rarer" to
"more common", that raises or lowers how its words compete with the rest in both
segmentation and ranking. The middle position, the default, changes nothing. A
word that is in two enabled dictionaries goes by whichever ranks it higher.

### Credit for JMdict words in the experimental vocabulary

The optional experimental dictionary has included words and readings from JMdict
(EDRDG, CC BY-SA 4.0) since v0.0.10, but the credits only acknowledged JMdict for
the kanji conversion tables. The credits page and licence files now say so.

### Character composer: regional list letters on variants

Small letters under each variant show the regional character lists it is on:
C (mainland China), J (Japan), K (Korea), T (Taiwan), H (Hong Kong). The tooltip
names the lists. No letter means nothing is recorded, not that a region does not
use the character.

### Windows: no more "About" in the input method menu

The same information is in Settings.

### Linux: installation and troubleshooting guide

[`docs/LINUX_INSTALL.md`](docs/LINUX_INSTALL.md) covers installing, setting up
IBus or Fcitx 5, reporting problems and uninstalling, and says which systems
have been tried on a real desktop.

Linux is now documented as installable from the apt repository or from source
only. Release pages still carry the package files, but installing them by hand
is no longer described.

### Linux: Fedora and Arch packages with each release

Releases now also carry Fedora RPMs (x86_64 and arm64) and Arch packages
(x86_64), split like the Debian ones and built from source by
`.github/workflows/distro.yaml`. The Fcitx 5 addon also builds with Fcitx 5.1.23
and later again.

### Linux: the Debian package is split, so Fcitx5 no longer needs IBus

The server, tools, OpenCC tables, icons and Emacs helper are now in
`marinamoji-common`. `marinamoji` holds only the IBus engine, and
`marinamoji-fcitx5` depends on `marinamoji-common` instead of `marinamoji`.
Settings and dictionaries stay where they are.

**If you are upgrading on Debian or Ubuntu:**

- **Installing downloaded `.deb` files by hand:** you now need both files, in one
  command:
  `sudo apt install ./marinamoji-common_*.deb ./marinamoji_*.deb`
- **Using `apt-get upgrade`:** it never adds packages, so it holds `marinamoji`
  back. Run `sudo apt install marinamoji` once. `apt upgrade` and
  `apt full-upgrade` need nothing extra.

## Unreleased (2026-12-04)

### Windows: Reconversion in the toolbar's right-click menu

It was only in the taskbar button's menu, which is not shown while the toolbar
is.

### Windows: the add-word dialog no longer takes 10 seconds to open

Before showing itself the dialog asks the focused window to copy its
selection. It now waits half a second for an answer instead of ten.

### Engine version 3.35.6354, and build tooling from upstream

The Mozc version shown to users and used for the Windows MSI is now
3.35.6354; our product version is unchanged. Windows builds use LLVM 23.1.6 and
PowerShell CI steps. The Qt build script is upstream's new one, and Qt is built
without FreeType, permissions or print support.

### Linux: Reconversion no longer deletes the selected text

On GNOME Wayland the panel menu could take focus for a moment, which cancelled
the reconversion after the selection had already been removed. IBus now leaves
the selection in place until you commit. On every platform, reverting a
reconversion now puts the original text back, as Escape does.

### Windows: legacy Language Bar removed, one text renderer

Ported from upstream. The extra buttons on the old floating Language Bar are
gone; the taskbar mode button and its menu stay. The candidate windows share
one DirectWrite text renderer and the GDI fallback is gone, so if Direct2D or
DirectWrite cannot start there is no candidate window.

### Upstream cleanup, stage 3

No intended behaviour change. More platform and channel checks are `if
constexpr` in the GUI and engine, the internal `SPELLING_CORRECTION`
attributes are now `READING_CORRECTION`, IPC backends are selected in the
build file, and unused C++ header code generators are gone. Where our GUI code
differs from upstream, ours was kept, and the settings
dialog (`config_dialog.cc`) is unchanged. The dev-channel GUI commit was skipped.

### Windows: Reconversion (再変換) in the input method menus

Reconverts the selected text, like the Reconvert key binding, matching the
macOS and Linux menus.

### macOS: the symbols palette no longer takes keyboard focus

Opening the palette from the toolbar made it the key window, so a symbol could
not be inserted until you clicked back into the application you were typing in.

### Upstream cleanup, stages 1 and 2

No intended behaviour change. Platform checks in client, config, engine,
session and IPC code and tests use `if constexpr` (31c3111e6, 8ac1a4314,
5e5495c6f, 4ca23628b, a9d9d7055, 7a09b288a, d100dfb99, 0d3edacf1). C++20
modernisation (ea787fe73, 242f6f967, c655cefdb, 80c3d406d, c4dc76778), which
removes `base/strings/assign.h`. Our IBus message translator was kept as it was.
Stage 2 was tested by hand on macOS only (#181).

### Debian source package builds with Debian's own tools

`packaging/debian` now builds offline with Debian sid's Bazel 7.7 and `-dev`
packages, using Bazel stand-ins adapted from Debian's mozc, instead of a Bazel
vendor tree. Downloaded data ships as a second orig tarball. The release `.deb`
(`packaging/linux`) is unchanged.

### Android-related upstream changes

Platform checks move from preprocessor guards to `mozc::port` predicates, and
the unused `prod_android` Bazel config is removed (802dbd1e8, 0ffa90050,
29041048f, 983aadf37, 3b8c214cc, 685323281, af47681e0, f3996ea22, 384f1b411,
7843da458, f1470371f, cbdf9b52d, 13c1ed91d, 1840758fb, fd2dc6d60, f687b9739).
The Android NDK is updated from r29 to r30 (517a127cb); the Android package
builds with it.

### Smaller upstream changes

- Desktop builds now ignore engine reload commands (b7c2163fb).
- The unused suffix dictionary data is gone from the data set (c522c26fe,
  bcec71580, 7296840bb, 648efd377, 92c7ecf48).
- Shared thread-local lattice, compiler warning fixes and other small cleanups
  (ec8c69423, 245e3e51f, b0ed7e5d6, 314c04513, 26a0f5ee9, b94d23fde,
  183f4c761, 1dbe6ad10).

### macOS packaging

The installer scripts now extract archives with `/usr/bin/ditto` instead of
`unzip`, which upstream reports fails on the package's symlinks on macOS 27.2
(3fc830d11).

### Data file hardening

Ported from google/mozc: bounds checks for `SerializedStringArray`, the LOUDS
trie, bit vector arrays and the POS data (730bbb0b6, b773df90a, f115eded7,
add20269d, 022575cac, 2a6797fe8), with the refactors they build on (83060ddfc,
ad93aee6a, 099318442, 3cf2d3855, 1d24fbc1d). We keep the
`SPELLING_CORRECTION` name; upstream's rename is not ported.

### Conversion

Ported from google/mozc:

- Bunsetsu boundary tuning (cee5de56d, d9363ae65).
- Particle omission transition cost bonus now defaults to 1000 (ffa0d7853).
- OSS dictionary updated to 20260816, Q3 2026 (40437a073).

`evaluation.tsv` matches a fresh build of our tree. OK went from 483 before
these changes to 497 after the tuning and 524 after the dictionary. Among cases
present both before and after, six are fixed and none newly fail. The test cases
themselves also changed, so the totals are not strictly comparable.

## Unreleased (2026-12-03)

### Upstream fixes

Ported from google/mozc, to stop two out-of-bounds reads:

- A key event with no key code and a non-Shift modifier (abd476f3f).
- Truncated UTF-8 in `Util::AppendUtf8Chars` and its callers (893e0c60b).

Also ported, a conversion bug fix (9a5baf1f9): the calculator, Unicode, symbol
and small letter rewriters no longer put a whole-sentence candidate over the
first segment once it is fixed, or after a multi-segment conversion has been
resized.

### Licensing

- The marinaMoji artwork is now declared CC BY 4.0.
- `char_info_mj.tsv` moves from CC BY-SA 2.1 Japan to CC BY-SA 4.0, under
  article 5(2) of the source licence, because Debian is unlikely to accept 2.1.
- `src/kage` is now declared GPL-3+ in the copyright files and credits page,
  and `mozc_tool` and `mozc_renderer` are listed as GPL-3+ binaries.
- Stopped tracking `build/`, `bazelisk.exe` and a built `.deb`.

## Unreleased (2026-12-01)

Character composer fixes. Written on Linux source only: not yet rebuilt,
installed or run, so neither fix is confirmed.

### Character composer

- **Minimise button**: the window is now a normal top-level window with the
  minimise and maximise hints set (`Qt::Window` with
  `Qt::WindowMinMaxButtonsHint`, no longer a dialog). On X11 Qt only tells the
  window manager that a window can be minimised when those hints are set, so
  GNOME drew a minimise button that did nothing. A second launch restores a
  minimised composer (`showNormal`).
- **Component search results with no installed font**: these results were listed
  (and counted) but their tiles came out blank. Each is now painted as an
  amber tile showing its drawing (GlyphWiki's glyph from the bundled data, else
  the character composed from its IDS), or its code point when no drawing is
  available.
- **Stroke counts**: a character Unihan has no count for gets the sum of its
  components' counts, so search results no longer fall into a "?" group.
- **Drawing data**: `extra_chars.txt` lists the extra characters whose glyphs
  are added to `kage_glyphs.tsv`; both were regenerated.
- **Translations**: "Adjust layout…" (bottom row, next to Clear), its
  tooltip, and the whole Adjust layout dialog it opens (title, field labels,
  buttons, help text) were missing from the catalogs, so they stayed in
  English on French and Japanese systems. Also added: the "Old form" / "New
  form" chips, "Adjusted by hand", the undrawable-variants note and the
  "curl not found" warning. `character_composer_{en,fr,ja}.qtts` now cover
  every string in the composer and `LayoutAdjustDialog` (new context), and
  the `.qm` files were regenerated. New test `AdjustLayoutIsTranslated`
  loads the shipped French and Japanese catalogs and checks the button and
  dialog title.

## v0.0.21 (2026-11-23)

The stable release after v0.0.20. Its release candidates (rc1 to rc15)
are rolled into this section, which is everything since v0.0.20, grouped by
area. The final build is the rc15 code with no further changes.

Main changes: related characters and component search on Ctrl+Shift+7 / 8,
a character composer that draws unencoded structures from GlyphWiki's data
(with hand adjustment of components), much richer character data (variants,
regional forms, IVD forms, MJ links), the Jigmo rare-ideograph font bundled
on Windows and macOS, and a set of Linux and macOS fixes. Several Linux and
Windows items below were written on macOS and have not been run on those
systems; they say so.

### Character composer

- **Prefer GlyphWiki drawings** (Preferences → Writing, off by default): when a
  composition matches a Unicode character, the specimen can show GlyphWiki's
  registered glyph instead of an IDS-composed drawing. Order: bundled dump,
  disk cache under the user profile, short network fetch. Unencoded structures
  are looked up on GlyphWiki by compound name (⿰木馬 → `u2ff0-u6728-u99ac`)
  when the bundled data and the cache lack them, and drawn locally if
  GlyphWiki has no such glyph. A name GlyphWiki lacks is not asked for again
  until the composer is reopened. The fetch uses `curl`; if it is missing the
  composer says so once.
- **Adjust layout…** (footer button): a window with the composed drawing and a
  box round each component. Drag to move, drag handles to resize (Shift on a
  corner keeps the shape), arrow keys nudge (Shift = 10), type
  Left/Top/Width/Height, snap to the square's edges and middle, the other
  components and the composer's own box, centre across/down, reset one or all.
  Nested layouts are adjustable. The preview, Copy and Insert use the adjusted
  boxes; an adjusted drawing is inserted as an SVG, not as the encoded
  character, and is dropped when the composition changes. Not saved anywhere;
  the new strings are English only.
- **Drawing geometry closer to GlyphWiki** (#150, #151, #152, #154):
  - Default ⿰/⿱ boxes use GlyphWiki's median overlap, positional forms
    (`-01`…`-04`) get wider boxes so their built-in narrowing is not applied
    twice, and `PreferPositionalVariant` no longer overrides a chosen `-j` form.
    ⿲/⿳, enclosures (⿴–⿺) and ⿻ follow learned medians.
  - `kage_subtrees.tsv` maps nested fragments to the GlyphWiki glyph used for
    them (`cdp-…`, `u2ff1-…`); on a 500-character sample, nested mean IoU rose
    from about 0.38 to 0.48.
  - Components no longer run into each other: after placing, each component is
    rasterized and neighbours whose strokes collide are squeezed apart (木巻,
    木馬 and ⿱龍龍 come out clean; interleaved forms such as 亻木 keep
    GlyphWiki's overlap).
  - The hand-tuned widening and overlap-pull rules for positional forms
    lowered the measured overlap with GlyphWiki over a sample spread across
    the whole IDS table, so they were removed. Only the shift of the right
    component next to a narrow left one (亻 and kin) stays. Mean IoU: ⿰ 0.66
    to 0.72, ⿱ 0.61 to 0.68, ⿲ 0.27 to 0.35. Characters tuned against the
    old rules (休, 明, 付) look slightly different.
  - Developer tools: `glyphwiki_compare` (render-and-diff harness, with a
    reviewed baseline checked by `glyphwiki_compare_test`; `--stride` samples
    the whole table, `--chars` scores exact characters) and
    [`docs/GLYPHWIKI_COMPARISON.md`](docs/GLYPHWIKI_COMPARISON.md), which
    records the licence and data policy (GlyphWiki dump free, KAGE engine
    GPL-3.0, nothing new shipped for the harness).
- **A component typed twice must occur twice:** 龍龍 now finds only characters
  containing 龍 at least twice (龖, 讋), not every character containing one.
- **Variants row** is a palette of clickable chips in the specimen colours:
  click one to make it the chosen character, right-click to copy it or the
  whole row. Variants from the MJ links file come after the others.
- **Fixes:** the specimen stays inside its plate; the specimen plate is no
  longer hidden by `WA_TranslucentBackground`; the status text no longer
  overlaps the glyph in dark mode; rare ideographs show in the slot and IDS
  fields (they were tofu even with Jigmo installed).
- **Linux:** the results grid, the variants row and the coverage check give
  the wide-coverage Han fonts (HanaMin, Jigmo, Noto CJK, …) first pick, ahead
  of the UI font, and a character counts as drawable only if its glyph has an
  outline. This is the attempted fix for blank, unmarked cells in the
  component search (issue 177). **Not tested on Linux; issue 177 stays open.**

### Related characters (Ctrl+Shift+7) and component search (Ctrl+Shift+8)

- **Related characters:** select one committed character and press
  **Ctrl+Shift+7** to list its related forms (異体字 / 旧字体 / 新字体) from
  `char_info.tsv`, like Kotoeri's 関連文字に変換. Enter confirms, Esc cancels;
  multi-character selections and characters with no variants do nothing.
- **Component search:** select one to four committed characters and press
  **Ctrl+Shift+8** (#115) for IDS exact encodes (with positional radical
  forms) and characters that contain every selected component (水/氵 and other
  radical families count as the same part). It lists only real characters:
  with nothing to offer it does nothing. It no longer offers a guessed drawing
  of the default layout, because the selection says nothing about how the parts
  combine and committing it inserted a different drawing from the one shown.
  Use the composer to choose a layout. Longer selections do nothing.
- **Shortcuts:** plain Ctrl+1 / Ctrl+2 are bound only in the Kotoeri keymap
  scheme; the ATOK, MS-IME and ChromeOS schemes no longer bind them (browsers
  and Word use Ctrl+digit). On every scheme the two actions are number-row
  shortcuts like Ctrl+Shift+1…6, matched by physical key so AZERTY works. They
  appear as two new rows in Preferences → Shortcuts and can be rebound; saved
  profiles get the rows on those chords, or on the next free number-row slot.
  New session commands `REQUEST_CONVERT_RELATED` / `REQUEST_CONVERT_COMPONENTS`
  start the same flow from the platform dispatchers. The Windows and ibus
  dispatcher changes have not been built or run on those systems.
- **The selection is kept until you pick a candidate:** the character is no
  longer deleted when the palette opens. Escape leaves the original in place.
  (Reconvert / 再変換 still removes the selection immediately.)
- **Palettes hide undrawable characters by default.** Characters no installed
  font can draw (amber) are no longer listed; a new checkbox, "Show characters
  that can't be drawn in the Ctrl+1 / Ctrl+2 palettes"
  (`show_unrenderable_palette_candidates`, off by default), brings them back.
  The composer always shows them. The session asks a new `base/font_coverage`
  (CoreText on macOS; fontconfig, loaded at run time, on Linux; DirectWrite on
  Windows).
- **Candidate kinds:** drawable Unicode is plain; Unicode no installed font can
  draw uses an amber plate (`MISSING_FONT`), unencoded SVG drawings a
  Prussian-blue plate (`UNENCODED_SVG`). The kinds and colours are in
  `src/base/specimen_kind.h`, shared by the composer and the macOS, Windows and
  Qt candidate windows. Dark mode: SVG-drawn characters sit on a white rounded
  plate and missing-font characters on a light warning-yellow plate, with the
  character in the window's dark navy (the Windows window is unchanged).
- **Missing-font rows show a drawing** where possible (macOS, Windows and
  Linux/Qt): bundled `kage_glyphs.tsv`, the on-disk GlyphWiki cache, IDS
  composition from parts, then a network fetch (cached under the user profile;
  the first hit for a new character can take a couple of seconds). Drawings are
  left-aligned like ordinary candidate text. `mozc_renderer` links `//kage`
  (GPL-3.0). macOS and Windows use the shared `renderer/candidate_kage`
  resolver (NSBezierPath / GDI+).
- **Platform notes:** the macOS check asks CoreText for a fallback font per
  character, so characters any installed font can draw are no longer all
  yellow. The Windows check now asks whether any installed font has the
  character (DirectWrite); before, a font without CJK marked every kanji amber
  and characters beyond the basic plane were always amber. Written on macOS;
  not built or run on Windows. The Qt window
  hides the empty shortcut column.

### Character data

- `char_info.tsv` was rebuilt from Unihan 18.0, `cjkvi-variants.txt` and
  GlyphWiki itaiji links (2026-11-12 dump). New columns: `ivs_forms`
  (registered IVD forms per collection; 13,949 rows) and `region_forms` (which
  of CN, HK, TW, JP, KR draw a character alike, from the Adobe Source Han
  CMaps, BSD-3-Clause; 11,795 of 28,056 characters differ). Neither is shown
  in the UI yet.
- `variants` gained about 12,400 links from tghb (通用规范汉字表, CC0 data) and
  入管正字 別表第四の一 (法務省告示第582号); 別表第四の二 (類字,
  look-alikes) is deliberately not used. 17,376 characters now have variants.
  `hydzd-variants.txt` (from the printed 漢語大字典) is no longer shipped;
  `cjkvi-variants.txt` stays (its project declares the variant data MIT).
  `twedu-variants.txt` was never used.
- New `char_info_mj.tsv` (CC BY-SA 2.1 Japan, IPA): 4,711 variant-to-standard
  links from the MJ縮退マップ, kept apart from `char_info.tsv`, installed on
  Linux, macOS and Windows and read by the composer after the other variants.
  Packaging is untested on Linux and Windows.
- **Provenance:** the shin/kyū pairs come from cjkvi `jp-old-style.txt` (MIT),
  a published list of old/new joyo and jinmei forms, the hyōgai list and the
  Bunkachō 1956 replacement-character list; KANJIDIC2, JMdict and Mozc only
  checked which forms are attested. The About dialog acknowledges EDRDG, and
  `credits_en.html` now credits EDRDG, the CJKVI data, Unihan, GlyphWiki and
  Source Han. The Debian and Linux copyright files now also cover the Unihan
  stroke counts, `char_info.tsv` and the KAGE data. `credits_en.html` ships on
  Linux.

### Fonts

- The Windows MSI and macOS pkg install **Jigmo** (CC0 1.0, release 20250912;
  CJK Extensions A–J) system-wide, so candidates for rare characters draw from
  a real font instead of the amber GlyphWiki drawing. Windows: a default-on
  "Rare-character fonts (Jigmo)" feature into `FontsFolder`; macOS:
  `/Library/Fonts`. About 70 MB installed (35 MB compressed); the zip is pinned
  by sha256 in `MODULE.bazel` (`jigmo_fonts`).
- Linux does not bundle it: the deb `Recommends: fonts-jigmo |
  fonts-babelstone-han | fonts-hanazono`; the Arch packages list `ttf-jigmo`
  as an optdepend.

### Preferences and privacy

- "Prefer GlyphWiki drawings" and the Sync tab's settings are autosaved (they
  were built after the autosave hookup and never saved). A headless Qt test
  covers the autosave wiring (#103).
- The website privacy policy (EN/FR/JA) gained a section on the IME's two
  network features, the optional GlyphWiki lookup (only the glyph or structure
  name plus the IP address any web request reveals) and the update check; the
  source text is [`docs/PRIVACY.md`](docs/PRIVACY.md). The in-app explanation of
  the GlyphWiki setting says what is sent and points to the policy. It and its
  "Character composer" subhead now have EN/FR/JA strings. The website text is
  in the site repository.
- About marinaMoji is gone from the macOS and Linux input-method menus.

### Converter

- Number conversion (from upstream Mozc) decodes counter suffixes (本, 階,
  個 …) and native-numeral expressions, with fewer false candidates such as
  `2書いて` for `にかいて`.
- The user history predictor no longer chains stale, unrelated links into
  synthesized phrases (#106).
- Internal: `SuffixDictionary` removed.

### Windows

- Candidate and cascading windows: stale DPI fixed (#1610). Saving files
  retries `MoveFileExW` when it is briefly refused (#1597).
- Word gets the foreground back after the COM insert.
- **File version:** the revision now has 32 slots per X.Y.Z (rc1–rc30, final =
  31) instead of 16, because `0.0.21-rc15` was rejected by the build. Values
  still rise across all earlier releases; the ceiling for X.Y.Z drops from
  0.40.95 to 0.20.47.
- **Builds:** the vendored LLVM/clang-cl is 22.1.8 on both x64 and arm64 (was
  20.1.1). The Windows runner images (`windows-2025`, `windows-11-arm`) now ship
  Visual Studio 18 / MSVC 14.52, whose STL refuses anything older than Clang 22
  (`error STL1000`); x64 broke on the Release run of v0.0.21 for this reason.
  An earlier attempt at LLVM 22 failed Bazel's absolute-path inclusion check on
  `lib/clang/22/include/*.h`. The cause was in the rules_cc patch, not LLVM:
  `_get_clang_version` took the last word of the first `clang -v` line, and
  LLVM 22 appends text after the version, so the registered built-in include
  directory was wrong. The patch now parses the version properly.
- The release build uses a shared Bazel remote cache (a Cloudflare Worker over
  R2, in `tools/bazel-cache-worker`).

### macOS

- With "use Japanese keyboard" on, the layout could flip back to AZERTY (the
  last ASCII layout) when switching input modes, because macOS resets the
  layout during the switch and the override was only applied in
  `activateServer:`. `setValue:forTag:client:` now queues a coalesced reapply
  150 ms later on the main queue (not synchronously, which re-entered the input
  system and froze). Trace logging of the layout was added around the override.
- **Stuck Left Shift mode lock:** a user (Japanese keyboard) switched layouts
  with the globe key and came back with the lock on and no way off.
  `ToggleLeftShiftModeLock` now releases an engaged lock before any
  eligible-mode or `disable_left_shift_direct_toggle` check, since the mode the
  client reports can differ from the one the toolbar shows. Likely cause, not
  confirmed on the user's machine. A **temporary bare F12** toggles the lock in
  any state (needs fn on Mac laptops); remove it once the root cause is
  confirmed fixed.
- The installer window shows the marinaMoji logo. The background updater
  follows release candidates on RC builds.

### Linux

- The `.deb` depends on `libqt6svg6` (the candidate window reads its footer
  logo through Qt's SVG plugin, loaded at run time, so it never appeared in the
  computed dependencies); the renderer logs a warning naming the file when the
  logo cannot be loaded.
- **Wayland:**
  - On GNOME Wayland, IBus surrounding text often reports no selection
    ([ibus#2760](https://github.com/ibus/ibus/issues/2760)), so Ctrl+Shift+7/8
    and reconvert silently did nothing in gedit. The engine now resolves text
    in order: surrounding selection → primary (`wl-paste -p`, under
    `timeout 0.2s`) → AT-SPI → caret fallback. Runtime dependency:
    `wl-clipboard`. Debug tag: `engine.selection`.
  - After a mouse selection Wayland leaves the caret at the start of the
    highlight, so Related/components acted on the neighbour; they now prefer
    the character(s) after the caret (end of line still falls back to before).
  - Forward-delete plus a focus-stealing candidate window made IBus commit the
    preedit into the hole (often a stray newline). The candidate popup now
    refuses focus and a short FocusOut grace keeps the conversion alive.
- Qt's default font merging often skips ExtB fonts such as HanaMinB even when
  fontconfig draws the character; the candidate window now uses the same
  wide-coverage family list as the composer, so the real glyph paints instead
  of an amber plate.
- `IbusEngineWrapper::HasPrivateInputHint` added (no behaviour change yet).

### Release process, CI and packaging

- The macOS Intel (x86_64) package is built natively on `macos-15-intel`; on
  `macos-15` (cross-build) the job never got a runner in eight attempts.
- Release builds retry `stapler` on transient CloudKit failures, prefetch
  Bazel dependencies with retries (`build_tools/bazel_prefetch.sh`) and
  authenticate GitHub downloads via `NETRC`, after GitHub release-asset 504s
  and anonymous-download timeouts failed rc8 to rc10. The macOS jobs run on
  `macos-15`; `auto_rerun.yaml` re-runs jobs that stalled for lack of a runner
  (up to six attempts). Release candidates no longer build the macOS Intel
  package (final tags and manual runs still do).
- CI saves the Qt cache as soon as it is built and keeps the Windows Bazel
  caches within the repository's limit; roadmap-data-only changes
  (`scripts/roadmap/**`) no longer trigger builds.
- The apt repository no longer republishes superseded release candidates to
  `gh-pages` (it had grown to hundreds of MB): only final releases and the
  newest tag are kept.
- **Debian source package scaffold** (`packaging/debian`, #53, #55): Bazel
  vendor mode for offline builds, a two-component DFSG source package, a
  Docker QA path (clean build and install smoke) and notes on the protobuf
  conflict with the distribution's version. Archive upload is parked; manual
  VM verification is issue 170.
- The roadmap overlay gained Linux desktop compatibility, official Debian and
  Linux release readiness nodes, and EN/FR/JA entries for #115, #153 and #154;
  roadmap-labelled issues are exported hourly or on issue events.

### Internal

- User-dictionary storage and importer moved to `client/user_dictionary`;
  platform `#ifdef`s replaced with `if constexpr` across session, config, IPC
  and GUI code; `SystemUtil::GetProcessId` and `GetThreadIdForWindows` added;
  `TipInputModeManager::HasPrivateInputScope` and
  `BitVectorBasedArray::Get` reworked. No behaviour change.

### Release candidate history

- 0.0.21-rc2, rc3, rc4, rc5, rc7, rc11, rc13, rc14 and rc15 were published.
- rc1 was tagged but never published (its macOS jobs could not get a `macos-26`
  runner). rc8 to rc10 failed in the dependency download or prefetch step
  (GitHub release-asset 504s and timeouts, then a wrong prefetch target), and
  rc12 was cancelled (its Intel macOS job waited hours for a runner). rc6 has
  no release.
- rc15 was the last release candidate; v0.0.21 is the same code.

## v0.0.20 (2026-11-03)

The first stable release since v0.0.19. Its release candidates (rc1 to rc9)
are rolled into this section, which is everything since v0.0.19, grouped by
area.

Main changes: a redesigned Preferences window that saves as you change things
(no Cancel/Apply/OK), a redesigned character composer with search by strokes,
a new toolbar logo, a converter fix for user-history phrases, and a
restyled Linux candidate window.

### Preferences, About and tools

- **Preferences** has a sidebar layout. Its pages are Writing, Dictionaries,
  Keyboard, Suggestions, Privacy & Sync and Application, with optional
  explanations under each setting (English, French, Japanese; no config keys
  or defaults changed).
- **Behaviour change: there is no Cancel, Apply or OK any more.** A change is
  saved about 0.2 s after you make it, and again when the window closes, so
  Esc or the close button cannot drop the last edit. There is no undo; "Reset
  to defaults" (which asks first) is the way back. Successful saves show
  nothing.
- Problems are shown in a banner at the top of the page, not in a dialog, and
  the banner disappears as soon as the problem is resolved:
  - **"Not saved yet: …"** (muted): the settings are incomplete, for example
    Custom keymap with an empty table or an invalid number-row shortcut.
    Nothing is written until it is fixed.
  - **"Could not save settings. …"** (amber): the settings are valid but could
    not be persisted, for example the converter is not running. The next
    change, or closing the window, retries.
- Closing the window with something still unsaved does show a dialog, because
  the banner would disappear with the window. Platform side effects (the IBus
  candidate-window file, the Windows IME hotkey, the macOS login item and
  `sync.conf`) are applied only when their own setting changes, not on every
  save.
- The autosave logic is a separate, Qt-free class (`autosave_controller`) with
  16 unit tests. For visual testing, `MARINAMOJI_PREFS_UI_PREVIEW=1` runs the
  dialog without saving anything and `MARINAMOJI_PREFS_UI_PREVIEW_DARK=1`
  forces dark chrome; any other value, including an empty one, is ignored.
- **About** lives on Preferences → Application. The About menu item and
  dialog open Preferences on that page (raising it if it is already running)
  instead of showing the old separate window.
- **Add Word** and **Dictionary** tools are restyled to match Preferences.
- **Dictionary tool, export:** an exported dictionary gets a `.txt` extension
  when none is typed, so **Import as new dictionary...** / **Import to current
  dictionary...** list it again (the import file picker shows only
  `*.txt *.tsv` by default, and exports used to keep whatever bare name was
  typed). The save dialog sets `txt` as its default suffix, and
  `AddDefaultExportExtension()` (`gui/dictionary_tool/export_file_name.{h,cc}`,
  with tests) adds it afterwards for native dialogs that ignore that, asking
  before replacing an existing `.txt`. A name that already has an extension
  (`.tsv`, `.csv` …) is kept as typed. The import dialog's format list calls
  the native format **marinaMoji** instead of upstream's "Google".
- **Symbols palette** is restyled on macOS, Windows and Linux/IBus, with
  updated French and Japanese strings.
- **Toolbar logo:** the new long logo (icon, wordmark, tagline) in light and
  dark, with a heavier wordmark (0.4 stroke) so its hairlines stay visible at
  24 px. The Windows PNGs (24/36/48 px) are re-rendered, and on Linux the logo
  is drawn at the screen's scale factor (it was a fixed 1x bitmap).

### Character composer

- **Three panels:** construct, examine and discover. Picking a search result
  only browses it: the composition in the editor is left alone, and "Return to
  composition" goes back.
- **Editor:** IVS sequence entry box, editable IDS box with zi.tools layout
  codes, and GlyphWiki positional forms so left/top parts draw narrowed.
  Circled ⓘ buttons explain the IDS box, Decompose and Find by components.
- **Character info** under the preview: Unihan data with Japanese readings in
  kana (on in katakana, kun in hiragana; 23,959 characters, against about
  13,000 before), 旧字体/新字体 ("old form"/"new form") lines, and variants
  that link to their GlyphWiki itaiji pages. `char_info.tsv` is rebuilt from
  Unicode 18.0 Unihan; older files without the new columns still load.
  `variants` also takes the pairs in two cjkvi-variants tables
  (`cjkvi-variants.txt`, `hydzd-variants.txt`), in both directions: 10,948
  characters had variants, now 21,417. That repository has no licence file,
  so this is recorded in `data/character_info/README.md` as a maintainer
  decision; its `twedu-variants.txt` is deliberately not used.
- **Search by strokes** (Discover → "Find by components"):
  - One **Strokes** field takes `12` (exactly 12), `<12` (fewer), `>8` (more),
    `9-12` (a range); `<=` and `>=` make the bound inclusive. A count can also
    be written among the components (`木12`, `木<12`, `木9-12`), full-width
    digits and signs work (`木９－１２`), and the filter can stand alone
    (`9-12`). Several filters all apply (`木>3 <9` is 4 to 8). A character
    with several regional counts matches if any one fits. A long result list
    is limited per stroke count, so a broad range still reaches its high end.
    Pressing Enter in the Strokes field runs the search.
  - **Sorted results:** by stroke count, then by leading stroke in the order
    一 丨 丿 丶 乛, under stroke-count headings (which cannot be picked). The
    leading stroke comes from a table of strokes, radicals and common
    components written by hand for marinaMoji (BSD-3-Clause, in
    `src/composer_ids/ids_table.cc`), and for any other character from the
    first component of its IDS decomposition. Characters whose first stroke
    differs between the Chinese and Japanese orders (馬, 長, 右 …) are left
    out of the table on purpose. No KanjiVG data is used.
  - Counts come from `stroke_counts.tsv` (Unihan `kTotalStrokes`, generated by
    `build_stroke_counts.py`), installed beside `ids_table.tsv` on Linux,
    macOS and Windows together with `LICENSE.Unicode`, the Unicode License v3
    that covers it (see `src/data/character_composer/README.md`). Without the
    file the stroke filter says so instead of matching nothing.
  - **Fonts and hidden characters:** result tiles and the Components tab fall
    back to installed wide-coverage CJK fonts (Hanazono, Jigmo, BabelStone Han,
    Plangothic, Noto/Source Han CJK, the system Han fonts). Find by components
    leaves out characters nothing installed can draw and says how many it hid
    ("N more are hidden because no installed font can draw them"). The check
    asks what Qt can really draw: a character counts as drawable when a listed
    font has it, when any other installed Japanese, Chinese or Korean font has
    it (that font is then named for that tile; IPAmj Mincho, Yu Gothic, MS
    Gothic, Microsoft YaHei, Hiragino, Unifont …), or when Qt finds a glyph
    through the system's own font fallback (fontconfig, Core Text,
    DirectWrite). Answers are cached for the session. The same filter applies
    to the Variants row (a tooltip says how many were left out) and to the
    Components tab (radical variants and difficult components included), and
    the specimen uses the same fonts as the tiles, so a picked result no
    longer turns into a box. The filter turns itself off when no installed
    font draws even a common character. The check lives in
    `gui/character_composer/glyph_coverage.{h,cc}`.
- **Components tab:** components grouped under full-width stroke-count
  headings (1 STROKE, 2 STROKES …) in a borderless catalogue (hover wash,
  Prussian-blue selected state, separate keyboard focus ring, faint
  unavailable cells), beside the results in the middle column. A click adds a
  component to the search, a second click removes it, and the columns follow
  the window width. First-stroke buttons (一 丨 丿 丶 乛) filter it. The View
  menu holds Radical variants (亻 扌 氵 …), Difficult components (off by
  default; about 500 more components from zi.tools' table) and Dim
  unavailable (components that would find nothing, or whose matches are all
  hidden, are greyed out).
- **Layout:** the Construct column is narrower, with a pale blue-grey
  background (the component editor and IDS field stay white), and each
  structure button shows a sample character under its icon. Structure and
  Components use the same serif headings as Explore characters and Results.
  An incomplete composition shows one line, "Complete the composition to
  preview the character.", and no metadata divider is drawn under an empty
  specimen.
- The translations are rebuilt from the `.qtts` (the committed `.qm` files
  were stale).

### Converter

- A user-history entry committed as one whole phrase no longer collapses the
  conversion into a single segment whose candidates were n-best combinations
  over the whole key; it is attached as a multi-segment candidate, so the
  default segmentation stays (#106).

### Windows

- **Candidate window:** shows the marinaMoji logo in the footer, as on macOS
  and Linux. The footer logo bitmaps
  (`data/images/win/candidate_window_logo_PBGRA32_*.bmp`) inherited from Mozc
  were fully transparent, so Windows drew an empty gap where the logo goes.
  They are now rendered from `logo_long_light.svg` by
  `generate_toolbar_icons.py` (24 px tall at 100%, 30/36/48 px at
  125/150/200%), with the same 4 px / 8 px side gaps as the other platforms.
  Light theme only, like the Windows candidate window itself.
- The IME starts in hiragana instead of direct input when it activates on a
  closed thread with no kana mode, so the character composer window (its own
  process) takes kana. Not verified on a real Windows machine.
- The Windows MSIs come out of CI unsigned and are signed by hand with
  `scripts/sign-windows-release.mjs`.

### macOS

- The candidate list's footer logo is rendered pixel-sharp on Retina displays
  (#110).
- Settings windows follow light/dark switches made while they are open (#111).
  GUI tools wait for `AppleInterfaceStyle` before re-syncing the colour
  scheme.
- CI generates the Bazel Xcode pin from the runner
  (`mac/write_local_xcode_config.sh`), retries `xcodebuild` when it aborts
  while pinning, and runs on macos-15. The committed `tools/local_xcode/BUILD`
  had a SDK version from a developer Mac, which broke every macOS job.

### Linux

- **Candidate window:** draws the marinaMoji logo in the footer, as on macOS;
  has rounded corners, a faint outline and a shadow that follows the shape;
  and falls back to plain windows with cut corners when no compositing
  manager runs (bare X11). `MARINAMOJI_CANDIDATE_WINDOW=plain|composited`
  overrides the detection. Style-sheet colours keep their alpha (scrollbar
  background and indicator were turning solid black). Fixed a crash of the
  Mozc candidate window and invisible candidates on GNOME.
- **Character composer result file:** the IBus engine deletes
  `character_composer_result.txt` after committing the character. The
  LibreOffice extension inserts only a file that is still there after a short
  grace period (the input method could not deliver it), so Writer no longer
  gets the character twice (#102). macOS and Windows already delete the file
  when they read it.
- **IBus id** changed to avoid a collision with Mozc.
- **apt:** RC packages sort before the final release. Debian treats a hyphen
  in the package Version as starting the debian revision, so `0.0.19-rc3`
  sorted *newer* than final `0.0.19`. `.deb` builds now use `0.0.19~rc3`
  (tilde), and the apt publisher rewrites historical hyphen-form RCs the same
  way, bumping matching finals to `X.Y.Z+1` so already-installed `-rc`
  packages can upgrade. A machine already on `0.0.19-rcN` gets no further RCs
  through apt and only moves on when the final is published, as `0.0.19+1`.
  Anyone who installed plain `0.0.19` from apt earlier gets a same-contents
  upgrade to `0.0.19+1`.

## v0.0.19 (2026-10-29)

The first stable release since v0.0.17. There was never a stable 0.0.18: its release
candidates (rc1 to rc14) were rolled into 0.0.19, so this section is everything since
v0.0.17, grouped by platform.

Main changes: the character composer (build a character from its parts, find characters
by component, draw a structure with no Unicode character as one KAGE glyph, hand the
drawing to the LibreOffice, ONLYOFFICE and Word plugins); a first-run setup wizard;
an experimental two-step Enter; Linux and Windows composer and palette fixes; macOS
AZERTY dead keys.

**Licence change to know about:** `mozc_tool` and the standalone composer link the
GPL-3.0 KAGE port (`src/kage`) and are GPL-3.0 as distributed; the input method itself is
unchanged (BSD-3-Clause).

Pair it with the office plugins from marinaMoji/plugin: LibreOffice extension 0.3.14 and
ONLYOFFICE 0.1.18, the first to insert the composer's drawings sized and aligned to the
text; the Word add-in is covered by marinaMoji/plugin#11 and #12.

**Not yet verified in a real host:** the setup wizard, two-step Enter, the Word direct
insert on both platforms, the ONLYOFFICE hand-off on Windows and Linux Flatpak, and the
odoriji additions. The Windows MSIs are built unsigned by CI and are signed afterwards with
`scripts/sign-windows-release.mjs`.

### Character composer

#### Character composer: Insert puts the drawing straight into Word (macOS and Windows)

When Word was the foreground app as the composer opened, Insert places the drawing at
Word's cursor without going through the add-in's pane: AppleScript on macOS, Word COM
through PowerShell on Windows. The picture is 1.0 x the font size, lowered 0.19 em, and
tagged `MARINAMOJI:ids=...` so the Word add-in's Render can resize it after a font change.
The same rule is used by the LibreOffice and ONLYOFFICE plugins. The macOS path needs the
Automation permission for Word. The Windows half compiles in CI but has not been run
against Word (marinaMoji/plugin#12); the macOS half is awaiting a full test (#11).

#### Character composer: ONLYOFFICE hand-off on Windows

`OnlyOfficePluginDirectory()` no longer returns empty on Windows. Insert now
writes `composer_result.js` into
`%LOCALAPPDATA%\ONLYOFFICE\DesktopEditors\data\sdkjs-plugins\{GUID}\` when the
plugin is installed (Plugin Manager or manual copy). Keep the marinaMoji panel
open, then Insert from the composer — same flow as macOS / Linux. This was the
reason composed-character images never appeared in ONLYOFFICE on Win11 (x64 or
ARM); the office plugin package alone could not fix it. Not yet verified in a
Windows VM.

#### Character composer: ONLYOFFICE hand-off finds Flatpak on Linux

On Linux, Insert still prefers
`~/.local/share/onlyoffice/desktopeditors/sdkjs-plugins/{GUID}/`, but if that
folder is missing it also looks under the Flatpak data dirs
(`~/.var/app/org.onlyoffice.desktopeditors/.../sdkjs-plugins/{GUID}/`, with and
without the extra `data/` segment). Ubuntu ARM often runs Desktop Editors from
Flatpak; writing only the .deb path left `composer_result.js` where the open
panel never saw it. Prefers a folder that already has `config.json` /
`index.html`. Not yet verified on an Ubuntu ARM VM.

#### Character composer: stays visible, Insert after IME input, candidate position

- The window now stays on top of the document (`WindowStaysOnTopHint`; X11 and
  macOS — Wayland compositors may ignore it). Pressing the toolbar button
  while a composer is already open now raises it on Linux/macOS: the second
  process sends SIGUSR1 to the first (it only worked on Windows before).
- Insert / Enter first commits any pending IME preedit, so a character still
  being converted in a box is no longer one step behind (Insert greyed out, or
  the previous character inserted). Enter in the search fields runs the
  search instead of Insert.
- IBus candidate window: the remembered preedit start (`preedit_begin_`) is
  only reused while the caret is at or right of it, and is cleared on
  FocusIn. Moving between boxes on the same row no longer drags the list back
  to an earlier box's left edge.

#### Character composer: find characters containing components

New "Find characters containing…" group under "Break apart a character".
Type one or more components; the list shows only characters whose
decomposition contains **every** one of them, at any depth (木 finds 某 and,
through it, 謀). Radical forms count as one component (typing 扌 also finds
what 手 builds). Click a result to load its parts into the editor. Backed by
`IdsTable::FindContaining`, whose inverted index is built on first search.
Results beyond 500 are not listed; add components to narrow.

#### Character composer: a structure with no Unicode character is drawn as one new glyph

Insert on a layout like ⿰木巻 used to place the two components side by side as
text, squeezed into their cells: two small characters, not a new one. It now
draws one glyph from GlyphWiki's KAGE stroke data, the way the Grognard editor
does: the components' strokes are placed in the layout's cells and a port of the
KAGE engine turns them into a single outline, so the result is a character, drawn
as an SVG `<path>` (no fonts needed, in the dialog preview, on the clipboard and
in the office plugins). A component with no stroke data still falls back to the
old text drawing.

- **`src/kage/`**: C++ port of kurgm's KAGE engine (Mincho). It reproduces the
  JavaScript engine's polygons point for point on real glyphs and composed
  layouts (`kage_engine_test`).
- **Laid out as GlyphWiki lays it out.** Placing each component in a plain half
  of the cell looked crude (a full-width 木 beside 幾). `kage_layout.tsv`
  (15,984 entries, 0.5 MB, learned offline from GlyphWiki's own glyphs and the
  IDS table) gives, for each operator, position and component, the variant
  GlyphWiki draws there (木 on the left is `u6728-01`, 心 at the bottom
  `u5fc3-04`, the left form of 言 is `u8a01-01`) and the box it puts it in. For
  characters GlyphWiki has, the result is nearly the same drawing; for new
  combinations the parts keep their usual shapes and places. No network is used
  at any point.
- **`src/data/kage/kage_glyphs.tsv`**: 57,161 GlyphWiki glyphs (radicals, kana,
  Extension A, Unified Ideographs, and what they place), 3.7 MB, installed with
  the other composer data on macOS, Windows and Linux; rebuilt by
  `build_kage_data.py`.
- **Licence: `mozc_tool` and the standalone composer become GPL-3.0 as
  distributed.** KAGE is GPL-3.0, so the code and every program that links it
  are. The input method (server, renderer, TIP, engine) does not link it.
  `src/kage/` has its own `LICENSE`; the root README lists it. Not yet checked on
  CI or in the installers (Windows installer wiring is untested here).

#### Character composer: Enter inserts; Linux candidates stay near the caret

- **Enter / Return** in a filled layout (Unicode or SVG ready) runs Insert —
  no mouse click on the button. Enter while typing Japanese is still handled
  by the IME first (confirm candidate into the box).
- On Linux, switching into the composer cleared focus but kept LibreOffice's
  last caret for candidate placement. When Qt then reported an empty caret,
  the candidate window opened at that old spot — far left of the dialog.
  Genuine `FocusOut` now drops the cached caret (odoriji menu bounce still
  keeps it). Remaining HiDPI/Wayland Qt+IBus mis-scaling is upstream.

#### Character composer: wider GlyphWiki variants for clearer drawings

`kage_glyphs.tsv` now keeps positional GlyphWiki forms (`u6728-01`, `u5fc3-04`,
…) for every character in the composer’s blocks, not only the bare `uXXXX` and
what those happen to reference (~62k glyphs, ~4.1 MB). When composing, a bare
table entry still upgrades to the usual form for that seat (`-01` on the left
of ⿰, `-03` on top of ⿱, `-05` for many frames, …) if the dump has it. Rebuild
from the same Grognard `kageCore.json`. Not yet checked in the app.

#### Character composer: Unihan info under the preview

When the layout finds an encoded character, the panel under the preview shows
stroke count, radical–stroke, pinyin, Japanese on/kun, a short gloss, and
Unihan variants. Data is `char_info.tsv` (about 28k characters in the
composer’s blocks), built offline from Unihan by
`data/character_info/build_char_info.py` and installed beside the IDS/KAGE
tables. Missing file is fine. Not yet checked in the app.

#### Character composer: editable IDS box with zi.tools layout codes

The draft IDS under the square is now a text field: editing the boxes updates
it, and typing into it updates the boxes. Two-letter codes from zi.tools
expand as you type (`LR言某` → `⿰言某`, also `UD` `LL` `UU` `OC` `OD` `OU`
`OR` `RD` `LD` `RU` `XX`). An ℹ button lists the codes. `?` means an empty
box. Not yet checked in the app.

#### Character composer: radical forms follow position, as in Grognard

Typing 手 in the left box of ⿰ now shows 扌 (and 言 → 訁, 水 → 氵, 人 → 亻,
竹 on top of ⿱ → 𥫗 …), the way the Grognard composer does. The 34
position rules are Grognard's `auto` table, kept as `radical_auto.json` and
shipped as `@` lines in `radical_forms.tsv`; `IdsTable::AutomaticFormFor`
reads them. Only typed input is converted. When a radical has other forms,
they appear as a small clickable list inside that box (手 · 扌 · ⺘), so the
base form can be put back without a separate **Next form** button. Lookup was
already family-based, so the found character is unchanged. Not yet checked in
the app.

#### Character composer: preview the drawing, and write it before the dialog closes

- For a structure with no Unicode character the preview square was blank;
  the SVG was built but never shown. The dialog now paints the same glyph
  layout (`ComposerGlyphs`, shared with the SVG) with `QPainter`, so Qt's SVG
  module is not needed.
- The SVG and the ONLYOFFICE hand-off were written after the dialog had
  closed, so an office plugin that reacts to its window regaining focus
  (LibreOffice's `OnFocus` job) could look before the file existed and never
  insert. They are now written from `OnInsert`, just before `accept()`.
  Not yet verified in the app.
- A part in a narrow or flat cell (the halves of ⿰ or ⿱) was drawn at half the
  cell's short side and left unsqueezed, so ⿰木巻 came out as two small full-
  width glyphs. Each part now takes the cell's long side as its size and is
  squeezed to fit (`scale_x` / `scale_y` on `PlacedGlyph`, a `transform` in
  the SVG), like the parts of a composed character.

#### Character composer: hand the drawing to the ONLYOFFICE plugin (macOS, Linux)

When Insert produces an SVG drawing, the composer also writes
`composer_result.js` (`window.marinaMojiComposerResult = {id, svg}`) into the
marinaMoji ONLYOFFICE plugin's folder, if the plugin is installed:

- macOS: `~/Library/Application Support/asc.onlyoffice.ONLYOFFICE/data/sdkjs-plugins/{GUID}/`
- Linux: `~/.local/share/onlyoffice/desktopeditors/sdkjs-plugins/{GUID}/` (or `$XDG_DATA_HOME/...`), or the Flatpak data dir when that is where the plugin lives
- Windows: `%LOCALAPPDATA%\ONLYOFFICE\DesktopEditors\data\sdkjs-plugins\{GUID}\`

The plugin's panel polls that file and inserts the drawing at the cursor, so no
button or clipboard step is needed. Unit-tested (`composer_result_test`); not
yet verified inside ONLYOFFICE Desktop on Linux. A result is picked up by any
ONLYOFFICE document whose marinaMoji panel is open, even if the composer was
started from another application.

#### Character composer: SVG status messages are translated

Three strings added with the SVG export ("No encoded character has this
structure. Insert places a drawing…", the lookup-data-missing variant, and
"Drawing copied to the clipboard.") had no entries in the en/fr/ja
translation files, so they showed in English in the French and Japanese
dialogs. The `.qtts` files are updated and the `.qm` files regenerated.

#### Character composer: unencoded structures produce an SVG drawing

When every box is filled but no Unicode character matches, Insert is still
enabled. The composer draws the IDS layout as SVG (`composer_svg`), writes
`character_composer_result.svg` (beside the usual result file), and puts the
SVG on the clipboard (`image/svg+xml` + plain text). Encoded matches still
insert as text through the IME as before. Office plugins (Word first) pick up
the clipboard drawing; LibreOffice / ONLYOFFICE wiring comes next.

Unit-tested (`composer_svg_test`); dialog Qt tests not linked on this Mac.

#### Character composer: Overlap (⿻) now looks like an overlap

The twelfth layout drew as a plain square and opened two fields stacked as
top/bottom halves, which looked like Above / below. It now draws two dashed
squares offset diagonally so they overlap, in the palette icon and in the
editor, with the first part at the upper left and the second at the lower
right. Only the geometry changed (`layout_geometry.cc`); the CHISE IDS data
says that the parts overlap but not where, so the drawing is schematic. About
300 characters use ⿻ at the top level (中 ⿻口丨, 大 ⿻一人, 乘 ⿻禾北).

Built and unit-tested on Linux (`layout_geometry_test`); not viewed in the
running dialog.

#### Character composer (Linux): build a character from its parts and insert it

The toolbar's character-composer button used to open zi.tools. On Linux it now
runs `mozc_tool --mode=character_composer`, a Qt dialog modelled on the composer
in the Grognard editor, limited to producing an encoded Unicode character.

- Pick one of the twelve IDS layouts (⿰ ⿱ ⿲ ⿳ ⿴ ⿵ ⿶ ⿷ ⿸ ⿹ ⿺ ⿻), type a
  component in each box, and the character that structure describes appears
  (`⿰言某` → 謀). A box can itself become a layout, to any depth: click a box,
  then a layout. Clicking the square's padding selects the outer layout again;
  × turns a nested layout back into one box (refused while two or more of its
  boxes are filled, so nothing is dropped silently).
- Matching also works across the forms of a radical (`⿰業刀` finds 𠟪, which the
  data records as `⿰業刂`), and is refused when two characters would share the
  reduced form.
- "Break apart" does the reverse: type 謀 and the layout fills in `⿰言某`.
- Insert prints the character on stdout; the toolbar reads it and commits it
  with `CommitToolbarText`. Copy puts it on the clipboard instead.
- New code: `src/composer_ids/` (operators, slot tree, IDS table; no Qt, no UI),
  `src/gui/character_composer/` (dialog, shape geometry shared by the square and
  the palette icons, EN/FR/JA translations). BSD-3-Clause.
- **Licence note.** The lookup data (`src/data/character_composer/ids_table.tsv`,
  101,298 pairs, and `radical_forms.tsv`) comes from the CHISE IDS project and is
  GPL-2.0-or-later. Rebuilt from upstream (cjkvi-ids `86b4d16`, chise/ids
  `ac35413`) by `build_ids_data.py`, a Python port of Grognard's two build
  scripts; the same inputs reproduce Grognard's table except for one Extension H
  entry upstream has since corrected. It is installed as plain files in
  `<server dir>/character_composer/` and read at run time; it is never compiled
  or linked into a binary, so the code stays BSD. The licence text and a README
  ship beside it, and `packaging/linux/data/copyright` and `credits_en.html` list
  it. Without the files the dialog still builds IDS strings; only the lookup is
  unavailable.
- Tests: `//composer_ids:all` (fixture tables, no GPL data), `//gui/character_composer:all`
  (offscreen Qt), and the manual `//composer_ids:ids_table_real_data_test`.
- **Windows and macOS: written, not built or run.** The result goes back through a
  file instead of a pipe (`composer_ids/composer_result.*`: the tool writes the
  character to `--result_file`, or on macOS to
  `<user profile>/character_composer_result.txt`, just before it exits; the input
  method reads it once the tool has exited, accepts at most 32 bytes of valid
  UTF-8, and deletes the file). The tool half is covered on Linux by
  `character_composer_libmain_test`, which drives `RunCharacterComposer()` offscreen
  and checks the file.
  - Windows: `TipTextService::LaunchCharacterComposer()` (`tip_text_service.cc`)
    starts `marinamoji_tool.exe --mode=character_composer --result_file="<temp>"`,
    waits for the process on a timer of the renderer callback window (so no worker
    thread outlives the DLL), then inserts the text through the same path as a
    Symbols Palette click. `OPEN_CHARACTER_COMPOSER` calls it instead of opening
    zi.tools. The installer ships `character_composer\` (the two TSV files, the
    GPL text and the README) beside the server (`installer_marinamoji_64bit.wxs`,
    `installer.bzl`, `build_installer.py`).
  - macOS: new `CharacterComposer.app` (`character_composer_macos`) in
    `Resources`, data in `Resources/character_composer`. The toolbar button
    (`composerClicked:`) opens the app, watches for it to quit, and commits the
    result with `outputResult:`, retrying for 3 s while the text field's
    controller becomes active again. `fix_qt_bundled_paths.sh` and
    `tweak_installer_files.py` list the new app.
  - Signing: nothing new to sign. On macOS `CharacterComposer.app` is signed with the
    other nested tool apps (the release `CODESIGN` define, then
    `fix_qt_bundled_paths.sh`, which now lists it); notarization is the first real
    test, so run `codesign --verify --deep --strict marinaMoji.app` on the first signed
    build. On Windows it is a mode of the existing `marinamoji_tool.exe`, already in
    the MSI, and the data files are plain text.
  - To check on each platform: button opens the dialog; Insert puts the character
    in the focused field; closing the dialog inserts nothing; a second click while
    open only raises the window; the data directory is present in the installed
    product.

#### Character composer toolbar button (placeholder)

New toolbar button right after the dictionary one, on macOS, Linux, and
Windows. For now it only opens <https://zi.tools/> in the default browser; a
real character composer comes later.

- Icons: `toolbar_composer_{light,dark}` (SVG for mac/Linux, pre-rendered PNGs
  at 24/36/48 px for Windows, listed in the WiX manifest).
- Windows: the renderer is locked down and cannot open a browser, so the click
  sends `OPEN_CHARACTER_COMPOSER` to the TIP, which opens the URL itself.
  macOS and Linux open it directly from the toolbar.

### Setup wizard, settings and palette

#### First-run setup wizard (EN/FR/JA)

Shown once for a brand-new profile: keyboard layout, conversion and live-conversion
choices, the two-step Enter option and a few preferences, then it writes the
configuration. A profile that already has `config1.db`, `user_dictionary.db`,
`history.db` or `cform.db` counts as existing and never sees it; an atomically created
`setup_wizard_shown` directory in the profile keeps concurrent IME processes from each
launching it (delete the profile or that directory to see it again). The font sizes are
scaled on Windows and Linux so the pages fit without scrolling. Not yet verified on any
platform beyond compiling in CI.

#### Two-step Enter (experimental)

An optional setting, off by default, in the setup wizard and the configuration dialog:
after a reading is converted the first Enter accepts it and leaves it underlined, the
second inserts it. It now applies after any conversion, not only when the candidate window
is open. Unconverted kana still inserts on one Enter. Labelled experimental in the wizard
and the settings panel (English, French, Japanese). Not verified in a real host; see #95.

#### Odoriji: the missing 〻〱〲〳〴〵

〻〱〲〳〴〵 (including the vertical 〳〴〵) are in the palette and the Symbols tab, and are
offered when converting おどりじ. Not verified in a real host.

#### Odoriji palette no longer opens in direct input mode

`Session::ShowOdorijiPalette` is a no-op in direct input mode. Nothing consumes
the palette's selection there, so it used to open and follow the cursor,
doing nothing, until the mode changed. The macOS shortcut still turns the IME
on first, so it opens the palette in the current composition mode as before;
only the toolbar and menu paths are blocked in direct mode.

#### Live conversion off by default at install

`use_live_conversion` now defaults to false (kana until Space). New installs
and profiles that never saved the option start in Manual mode; Preferences →
Misc → Initial conversion mode, the toolbar button, and Ctrl+Shift+6 still
turn it on. Profiles that already saved Automatic keep that setting.

#### Composer toolbar icon: back to white 日 strokes on navy

The previous macOS fix split the artwork so the 日 counters became white boxes,
which changed the look (navy lines on white). Restored the original single-path
artwork with `fill-rule:evenodd` instead: the half-fill is navy, the 日 strokes
are knocked out to white, and the counters stay navy; 月 is unchanged. Windows
PNGs restored to the original renders. Checked with an NSImage render.

#### Keyboard Shortcuts moved from the toolbar into menus

The toolbar had too many buttons, so the Keyboard Shortcuts button is gone on
every platform; the window itself is unchanged.

- **Windows:** the toolbar's right-click menu already had *Keyboard Shortcuts*.
  It is now also in the taskbar input-indicator (language-bar) menu, so it is
  reachable with the toolbar hidden. New `TipLangBarCallback::kKeyboardShortcuts`
  and `TipEditSession::ToggleShortcutsWindowAsync` (flips the focused context's
  shortcuts-window flag, as the renderer's click does); strings added for
  Japanese and English.
- **macOS:** *Keyboard Shortcuts* added to the input-method menu
  (`MozcShortcutsWindowShow`).
- **Linux:** *Keyboard Shortcuts* added to the ibus panel menu
  (`Option.KeyboardShortcuts`, handled in `MozcEngine::PropertyActivate`), with
  French and Japanese translations.
- The `toolbar_shortcuts` icons are no longer used by any toolbar; the files are
  still shipped. Not built or run; whether the Windows window opens when the
  toolbar is hidden needs checking on a real machine.

#### Live conversion toolbar toggle (Apple-like preedit)

Optional **live conversion** (automatic conversion): while composing, the top
realtime conversion (REALTIME_TOP) is shown in the underline instead of raw
kana. **On by default** for new installs (together with shin, the default kanji
style); switch it off for kana-until-Space typing.

- Toolbar button on macOS, Linux, and Windows. Toggling it saves the setting
  (`use_live_conversion`), so it persists across sessions like shin/kyu does.
- Preferences → Misc → **Initial conversion mode** (Automatic / Manual) sets the
  start-up value, next to **Initial kanji style**. It replaces the old
  "Use live conversion" checkbox on the Suggest tab, and is shown on Windows too
  (the kanji-style row is still Linux/macOS only).
- The saved default flipped from off to on: installs that never set the option
  (for example release-candidate testers) now start in automatic mode.
- Default shortcut **Ctrl+Shift+6** (also **Ctrl+Shift+L** in the keymap
  TSVs); remappable under Preferences → Shortcuts with the other number-row
  actions. Older profiles that only store six bindings get the new row when
  slot 6 is free.
- Manyōshū mode keeps live conversion: kanji stay in the underline; leftover
  kana are still shown as katakana.
- Enter commits the live surface; Space promotes/refines it (single-segment
  cycles candidates; multi-segment runs full Convert for segment focus).
- Distinct from **Use realtime conversion**, which only fills the suggestion
  list.

### Windows

#### Windows: the TIP starts every thread in Hiragana

`Activate` turns the IME on in Hiragana (and the session starts in precomposition)
instead of copying TSF's usually closed state. The toolbar and Symbols Palette are kept
up, and an IME-off is ignored, while the palette is open, so opening it no longer snaps
the mode indicator to Direct. If TSF refuses the open or mode change, the input mode
manager follows what TSF holds. Not yet verified on Windows: that the palette's "open"
flag always clears when it closes (#93).

#### Windows: the composer's drawing reaches office plugins

The Windows IME starts the composer with a temporary `--result_file`, and the
composer wrote the SVG only beside it, where no plugin looks. It now always
writes `character_composer_result.svg` in the user-profile directory too (the
copy beside the result file stays). This is why the LibreOffice extension never
inserted a drawn character on Windows.

#### Windows / Linux: character composer Insert reaches the document again

Two delivery bugs, one per platform; macOS already retried until a controller
was active.

- **Windows:** `Process::SpawnProcess` never wrote the new process id into
  `*pid`. `LaunchCharacterComposer` then called `OpenProcess(0)`, failed, and
  immediately deleted the empty temp result file — so Insert closed the dialog
  but the TIP never saw the character. The pid is set from `CreateProcess`
  now, and insert is retried for a few seconds while the document regains
  focus.
- **Linux:** the composer's Qt window steals IBus focus; `CommitToolbarText`
  ran on FocusOut and the client dropped the text. Commits now wait until
  `FocusIn` (same ~3 s retry budget as macOS). Symbols Palette is unchanged
  (it never takes focus).

Not built here (no Windows toolchain; Linux ibus headers missing on this Mac).

#### Windows / macOS / Linux: Symbols Palette Odoriji tab inserts again

A follow-up to "odoriji palette no longer opens in direct input mode". That
change made `SHOW_ODORIJI_PALETTE` a no-op in Direct, so the Symbols Palette
Odoriji tab's old `SHOW` then `SUBMIT_CANDIDATE` pair never armed the list and
clicks inserted nothing (other tabs still worked via `INSERT_SYMBOL_TEXT`).
The tab now sends `INSERT_ODORIJI_DEFAULT` with the clicked index: the mark is
inserted and becomes the Ctrl+Shift+1 default, in any mode including Direct.
Same path on Windows, macOS, and Linux. Session unit-tested; Windows TIP /
renderer not built here.

#### Windows: odoriji candidate list and Symbols Palette odoriji insert (#80)

Ctrl+Shift+2 opened the odoriji candidate list, but arrows, Space, and clicks
did nothing; the Symbols Palette opened but its Odoriji tab also failed to
insert. Two Windows/session gaps:

- **Candidate window click/hover.** The renderer sends `SELECT_CANDIDATE` /
  `HIGHLIGHT_CANDIDATE`. Odoriji commit lived only under `SUBMIT_CANDIDATE`,
  and highlight went through the converter path (inactive for this list), so
  clicks and mouse-move were no-ops. `SelectCandidate` / `HighlightCandidate`
  now call `OdorijiPalette::TryCommitCandidate` /
  `TryHighlightCandidate` when the palette is open. `DoNothing` also keeps
  overlaying the list while it is visible so TestSendKey / no-op paths do not
  wipe `last_output` on Windows.
- **Symbols Palette Odoriji tab.** `SendShowOdorijiPaletteAndSubmit` sends
  `SHOW_ODORIJI_PALETTE` then `SUBMIT_CANDIDATE`, but the Windows
  renderer→TIP allowlist rejected both. They are allowlisted, handled in
  `OnRendererCallbackAsync`, and applied with a **synchronous** edit session
  so SHOW finishes before SUBMIT (SUBMIT needs the palette already visible).

Not built on this machine (no Windows toolchain here). Re-test on Windows:
Ctrl+Shift+2 → Space/arrows move highlight, Enter/1–8/click insert; Symbols
Palette → Odoriji tab click inserts and sets the Ctrl+Shift+1 default.

#### Windows file versions now rise between release candidates

The Windows MSI replaces an installed `.exe`/`.dll` only if the new file has a
higher file version. The fourth version field ignored the `-rcN` suffix, so
`0.0.18-rc1` and `-rc2` (and the final) had identical binary versions:
upgrading rc1 to rc2 refreshed the unversioned files (icons) but left the old
program files running — the Windows toolbar showed the new live-conversion icon
next to the old Settings button.

`build_tools/mozc_version.py` now maps `X.Y.Z[-rcN]` to
`(major*10000 + minor*100 + patch) * 16 + slot`, with slot = rc number (1-14) for
an rc and 15 for the final: `0.0.18-rc1` -> 289, `-rc2` -> 290, `0.0.18` -> 303.
Always rising, rc below its final, and above every value the old scheme gave
(0.0.17 -> 17, 0.0.18-rc1/-rc2 -> 18), so existing installs upgrade normally.
Limit: X.Y.Z below 0.41.0 (16-bit field); other suffixes, rc0 and rc15+ fail the
build. Installs of rc1/rc2 stay on stale binaries until they move to the next
release built with this change. Tests added; not built on Windows.

### macOS

#### macOS: circumflex and trema dead keys compose again in Direct input (#83)

Switching from AZERTY to marinaMoji keeps the AZERTY layout, but macOS still
holds the dead key after the input method has seen ^. The vowel is swallowed
by that pending accent, so ê and ë never appear. Direct input now composes the
accent itself and, once that is stored, reads the key's character to clear
macOS's copy of the dead key so the vowel arrives. Shift+¨ is no longer
treated as Shift pressed alone, which was leaving Direct before the vowel.
Ctrl / Option / Command chords are unchanged, and a vowel that completes the
Right Shift macron still goes to marinaMoji. Verified locally with ABC-AZERTY
in Direct (`^`+`e` → ê, Shift+`^`+`e` → ë).

#### macOS: character composer follows the system's preferred languages

A French-system user got the composer in Japanese while another Mac, set up
the same way, showed French. The Qt tools' bundle declared only a Japanese
development region and no localizations, and Qt's locale list can be narrowed
to what the bundle declares. `GuiUtil::InstallTranslator` now tries the
preferred languages from `CFLocaleCopyPreferredLanguages` in order before
falling back to `QLocale::system()`, and `mozc_tool_info` declares
`CFBundleLocalizations` (en, fr, ja). This applies to every Qt tool, not just
the composer. Not yet confirmed on the affected Mac.

#### macOS: a pinned Symbols Palette stays open when you click away

`windowDidResignKey:` always called `dismissPalette`, so "Pin palette" only
kept the window open after inserting a symbol — clicking the document (or
another app) still closed it. Same idea as the earlier Linux FocusOut fix:
when Pin is checked, ignore focus loss; Escape still closes. Symbol clicks
now prefer `g_active_controller` so inserts go to the field that currently
has focus after you click away. Not built or run.

### Linux

#### Linux: hide the toolbar while the character composer is open

On GNOME the composer and toolbar both run as XWayland. When Insert closed the
composer, focus often returned to the toolbar instead of Wayland-native gedit,
so IBus never saw `FocusIn` and Unicode Insert was dropped. Opening the
composer now hides the toolbar (and symbols palette); it is shown again after
a successful flush, when retries end, or if the composer is cancelled.

After Insert, raise the app that last had IME focus. Ubuntu Text Editor uses
D-Bus `Application.Activate`; classic gedit must not (that opens a new empty
tab) — it gets AT-SPI `grab_focus` on an existing window instead. XWayland
apps like Cursor already regain focus once the toolbar is hidden.

#### Linux: composer Unicode Insert retries IBus flush; office plugins as backup

After queueing a Unicode character for `FocusIn`, the toolbar retries a flush
for ~3 s while the engine is focused (covers FocusIn that arrived before
stdout was read). The composer also writes the character to the profile
`.txt` and to ONLYOFFICE `composer_result.js` (`text` field) so LibreOffice /
ONLYOFFICE plugins can insert when IBus is late — IBus remains the path for
apps without a plugin.

#### Linux: toolbar on GNOME Wayland uses XWayland even if GDK_BACKEND is set

Ubuntu exports `GDK_BACKEND=wayland`. The toolbar’s “prefer X11” helper used to
skip when that variable was already set, so the bar stayed on native Wayland:
it could take IME focus, would not stay a floating dock, and drag failed.
It now overwrites `GDK_BACKEND=x11` when `DISPLAY` is available (same idea as
the character composer’s `QT_QPA_PLATFORM=xcb`), and `IsWayland()` / `IsX11()`
follow the real GDK backend instead of only `XDG_SESSION_TYPE`.

#### Linux: character composer Unicode Insert waits for a real FocusIn (#92)

Stay-on-top via XWayland fixed the buried window. An attempt to also
`XSetInputFocus` the previous window on Unicode Insert broke Insert entirely on
Wayland-native editors (gnome-text-editor): focus hit an XWayland window, IBus
treated the commit as done, and the character was dropped. Unicode Insert now
only queues until the document’s real `FocusIn` (click the editor if needed);
SVG Insert still restores X11 focus for Writer / ONLYOFFICE.

#### Linux: the character composer runs through XWayland on Wayland (#91, #92)

Under a Wayland session the composer used Qt's native Wayland backend, where a
window has no global position. The IBus candidate window (drawn by the xcb
renderer) opened far left of the caret, and `WindowStaysOnTopHint` and
`raise()` are ignored, so the document hid the composer and the toolbar button
could not bring it back. The composer now sets `QT_QPA_PLATFORM=xcb` when
`DISPLAY` is available, as the renderer already does; an explicit
`QT_QPA_PLATFORM` still wins. Not yet tried on a Wayland desktop.

#### Linux: character composer Insert into LibreOffice is less flaky

The composer's Qt window steals IBus focus. Insert already retried
`CommitToolbarText` for ~3 s waiting for `FocusIn`, but LibreOffice often
hands focus back later (or only after a click in the document), so the
character was dropped. The text is now kept on the engine and flushed on
the next `FocusIn` (up to 60 s). Matches the "sometimes works" pattern
when the user happened to click back into Writer in time.

#### Linux: Symbols Palette can be dragged and no longer looks permanently grey

The palette reused the toolbar's "no dock" hints, including X11
`override_redirect` (unmanaged → titlebar drag does nothing) and
`accept_focus=false` (themes paint `:backdrop`, so it looked deselected). It
is now a keep-above utility that still refuses keyboard focus, with its own
header-bar drag (manual move, same idea as the toolbar) and CSS so `:backdrop`
keeps the active colours. Not built or run.

#### Linux: Backspace after kana commit still crashed some terminals (#36)

Follow-up: the earlier “only delete when preceding text is non-empty” gate
still crashed. Wayland can report preceding text while GTK has no real
surrounding buffer, and `delete_surrounding_text` then SIGSEGVs gnome-terminal
(LP#2051381 / mutter#3102); synthetic `forward_key` is the other killer (key
loop). Echo-back Backspace now matches upstream Mozc by default: decline the
key and let IBus deliver the real Backspace — no delete, no synthetic forward.
The SendKey-failure fallback and the stale-surround Left injection follow the
same rule. `MARINAMOJI_IBUS_ECHO_BACK_FORWARD=1` restores the old
delete-or-forward behaviour for A/B testing only.

Linux-only; not compiled locally (macOS has no ibus headers). Re-test: in
gnome-terminal, かねとも → 兼倶 → Enter → Backspace (terminal stays up; the
character deletes). Debug log should show `engine.echoback decline_passthrough`.

#### Linux: defer the odoriji candidate window until it can be placed (#25)

Opening Odoriji from the IME menu (and typed odoriji / Ctrl+Shift+2 with no
caret yet) used to paint the candidate window at a zero or stale rect and then
move it — a quick corner flash, or a jump after FocusIn.

- **IME menu:** never paint in `PropertyActivate`. Stash the Output in
  `deferred_candidate_output_` and show it once on FocusIn or a usable
  `set_cursor_location`. An 80ms timeout covers apps that do not bounce focus;
  it is skipped if FocusOut already ran, so we do not paint while the panel may
  own the caret. The old re-SHOW round-trip is removed.
- **Typed / Ctrl+Shift+2:** `UpdateAll` defers the same way when
  `EnsureUsableCursorArea` fails; `MaybeFlushDeferredCandidateWindow` paints
  on the first usable caret report.

Linux-only; not compiled locally (macOS has no ibus headers). Re-test: IME-menu
Odoriji on gedit (no corner flash); Ctrl+Shift+2 as first key in a fresh
Firefox/LibreOffice window (appears at caret once, not in the corner first).

#### Linux: a pinned symbols palette stays open when focus moves to another window

`MozcEngine::FocusOut` closed the symbols palette unconditionally, so the
"Pin palette" checkbox only took effect after clicking a symbol
(`OnSymbolButtonClicked`) and the palette still vanished whenever you clicked
into another window.

- `MozcToolbarHideSymbolsPalette(bool force = false)` now does nothing while
  the palette is pinned unless `force` is true. Focus-out uses the default, so
  a pinned palette stays; the toolbar's delayed hide is skipped with it, as it
  already was for any visible palette.
- Escape passes `force=true`, so it still closes a pinned palette (the palette
  never takes keyboard focus, so Escape is the only keyboard way to close it).
- Not built or run.

### Release process and CI

#### Release CI: Windows version check finds the tool by its marker, not its name

rc10, rc11 and rc12 all failed on Windows in "Verify product version in build"
(the build and the MSI were fine): the step looked for `mozc_tool.exe` /
`marinamoji_tool.exe` under `bazel-out`, and neither name is what Bazel leaves
there (the final file is a symlink named after the target, under another
configuration). The step now checks every `.exe` built in `gui/tool` and passes
when one carries the `marinaMoji-product-version=<version>` line from
`version.cc`; on failure it lists what is there. Checked against a simulated
output tree only: it can run for real only on a tag.

#### CI: character composer Qt tests only run on Linux

`character_composer_dialog_test` and `character_composer_libmain_test` link
Qt, which only the Linux test job provides (on macOS the Qt frameworks are
linked by the app bundle, so a plain `cc_test` failed with undefined `QWidget`
symbols; the Windows x64 job builds no Qt). Both are now
`target_compatible_with = linux`, like `github_update_checker_test`, and the
Windows x64 test job skips `//gui/character_composer/...` as arm64 already
did. `WorksWithoutDataFiles` now expects Insert to be enabled (SVG drawing)
when no data files are found, matching the SVG-export change below.

### Release candidate history

- 0.0.18-rc1 to rc7, rc13 and rc14 were published; rc8 to rc12 were tagged but never
  published (the new "Verify product version in build" step failed every build job, then
  on Windows; rc12's macOS jobs were also cancelled waiting for a hosted runner).
- 0.0.18-rc15 was tagged but never published: the Windows file-version scheme
  (`_MarinaWindowsRevisionFromVersion`) has 14 rc slots per patch version, so it failed
  both Windows builds. The slots start again at the next patch version, hence
  0.0.19-rc1 (revision 305, above rc14's 302).
- 0.0.19-rc1 and rc3 were published. rc2 was never published (its first macOS build
  failed on the nested `SetupWizard.app`, and the retry sat in the runner queue).

## v0.0.17 (2026-10-16)

### The Windows installer registers the sync task even when started unelevated (#46)

On a managed x64 machine (domain admin account) installing the MSI by double-click left no
`marinaMoji Sync` task: the installer ran, `RegisterSyncTask` returned success, and nothing
was registered, so there was no sync daemon and therefore no update check. The same repair
run from an elevated PowerShell registered the task and started it. Cause: `RegisterSyncTask`
runs impersonated as the installing user, and when the installer is started unelevated the
impersonated token is not elevated; Task Scheduler needs elevation to create a
logon-trigger task, the error was swallowed (`Return="ignore"`), and nothing was logged.

- New `RegisterSyncTaskForLoggedOnUser` action, run as SYSTEM right after `RegisterSyncTask`,
  registers the task for the logged-on user (`[%USERDOMAIN]\[LogonUser]`, passed as
  CustomActionData) only if the task still does not exist, then starts it. A working first
  attempt is left untouched. `RegisterLogonTask` gained an optional `user_id`, and
  `IsTaskRegistered` is new (`win32/base/task_scheduler_util`).
- Both registration attempts now write their HRESULT to the installer log
  (`msiexec /l*v`): look for lines starting `marinaMoji:`. Seen on the x64 machine:
  `RegisterSyncTask as the installing user failed, HRESULT 0x80070005` (access denied).
- The SYSTEM action now always registers (updates) the task for the logged-on user, not only
  when it is missing. Seen on a private x64 laptop (v0.0.17-rc5): an old install had left a
  task with Task Scheduler's defaults (no author, no trigger delay, "do not start on
  batteries"), the unelevated update could not replace it, and on battery the daemon sat
  `Queued` and never ran. Started by hand the daemon was fine. Deployment-tool installs with
  no interactive user (SYSTEM, machine account) are skipped.
- The daemon refresh no longer depends on that first attempt succeeding: the old daemon is
  stopped either way, and the SYSTEM action starts the task whether it just registered it or
  found it already there. (v0.0.17-rc4 only did this when the first attempt succeeded, so on
  such a machine a repair or update left no daemon running until the next sign-in.)
- `RegisterSyncTaskRollback` runs as SYSTEM so it can delete a task SYSTEM created.
- Not built or run on Windows here (Windows CI compiles it); the x64 machine that showed the
  problem needs a double-click install of the next release to confirm. Uninstall still removes
  the task as the impersonated user; check it removes a task registered by the fallback.

### The updaters find the x64 MSI and the Intel .pkg (2026-10-16)

On an x64 Windows machine "Check for updates…" and the update offer sent the user to the
releases page instead of downloading, because the updater looked for an asset whose name
contains `x64` while the MSI is published as `marinaMoji-<tag>-windows-x86_64.msi` (`x64`
is not a substring of `x86_64`). The macOS Intel package had the same problem (`intel64`
versus `macos-x86_64.pkg`). `AssetMatchesArch` in `base/marina_github_releases.cc` now also
accepts `x86_64` (and `amd64`, `aarch64` for ARM). The unit tests used made-up names
(`-x64.msi`), so they never caught it; the new ones use the real asset names and fail on the
old matcher. Found while testing the x64 MSI (#46). Existing x64 installs cannot update
themselves into the first release that contains this; they need a manual install once.

### Windows MSI adds a Start menu entry (2026-10-16)

Microsoft Store certification (10.1.2.10) failed the listing because the
installed product could not be found in the app list or on the desktop: the MSI
registered the input method but created no shortcut. The MSI now installs an
all-users Start menu shortcut, "marinaMoji Preferences", that opens the
preferences dialog (`marinamoji_tool.exe --mode=config_dialog`). The fix takes
effect in the next release; the Store submission must then be updated to that
release's MSI.

### Updaters delete the installers they downloaded earlier (#74) (2026-10-16)

Each in-app update left its `marinaMoji-update-<tag>.msi` (Windows, ~27 MB) or
`.pkg` (macOS Preferences path) in the user profile directory, so a Windows VM
that had updated eight times held over 200 MB. `base/marina_update_cleanup.h`
deletes a file named `marinaMoji-update-<tag>.msi|.pkg` once its tag is not newer
than the running version (compared with `marina_semver`; a download of a newer
release is left alone, and names or versions that do not parse are never
touched). It runs at the start of the Windows sync check (logged in
`marina_update.log` when it removes something) and of the Preferences check on
macOS and Windows. The macOS background helper and `marina_auto_update.mm`
already deleted their own package. Unit-tested (`marina_update_cleanup_test`);
the Windows and Preferences call sites are not run on a real machine yet.

### An update now restarts the sync agent, so it runs the new code (#63) (2026-10-15)

After an in-place update the sync agent, which on Windows also hosts the update
check, kept running the code it had started with until the next sign-in or login:
on Windows the installer replaced `marinamoji_sync.exe` but left the old process
alive (observed: its start time was before the install while the cache service,
renderer and server were restarted), so once the 24 h offer hold expired it would
have offered a release that was already installed again; on macOS the postinstall
stopped the converter, renderer and the IME but not Sync (observed: the same Sync
PID through two silent updates).

- **Windows:** the installer's `RegisterSyncTask` custom action (which runs just
  before `InstallFinalize`, after the files are in place) now terminates the
  installing user's running `marinamoji_sync.exe` and starts the task again
  (`TaskSchedulerUtil::RunTask`, new). Other users' daemons keep running until they
  sign in (the open fails; they are not touched). The process is ended with exit
  code 0 so Task Scheduler does not add its own restart attempt. `UnregisterSyncTask`
  (uninstall and rollback; it is skipped on upgrades) also stops the daemon, so a
  locked executable no longer blocks removal. Starting the task can fail when the
  installing user is not the one logged on; that is ignored.
- **macOS:** the postinstall now also runs `killall marinaMojiSync` next to the
  converter and renderer. The health check that follows starts the app, which
  starts Sync again (`EnsureSyncAgentRunning`, re-registering first if launchd
  reports a stale launch constraint). Checked on this Mac with the same steps:
  stop Sync, restart the app, Sync is running again with a new PID (45848 became
  74987).

The Windows C++ compiled in CI on both architectures (`CI for Windows` on `bd99dcd`:
x64 and ARM64 builds and tests passed).

**Validated in real installer runs (#68, v0.0.16 to v0.0.17-rc1, 2026-10-16):** on a
Windows 11 ARM VM the sync process was replaced during the update with no sign-out
(PID 10204 became 1696), the new daemon reported `0.0.17-rc1 is up to date` with no
popup, an update over v0.0.16 with no daemon running left the task running with a new
process, and uninstalling left no `marinamoji_sync.exe` behind (the uninstall restart
prompt is by design: the installer's `ScheduleReboot`, not the daemon). On macOS the
Sync PID changed during the in-app update (74987 became 5955) and stayed running with
no `spawn failed`. The sync process is ended abruptly, so an update that lands in the
middle of a sync could cut it short.

### macOS: the unused ActivatePane installer plugin is deleted (#65) (2026-10-15)

It stopped being shipped in `ccb106a3f` (and a clean-VM control run showed it never
added marinaMoji to the input sources anyway), but its source and Bazel targets were
still built into every release. Removed: `src/mac/ActivatePane/` (source, xib,
en/fr/ja strings), the `activate_pane` and `activate_pane_lib` targets and the
`:activate_pane` input of `zipped_installer_files` in `mac/BUILD.bazel`, its entry in
`InstallerSections.plist`, its file-move in `mac/tweak_installer_files.py`, and the
stale references in `docs/LOCALIZATION.md`, `mac/README.md` and a comment in
`gui/base/stats_config_util.cc`. Left alone: `DevConfirmPane` (dev channel), the
section-list file (still moved for the non-marinaMoji path), the unused Packages-app
template `mac/installer/Mozc_template.pkgproj` and the upstream design note
`docs/design_doc/mac_version.md`, which still mention it. Checked: buildifier, and the
file-moving script on layouts without the plugin for both the marinaMoji and the stock
paths. The real package build is exercised by the macOS CI (`bazelisk build package`).

### macOS: an installer cannot enable the parent input source; the enable-order theory was wrong (2026-10-15)

The v0.0.16 install log from a clean macOS 27.0.1 VM (the status logging added in
v0.0.16 did its job) shows `TISEnableInputSource(org.mozc.inputmethod.Japanese): 0`
(success) for the parent, then three retries, each `0`, and the parent still reported
`enabled=0`; `TISSelectInputSource(...base)` returns `-50`; all five modes report
`enabled=1`. So enabling modes first and the parent last, with retries, changes
nothing, exactly like the v0.0.14 control with the plugin: macOS only lets the user
add a third-party input method (System Settings > Input Sources > +). Registration
works and the source is offered under "+" at once. The earlier "parent enabled=0 vs
enabled=1" difference was just that the maintainer's own Mac had it added by hand.
Tested on macOS 27 only; older versions may let `TISEnableInputSource` work, so the
enable/select calls stay.

Cleanup (done, in the next release): `RegisterInputSource` (`mac/main.mm`) is back to a
single pass in the order macOS lists the sources, without the three parent retries (about
3 seconds per clean install, to no effect) and without the modes-first/parent-last
ordering that did not help; it keeps the per-call `TISEnableInputSource` /
`TISSelectInputSource` status logging that settled the question, and selects only the
base mode (the parent is not select-capable). The calls stay for macOS versions that may
still honour them. Closes the "does the installer activate it" question (#66); the manual
step is explained on the installer's last screen. Compile-checked only.

### macOS: first installs never add marinaMoji by themselves, so the last screen says what to do (2026-10-15)

A control run settles the question the plugin removal raised. On the same clean VM
snapshot, the **v0.0.14** package (with the ActivatePane plugin, "activate" chosen)
behaves exactly like v0.0.15: everything works, but marinaMoji is only offered under
"+" in System Settings > Keyboard > Input Sources and has to be added by hand. So
removing the plugin did not cause it, and the plugin never did that job. The earlier
"parent entry enabled=0" reading is therefore a symptom to investigate, not a
regression, and the enable-order change already on `master` is an unproven
experiment (kept for its per-call status logging, which will show what macOS
answers).

Since a new user always has to add it, the Conclusion page (en/fr/ja) now says so
plainly: *add it under System Settings > Keyboard > Input Sources > Edit… > + >
Japanese > marinaMoji > Add*, already there when updating, with the logout advice
kept as a fallback. Before, it only said "if it does not appear, log out and add it",
which buried the one step every first install needs. The French menu name was checked
on a French Mac: it is "Méthodes de saisie" (not "Sources d'entrée", the earlier wording).

### macOS: enable the parent input source last (first install on a clean VM) (2026-10-15)

After a graphical install of v0.0.15 on a clean VM, marinaMoji was only offered
under "+" in System Settings > Keyboard > Input Sources and had to be added by hand.
The postinstall log (the registration code's own report after enabling) shows why it
is plausible: the parent entry `org.mozc.inputmethod.Japanese` (the top-level
"marinaMoji" the Settings list shows) was `enabled=0` while every mode was
`enabled=1`, whereas `marinaMoji --verify_input_source` on a Mac where it works shows
the parent `enabled=1`. macOS returns the sources in no fixed order, and on the VM
the parent was listed first, so it was enabled before its modes.

**Change:** `RegisterInputSource` (`mac/main.mm`) enables the modes first and the
parent last, in a freshly fetched list, retries the parent up to three times if it is
still reported disabled, and prints each `TISEnableInputSource` /
`TISSelectInputSource` status into the install log. **Unconfirmed:** this is a
hypothesis from one log; compile-checked only, not run (the registration needs a
real GUI session and cannot be linked on the authoring machine). It needs a clean-VM
install of the first release containing it (#62, #66). Whether the removed ActivatePane
plugin would have enabled the parent on the same VM was never measured.

### vm_trial_marinamoji.sh read the wrong preference for "enabled" (2026-10-15)

A clean-VM install reported `Enabled: (no marinaMoji)`, which I took to mean the
installer had not enabled the input source (bug #66, and a postinstall change that
waited for the setting to be saved). That was a misreading: the script looked only
at `com.apple.HIToolbox` `AppleEnabledInputSources`, which holds layouts and Apple's
own methods. A third-party method such as marinaMoji is enabled in
`com.apple.inputsources` `AppleEnabledThirdPartyInputSources`; on a Mac where
marinaMoji works it is absent from the HIToolbox list and present in the third-party
one, and the VM report's `ThirdParty:` line did contain `org.mozc.inputmethod.Japanese`.
The script now reports `Enabled: YES/NO` from the third-party list and labels the
other lines (`Selected` is the source in use right now, which is often another
layout). The postinstall change was never committed. What the VM user actually saw
in System Settings (already in the list, or had to be added) is still to be settled.

### macOS: the installer no longer triggers "install the command line developer tools" (2026-10-15)

On a clean VM the postinstall log contained `binary arch: xcode-select: note: No
developer tools were found, requesting install.` The postinstall ran
`/usr/bin/lipo -archs` to record the binary's architecture. `lipo` is one of the 78
hard-linked developer-tool shims in `/usr/bin` (link count 78; `file` and
`codesign` are real programs, link count 1), and on a Mac without the command line
developer tools, merely running it makes macOS offer to install them. Most users'
Macs do not have them, so every install and update, including silent ones, could
raise that dialog. Developer Macs hid it.

**Fix:** `mac/installer/postflight_template.sh`, `mac/diagnose_marinamoji.sh` and
`mac/vm_trial_marinamoji.sh` use `/usr/bin/file -b` (e.g. `Mach-O 64-bit executable
arm64`; a universal binary reports both architectures) instead. No other `lipo` call
exists in `mac/` or `base/`, and no other developer-tool shim is used by the
installer scripts. From the first release containing this (the fix is not in
v0.0.15). Not yet checked on a Mac without developer tools after the change.

## v0.0.15

### macOS: no more "this package needs to run a program" warning (2026-10-15)

Every macOS install showed a system dialog before anything else: *"Ce paquet exige
l'exécution d'un programme pour déterminer si l'installation est possible"*
(Annuler / Autoriser). It comes from an installer plugin inside the package,
`ActivatePane.bundle`, inherited from upstream Mozc (the final "activate marinaMoji
now?" pane). Confirmed by experiment: v0.0.13 and v0.0.14 packages both showed it,
and a copy of v0.0.14 with the plugin removed showed no warning at all.

The plugin had nothing left to do for marinaMoji: the postinstall already
registers, enables and selects the input source; the plugin's own launchd step
loads two `/Library/LaunchAgents` plists that no longer exist (the agents are
registered inside the app with SMAppService and the postinstall deletes the old
ones); its usage-statistics part only applies to Google's builds. The final
Conclusion page still tells the user to log out and in if the input source is not
listed.

**Change:** `mac/tweak_installer_files.py` leaves the plugin and
`InstallerSections.plist` out of marinaMoji (`oss`) packages; the stock-Mozc path
still includes them (checked with a simulated layout). `mac/build_package.py`
passes `--plugins` to `productbuild` only if `Plugins/` exists: verified that
`productbuild` builds fine without the option and **fails** if it names a missing
folder, so that guard is required. The plugin's source and Bazel targets are left
in the tree and still built (unused); delete them later if this holds. The real
package pipeline was not run locally; the first CI build of this change is the
test.

## v0.0.14

### macOS: "could not open it" shown although the Installer opened (2026-10-15)

With v0.0.12, Download & Install now opened the Installer, but an error
"Downloaded the installer but could not open it" appeared at the same moment. The
download itself had succeeded (no entry in `marina_update.log`, package on disk).
`MarinaOpenLocalPath` waits for `open` with `waitpid`, and Preferences is a Qt
application whose `SIGCHLD` handler can interrupt that call (EINTR) before the
status is collected; any `-1` was treated as failure. Most likely cause; not
reproduced from outside the app.

**Fix:** retry `waitpid` on EINTR, and treat ECHILD (already reaped elsewhere) as
success because `open` was launched. The silent helper's `RunCommand` got the
same EINTR loop. Also the dialog title said "Update download failed" even when
the failing step was opening the installer (this is why an earlier report called
it a download failure); it now says "The update could not be downloaded or
started" (fr/ja translated). Compile-checked only.

### Update checks every 6 hours; the same release is offered at most once a day (2026-10-15)

One 24-hour stamp used to do two jobs: spacing out checks and limiting how often
the popup appears. Left running overnight the Windows VM showed no popup for a
release published a few hours after its last check, while deleting the stamp gave
one at once (the designed throttle, not a failure), so a release could take up to
a day to reach anyone. Checking is one small request, so the two are now separate:

- **Check:** `kMarinaAutoUpdateCheckInterval` is 6 hours (was 24). The macOS
  UpdateHelper `StartInterval` is 21600 s (was 86400).
- **Offer:** new `marina_auto_update_offer` stamp ("<unix seconds> <tag>"). The same
  release is shown again only after 24 hours (`kMarinaUpdateOfferInterval`), whatever
  was answered, so "Later" does not nag every 6 hours; a different (newer) tag is
  never held back and is offered at the next check. The decision is a pure function,
  `ShouldOfferMarinaUpdateGiven`, with `marina_update_throttle_test` (6 cases, run
  and passing under Bazel). Used by the Windows sync-task check, the macOS popup and
  Preferences' automatic check on opening. A check the user starts by clicking
  "Check for updates" always shows its result.
- Not changed: the macOS popup still records a check before the request finishes (to
  stop concurrent activations fanning out), so a failed request still uses that
  6-hour slot; the Windows check records only completed checks.

### Windows: signed MSIs are mirrored for the Store automatically (2026-10-15)

`marinaMoji/downloads` mirrors the signed Windows MSIs on GitHub Pages at stable,
direct (non-redirecting; verified HTTP 200) URLs, which the Microsoft Store
needs. Adding a release meant editing `versions.txt` there by hand, and the
workflow's signature check only grepped each MSI for the text "DigitalSignature",
which shows a signature exists, not that it is valid or ours.

- **Automatic:** `scripts/sign-windows-release.mjs` now adds the tag to
  `versions.txt` in the downloads repo after a verified `--upload`. It is done
  there rather than by a GitHub event because signing is the one interactive step
  (Certum SimplySign) and uploading release assets fires no workflow event.
  Prereleases and drafts are skipped; a failure only warns (the release is
  already published). `--mirror-only <tag>` mirrors an already-signed release
  without signing again; it checks the MSIs are signed first and is idempotent.
- **Stricter:** the downloads workflow now runs `osslsigncode verify` against a
  pinned public Certum CA bundle (`ca/verify-bundle.pem`) with timestamp
  verification, and requires the signer to be "Open Source Developer Daniel
  Patrick Morgan". The first attempt matched only Homebrew's subject format and
  wrongly rejected valid signatures on Ubuntu (caught by the live run; no
  deploy happened, the old site stayed up); it now accepts both formats. Tested
  with signed (accepted) and unsigned, imposter-name and CA-certificate subjects
  (rejected).
- **Docs:** README and SECURITY no longer promise "signed MSIX packages" for the
  Store. A Store listing, if done, would be the signed MSI; the earlier decision
  entry ("Windows ships unsigned; Microsoft Store ruled out") predates Certum
  signing. No Store submission has been made, and whether certification accepts a
  system-wide text-service installer is untested.

## v0.0.13

### macOS: the sync agent can fail to launch after an upgrade (launch constraint) (2026-10-15)

After updating to v0.0.12 in-app, `launchctl list` showed the sync agent with
exit status 78 and `launchctl print` said `job state = spawn failed`, `last exit
code = 78: EX_CONFIG` and `needs LWCR update`. SMAppService pins each item's
launch constraint (LWCR) to the binary's cdhash when it is registered; the
upgrade replaced the binary, launchd kept the old constraint and refuses to
start the job. The code is correctly signed and notarized (verified), so this is
not a signing problem. v0.0.12's restart logic only handles "loaded but not
running" and `kickstart` cannot fix a stale constraint, so it does nothing here.

**Fix:** `mac/main.mm` treats a job in the `spawn failed` / `needs LWCR update`
state like an unloaded one and unregisters and registers it again, which
refreshes the constraint. `vm_trial_marinamoji.sh` reports this state as
`SPAWN-FAILED(needs re-registration)` and still FAILs the Sync check. Not yet
confirmed that re-registering clears it; the manual equivalent is switching
marinaMoji off and on in Login Items & Extensions.

### macOS: a download failure now says why (2026-10-15)

A brief "download failed" during the in-app update gave no reason, and
`MarinaCurlDownload` swallowed curl's exit status. It now returns "curl failed
(exit status N)" (shown in Preferences) and writes the same to
`marina_update.log`.

## v0.0.12

### Release builds log nothing: a diagnostic log for the update checkers (2026-10-14)

`.bazelrc` builds releases with `ABSL_MIN_LOG_LEVEL=100`, which compiles every
`LOG(...)` statement out, and `RegisterLogFileSink` is compiled out under
`NDEBUG`. So no release binary has ever written a log, which is why the macOS
helper's failed run and the Windows update check that never showed a popup both
left nothing to debug. (My earlier "log to stderr" fix for the helper could not
have worked for the same reason.) New `base/marina_update_log.{h,cc}` appends one
plain line per decision or failure to `<profile dir>/marina_update.log`
(capped at 64 KB) and, on macOS, to stderr, which the UpdateHelper plist sends to
`/var/log/marinaMojiUpdateHelper.log`. Used by the macOS helper and the Windows
update check (`renderer/win32/marina_auto_update.cc`, now hosted in the sync
task). On Windows read `...\AppData\LocalLow\marinaMoji\marina_update.log`.
Compile-checked on macOS only; the Windows code is built in CI.

### macOS: the sync agent stays dead after an upgrade (2026-10-14)

After an upgrade `launchctl list` showed the sync agent loaded but not running
(last exit -9). It runs for the whole session (RunAtLoad, no KeepAlive), so
nothing started it again and auto-sync stopped until the next login. The
upgrade check passed anyway because it only looked at "loaded".

**Fix:** `mac/main.mm` now reads `launchctl print` to tell loaded-and-running
from loaded-but-stopped (running jobs print `state = running`; verified on the
affected machine) and `launchctl kickstart`s the sync agent at startup when it
is loaded but not running. `vm_trial_marinamoji.sh` now requires the sync agent
to be *running*, and lists each agent as running / loaded-not-running /
NOT-loaded. Compiles; not run end to end.

### macOS: Preferences gives feedback when switching automatic updates (2026-10-14)

Ticking the new "Install updates automatically" box worked but showed nothing, so
it looked like it did nothing. It now confirms "Automatic updates are on" /
"are off" (fr/ja translated).

## v0.0.11

### macOS: the silent updater failed under launchd and left no trace (2026-10-14)

With automatic updates enabled, kickstarting the UpdateHelper daemon on a
v0.0.9 install ended with exit status 1 and nothing was installed. Run by hand
with `sudo` it updated to v0.0.10 straight away. The helper's first scheduled
run (nothing newer existed) had exited 0, so networking and `curl` were fine;
what differs is the download destination, `<profile>/silent-update-*.pkg`:
`sudo` keeps your own home directory (which exists), launchd uses root's, where
`marinaMoji/` may not, and `curl -o` does not create directories. The helper
also logged nothing anywhere (INFO was below the stderr threshold and its log
file was never created), so the failure was invisible.

**Fix:** `MarinaCurlDownload` passes `--create-dirs`; the helper logs at INFO to
stderr and the LaunchDaemon plist sends stderr/stdout to
`/var/log/marinaMojiUpdateHelper.log`. The cause is inferred, not observed (the
old build logged nothing); the new log will show it if it is something else.
Note that an already-registered daemon may keep its old launchd definition (no
log file) until it is re-registered.

### macOS: Preferences switch for automatic background updates (2026-10-14)

The silent updater (the UpdateHelper LaunchDaemon) could only be enabled from
the one-time alert in the update popup that marinaMoji shows by itself, shown at
most once ever and never from Preferences; there was no way to turn it off.
Preferences > Misc now has "Install updates automatically in the background"
(macOS only, fr/ja translated). It acts immediately, because it registers or
removes a system item; if macOS needs approval it opens Login Items and says
what to switch on. The popup no longer offers it when it is already on.

Mechanism: Preferences is a nested `ConfigDialog.app`, and SMAppService
resolves the plist against the calling process's main bundle, so it could not
register the daemon itself. `marinaMoji --silent_update status|enable|disable`
(`mac/main.mm`) does it and prints `on`/`off`/`approval`/`missing`. Compiles;
the Qt/ObjC code has not been run end to end.

### macOS: "Download & Install" in Preferences did nothing (2026-10-14)

Clicking Download & Install in Preferences > Misc > Check for updates
downloaded the package (verified byte-identical to the release) and then
nothing happened: no Installer window, no error. The app opened it with
`Process::SpawnProcess("/usr/bin/open", path)`, which splits its argument on
spaces, and the package is always saved under
`~/Library/Application Support/marinaMoji/`. `open` therefore got
`.../Application` and `Support/marinaMoji/...pkg` as two arguments and failed,
but launching `open` itself succeeded, so the failure was swallowed. Affected
every macOS user of the in-app updater. (The silent LaunchDaemon updater uses
an argv vector and was not affected; the Windows path uses `QDesktopServices`.)

**Fix:** `MarinaOpenLocalPath` (`base/marina_curl_fetch.cc`) now spawns `open`
with the path as a single argv entry and returns false if `open` exits
non-zero, so a failure shows "Downloaded the installer but could not open it".
Found by testing the real GUI update path, which the `--verify-upgrade` script
does not exercise.

**Build break in the first attempt (caught by CI before release):** the fix
declared `extern char** environ;` inside `namespace mozc`, i.e. the symbol
`mozc::environ`, so `config_dialog_macos` and `mozc_prelauncher_macos` failed to
link and the v0.0.11 macOS package did not build. It now uses
`*_NSGetEnviron()`. The local SDK on the authoring machine cannot link, and the
isolated compile check had lifted the declaration out of the namespace, so it
missed this.

## v0.0.10

### macOS: the sync agent was silently left unloaded after upgrades (2026-10-14)

The v0.0.8 -> v0.0.9 upgrade test passed, but its `INFO` line showed
`Sync=NOT-loaded`, and BTM's last use for the sync agent was 2026-10-02. Same
stale "enabled but not loaded" state as the converter, but the startup repair
skipped it because it had nothing to look up: the check used
`bootstrap_look_up` on a Mach service, and the sync agent publishes none.

**Fix:** `mac/main.mm` now asks launchd directly (`launchctl print
gui/<uid>/<label>`, exit status 0 = loaded; verified 0/0/113 for
converter/renderer/sync on the affected machine) for all three agents and
re-registers any that are enabled but not loaded. `vm_trial_marinamoji.sh`
now FAILs when the sync agent is not loaded after the app starts. Not yet
confirmed in a release.

### Windows: the update check now runs in the sync task, not the renderer (2026-10-14)

The check lived in the renderer, which is sandboxed (low integrity,
locked-down job with `ActiveProcessLimit = 1`) and so could not launch an
installer; on the VM it also showed nothing at all after the stamp file was
deleted, so automatic updates effectively did not exist and the only working
path was Preferences > Misc > Check for updates (which needs Preferences open).

**Change:** `marinamoji_sync.exe --daemon` (the per-user Task Scheduler logon
task, normal integrity) now starts `StartMarinaAutoUpdateChecker()`; the
renderer no longer does. The offer uses `MessageBoxW` instead of
`TaskDialogIndirect`, because the sync binary has no comctl32 v6 manifest and
importing `TaskDialogIndirect` without one would stop the binary loading (and
take sync down with it). Yes = download and install, No = release page, Cancel =
remind tomorrow. The settings-dialog path is unchanged. **Not built or run on
Windows**; the first release containing it cannot be updated *to* by this
mechanism from older versions, only from itself onwards.

### Windows: MSI upgrades installed but left the old binaries (2026-10-14)

After the ProductCode fix, upgrading v0.0.8 with the v0.0.9 MSI ran to the end
and asked for a restart, yet Preferences still said 0.0.8. Every Windows binary
of every marinaMoji release has file version 3.34.6345.0 (the Windows revision
is 0 on the stable channel), and Windows Installer does not overwrite an
installed versioned file with one of the same version. Observed on the VM:
all `marinamoji_*.exe`/`.dll` report 3.34.6345.0; inferred cause, not yet
confirmed by hashing the files against the MSI contents.

**Fix:** `build_tools/mozc_version.py` takes `--marina_version_file` (wired in
`base/BUILD.bazel`) and, for Windows only, uses the marinaMoji release as the
fourth version field: `major*10000 + minor*100 + patch`, so `0.0.9` ->
`3.34.6345.9`, `0.0.10` -> `.10`, `0.1.0` -> `.100`, `1.0.0` -> `.10000`. It rises
with every release while minor and patch stay below 100 and the result fits 16
bits (65535); otherwise the build fails loudly rather than shipping a version
that does not rise (an earlier draft ignored the major number, so 1.0.0 would
have mapped to 0). An `-rcN` suffix is ignored, so an rc and its final release
share a revision. A Mozc merge that raises BUILD (6345) raises every file
version above these regardless of this field. macOS and Linux versions are unchanged. The existing
Upgrade-table range is inclusive, so older installs are still detected.
Effective from the first release built with it; v0.0.9 cannot upgrade v0.0.8
in place. Not built on Windows.

## v0.0.9

### Windows: MSI upgrades were refused ("Another version of this product is already installed") (2026-10-14)

Upgrading a v0.0.7 install with the v0.0.8 MSI (by hand or via Preferences >
Check for updates) failed with Windows Installer error 1638. The MSI's
ProductCode was `uuid5(branding, Mozc version, arch)`, and the Mozc version
(3.34.6345.x) is the same across many marinaMoji releases, so consecutive
releases shared one ProductCode with different contents. Fresh installs were
unaffected. The `Upgrade` table's inclusive range already detects an older
product with the same Mozc version, so only the ProductCode needed to change.

**Fix:** for marinaMoji branding, `win32/installer/build_installer.py` now adds
the contents of `marina_product_version.txt` to the ProductCode seed (passed in
by `installer.bzl` as `--marina_version_file`). **v0.0.8's MSIs cannot upgrade
an existing v0.0.7**; uninstall first, or use v0.0.9 or later. Not built on
Windows yet.

### Windows: the update offer could never launch anything (2026-10-14)

The auto-update check runs in the renderer, which `RendererClient` starts
through `WinSandbox` at low integrity with a restricted token inside a
locked-down job (`ActiveProcessLimit = 1`). Such a process cannot create child
processes, so "Download & Install" (ShellExecute of the MSI) and "Open release
page" failed, silently. Separately, `MarkMarinaAutoUpdateCheckRan()` ran
*before* the network fetch, so one failed check (offline, no proxy yet at
login) suppressed update checks for the next 24 hours, and nothing was logged.

**Fix** (`renderer/win32/marina_auto_update.cc`): when the renderer detects the
job limit it shows an information-only notice pointing to Preferences > Misc >
Check for updates, which runs at normal integrity and can launch the installer.
The 24h window is consumed only by a completed check, and the check now logs
(INFO/WARNING) to the renderer log. Found by code reading; **not built or run
on Windows**. Known remaining gap: the Preferences path downloads with `curl`
and does not verify the SHA-256 digest the way the renderer path did.

### macOS: tell the user when background items need approval (2026-10-14)

Root cause of the post-v0.0.8 "Failed to retrieve the current configuration
values": after the upgrade the "Allow in the Background" switch for marinaMoji
(System Settings > General > Login Items & Extensions) was off, macOS reported
the agents as `RequiresApproval`, and the app only logged that, so the
converter never started. Only the user can flip that switch.

**Fix:** `mac/main.mm` shows an alert (en/fr/ja, at most once a day, never
blocking startup) with a button that opens Login Items. The Preferences error
message on macOS now names the switch. `vm_trial_marinamoji.sh` labels
agent-load failures with this cause when `smd` logged status 2. Why the switch
was off after the upgrade is still unknown.

## v0.0.8

### macOS: VM trial script can verify an upgrade (2026-10-14)

`mac/vm_trial_marinamoji.sh --verify-upgrade --pkg <new.pkg> [--yes]` upgrades
an existing install and checks, without any eyeballing: converter and renderer
loaded in launchd before the upgrade, right after it, and after the app
starts; installed release version (package receipt) changed; the postinstall health check line; and
self-heal (it unloads the agents, restarts the app, and requires them to come
back). PASS/FAIL per check in `05-verify-upgrade.txt` and `report.md`; exit 1
on any FAIL. Not yet run on a VM. It does not cover the silent LaunchDaemon
updater or the Settings window itself.

### Settings: show the installed version (2026-10-14)

On Windows the About dialog is only reachable from the language-bar menu,
which is easy to miss on Windows 11, so there was no obvious way to check
which version is installed (e.g. when testing auto-update in a VM). The
Misc tab of the settings dialog, next to the update controls, now shows
"Current version: X" on every platform. fr/ja translations and `.qm` files
updated. Not compiled locally (Qt Bazel repository unavailable in the
authoring shell).

### macOS: upgrades no longer unload the live agents (2026-10-14)

Probable root cause of the post-update "Failed to retrieve the current
configuration values" error. The postinstall's legacy-agent cleanup ran
`launchctl bootout gui/<uid>/<label>` for Converter/Renderer/Sync on every
install, whether or not a legacy plist existed. Those are the same labels the
app registers with SMAppService, so each upgrade unloaded the live jobs while
Background Task Management kept reporting them `Enabled`, and the app skipped
re-registering them.

**Fix:** `mac/installer/postflight_template.sh` boots a job out only when a
legacy plist for it exists. It also starts the new app at the end and logs
`health check: converter is loaded in launchd` (or a `WARNING ... NOT loaded`
line) to `/var/log/install.log`, so a broken update is visible there. Together
with the startup re-registration below this should make updates, including the
silent auto-updater, self-healing. Untested on a notarized build.

### macOS: re-register agents that are "enabled" but not loaded in launchd (2026-10-14)

After updating to v0.0.7, Background Task Management kept reporting the
Converter/Renderer/Sync agents as `Enabled` while launchd had no such jobs
loaded. `RegisterLaunchAgents()` trusted the status and skipped registration,
so the converter's Mach service did not exist: typing failed with
`EnsureSession failed` and the settings dialog showed "Failed to retrieve the
current configuration values".

**Fix:** `mac/main.mm` now checks with `bootstrap_look_up` that the Mach
service of an `Enabled` Converter/Renderer is known to launchd; if not, it
unregisters and registers the item again. Untested on a notarized build.
Workaround meanwhile: toggle the marinaMoji items off and on in System
Settings > General > Login Items & Extensions.

## v0.0.7

### macOS: pkg postinstall must not ad-hoc re-sign (2026-10-13)

Installing a notarized `.pkg` on macOS 26+ still left Converter/Renderer
dying with `SIGKILL` / Launch Constraint Violation (launchd exit 78) and the
floating toolbar never appearing. Root cause: `postflight_template.sh`
(postinstall) ran `fix_qt_bundled_paths.sh … "-"` which **ad-hoc re-signed**
the freshly installed bundle and invalidated Apple notarization. Gatekeeper
then reported `Unnotarized Developer ID` even though the `.pkg` itself was
notarized.

**Fix:** remove that re-sign from postinstall (release payload is already
path-fixed and notarized in CI). `fix_qt_bundled_paths.sh` now refuses
ad-hoc `-` when `spctl` says the app is notarized. `install_marinamoji.sh`
replaces the destination with `rm -rf` + `ditto` (merge broke seals) and
prefers `MARINAMOJI_CODESIGN_IDENTITY` / Developer ID over `-`, with a
warning that local unnotarized builds still cannot satisfy SMAppService
Launch Constraints — use a GitHub Releases `.pkg` for a working IME.
`diagnose_marinamoji.sh` now prints Gatekeeper / notarization status.

Also: Bazel macOS 26 Xcode discovery (`xcode-locator` / LaunchServices)
pinned via `tools/local_xcode` + `mac/fix_bazel_xcode_config.sh` fallback
and `.bazelrc` `--xcode_version_config`.

### Sync: learned character forms and entry flags; migrate cform.db (2026-10-12)

The upstream merge below moved `CharacterFormManager`'s learned forms (the
last half/full-width choice per character, and the last number style) into
`UserHistory.character_form_history`, and added `Entry.entry_flags`. Sync
carried neither.

- The bundle has a new file, `character_forms.tsv`, synced together with
  history. The proto stores no timestamps, so each device stamps a value with
  the time a sync first saw it. It keeps those stamps in
  `character_forms.local.tsv` in the profile directory. The merge rule is
  last writer wins per character (and for the number style); on a tie the
  local value is kept. The plain "keep local on conflict" rule would never
  converge between two devices. Clearing history is not propagated, the same
  as for history entries.
- `history.tsv` gets a sixth column, `entry_flags`, which is ORed on merge
  (the predictor only ever ORs flags in). Files from older versions still
  import, with flags 0, and older versions ignore the extra column and
  bundle file. An older device that writes the bundle drops them, and newer
  devices re-add them on their next sync.
- History import now updates an existing entry instead of replacing it.
  Before, every sync wiped the entry's bigram links (`next_entry_fps`),
  segment boundaries and `removed` flag. Removed entries are no longer
  exported, because other devices were learning them as live entries.
- Upstream does not migrate `user://cform.db`; it just stops reading it, so
  every existing user would lose their learned forms once.
  `CharacterFormManager::LoadStorage()` now reads the old file once
  (`config/legacy_character_form_db.cc`), adds any forms the history file
  lacks, and deletes it. LruStorage keeps only seeded fingerprints of its
  keys, so the reader probes all 64K UCS2 keys. This runs once and is fast.
- The sync daemon is one long-lived process, so `CharacterFormManager` is a
  singleton there too, and loading or saving `UserHistoryStorage` now loads
  and saves it. Two fixes follow. Export and import now wait for the
  `AsyncLoad()` that the storage constructor starts: it could finish after
  the import and wipe the imported entries, and now the forms too. And when
  there is no history file, the singleton is cleared so that an earlier
  cycle's forms are neither exported nor saved back.

New tests: `sync_character_form_test`, `sync_history_test`, new cases in
`sync_merge_test`, and `config:legacy_character_form_db_test`.

### Merged upstream Mozc through BUILD_OSS 6345 (2026-10-12)

Brings in 142 upstream commits (2026-07-15 → 2026-10-09). User-visible
effects:

- User-dictionary entries registered as 記号, 顔文字 or 独立語 now start at cost
  2000 instead of 500, so they no longer outrank common system candidates.
- Learned character forms (full/half width) and number styles move from
  `cform.db` into the user history file (`UserHistoryStorage`). Sync and a
  one-time migration of the old file are covered in the entry above.
- The config dialog's "Clear personalization data" now clears prediction
  history too; the separate buttons on the Suggest tab are gone upstream.
- Linux (Qt renderer): dark theme following the desktop color scheme,
  vertical scroll indicator, footer label, and color fixes.

How the conflicts were resolved:

- Dark theme: upstream added its own `renderer_style_dark.textproto` for the
  Qt renderer. Ours moves to `renderer_style_dark_mac.textproto` and is still
  the dark theme on macOS; other platforms use upstream's. The handler now
  returns `RendererStyle` by value and takes a `ColorTheme`. The no-argument
  overload still follows the macOS appearance, and the dark theme never gets
  the light theme's white fill (issue #37).
- The Qt shadow frames are kept, with upstream's footer delegate and
  scroll bar inside them.
- macOS installer, `main.mm` and `build_package.py`: kept ours. Upstream's
  `--register_input_source` duplicates ours, and its `RequireLogout`
  contradicts the in-session registration.
- ibus: kept our modifier mask. Upstream also ignores Mod3/Mod5, which is
  where AltGr lands, and we map those to Right Alt.
- User dictionary cost penalty and compound-noun partial match: these
  were cherry-picks, now superseded by upstream's later versions.
- CI: kept our jobs and artifact names, and pinned actions to upstream's
  commit hashes.

### Kyūjitai mode: IVS glyph variants (two-dot 辶 etc.) are now shown (2026-10-02)

The shin/kyū tables carry glyph variants that have no codepoint of their own,
written as a base character plus an Adobe-Japan1 variation selector
(送 → U+9001 U+E0101): 刃 and the shinnyō (辶) set — 追 送 逐 導 巡 込 迅 迎 近 返
述 途 通 逝 速 造 逮 週 進 遂 遇 遊 運 遍 過 道 達 違 遠 遣 適 遭 遮 遵 遷 選 遺 避 還
and a few more. `EnvironmentalFilterRewriter` strips such selectors unless the
client declares `IVS_CHARACTER` in `Request.additional_renderable_character_groups`,
and no client does, so users only ever saw the plain character.

`SessionHandler` now adds `IVS_CHARACTER` to the default request and to every
request a client sets, so it applies on all platforms without per-client
code. This reverses the "deliberately not done here" note in the issue #7
entry below. Checked on Linux (ibus): 送る通道 commits with U+E0101 and the
font draws the two-dot form. macOS and Windows have not been checked yet; a
font without IVS glyphs falls back to the plain character, but an
application that cannot handle the selector may show a box or a stray mark.

`OpenccRewriterTest.NoIvsSequencesInOutput` (a guard that no candidate ever
carries an IVS) asserted the opposite of this, and is replaced by
`IvsOutputKeepsBaseCharacters`: a candidate may carry the selector, but its
base characters must be unchanged and it must never come out empty.
`EnvironmentalFilterRewriter`'s own tests still cover the stripping path for a
client that does not declare `IVS_CHARACTER`.

Also: the committed `marinaShin2KyuVariants.ocd2` had gone stale — table
commits changed `marinaShin2KyuVariants.txt` without recompiling and
committing the `.ocd2`, so the dictionary shipped missing entries (415 instead
of 422, then 463 after the shinnyō additions). Recompiled with
`src/regen_opencc.sh`. After editing a CSV, commit the `.txt` *and* `.ocd2`
files it regenerates. Note `import_opencc_tables.sh` overwrites the local
CSVs from `character_conversion`; edit the CSVs there, or use
`regen_opencc.sh` for a local-only edit.

## v0.0.6

### macOS: fix Linux CI build (Qt 6.5+ API on Ubuntu's older Qt6) (2026-09-16)

`about_dialog.cc`'s dark-mode detection used `QStyleHints::colorScheme()` /
`Qt::ColorScheme`, both Qt 6.5+ only. macOS's Homebrew Qt (6.11) has it, but
Ubuntu 24.04's distro Qt6 package is 6.4.2, so CI for Linux failed outright.
Reads the effective `QPalette` window color's lightness instead — portable
back to Qt 5, and correct regardless of whether a given Qt version surfaces
the OS appearance directly.

### macOS: install updates synchronously instead of hoping a GUI wizard finishes (2026-09-16)

The interactive update flow only ever downloaded the `.pkg` and called `open`
on it, handing off to a separate Installer.app wizard with no way to know
whether the user actually finished it. It now runs `installer -pkg ...
-target /` itself under one synchronous `do shell script ... with
administrator privileges` prompt, and reports a real outcome — success,
download failure, install failure, or the password prompt being cancelled —
instead of silently assuming success once the wizard launched.

This also fixed the silent-auto-update consent failing to register
(`smd`/BTM: "record not found"): that registration asks the OS to vouch for
a LaunchDaemon living inside marinaMoji.app's own bundle, and it was being
requested after `installer` had already overwritten that same bundle in
place, from the now-stale process that used to be it. The consent is now
offered before the install runs, keeping the on-disk bundle and the
requesting process consistent.

### macOS/Qt: About dialog dark mode, logo, and branding fixes (2026-09-16)

The About dialog forced a hardcoded white/black palette regardless of system
appearance, and its logo never actually rendered: it read a bundled `.svg`
via `QImageReader`, but no Qt dialog in this app bundles the
`imageformats/libqsvg` plugin (or `QtSvg.framework`) decoding one requires,
so the read silently failed every time. Switched to a pre-rasterized
light/dark PNG pair instead — no extra plugin or framework needed, since
QtGui decodes PNG natively — and let the window palette follow the system
default instead of overriding it. Also: the "website" link now points to
https://marinamoji.crcao.fr (GitHub links unchanged), and the uninstaller's
completion dialog said "Mozc files have been erased" instead of "marinaMoji".

### macOS: harden package install against relocation and stale sessions (2026-09-16)

PackageKit could follow a moved `marinaMoji.app` (for example an old scrub that
parked the bundle on the Desktop) and leave `/Library/Input Methods/` empty.
New packages mark the IME app `BundleIsRelocatable=false`, stamp the real
product version from `marina_product_version.txt` into `pkgbuild` /
`distribution.xml` (one place to bump; release tags already write that file),
and postinstall now enables/selects the input source (with a second pass after
restarting the input-source agents) instead of only registering it. Messaging
about a possible logout remains for poisoned sessions. `diagnose_marinamoji.sh`
checks for relocation leftovers, and `docs/RESTORE_MACHINE.md` no longer
teaches moving the app to the Desktop.

### macOS: tell installers when a logout may still be needed (2026-09-16)

`TISRegisterInputSource` can return success and list every marinaMoji mode
while System Settings still hides the IME until logout — especially after
earlier install attempts in the same login session. No public API can detect
that UI failure, so the installer now says so explicitly: postinstall logs
"registration API succeeded" plus a logout hint, ActivatePane shows the same
note on fresh install and upgrade, and the package Conclusion page repeats it
in English, French, and Japanese.

### macOS: opt-in silent background auto-updater (2026-09-16)

The existing in-app update check only ever downloaded the installer and
opened it — completing the install still required clicking through macOS's
own Installer.app wizard as a separate, easy-to-miss step. A user who
accepted the offer but didn't finish that second step looked, from the
app's perspective, identical to one who was fully up to date, with no
retry short of digging into Preferences.

marinaMoji now offers, once, right after a user accepts an update for the
first time: "Install future updates automatically?" Accepting registers a
new headless LaunchDaemon (`marina_update_helper_main.cc`) with
`SMAppService`, the same mechanism already used for the Converter/Renderer/
Sync agents — this is what prompts the one-time System Settings approval.
Once approved, the daemon checks GitHub daily as root and installs updates
directly via `installer -pkg -target /`, with no further prompts. The offer
is tracked by a new stamp file (`marina_update_throttle.h`) so it is asked
at most once ever, regardless of the answer; declining leaves updates
exactly as interactive as before.

Both the interactive and silent download paths now also verify the SHA-256
digest GitHub published for the release asset before running the installer
(`FindMarinaPkgSha256Digest`), matching the check the Windows MSI path
already had.

### macOS: scrub deletes instead of relocating, and forgets the package receipt (2026-09-16)

`scrub_marinamoji.sh` used to move `marinaMoji.app` to the Desktop rather
than delete it, and left the `org.mozc.pkg.JapaneseInput` package receipt in
place. Both confused later `.pkg` installs: PackageKit treats an on-disk
match for a still-registered receipt as a "relocation" and reinstalls there
instead of into `/Library/Input Methods/`, so a Desktop backup silently
became the real install target and `/Library/Input Methods/` stayed empty.
The app bundle (and any leftover copies — old Desktop backups, mdfind hits)
is now deleted rather than moved, and the receipt is forgotten via
`pkgutil --forget` so a fresh `.pkg` install has nothing stale to relocate
against.

## v0.0.5

### macOS: scrub no longer reboots the Mac (2026-09-15)

`scrub_marinamoji.sh` called `launchctl bootout "system/${plist}"` as one
argument. launchd treated that as a bootout of the whole **system** domain,
so entering the sudo password immediately restarted the machine before the
app was removed. Domain and plist path are now separate arguments.

### macOS: stop bootstrapping obsolete external LaunchAgents (2026-09-15)

Dev install still called `install_launchagents.sh`, which copied
`BundleProgram`-only plists into `~/Library/LaunchAgents` and ran
`launchctl bootstrap`. That path is obsolete: agents live inside
`marinaMoji.app` and register via SMAppService (`main.mm`). Bootstrap failed
with `Input/output error` and aborted install after `ditto`. The helper now
only removes leftover external agent plists; docs match the SMAppService flow.

### Windows: dictionary fast-add defaults to Ctrl+Shift+9 (2026-09-15)

Windows often swallows `Ctrl+Shift+0` for input-language switching — even
when Settings shows Left Alt+Shift or “(None)” — so the key never reaches
marinaMoji (or any other app). `Ctrl+Shift+1`…`9` are fine; only `0` is
black-holed. On Windows only, the bundled number-row default for Dictionary
entry is now physical slot 9 (`Ctrl+Shift+9`). Linux and macOS keep
`Ctrl+Shift+0`.

`GetEffectiveMarinaNumberRowBindings()` migrates stored Windows profiles
that still have Dictionary on Ctrl+0 or Ctrl+Shift+0 over to Ctrl+Shift+9,
unless the user already put another action on that slot. Settings hides
Ctrl+Shift+0 from the Key dropdown whenever Modifier is Ctrl+Shift, and
validation rejects that chord on Apply. A short note in Shortcuts explains
the Windows default; README and the Windows port plan document the split.

## v0.0.4

### Diagnostics: removed the temporary MarinaDebugLog apparatus (2026-09-11)

The Windows toolbar / taskbar mode-icon investigation
([#30](https://github.com/marinaMoji/marinaMoji/issues/30)) is closed, so the
diagnostic logging that supported it and the earlier odoriji-palette,
Ctrl-chord and Linux-return rounds is gone: `base/marina_debug_log.h` and its
build target, every `MarinaDebugLog` call site and the per-module
`[marinaMoji/...]` helpers, and `ipc/win32_ipc.cc`'s mutex / `WaitNamedPipe`
timing hooks (reverted to the original `DLOG`/`LOG`). The `%TEMP%\marinamoji-debug.log`
file and the DebugView stream it fed are no longer produced.

Behavioural changes made during those investigations stay: the AltGr number-row
guard, the mode-icon registration order, `GetRendererCallbackContext()`'s
private-context fallback, and `toolbar_config.cc` creating its parent directory
and not caching a failed write.

### CI: one artifact naming scheme; release asset filenames changed (2026-09-10)

Build artifacts are now `marinaMoji-<platform>-<arch>` and failing-test logs
`test-logs-<platform>-<arch>`, with `platform` in {`linux`, `macos`, `windows`}
and `arch` in {`x86_64`, `arm64`} everywhere. Previously each workflow had its
own scheme and the Linux zip still carried the upstream `mozc` name.

Release *asset* filenames change with it: `marinaMoji-<tag>-macos-<arch>.pkg`
and `marinaMoji-<tag>-windows-<arch>.msi` (both gain the platform segment;
`intel64`/`x64` become `x86_64`). Linux release assets were already
`marinaMoji-<tag>-linux-<arch>.zip` and are unchanged. Also fixes a collision
where both Linux test-matrix architectures uploaded to `test-logs-Linux`, so
one clobbered the other.

### Windows: "Hide toolbar" needed repeated clicks; the taskbar mode icon could go dead (2026-09-10, issue #30)

Two bugs behind the original report.

**The mode icon went inert.** It was suppressed by removing it from
`ITfLangBarItemMgr`. Windows keeps a taskbar button it has already drawn, and
`RemoveItem()` makes TSF unadvise the item's sink, so every later mode update
was dropped and its right-click menu opened nothing. Both input-mode items now
stay registered for the whole activation, and the suppression is applied
*before* `AddItem()` so the item never briefly reports itself visible.

**"Hide toolbar" often did nothing until the second or third click.** The
renderer's HIDE_TOOLBAR signal reached the TIP, but `GetRendererCallbackContext()`
returned null and the click was dropped. On Windows 11 Notepad
`ITfThreadMgrEventSink::OnSetFocus` is never called with a non-null document
manager, so the `last_focused_document_manager_` fallback was itself always
null, and `GetFocus()` returns nothing outside a keystroke. The apparent
multi-second "freeze" some testers saw was just the gap between repeated clicks
— nothing was running. Fixed with a last-resort fallback to any context the
TIP is actively servicing; confirmed on a real build, the first click now
hides the toolbar every time.

**Known limitation.** Once the Windows 10/11 taskbar has drawn the input-mode
button, a text service cannot withdraw or blank it — not its status bit, its
style flags, its icon, or its text; `ITfLangBarItemMgr` has no per-item
show/hide. Four mechanisms were tried. So the icon is absent at startup and
appears correctly on the first toolbar-hide, but if the toolbar is then shown
again in the same session the icon stays until the next IME switch. It remains
a live, correct indicator with a working menu — no longer the dead icon of the
original report.

Not built locally: no Windows toolchain on this machine.

### Linux: Backspace in a terminal could crash the engine (2026-09-09, issue #36)

Echo-back Backspace in a client with no surrounding-text support — VTE,
gnome-terminal — synthesised a press/release pair. A terminal that hands
forwarded events back to the engine turns that into a loop, and gnome-terminal
dies on it. The engine now declines the key in that case and lets IBus deliver
the real Backspace. `MARINAMOJI_IBUS_ECHO_BACK_FORWARD=1` restores the old
synthetic forward for the clients that were the reason it existed.

Linux-only; not compiled locally (macOS has no ibus headers).

### Windows / Linux: AltGr chords on the number row reached the application again (2026-09-08, issue #33)

The marina number-row shortcuts (`Ctrl`+digit, and `Ctrl`+`` ` ``) matched on
Ctrl alone. Windows reports AltGr as Ctrl+RightAlt, so every AltGr press on a
bound slot was consumed and never delivered — on French AZERTY that silently
removed `@` `~` `#` `{` `[`. All three entry points now take an explicit `alt`
argument and refuse the chord when it is set; a genuine `Ctrl`+`Alt`+digit is
an application shortcut, never a marina binding. The ibus dispatcher had the
same gap (there it was `Ctrl`+`Alt` / `Ctrl`+`AltGr` at risk, not plain AltGr)
and is fixed the same way. This is the counterpart to the preserved-key work
in the 2026-09-08 "make the chosen layout's AltGr level work" entry.

### Windows: the user symbols editor was unavailable (2026-09-08, issue #31)

Preferences → Dictionary → User symbols returned "L'éditeur de symboles
utilisateur n'est pas disponible sur cette plateforme". The button was wired up
on every platform but `ConfigDialog::EditUserSymbols()` was guarded by
`__APPLE__ || __linux__`. Added a `_WIN32` arm pointing at
`SystemUtil::GetUserProfileDirectory()` + `/user_symbols.txt`, which is where
the TIP already reads the file, so edits reach the Symbols Palette without a
refresh signal. Read and write go through `FileUtil` instead of `std::fstream`
while here — MSVC interprets a narrow `fstream` path in the active code page,
not UTF-8, so the editor would have silently done nothing for anyone whose
profile directory contains non-ASCII characters.


### ibus: place the odoriji palette at the caret for every trigger, not just the IME menu (2026-09-10, issue #25)

Further follow-up to the 2026-08-28 and 2026-09-08
([#25](https://github.com/marinaMoji/marinaMoji/issues/25)) fixes. Those made
the palette open at the caret when it is opened *from the IME menu*. Typing an
odoriji (or Ctrl+Shift+2) as the first input into a freshly opened window —
Firefox, LibreOffice — still drew the palette in the top-left corner of the
screen; it only moved to the caret once a character had been committed.

The corner placement is one cause reached two ways. Until an application sends
its first `set_cursor_location`, the engine's cursor rect is all-zero, and the
renderer draws an empty rect's bottom-left at the screen corner. The
2026-09-08 change added a last-known-good rect (`last_usable_cursor_area_`) to
substitute in that case, but wired it only into `ProcessPropertyActivate` and
`MaybeReshowOdorijiPalette` — the IME-menu path. A directly typed odoriji goes
through the ordinary candidate-window path (`UpdateAll` →
`CandidateWindowHandler`), which read the raw rect with no substitution.

- `MozcEngine::UpdateAll` now calls `EnsureUsableCursorArea` before handing a
  visible candidate window to the renderer, so the substitution covers every
  trigger. `SetCursorLocation`'s non-pending path does the same before
  redrawing an already-open window.
- `EnsureUsableCursorArea` clears `CandidateWindowHandler`'s cached
  preedit-origin rect (new `ClearCursorPositionCache`) when it substitutes,
  so a rect borrowed from another application cannot pin the left edge of a
  later same-line preedit through the workaround in `SendUpdateCommand`.
- The genuinely-first-input case — nothing worth drawing at has *ever* been
  reported this session, so there is nothing to substitute — is unchanged:
  the palette still appears in the corner until the caret moves. Deferring
  the draw until the first `set_cursor_location` is the remaining piece and
  is tracked on #25, pending testing on apps that report the caret on
  focus-in.

Linux-only code; not compiled locally (macOS has no ibus headers).

### Phrases no longer vanish in kyūjitai mode (2026-09-10, issue #7)

大丈夫 and 丈夫 were present in the candidate window in shinjitai mode and
absent in kyūjitai mode. Three separate things had to be wrong for that, and
all three are fixed.

**The table asked for an invisible character.** Four rows of
`data/marina_opencc/tables/char_complete_shin_kyu_table_manual.csv` — 丈, 冴,
刃, 棚 — mapped a character to *itself plus a variation selector*
(丈 → U+4E08 U+E0101) rather than to a different character, as the other 424
rows do. These are Adobe-Japan1 glyph variants (印刷標準字体), not
shinjitai/kyūjitai pairs: none of the four was simplified in the 1949 reform,
so there is no kyūjitai codepoint to map to. All four were marked `corrected`,
and for 丈 and 棚 no source (jmdict, kd2, mozc) attested a kyū form at all.
The `kyu` cells are now blank — the row and its provenance stay in the CSV,
and the generator skips rows without a `kyu` value. Regenerated with
`src/regen_opencc.sh`: Variants dropped 419 → 415 keys, and the Phrases and
Characters `.ocd2` files rebuilt byte-identical.

**The filter deleted candidates rather than repairing them.**
`EnvironmentalFilterRewriter` erases any candidate containing U+E0100–U+E010E
unless the client declares `IVS_CHARACTER` in
`Request.additional_renderable_character_groups` — and no marinaMoji client on
any platform declares it. Since `OpenccRewriter` rewrites the original
candidate in place rather than adding a sibling, there was nothing left to
fall back to and the word disappeared outright. The IVS group now strips the
selectors and keeps the base characters, which do render, instead of erasing:
erasure only happens when stripping would leave a duplicate of a candidate the
segment already has. That last case is upstream's `IvsVariantsRewriter`, whose
additive 辻󠄀/榊󠄀/煉󠄁獄 candidates were being silently eaten for the same reason
and now collapse into their base candidate deliberately. Declaring
`IVS_CHARACTER` per platform is a separate question about font coverage and is
deliberately not done here.

**The rewriter converted each candidate twice.** `OpenccRewriter::Rewrite` ran
the tables over `value`, which sets `content_value` as a side effect, and then
over the resulting `content_value` again. Worse, the variants were conversions
of the *whole* surface but were assigned as the content part, so a candidate
with okurigana or a trailing particle ended up with `content_value` holding
the full surface. It now converts the content part only, once, and re-attaches
the functional part (which is kana) unchanged.

`rewriter/opencc_rewriter_test.cc` is new — the rewriter had no coverage at
all. It runs against the real shipped tables via `OPENCC_DATA_DIR`, and covers
the disabled case, plain conversion, functional-value preservation, one-to-many
expansion, and a regression guard that no candidate comes out carrying an IVS.

### Ctrl+Shift+0 has one owner on every platform (2026-09-10)

The word-register chord had two bindings competing for it. The marina
number-row dispatcher owns (Ctrl+Shift, physical slot 0) on macOS, Linux and
Windows alike, resolving the physical key so the chord is the same on QWERTY,
AZERTY and Dvorak. But every shipped keymap TSV also carries
`Ctrl Shift )` → `LaunchWordRegisterDialog` — upstream Mozc's way of spelling
Ctrl+Shift+0, matching only where Shift+0 actually produces ")".

`IsMarinaNumberRowKeymapBinding()` exists to drop keymap rows the dispatcher
owns, and it is what keeps the other five number-row shortcuts single-owner,
but for `LaunchWordRegisterDialog` it only recognised the spellings
`Ctrl 0`/`Ctrl Shift 0`, which no keymap uses. So the `)` row survived, with
two visible effects: on a US layout the keymap fired as a second, layout-
dependent path for the same action, and the Shortcuts window listed the
Dictionary entry command twice — once as `Ctrl Shift )`, once as the
configured `Ctrl Shift 0`. `Ctrl )` and `Ctrl Shift )` are now recognised too,
so the row is dropped at keymap load time and the dispatcher owns the chord
alone. ATOK's `Ctrl F7` is untouched — not a number-row chord.

**Stale Ctrl+0 profiles (2026-09-13).** Even with the keymap row gone, the
chord did nothing on profiles that had gone through the Settings dialog
between 2026-06-11 and 2026-07-24, when the shipped default for the
dictionary action was still Ctrl+0. The dialog stores all six bindings once
any row is customised, and a stored list wins over the defaults, so those
profiles kept the June chord indefinitely — invisibly, since the row reads
"Ctrl / 0" in Settings and nothing says that was ever a default.
`GetEffectiveMarinaNumberRowBindings()` now treats a stored dictionary
binding of exactly (Ctrl, slot 0) as the old default and reads it as
Ctrl+Shift+0, unless the user has put another action on Ctrl+Shift+0. Since
every platform's dispatcher, the Settings dialog and the Shortcuts window all
go through that function, the fix applies everywhere at once, and the next
save from Settings persists the migrated value. The old chord is not kept as
an alias.

Verified per platform while tracing this: the physical-slot mapping is right
in all three dispatchers (`win32/tip/win32_physical_slot.cc` scan code 0x0B,
`unix/ibus/ibus_physical_slot.cc` evdev 11, and `mac/KeyCodeMap.mm`, which
normalises `kVK_ANSI_0` to '0' before the shared lookup), and none of them
gates the dispatch on the IME being active, so the chord also works from
direct mode.

### Windows: pre-filled word register replaces the docket (2026-09-10)

The Windows toolbar's dictionary button opened the docket review queue
instead of the pre-filled "Add Word" dialog macOS and Linux have. The docket
is removed and Windows now runs the same fast-add path as the other two
platforms: the button, `Ctrl+Shift+0`, and the configurable number-row
shortcut all open `word_register_dialog` with the surface and reading of what
was just typed or committed already filled in.

Three things had to change for the prefill to actually arrive on Windows;
the session-side prefill itself (`Session::LaunchWordRegisterDialog`, which
fills `Output::word_register_expression` and
`::word_register_reading_candidates`) was already cross-platform.

- `win32/base/keyevent_handler.cc`: `MaybeSpawnTool()` re-derived the tool
  name from `launch_tool_mode` and called `LaunchTool(mode, "")`, which drops
  every other field of the Output. It now calls `LaunchToolWithProtoBuf()`,
  the same entry point macOS and Linux use, so the prefill rides along.
- `client/client.cc`: the prefill reaches `mozc_tool` through the
  `word_register_bootstrap.pb` file in the user profile directory — the one
  macOS already used — rather than through the environment the tool inherits.
  On Windows the client runs inside the TSF text service, i.e. inside
  whatever application has focus, so the environment route would mean a
  process-wide mutation of Word's or Chrome's environment block holding a copy
  of what the user just typed, inherited by every child they spawn afterwards.
  The file is read, then unlinked, by `SetDefaultEntryFromBootstrapFile`, now
  compiled on Windows as well as macOS; the environment variables stay as a
  fallback for a hand-launched `mozc_tool`. Linux is unchanged and still uses
  the environment, where the client lives in the ibus daemon rather than in
  the focused application.
- `win32/tip/tip_keyevent_handler.cc`: the marina number-row branch bypasses
  `KeyEventHandler::ImeToAsciiEx`, which is where the ordinary key path
  spawns tools, so `MARINA_NR_WORD_REGISTER` returned a `launch_tool_mode`
  nobody acted on and the shortcut did nothing. It now spawns the tool
  itself, mirroring ibus, where every Output reaches `UpdateAll()`.

Removed with the docket: `dictionary/docket_store.*`, `gui/docket/`,
`EngineInterface::IsKnownWord()`/`RecordDocketCandidate()` and their `Engine`
implementations, the capture hook in `Session::CommitInternal` (and the
`Session::engine_` reference that existed only to serve it),
`Session::LaunchDocketDialog()`, the toolbar badge dot, and `docs/DOCKET.md`.
`SessionCommand::LAUNCH_DOCKET_DIALOG` (43) and `Output::DOCKET_DIALOG` (4)
are marked `reserved` rather than reused.

### Windows: make the chosen layout's AltGr level work on an OS layout without one (2026-09-08)

Second half of [#33](https://github.com/marinaMoji/marinaMoji/issues/33).
`20449371a` stopped the number-row shortcuts from eating AltGr chords; this
makes the chords produce their characters when the OS layout has no AltGr
level of its own.

With marinaMoji set to AZERTY on a US or Dvorak Windows layout, the right Alt
is a plain Alt: Windows injects no Ctrl, turns Alt+key into a system key, and
a TSF text service is never offered it through its keystroke sink. So
`HandleDirectModeLayoutKey` never ran, `kFrAltGr` was never consulted, and the
application saw a bare Alt chord — AltGr+E opened Notepad's Edit menu instead
of typing €. Dead keys were unaffected because they are unmodified keypresses.
The AltGr layer therefore only ever worked on an OS layout that already had
one, which is why it passed testing on French Windows.

- `RomajiKeyboardLayoutEmulator::GetAltGrVirtualKeys()` reports the VKs on a
  layout's AltGr level (characters and AltGr dead keys alike).
- The TIP registers those as `TF_MOD_RALT` preserved keys — the mechanism
  upstream already uses for Alt+`` ` `` (Kanji) — in both the plain and the
  Shift variant, since Italian, UK and bépo populate the shifted half.
  Registration is keyed to the selected layout and re-synced on document
  focus, so a change in Preferences applies to running applications.
- Nothing is registered for MARINA_KBD_OS_DEFAULT, US, Dvorak or JIS: on those
  the right Alt stays a plain Alt, which is what the selection means.
- `OnMarinaAltGrPreservedKey()` claims the chord only when the *right* Alt is
  down and the key pipeline consumes it; otherwise it re-posts
  `WM_SYSKEYDOWN` so the application still gets its accelerator, the same
  workaround the F10 preserved key already uses.

Direct mode only. Composition mode still has no AltGr layer (see the contract
in `keyboard_layout_tables.h`) — the preserved key fires, the key is not
consumed, and it is handed back to the application.

Not built: no Windows toolchain on this machine.

### ibus: place the odoriji palette at the caret when opened from the IME menu (2026-09-08)

Follow-up to the 2026-08-28 focus fix for
[#25](https://github.com/marinaMoji/marinaMoji/issues/25). The palette no
longer disappears when the panel menu closes, but it was drawn in the
top-left corner of the screen and stayed there until the first Space
keystroke repositioned it.

The renderer anchors the candidate window to the caret rect the app last
reported through `set_cursor_location`. While the ibus panel menu owns the
focus, that rect is empty (all-zero, or zero-sized), and the bottom-left of an
empty rect is the top-left of the screen.

- `MozcEngine` now remembers the last caret rect worth drawing at
  (`last_usable_cursor_area_`) and substitutes it whenever the engine's
  current rect is unusable — so the palette opens where the caret is, without
  waiting for focus to come back.
- `MaybeReshowOdorijiPalette()` stays pending instead of re-showing at an
  unusable rect, and `set_cursor_location` no longer repositions the palette
  while pending: a fresh caret rect still wins, but an empty one can no longer
  bounce the palette into the corner and back.
- The `FocusOut` suppression now also covers a focus bounce that outlasts the
  500 ms grace period, as long as the palette is still waiting for focus to
  return from the menu.
- With `MARINAMOJI_IBUS_DEBUG_LOG` enabled, activating the menu item logs
  `engine.odoriji show_from_menu usable_rect=0|1`, which says whether the
  substitution was needed.

### ibus: log cursor rect and surround-stale flag in debug sessions (2026-08-31)

When `MARINAMOJI_IBUS_DEBUG_LOG` is enabled:

- **`cursor_at_focus_in`** on each `focus_in`: caret rect plus
  `surround_stale` flag (surrounding text may lag after a declined Return).
- **`surround_stale_after_echo_back set/cleared`** when that flag is armed or
  cleared (by `set_cursor_location` or a consumed key).
- **`set_cursor_location … surround_stale_cleared=1`** when a client caret
  update clears the stale flag (logged only on that transition, not every
  caret move, to limit log volume).

### ibus: env var for legacy echo-back Shift_L; session banner in debug log (2026-08-31)

- **`MARINAMOJI_IBUS_ECHO_BACK_SHIFT_L`**: when set to a truthy value (`1`,
  `true`, `yes`, …), echo-back Backspace again forwards the bare `Shift_L`
  release (3 synthetic events per Backspace instead of 2). Default is **off**.
  Lets the collaborator A/B-test the one behaviour change in the same
  environment without swapping builds.
- **Debug session banner**: the first line written when
  `MARINAMOJI_IBUS_DEBUG_LOG` is enabled records build version, echo-back
  Shift_L flag, and display-server hints (`XDG_SESSION_TYPE`, `WAYLAND_DISPLAY`,
  `DISPLAY`, `GDK_BACKEND`).
- User guide: [`docs/LINUX_IBUS_DEBUG.md`](docs/LINUX_IBUS_DEBUG.md).

### ibus: stop inventing a Shift release on echo-back Backspace; log every synthetic event (2026-08-31)

Follow-up to the entry below. The collaborator's 2026-08-31 session (pid 81280,
70 minutes, 40122 lines) is the first log taken with the lifecycle logging from
"Linux return bug stab" in place, and it captures the failure end to end for the
first time. She reported Return doing nothing at 16:37, 16:38, 16:39, 16:40,
16:42, 17:02, 17:05 and 17:30 JST. The 16:42 case, verbatim:

```
16:42:37.743  RET press -> server_output consumed=0 pre=0 res=0  -> return false   [nothing]
16:42:40.218  RET press -> server_output consumed=0 pre=0 res=0  -> return false   [nothing]
16:42:41.4    reset x3 / set_content_type purpose=0 hints=0
16:42:41.5    focus_out -> focus_in -> focus_out -> focus_in
16:42:41.665  set_content_type purpose=0 hints=64                                  [she clicked]
16:42:42.756  RET press -> server_output consumed=0 pre=0 res=0  -> return false   [worked]
```

Three Return presses, byte-identical engine behaviour, and only the third one
reached the application. That settles where the bug is not: the engine declined
all three correctly, so IBus was obliged to deliver all three. Across the whole
session all 395 Return presses were handled correctly (330 committed a
composition, 55 declined, 10 forwarded while inactive), all 330 commits had a
genuinely live preedit -- zero phantom commits -- and the keystroke transcripts
read as ordinary romaji input. **The failure is in delivery of a key the engine
declined, not in any branch of `ProcessKeyEventInternal`.**

What the eight reported minutes have in common is not Return and not focus
churn. Per-minute averages, reported minutes against the other 41:

| | reported | other | |
|---|---|---|---|
| echo-back Backspaces | 16.88 | 2.76 | 6.1x |
| Backspace releases | 16.00 | 3.41 | 4.7x |
| Return presses | 8.88 | 7.93 | flat |
| focus_out | 2.75 | 4.93 | *lower* |
| reset | 3.50 | 7.00 | *lower* |

Returns in those minutes also sit 3x closer to an echo-back Backspace (median
14.0s against 44.6s). So: `ForwardBackspaceForEchoBack`.

That function was forwarding **three** synthetic events per Backspace -- press,
release, and a bare `Shift_L` release -- while the engine swallowed both real
ones (the press via `TryHandleEchoBackBackspace` returning true, the release via
`return_backspace_release down_consumed=1`). At ~17 Backspaces a minute that is
~50 fabricated events a minute entering the client. The GTK IBus IM module keeps
a queue of the events it has already handed to the engine so it can recognise
its own forwarded events instead of reprocessing them; a surplus there is a
plausible way for a later genuinely-declined key to match a stale entry and be
dropped, and re-establishing the input context clears it -- which is what the
click at 16:42:41 did. The forwarded events do not re-enter the engine: 0 of 248
echo-backs produced an engine-visible `Shift_L` release.

The `Shift_L` release is gone. It was a workaround for a different symptom
("spurious focus_out/focus_in after forwarded Backspace"), and it was the only
one of the three with no real key behind it. Press and release still go, since
Wayland/GTK clients drive auto-repeat off the pair.

Also added, so the next session can settle this rather than suggest it:

- `IbusEngineWrapper::ForwardKeyEvent` is now the single choke point for
  synthetic events and logs each one (`engine.forward forward_key ...`), as does
  `DeleteSurroundingText`. `ForwardBackspaceForEchoBack` routes through it.
- `TryHandleEchoBackBackspace` names which of its three exits it took
  (`engine.echoback delete_surrounding` / `forward_no_preceding_text` /
  `forward_surrounding_text_failed` / `forward_no_surrounding_cap`). Only the
  first injects nothing. `return_echo_back_backspace_consumed` could not
  distinguish them, so there was no way to tell how much of the 248 was
  avoidable. Note the surrounding-text path was already preferred where
  available -- the change here is purely that the branch is now visible.
- `FocusIn` logs the client's capability mask (`engine.lifecycle capabilities`),
  broken out for surrounding-text, since that bit decides which echo-back exit a
  given application takes.
- `ibus_debug_log` is now its own `mozc_cc_library` rather than being compiled
  straight into `ibus_mozc_lib`, so `ibus_wrapper` can log too.

Two things to be honest about. First, the direction of the Backspace
correlation is not established: heavy backspacing may partly be a consequence of
the bug (delete and retry) rather than its cause -- at 16:42 the Backspaces
precede the dead Returns, at 16:37 they follow. Second, this is an experiment
chosen on the strength of an association over eight self-reported minutes, not a
proven fix. If the spurious focus bounce the `Shift_L` release was papering over
comes back, the answer is to address it without fabricating a key event.

On the report that this got worse with the new version: neither half of the
previous change can account for it. The age guard never fired at all
(`skip_stale_release` appears 0 times), and replaying the session shows the
keycode fix behaving as designed -- keyval-keying would have produced 77
synthetic releases (14 stale) where keycode-keying produced 63 (1 stale),
matching the 60 logged. `9334d27a5`'s ibus changes are inert here too
(`odoriji_show_pending_` was never set; no `engine.odoriji` lines). Exposure
also changed sharply: 2026-08-27 was ~7h of testing with the IME off 40% of the
time and 203 Return presses, against 70 minutes of real Japanese writing and
395 Return presses here.

### Odoriji palette from the IME menu appeared in the corner, or not at all (2026-08-28)

Clicking "Odoriji (iteration marks)" in the IME menu flashed the palette in
the top-left corner of the screen on Linux and then dropped it; on Windows
nothing appeared until you went back to the editor and typed. The palette is
a candidate window: it has to be shown against the focused text surface, and
while the menu is up the focus is the menu's.

Windows: the langbar handler (`OnMenuSelect`, `kOdoriji`) sent
SHOW_ODORIJI_PALETTE straight to the server and posted a UI-update message.
The server turned the palette on, but the focused context's `last_output()`
was never replaced, and that is what the renderer draws from -- so the
palette waited for the next keystroke to refresh the UI. It now goes through
`TipEditSession::ShowOdorijiPaletteAsync()`, an async edit session on the
focused context, which updates the context as soon as the application grants
it, i.e. as soon as the menu is out of the way. Same path the Ctrl+Shift+2
shortcut already takes.

Linux: the palette was drawn from `PropertyActivate` while the ibus panel
menu still held the focus, so it went to a stale or zero cursor rect (the
top-left corner) and was torn down when the menu closed. The 500 ms
FocusOut grace only covered a FocusOut that arrived promptly. The show is
now remembered as pending and re-issued on the first FocusIn or
set_cursor_location within three seconds -- whichever the environment
delivers -- so the palette lands where the caret is.

macOS is left alone: `-odorijiPaletteMenuClicked:` goes through
`processOutput` with `[self client]`, and the caret rect is queried from the
app on the next event-loop turn, so the IMK menu never gets in the way.
Worth a look when next testing there, since it was not verified.

Needs a new build to verify on both platforms: open the palette from the IME
menu with the caret in a text field; it should appear at the caret and stay.

### Toolbar: shin/kyū icon lagged the actual conversion mode (2026-08-27)

Ctrl+Shift+3 / Ctrl+Shift+F (and the toolbar button) did flip
`use_traditional_kanji` in the session — the next conversion used kyū or
shin as requested — but the floating 新/舊 icon often stayed put.

The icon was updated only when `output.config()` was present. That field
is filled on the toggle command itself. Every later Output (including
`OutputKey` from the next TSF test-key, and ordinary typing) has no
config. On Windows the TIP coalesces renderer UPDATEs onto the latest
payload, so the config-bearing update was frequently overwritten before
the toolbar drew. Sticky local state never saw the new value.

`Status` now carries `use_traditional_kanji` from `OutputMode`, the same
way it already carries composition mode and the Left Shift lock. The
Windows, Linux and macOS toolbars read that flag on every update.

Separately, holding Ctrl+Shift+F on Windows was sending the toggle once
per OS key-repeat (DebugView: Dvorak `vk=89` / scan `0x15` → `'f'`,
`to_server=1` many times), so the *final* mode depended on how long the
key was down. Repeats of Ctrl+Shift are now claimed and not sent to the
session. Ctrl+Shift+3 already had that in the number-row dispatcher.

Needs a new MSI to verify: one tap of Ctrl+Shift+3 or Ctrl+Shift+F should
move the icon with the mode; a held chord should toggle once.

### Windows: empty console window at every sign-in (2026-08-27)

A blank terminal titled with the install path opened on every logon. The
installer registers a per-user Task Scheduler logon task that runs
`marinamoji_sync.exe --daemon` (`RegisterSyncTask` in
[`custom_action.cc`](src/win32/custom_action/custom_action.cc)), and that
binary was the one Windows executable in the tree not linked against
[`//base/win32:winmain`](src/base/win32/BUILD.bazel), which forces
`/SUBSYSTEM:WINDOWS`. `mozc_server`, the renderer, the broker, the cache
service and `mozc_tool` all use it; `marinaMojiSync_win` did not, so it linked
as a console application and Task Scheduler gave it a console window. Task
Scheduler has no "hide window" setting for an interactive task, so the
subsystem is the only real lever.

Added the dep via `mozc_select(windows = ...)` on `sync_main_lib`, which the
Linux binary shares, and added `//sync:__pkg__` to winmain's visibility list.
No console is created at all now, rather than one being hidden or closed
quickly. The installed binary is what the task runs, so this needs a new MSI,
not just a rebuilt executable; the task itself needs no re-registration, since
its command path and arguments are unchanged.

There turned out to be **two** autostart mechanisms, so all six installed
executables were audited rather than just the obvious one:

1. the Task Scheduler logon task above, and
2. an `HKLM\...\CurrentVersion\Run` value registering
   `marinamoji_broker.exe --mode=prelaunch_processes`
   ([installer_marinamoji_64bit.wxs:849](src/win32/installer/installer_marinamoji_64bit.wxs:849)).

`mozc_server_win`, `mozc_tool_win` and `marinaMojiSync_win` reach winmain
through their main libraries; the renderer, broker and cache service depend on
it directly. `marinaMojiSync_win` was the only one missing it. Nothing else
the installer ships can open a console at logon.

`marinamoji_sync.exe` is also a command-line tool -- `--help`, `--status` and
`--now` all print -- and a Windows-subsystem process has no console of its
own, so those would have gone silent when run from a prompt. `main()` now
calls `AttachConsole(ATTACH_PARENT_PROCESS)` and reopens the standard streams
on `CONOUT$` when there is a parent console. The logon task has no parent
console, so the daemon path does nothing there, which is the point. Note the
usual caveat of this pattern: cmd.exe does not wait for a Windows-subsystem
process, so its prompt returns before the output appears.

Unrelated but visible in the same report: the product installs into
`C:\Program Files (x86)` despite being a 64-bit package, because the .wxs
uses `ProgramFilesFolder` (32-bit) rather than `ProgramFiles64Folder`. That is
inherited from upstream -- `installer_oss_64bit.wxs` and
`installer_64bit.wxs` do the same, and Google Japanese Input has always
installed there. Left alone: it is cosmetic, and moving an installed
product's directory has upgrade consequences worth deciding on deliberately.

### Diagnostics: also write %TEMP%\\marinamoji-debug.log (2026-08-27)

Sysinternals DebugView often crashes on File→Save As when the capture is
busy (every keystroke plus toolbar updates). `MarinaDebugLog` now appends
the same ASCII lines to `%TEMP%\marinamoji-debug.log` as well as
`OutputDebugString`, so a capture does not depend on DebugView exporting.
TIP, renderer and server share the file (`FILE_APPEND_DATA`). Delete the
file before a clean run. Until that MSI is installed: do not use DebugView
File→Save As (it crashes on a busy capture); filter Include to `dispatch`
and copy-paste. Sysinternals DebugView is often blank on Windows 10/11
until “Capture Global Win32” is on and it is run as administrator;
DebugView++ is more reliable.

### Windows: Ctrl+Shift+3 also flipped kana/Direct (2026-08-27)

Reported as the toolbar randomly switching kana/Direct, then after many
presses doing shin/kyū *and* kana/Direct. DebugView showed the shortcut
itself was always correct (`scan=0x4`, `slot=3 action=3`,
`TOGGLE_TRADITIONAL_KANJI`, `use_traditional_kanji` 0→1→0…). Kyū/shin is
applied on the **next conversion**; the current preedit is not rewritten
in place (that used to freeze the client).

The extra kana/Direct flip is a second gesture on the same chord. Left
Shift alone toggles Japanese ↔ Direct. After Ctrl+Shift+3 you still
release Shift; if **Ctrl is already up**, that release looks like a lone
Left Shift tap. Release order made it look random; both icons together
meant both gestures had fired.

Number-row dispatch now records the digit as `last_down_key` and marks
leftover Shift/Ctrl key-ups so they are not sent to the session. A real
Left Shift tap with no Ctrl still toggles Direct. Same leftover-Shift
family as the odoriji palette vanishing on Shift key-up.

### Windows: odoriji palette vanishes on Shift key-up (2026-08-27)

DebugView of `Ctrl+Shift+2` showed the list opening (`ShowOdorijiPalette
visible=1`, 8 candidates) and then a Shift **key-up** (`vk=16 scan=0x2a`)
applying an empty Output, which hid the candidate window. The `2` is handled
by the number-row dispatcher and never recorded as `last_down_key`, so Mozc
still thought the last key was Shift and treated the release as a Left Shift
tap (Japanese → Direct). The palette is a candidate window, not the Symbols
window.

The digit is now stored as `last_down_key`. While the palette is open,
modifier-only events are consumed and Left/Right Shift taps are ignored. An
empty key-up is not applied if a candidate list is already showing.

### Windows: number-row shortcuts dropped fast repeat presses, and cost an IPC per keystroke (2026-08-27)

Two faults in the same dispatcher, both found from the report that
Ctrl+Shift+1 was too slow to insert odoriji at any speed and that
Ctrl+Shift+3 "does nothing several times".

**Genuine repeat presses were being swallowed.** `ShouldSuppressAutorepeat`
existed to stop a *held* chord re-firing on OS key-repeat, but implemented
that as "same slot and action within 300ms" — which cannot tell OS key-repeat
from a fast second press. Tapping a shortcut faster than about three times a
second silently dropped presses, and because `last_time` was only updated on
a press that fired, a steady tap landed in and out of the window and looked
random. Windows reports this authoritatively in the WM_KEYDOWN lparam:
`LParamKeyInfo::IsPreviousStateDwon()` is bit 30, set only when the previous
key state was already down. `DispatchMarinaNumberRowShortcut` now takes that
flag and drops the timer. A held chord is still claimed — letting it fall
through would type the digit — but fires once; a real second press always
fires, however fast.

The Linux dispatcher keeps its time window: IBus offers no equivalent flag,
X11 autorepeat being indistinguishable press/release pairs.

**The config was fetched over IPC on every key-down.** `OnTestKey` called
`GetClient()->GetConfig()` for every key the user pressed, before knowing
whether the key was even in the number row, and `TryDispatchMarinaNumberRowShortcut`
did it again in the real key phase — two server round trips per keystroke on
all typing, not just shortcuts. Added `CouldBeMarinaNumberRowShortcut()`, a
scan-code and Ctrl test with no config lookup, as a guard in front of both.
Ordinary typing now pays nothing.

The DebugView capture of Ctrl+Shift+3 (2026-08-27) closed the “wrong action”
suspicion: every press was `slot=3 action=3` (shin/kyū) and
`use_traditional_kanji` flipped in the session. The kana/Direct toolbar jumps
were a leftover Left Shift tap when Ctrl was released first — see
“Ctrl+Shift+3 also flipped kana/Direct” above, not a mis-bound slot 5.

### Diagnostics: LOG() does not exist in the builds we test (2026-08-27)

Debugging the Windows shortcut problems below stalled on the discovery that
logging is entirely absent from a CI artifact. `.bazelrc`'s `release_build`
config, which CI uses for both architectures, passes:

- `--compilation_mode=opt`, which defines `NDEBUG`. `base/log_file.cc` wraps
  its whole `RegisterLogFileSink` body in `#if !defined(NDEBUG)`, so no log
  file sink is ever registered.
- `--copt=-DABSL_MIN_LOG_LEVEL=100`, which makes absl discard every `LOG`
  statement at compile time. The calls are not merely unrouted; they are not
  in the binary.

`MOZC_VLOG` is dead twice over: `config_handler.cc`'s `NormalizeConfig` also
force-clears `verbose_level` to 0 under `NDEBUG`, which is why the settings
dialog hides its Logging section on release builds.

Added [`base/marina_debug_log.h`](src/base/marina_debug_log.h): a
`MarinaDebugLog()` that survives all of that, writing to `OutputDebugString`
on Windows and stderr elsewhere. Read it with Sysinternals DebugView with
"Capture Win32" enabled, filtering on `[marinaMoji]`. It is cross-platform so
that `session/` can use it too, and it is the only channel available in
`marinamoji_tip64.dll` at all: the TIP is loaded into arbitrary host
applications that never call `InitMozc`, so it has no log file even in a
debug build.

Keep the text ASCII; `OutputDebugStringA` passes bytes through unconverted.

This and every call site are marked TEMPORARY. Removing them is deleting the
header, its four BUILD deps, and everything `grep MarinaDebugLog` finds.

### Windows: Ctrl+Shift+3 and Ctrl+Shift+F do not toggle kyūjitai — resolved (2026-08-27)

First report: both bindings for `ToggleTraditionalKanji` seemed swallowed.
DebugView later showed Ctrl+Shift+3 *did* fire (`slot=3 action=3`); the
visible kana/Direct jump was a leftover Left Shift tap. See “Ctrl+Shift+3
also flipped kana/Direct” above. Recording what was eliminated so it does
not get re-derived:

- **Not the action.** The toolbar's Traditional kanji button sends the same
  `SessionCommand::TOGGLE_TRADITIONAL_KANJI` and works fully, which also
  clears the config round-trip and the OpenCC converter on Windows.
- **Not the binding.** The Shortcuts tab shows slot 3 bound to Traditional
  kanji, and `ScanCodeToPhysicalSlot` maps `0x04` to `MARINA_SLOT_3`
  contiguously with slots 4 and 5, which do work in the same window at the
  same moment.
- **Not the keymap stripper.** `IsMarinaNumberRowKeymapBinding` only matches
  number-row key *names*, so `ms-ime.tsv`'s `Ctrl Shift F` rule survives.
- **Not a shared gate.** `OnTestKey` and `OnKey` are separate functions; the
  TIP never writes config; `Client::SendCommand` calls `EnsureSession`.
- **Not Dvorak, for Ctrl+Shift+3.** That path is driven by scan code, which
  is layout-independent.

The two keys reach the action by different routes — `Ctrl+Shift+F`
through the keymap, `Ctrl+Shift+3` through the physical-slot dispatcher,
since `ms-ime.tsv` has no `Ctrl Shift 3` row. Ctrl+Shift+3 is closed.
Ctrl+Shift+F is still worth a capture if it fails: the Mozc KeyEvent in
`keyevent_handler.cc` should report `f`; any other letter is the Dvorak
double translation, the same family as the macron dead-key bug.

### Odoriji palette disappears when the chord is released — resolved (2026-08-27)

Ctrl+Shift+2 showed the palette; releasing the modifiers hid it again, and
Space brought it back. Windows only. Confirmed by DebugView and fixed: see
“odoriji palette vanishes on Shift key-up” above. The first hypothesis
(overlay missing on `OutputKey`) was close but not the actual path — the
palette *was* applied, then a leftover Shift key-up applied an empty Output
and hid the candidate window. Recording the investigation:

The palette is not a window of its own — it is drawn *as the candidate
window*, via `OdorijiPalette::OverlayOutput` filling
`output.candidate_window()`. That overlay is applied in exactly one place,
`Session::Output`. `OutputComposition` and `OutputKey` do not apply it, though
both do apply the neighbouring `manyoshu_mode_` display conversion — the same
asymmetry that a missing case usually looks like. So any output path other
than `Session::Output` emits an Output with no candidate window, and the
client drops the palette. A modifier key-up round-tripping to the server on
Windows would do exactly that, and would explain why Linux is unaffected.

The confirming sequence was `ShowOdorijiPalette: visible=1`, then a Shift
key-up applying an empty Output (`candidates=-1`). The overlay was already
in place; the leftover Shift tap hid it. Probes remain until the TEMPORARY
`MarinaDebugLog` sites are removed.

### Settings dialog has no visible edge on GNOME Wayland (2026-08-27)

The settings window ran straight into whatever was behind it, with no shadow
and no border. This is not something marinaMoji turns off: GNOME's compositor
deliberately does not implement `xdg-decoration`, so on a Wayland session Qt
draws its own decorations and the window manager contributes no shadow. Every
Qt application on GNOME Wayland behaves this way.

Added a hairline border to the dialog instead of chasing the shadow, since
the point is to see where the window ends. It uses `palette(mid)` rather than
a fixed colour so it follows light and dark themes, and
`Qt::WA_StyledBackground`, without which Qt will not paint a stylesheet box on
a top-level widget at all.

Applied only when `QGuiApplication::platformName()` starts with "wayland". An
X11 session gets a real server-side frame and shadow from the window manager,
and macOS and Windows have native frames, so an extra inner border there would
just look wrong.

Verified by loading `config_dialog.ui` through PySide6 offscreen with the
dialog's real stylesheet and grabbing the rendered pixels: the edge goes from
`#efefef`, identical to the dialog background, to `#b8b8b8`, distinct from the
`#9f9f9f` interior.

The alternative considered and rejected was forcing the GUI onto XWayland with
`QT_QPA_PLATFORM=xcb`, which would restore real decorations and a shadow but
costs blurry rendering under fractional scaling and per-monitor DPI.

### Mode indicator: Katakana / Manyōshū waited for a keystroke (2026-08-27)

Picking Katakana (Manyōshū) from the toolbar or language bar left the mode
icon on hiragana until you typed. Hiragana did not do this.

Manyōshū is implemented as hiragana in the composer with a katakana *display*
conversion, so `status.comeback_mode()` stayed HIRAGANA after the switch.
Windows only flashed the near-caret balloon and wrote TSF conversion bits
when that logical/comeback value changed, and the balloon sprite had no
Manyōshū case (it fell back to the Direct “A”). Linux updated the IME-panel
icon only when the stored mode differed, but the toolbar path had already
written the new mode, so the panel skipped the refresh. macOS never told
the system `selectInputMode:` on a toolbar pick (keyboard toggles still
must not, or they can freeze).

`status.comeback_mode()` is now MANYOSHU while Manyōshū is on. Windows
treats a visible-mode change as a conversion-mode notify and draws ア for
Manyōshū. Linux lets `UpdateAll` see the change. macOS calls
`switchDisplayMode` for non-keyboard picks.

### Windows CI: summary-information codepage must be ANSI (2026-08-27)

Run 33048427675 got past the Python and into wix itself, which rejected the
package: `WIX0349: The code page '65001' is invalid for summary information.
You must specify an ANSI code page.`

An MSI has two codepages and I had been passing one value to both. The
*database* codepage is the string pool's, and 65001 is right there and
necessary: the multilingual package holds English, French and Japanese
strings in one pool and no ANSI codepage covers both French accents and
Japanese kana. The *summary information* codepage is separate and Windows
Installer requires it to be ANSI. `<Package Codepage>` took 65001 without
complaint; `<SummaryInformation Codepage>` on the next line did not.

Split them: `InstallerSummaryCodepage` is now its own define, 1252 for the
Latin cultures and 932 for Japanese, while `InstallerCodepage` stays 65001
everywhere. Only one string reaches summary information — the installer
description — and each culture's now round-trips through its own ANSI
codepage, which is checked offline rather than assumed.

### ibus: stale synthetic key-releases leaked into the focused client (2026-08-27)

Reported as "Return not working, clicking elsewhere fixes it", once during the
day. The ibus debug log for 2026-08-27 (pid 14265) clears the Return path
itself: all 203 Return presses were handled correctly — 96 committed a
composition (`consumed=1 has_result=1`), 34 passed through unconsumed, 73 hit
`return_inactive_forward` with the IME off — with no silent swallow
(`consumed=1` and nothing to show for it), no `return_disabled_forward`, no
`return_sync_overlay_consumed`, and `mods=0 pressed=0 pending=0` on 201 of 203.
Nothing wedged in `ProcessKeyEventInternal`.

What the log does show is a real leak one step upstream.
`KeyEventHandler::currently_pressed_non_modifiers_` — the failsafe that
synthesizes a key-release when the real key-up never arrives, so a key cannot
stick across a focus change — was keyed on **keyval**. Keyval reflects the
modifier state of each event individually, so one physical key produces two of
them:

```
11:23:32.565  Shift_L  65505  keycode=42  down
11:23:33.151  'C'      67     keycode=46  down   -> map[67] = 46
11:23:33.212  Shift_L  65505              UP
11:23:33.267  'c'      99     keycode=46  UP     -> erase(99): no-op, 67 leaks
```

Lifting Shift before the letter — the ordinary way to type a capital — leaked
an entry that nothing could ever erase. Every one of the 202 synthetic releases
forwarded that day came from the leaked map: 72 had been "held" over a second,
31 over thirty seconds, worst case 541s (`K`) and 530s (`D`). At 11:54:33 the
map claimed seven letters were down at once (`B C D E U V W`). Every stale
keyval was a shifted character, `0` and `.` included, which on the AZERTY
layout in use need Shift too (matching the 118 `translate_failed keyval=233`
and 23 `keyval=224` lines from the unshifted forms of those same keys).

`ForwardTrackedReleases` flushes that map via `ForwardKeyEvent`, and it runs
from `FocusOut`, `Disable` and `SetContentType` — precisely when focus has just
moved. So the leaked key-ups were injected into the *newly* focused client, and
`ReleaseTrackedModifiers`' following `Clear()` is why clicking elsewhere heals
it. Return leaks by the same map whenever its own key-up never arrives (a press
forwarded to an app that then moves focus): 5 such presses that day, 8 dumps
carried a synthetic Return release, and one was still marked held when the log
ended.

Two changes, both in `unix/ibus/key_event_handler.{h,cc}`:

- The map is keyed on hardware **keycode** (modifier-independent) and stores
  the keyval last seen for that key, which is what the synthetic release
  reports. Fixes the Shift case outright.
- Entries carry a press timestamp, and `TrackedReleaseKeys` skips any older
  than 2s, logging `key_handler.release skip_stale_release`. Keycode-keying
  cannot help where the release was genuinely missed; a key "held" for minutes
  is not held, and forwarding for it is exactly the stray-key-up bug.

Replaying the day's log through both algorithms: keycode-keying removes 67 of
the 70 stale forwards, the age guard removes the remaining 3 (worst 153s).
Zero stale synthetic releases after the fix. Regression tests for both in
`key_event_handler_test.cc`.

The log could only get this far by inference, because there was no focus
logging at all — `engine.lifecycle` only ever emitted
`release_tracked_modifiers`, from three of its call sites. Added
`MozcEngine::LogLifecycle`, called from `Enable`, `Disable`, `FocusIn`,
`FocusOut` and `Reset` with the engine name and the activated/disabled/mode
triple, plus a `set_content_type` line with purpose and hints. A stuck-key
report should be readable directly from the log next time rather than
reconstructed from what is missing.

### Windows CI: installer culture table moved out of Python (2026-08-27)

Run 33043605671 got through all the C++ — the toolbar shadow work compiled —
and then failed in the installer genrules with `ModuleNotFoundError: No
module named 'installer_cultures'`. Bazel stages `build_installer.py` in
runfiles under `win32/installer/`, and the bootstrap puts the runfiles root
on `sys.path`, not the script's own directory, so a bare `import
installer_cultures` cannot resolve. The repo has no precedent to copy
either: every Python cross-module import here is from a top-level directory
(`from build_tools import mozc_version`), and nothing imports a sibling out
of a nested package, so there was no known-good form for
`win32.installer.installer_cultures` and no way to test one short of another
hour-long CI run.

Deleted the shared module. `win32/installer/BUILD.bazel` is now the one
definition of the culture set — culture, output MSI, `.wxl`, LCID and
codepage — and passes them down as flags: `build_installer.py` gained
`--language` and `--codepage`, and `embed_transforms.py` now takes
`--base` / `--base_language` / `--transform LCID=PATH` instead of culture
names. Neither script imports the other or anything outside stdlib and
`build_tools`.

Also fixed a latent bug in `embed_transforms.py` while in there: MSIHANDLE
is a 32-bit table index, not a pointer, and the handles were declared
`c_void_p`. It would most likely have worked by accident on x64 — the upper
half stays zero and the calling convention ignores it — but it is now
`c_uint32`, with `MsiCreateRecord`'s return type declared to match.

### Windows CI: wrong namespace on WinUtil::DecodeWindowHandle (2026-08-27)

The Windows build broke on master (run 33020383634, both x64 and arm64) with
`'mozc::WinUtil' is not a class, namespace, or enumeration` from
`shortcuts_window.cc`. `DecodeWindowHandle` is a static member of
`mozc::WinUtil` in `base/win32/win_util.h`, but two of the windows added in
"Big Windows batch" qualified it as `::mozc::win32::WinUtil` — the namespace
that `base/win32/wide_char.h`'s `Utf8ToWide` / `WideToUtf8` live in, which is
probably where the habit came from. Fixed in both `shortcuts_window.cc` and
`symbols_palette_window.cc`; only the first had been reached before Bazel
aborted, so the second would have failed the next run. The BUILD deps were
already correct.

Note the build stopped at the first error, so targets after it were never
compiled — a green run is the only real confirmation there was nothing else.

That played out immediately: run 33025045301 got past both of those files
and then failed on `'wil/resource.h' file not found` in the new
`shadow_window` target, which was missing `@com_microsoft_wil//:wil` from
its deps. Added. Because `toolbar_window` depends on `shadow_window`, the
toolbar's own changes still have not been compiled by anything.

### Drop shadows for the frameless popup windows (2026-08-27)

Both popups are frameless (`Qt::ToolTip | Qt::FramelessWindowHint`), so no
window manager decorates them and they sat on whatever was behind them with
no visible edge. Qt clips a `QGraphicsDropShadowEffect` to its top-level
widget's bounds, so a frameless popup cannot cast one itself; it has to sit
inside a slightly larger translucent parent for the shadow to spill into.
`CreateShadowFrame()` in
[`qt_window_manager.cc`](src/renderer/qt/qt_window_manager.cc) builds that
parent, and geometry now goes through `MoveContent` / `ResizeContent` /
`ContentRect`, which all speak in terms of the *content* rect. The
positioning maths and the rect reported back to the IME are unchanged — the
12px margin never leaks into either.

The frame deliberately has **no layout**. The first attempt used a
`QVBoxLayout` with contents margins, which imposed the table's
`minimumSizeHint()` — 90x90 for a `QAbstractScrollArea` — on the frame. A
top-level `resize()` was never clamped that way, so short candidate lists
(a single row is ~24px tall) would have been silently inflated to 90px.
Positioning the child by hand keeps the requested size exact. This was
caught by modelling the call sequence in PySide6 and comparing old against
new across a range of sizes: 180x60 came back as 180x90 and 64x24 as 90x90
under the layout, and exact without it.

Translucency needs a compositor. Wayland and GNOME/X11 always composite; on
bare X11 with no compositing manager the margin degrades to an unpainted
border rather than breaking the popup.

On Windows the candidate and infolist windows already carried
`CS_DROPSHADOW`, and the symbols palette and shortcuts window have real
chrome that DWM shadows. The toolbar had none: it is `WS_EX_LAYERED`, which
`CS_DROPSHADOW` does not apply to, and DWM does not decorate a caption-less
`WS_POPUP`. It now gets one from a separate click-through window,
[`shadow_window.{h,cc}`](src/renderer/win32/shadow_window.h), stacked
immediately behind it.

The alternative — inflating the toolbar's own bitmap and drawing the shadow
into the margin — was rejected because it would move the origin of every
button rect, and with it hit testing, dragging, screen-edge clamping and the
MSAA rects in `toolbar_accessible.cc`. A separate window leaves all of that
untouched; `WS_EX_TRANSPARENT` keeps it out of hit testing entirely. It is
driven from `ToolbarWindow::UpdateShadow()`, called from `Redraw()`, from
the first show, and from `WM_WINDOWPOSCHANGED` so it stays glued during a
drag (the system moves the toolbar itself, so no redraw happens until
`WM_EXITSIZEMOVE`). The bitmap is rebuilt only when size, radius or DPI
scale changed, so a hover repaint costs one `SetWindowPos`. Restacking the
shadow behind the toolbar can send the toolbar its own
`WM_WINDOWPOSCHANGED`, so `updating_shadow_` guards against recursing.

The shadow is a signed-distance rounded rect with a quadratic falloff rather
than a real Gaussian convolution — visually equivalent for a solid rounded
rect, at one `sqrt` per pixel.

The Windows sync overlay is deliberately left alone. It is uniformly
translucent (`SetLayeredWindowAttributes`), so a shadow behind it would show
*through* it.

The Linux toolbar ([`unix/ibus/mozc_toolbar.cc`](src/unix/ibus/mozc_toolbar.cc))
was missed by the first pass, which only covered the candidate and infolist
windows. It is a GTK3 undecorated toplevel whose chrome is an event box
styled by CSS; it had a 1px border but no `box-shadow`. Added one, plus a
12px `margin` on the frame for the shadow to fade into, since GTK draws
box-shadow into a widget's margin. The toplevel's default size and height
request grew by twice that so the chrome keeps its own dimensions.

That margin is transparent but still part of the window, and an ARGB toplevel
accepts input across its whole surface, so it would have become a halo that
swallowed clicks meant for the window behind. `UpdateToolbarInputShape()`
restricts the input region to the frame's allocation on every size-allocate.
GTK does this itself for its own client-side decorations, but not for a
margin applied to a child widget.

On macOS the renderer panels are `NSPanel`s with `hasShadow` left at its
default of YES and nothing turning it off, so they should already have one.

None of the Windows code here has been compiled or run; it was written on
macOS. The shadow's appearance was checked by rendering the same constants
and formulas offscreen, but the window plumbing — z-order, the drag path,
DPI changes, and that clicks still reach the toolbar — needs a Windows test.

### Settings: Advanced tab was vertically centred, not top-aligned (2026-08-27)

The Advanced tab (`inputSupportTab`, "Avancé") was the only one of the six
`.ui` tabs whose `QVBoxLayout` had no trailing expanding spacer. With
nothing in the layout able to absorb the leftover height, Qt spreads it
around the items instead, so the two setting groups drifted apart and away
from the top of the page as the dialog grew. Added the same
`Minimum`/`Expanding` spacer the other five tabs already end with.

Measured before and after by loading `config_dialog.ui` through PySide6 with
the dialog's real stylesheet and the Linux visibility rules applied, at the
same size as the reported screenshot. Advanced went from first item at
y=134 with a 124px inter-group gap to y=11 with a 1px gap; the other five
tabs were already at y=11 and were unchanged. The two tabs built in code,
Shortcuts and Sync, both end in `addStretch()` and were never affected.

### Remove Ctrl+Alt+vowel macron shortcuts (2026-08-27)

The default way to type ā ē ī ō ū is **Right Shift tap, then a vowel** in
Direct input, on Windows, macOS, and Linux. `Ctrl+Alt`+vowel (and the
`Ctrl+RightAlt` / `Ctrl+AltGr` aliases, plus Shift for capitals) is no longer
bound: that chord collided with desktop shortcuts and with AZERTY `AltGr`
(which Windows reports as Ctrl+Alt).

Removed from every default keymap TSV (`ms-ime`, `atok`, `kotoeri`,
`chromeos`, `mobile`). Dropped the client hacks that existed only for the
chord: macOS `tryMacronVowelChord` / `macron_shift` in
`mac/mozc_imk_input_controller.mm` and `mac/KeyCodeMap.mm`; the Windows
uppercase `key_code` fixup in `win32/base/keyevent_handler.cc`; IBus
Ctrl+Alt+Hiragana → `a` in `unix/ibus/key_translator.cc`. Tests that pinned
those hacks are gone.

Unchanged: **`Ctrl+Alt+Right Shift`** on Windows (Left Shift mode lock);
**AltGr+¨** / **AltGr+^** as a layout dead key. ASCII composition still does
not arm Right Shift — switch to Direct input (or use AltGr+¨) for macrons
there.

Docs: `docs/MACRON_VOWELS.md`; ShareDocs `WINDOWS_TESTING.md`,
`MACOS_TESTING.md`, `Testing_Checklist_WP7.md`, `Keybinding_notes.md`,
`Fonctions.md`.

### Windows: multilingual MSI (en-US / fr-FR / ja-JP) (2026-08-27)

`marinaMoji64.msi` is now a single package that installs in English, French
or Japanese according to the machine's language. It had been English-only
since 2026-08-08, when the four user-visible installer strings inherited
from upstream Mozc were translated out of Japanese and `<Package>` moved
from `1041`/`932` to `1033`/`1252`; that entry noted a genuinely
multilingual installer as a larger change, and this is it.

**Strings.** The four messages — the Windows-version gate, the
administrator-privileges gate, the ARM64 gate, and the
newer-version-installed error — plus the summary-information description now
come from [`win32/installer/loc/*.wxl`](src/win32/installer/loc/) via
`!(loc.*)`, with `<Package>`'s `Language`/`Codepage` from
`$(var.InstallerLanguage)` / `$(var.InstallerCodepage)`. Those defines have
no fallback, so a culture whose `.wxl` is missing fails the build instead of
producing a mislabelled MSI.
[`installer_cultures.py`](src/win32/installer/installer_cultures.py) holds
the one culture table that `build_installer.py` and `embed_transforms.py`
both read, so they cannot disagree about which cultures exist.

**Packaging.** `build_installer.py` gained `--culture` and `--loc_file` and
runs once per culture, producing `marinaMoji64.<culture>.msi`. Those are
intermediates — individually buildable for debugging, but not what ships.
[`embed_transforms.py`](src/win32/installer/embed_transforms.py) then diffs
the fr-FR and ja-JP databases against the en-US one with
`MsiDatabaseGenerateTransformW`, stores each result in the en-US database's
`_Storages` table under its LCID, and rewrites the summary `Template` to
`<platform>;1033,1036,1041`, which is what tells Windows Installer there are
language transforms to choose between. It drives msi.dll through ctypes
rather than shelling out to `msidb.exe` or the SDK's `WiSubStg.vbs`: msi.dll
is on every Windows machine, the SDK tools would be a new build dependency,
and the VBScript samples are no longer shipped at all. Both validation
arguments to `MsiCreateTransformSummaryInfoW` are zero — a language
transform legitimately changes the package language, so validating it
against the base would reject it.

The genrule body moved to
[`installer.bzl`](src/win32/installer/installer.bzl) because BUILD files
cannot define functions, and `//win32/installer` is a filegroup over the
combined package. The output path is unchanged, so `//:package`, the CI
artifact paths, the release asset name and the docs all keep working; the
Windows CI workflow is byte-identical to before this work, and the release
workflow differs only by a comment. The upstream Mozc and
GoogleJapaneseInput brandings pass no culture and still build a single
unlocalized MSI from their own .wxs.

**Two consequences worth knowing about.**

*ProductCode is derived, not minted per build.* A language transform may not
change the ProductCode, so all three cultures of a version must share one,
ruling out the fresh GUID WiX generates by default. It is now
`uuid5(namespace, branding-version-arch)`. That preserves what upstream
relied on — the ProductCode changes with the version, so upgrades do not
trip "Another version of this product is already installed" — and adds
reproducibility: rebuilding a version yields the same ProductCode rather
than a new one.

*Codepage is 65001 everywhere,* including ja-JP, which was 932. A single
database string pool has to hold French accents and Japanese kana at once,
and no ANSI codepage does. UTF-8 MSI support long predates the Windows 10
1809 floor this package already enforces.

`embed_transforms.py` also refuses to embed a transform over 512 KB. One
should be a few KB here; a large one would mean WiX did not produce
byte-identical cabs across the three passes and the transform is carrying a
second copy of the payload. Failing the build beats shipping a package
several times the intended size.

**Untested on Windows.** None of the msi.dll code has executed — it cannot
run on the macOS host the rest of this was written on. What was checked
offline: ProductCode identical across cultures and distinct per
version/arch, the culture tables and `.wxl` files agreeing on LCID and
codepage, every `!(loc.*)` and `$(var.*)` resolving, and the
argument-validation paths. Still to check on the first Windows build, in
order: that transform sizes come back small, that `Template` reads
`x64;1033,1036,1041`, that **upgrading over an already-installed version
still works** (the ProductCode change lands here), and that a non-elevated
run on a French or Japanese machine shows a translated message.

**Scope.** This only ever covered the installer's own strings, all of which
are error-path: a successful install looks the same in every language. The
progress and uninstall chrome is drawn by msiexec in the OS UI language, and
the cache service's display name and description come from the binary's
string resources (`@[#marinamoji_cache_service.exe],-100`/`-101`), so
neither was the MSI's to localize. The installed credits file is still
`credits_en.html` in all three languages.

### Windows: Left Shift double tap looked like it needed a third tap (2026-08-26)

On Windows the mode lock appeared to engage only on the *third* Left
Shift tap: tap 1 flipped Hiragana → Direct, tap 2 flipped back with no
padlock, tap 3 showed the padlock. The gesture itself was fine all
along — the lock engages on tap 2 as designed, and the toolbar was
drawing the wrong flag.

`left_shift_direct_lock` only ever exists on `output.status()`, where
`Session::OutputMode` sets it. But `ToolbarWindow::OnUpdate` prefers
`application_info().indicator_info().status()` whenever it is present
(deliberately, for mode/activated: the TIP's `TipInputModeManager` is
the authoritative state there and renderer output can lag during focus
transitions). That Status is built field by field in
[`tip_ui_handler_conventional.cc`](src/win32/tip/tip_ui_handler_conventional.cc)
-- `activated` and `mode`, nothing else — so the lock flag read back as
its proto default `false`.

The timing is what disguised it as a lost keystroke: `indicator_info`
is attached exactly when `IsIndicatorVisible()`, i.e. just after a mode
change. Tap 2 changes the mode *and* engages the lock, so that update
carried `indicator_info` and the toolbar drew the unlocked icon. Tap 3
changes nothing (`ToggleLeftShiftDirect` early-returns once locked), the
indicator has gone, the toolbar falls back to `output.status()` — and
the padlock finally appears.

`ToolbarWindow::OnUpdate` now reads the lock from `output.status()`
only, never from whichever Status supplied mode/activated, and keeps it
sticky when an update carries no status at all (the same pattern as
`use_traditional_kanji_` beside it). The TIP also copies the flag into
`indicator_info.status()` so the two sources agree and the next reader
of `indicator_info` does not fall into the same partial-Status trap.

Ruled out first, with a test rather than by reading: `session_test.cc`
gained `LeftShiftDoubleTapLocksWithWindowsClientKeyShape`, which replays
the Windows key shape through the engine — every tap as a *key-up*
whose `KeyEvent` carries the client's cached `mode`/`activated`,
`TestSendKey` before each `SendKey`, each reply's status fed into the
next event — and two taps lock. The pre-existing tests sent a bare
modifier-only event, which macOS and Linux do but the TSF client never
does, so the mode-dependent early returns in `ToggleLeftShiftDirect` and
`ToggleLeftShiftModeLock` had no Windows-shaped coverage. Neither Win32
change is compiled here (macOS tree); the session test passes.

### Windows: taskbar mode indicator returned after a Deactivate/Activate cycle (2026-08-26)

The fix from "Actually hide taskbar mode icon by removing it from the
langbar" worked only until TSF cycled the text service. `TipLangBar`
started `mode_icon_registered_` at `true`, `UninitLangBar()` never reset
it, and `InitLangBar()` re-added both input-mode items unconditionally.
TSF calls `Deactivate()` and `ActivateEx()` repeatedly on the *same*
text service object — switching keyboard layouts and back is enough --
so after the first cycle the flag read `false` while the items had just
been re-registered. `UpdateMenu()` then saw its state as already matching
the preference, removed nothing, and the mode icon stayed in the taskbar
regardless of the toolbar setting.

Registration is now derived in one place, `SyncModeIconRegistration()`,
which reconciles the two items against `LoadToolbarVisiblePreference()`.
`InitLangBar()` only *creates* them and calls the helper, so when the
toolbar is visible they are never added in the first place (no window
where the icon flashes up between activation and the first focus
change); `UninitLangBar()` clears the flag, which now starts `false`
since nothing is registered before init. Unverified from macOS.

Still open if the icon persists: the Windows 10/11 tray indicator may
not be the langbar item at all but the shell's own input indicator
reading the TSF open/close and conversion-mode compartments, in which
case no `ITfLangBarItemMgr` juggling can hide it.

### Windows toolbar: Shortcuts window opened behind the focused app (2026-08-26)

The toolbar's **Shortcuts** button looked dead on Windows for the same
reason it did on macOS, expressed in Win32 terms.
`ShortcutsWindowTraits` was `WS_OVERLAPPEDWINDOW, WS_EX_TOOLWINDOW` —
no `WS_EX_TOPMOST` — while `ShortcutsWindow::OnUpdate` shows the window
with `ShowWindow(SW_SHOWNA)` (show without activating). The renderer is
not the foreground process, so the window was created and shown
*underneath* the application being typed into: no error, nothing
visible.

The Symbols Palette already documents this trap in
[`symbols_palette_window.h`](src/renderer/win32/symbols_palette_window.h)
("The toolbar is topmost, so the palette must be as well. Otherwise
`SW_SHOWNA` succeeds but the palette is immediately covered by the
focused application") — the shortcuts window was the one window that
had not been given the same treatment. It is now `WS_EX_TOPMOST` too.
`WS_OVERLAPPEDWINDOW` and `SW_SHOWNA` are kept, so it stays resizable
and focusable but does not steal focus from the text field until the
user clicks it. Not yet built or run: this is Win32/ATL, unverified
from a macOS tree.

### Windows toolbar: wordmark rendered soft at every DPI (2026-08-26)

The long marinaMoji logo looked noticeably less crisp than the six
square icons beside it. The generated logo PNGs are one pixel too tall
— `logo_long_light_24.png` is **108x25**, not 108x24 (likewise 162x37
and 216x49) — because `resvg` honours the requested *width* and derives
the height from the aspect ratio, rounding up (108 / 4.4901 = 24.05 ->
25).

`ToolbarWindow` fits the logo to the icon height, so it computes a draw
size of `round(108 * 24 / 25) x 24 = 104x24`, which differs from the
asset's `108x25` and therefore trips `BlendIcon`'s resample path: a
0.96x bilinear pass over letterforms whose stems are about a pixel
wide, at *every* DPI including 100%. The square icons are `24x24` drawn
at 24 and are blitted 1:1, which is why only the wordmark looked soft.

[`generate_toolbar_icons.py`](src/data/images/win/generate_toolbar_icons.py)
now renders the logo at 4x and does one Lanczos downsample to exactly
`(width, size)`, so the shipped PNG is exactly the tier height whatever
resvg rounds to; `verify_pngs()` asserts the dimensions (square icons
exactly `size x size`, logo exactly `size` tall) so this cannot regress
silently. **The PNGs themselves have not been regenerated** — that needs
`pip install resvg-py pillow` and a run of the script.

Not addressed: at 125% and 175% scaling everything is resampled anyway,
because `kIconSizeTiers` is {24, 36, 48} while `icon_draw_size_` becomes
30 or 42. Adding 30 and 42 tiers would make the two most common Windows
laptop scale factors 1:1, at the cost of two more PNGs per icon and a
full asset regeneration.

### macOS toolbar: Shortcuts button opened a window nobody could see (2026-08-26)

The toolbar's **Shortcuts** button appeared dead: clicking it did
nothing. `MozcShortcutsWindowController` built a plain `NSWindow`, and
the IME bundle is `LSBackgroundOnly` + `LSUIElement`
([`src/mac/Info.plist`](src/mac/Info.plist)) — a background-only process
cannot order an ordinary window to the front, so
`makeKeyAndOrderFront:` silently did nothing. Every other window the IME
shows (the toolbar itself, the symbols palette) is a non-activating
floating `NSPanel`, which is why those work.

The shortcuts window is now built like the symbols palette:
`NSWindowStyleMaskNonactivatingPanel`, `floatingPanel:YES`,
`NSPopUpMenuWindowLevel`, `hidesOnDeactivate:NO`,
`becomesKeyOnlyIfNeeded:YES` (so its three tables stay scrollable and
selectable without stealing focus from the app being typed into), and
`CanJoinAllSpaces`.

### macOS: Right Shift in Direct input toggled Manyōshū instead of arming the macron (2026-08-26)

A Right Shift tap in Direct input switched to katakana rather than
arming the macron dead key. `-dispatchRightShiftAlone:` called
`-ensureConverterActivated:` before sending the tap, so the session had
already left `ImeContext::DIRECT` by the time it arrived;
`Session::IsMacronEligibleContext()` was then false and the tap fell
through to `ToggleManyoshuHiragana`. Because that path does not consume
the key, `macronDeadKeyPending_` was cleared too — the dead key could
never arm on macOS at all.

The client no longer activates the session while `mode_` is DIRECT:
`Session::SendKey` is answered whether or not the session is activated,
so the tap reaches the server either way. The same activation was
removed from the macron *completion* key in `-handleEvent:client:`
(previously `mode_ != DIRECT || macronWasPending`), since
`Session::InsertMacronVowel` commits the vowel directly only while the
session is still in `ImeContext::DIRECT` — otherwise it falls through to
`InsertCharacter` and would have composed あ instead of committing ā.
Linux never had this bug: `mozc_engine.cc`'s inactive-key gate lets the
tap and the completion through without any `TURN_ON_IME`.

### Number-row shortcuts: unbound slots beep (not a macOS bug) (2026-08-26)

Investigated `Ctrl+Shift+2` (odoriji palette) and `Ctrl+Shift+5`
(hiragana/direct) beeping on macOS while `Ctrl+Shift+1` and `3` worked.
The key path was innocent: `KeyCodeMap` maps *physical* `kVK_ANSI_1`…`0`
under Ctrl+Shift to US digits before any layout translation, so Dvorak
and AZERTY match QWERTY slots. The saved config simply had the palette
on slot **6** and hiragana/direct on slot **9**;
`GetEffectiveMarinaNumberRowBindings` falls back to the defaults only
when the stored list is *empty*, so a saved list is used verbatim and
the unbound chords fall through to the ordinary keymap, are consumed by
nobody, and beep. No code changed. Worth knowing that there is no
"restore defaults" control in the Shortcuts tab — a slot moved by
accident has to be moved back by hand.

### macOS: diagnosed ad-hoc-signed Converter/Renderer getting SIGKILLed (2026-08-26)

Investigated a local install where the Input Sources list showed the raw
mode key (`com.apple.inputmethod.J…`) instead of "marinaMoji", and the
input source had no mode submenu or candidate toolbar at all.

The bundle's own localization was fine (`English.lproj/InfoPlist.strings`
correctly maps `com.apple.inputmethod.Japanese` → `marinaMoji`), so the
menu-label issue is HIToolbox caching the mode name from an earlier,
incomplete registration — cleared by removing the input source, deleting
`~/Library/Preferences/com.apple.HIToolbox.plist`, logging out/in, and
re-adding it.

The missing submenu/toolbar had a different, more consequential cause:
`~/Library/Logs/DiagnosticReports/marinaMoji{Converter,Renderer}-*.ips`
showed both helper processes killed on launch with `SIGKILL (Code
Signature Invalid)`, `CODESIGNING` / Launch Constraint Violation — the
main `marinaMoji` binary loads leniently via IMKit, but `launchd`-spawned
agents (`org.mozc.inputmethod.Japanese.Converter`/`.Renderer`) hit a
stricter signature check on current macOS that plain ad-hoc signing
(`codesign -s -`) doesn't satisfy. [`src/config.bzl`](src/config.bzl)
hardcodes every codesign identity — release, testing, and installer — to
`MACOS_CODESIGN_IDENTITY_PSEUDO` ("-"). No code changed yet; the fix is
to sign with a real (free, self-generated) Apple Development certificate
and point `MACOS_CODESIGN_IDENTITY_TESTING` at it before rebuilding.

Also noted: the `.pkg` installer being unsigned only blocks the initial
double-click (right-click → Open, or `xattr -d com.apple.quarantine`
works around it) and is unrelated to the launch-constraint crash above.

### macOS: IME process crash while typing (empty preedit / `;r`) (2026-08-26)

Typing sometimes stopped until the input source was switched away and
back. Crash reports (`marinaMoji-*.ips`) showed the IME process
(`marinaMoji`) dying with `EXC_BAD_ACCESS` in `objc_retain` /
`objc_storeStrong`, not the converter daemon. Stack:

`handleEvent` → `updateComposedString:` → `-selectionRange` →
`[IMKInputController selectionRange]` → `composedString:`.

After a commit with an empty preedit (including `;r` inserting a
kaeriten then clearing marked text), `cursorPosition_` is `-1` and the
code called Apple's `selectionRange`, which immediately retains
`composedString_`. Word and other hosts also retain the marked-text
object; we were handing them the same `NSMutableAttributedString` we
keep mutating, so that pointer could already be bad. Switching IMEs
relaunches the IMK process, which is why that recovered it.

`mac/mozc_imk_input_controller.mm`: compute the caret from our own
preedit (`markedTextSelectionRange`) instead of `[super selectionRange]`;
`composedString:` and `setMarkedText:` now use an immutable snapshot
(`composedStringSnapshot`).

### macOS Preferences: leftover English and clipped descenders (2026-08-26)

The Qt Preferences window still showed English on Shortcuts, Sync,
privacy copy, updates, Apply/Cancel/OK, and the experimental-vocabulary
checkbox: those strings used `tr()` / `QObject::tr()` but had never been
extracted into `config_dialog_fr.qtts` / `.qm`. Filled unfinished FR/JA
catalogs (including long Shortcuts/Sync strings), regenerated
`config_dialog_{en,fr,ja}.qm` via `lupdate`/`lrelease` (`.qtts` copied
through a temporary `.ts`). Shortcut-table actions now use explicit
`QObject::tr(...)` in `ActionLabel()`; dictionary-pack checkbox uses a
literal `tr("Experimental vocabulary…")`; OK is `tr("OK")`.

Descenders (`g`, `p`, `y`) were clipped: stylesheet padding on labels,
checkboxes, buttons, tab bar, and table items; `AdjustTabBarForDescenders`;
`usageStatsMessageGroup` size policy Fixed → Minimum; wrapped-label
contentsMargins; shortcuts table row height = font height + 14. Relabelled
"Start in at system startup" → "Initial kanji style".

### macOS IME menu: localize leftover English; ellipsis only for dialogs (2026-08-26)

After the Config nib loaded, several extra-menu titles stayed English
because they were hardcoded in the xib; code-inserted items already used
`MarinaLocalizedString`. `applyLocalizedImeMenuTitles` now maps actions to
`MM.*` keys after nib load and in `-menu`. Added
`MM.Reconversion`, `MM.Preferences`, `MM.AddWord`, `MM.About`,
`MM.DictionaryTool` in `mac/Resources/{en,fr,ja}.lproj/Localizable.strings`.

Ellipsis follows the macOS convention: **…** means the item opens another
window; immediate actions have no dots. "Add a word" got an ellipsis.

### macOS IME extra menu missing under French (and similar) locales (2026-08-26)

marinaMoji was selected in the input menu but only system items appeared
(no Traditional kanji, Odoriji, Toolbar, Preferences, …). Extra commands
come from `Config.nib`. That nib lived only in `English.lproj` /
`Japanese.lproj`. `fr.lproj` and `French.lproj` had strings but **no**
`Config.nib`. As the main bundle, `loadNibNamed:@"Config"` returns `NO`
when preferred localizations are `fr`/`French`, so `menu_` stayed nil.

Japanese usually still found `Japanese.lproj/Config.nib`. Languages
without their own Config nib (e.g. Chinese) would fail the same way;
adding a strings-only lproj without a Base/nib would reproduce it.

Fix: `mac/Base.lproj/Config.xib` (always found); File's Owner in
English/Japanese/Base xibs is `MozcImkInputController` (was
`GoogleJapaneseInputController`); nib load retains `topLevelObjects_`,
searches known localizations, and falls back to a programmatic menu.
`mac/BUILD.bazel` includes `Base.lproj/Config.xib`.

### macOS toolbar restored off-screen after an external monitor (2026-08-26)

After a source build the floating toolbar seemed missing. The IME was
running; `~/Library/Application Support/marinaMoji/toolbar.conf` still
had `x=1591` from an external display, off a 1512-wide built-in screen
(`onscreen=false`). Immediate workaround: move the saved origin on-screen.

`mac/mozc_toolbar.mm` now clamps restored and dragged origin onto a
visible screen (same idea as Windows `ClampToVisibleArea`).
`MozcToolbarShow` / `EnsureToolbar` call `clampWindowToVisibleScreen`.

### Shortcuts tab: Right Shift macron dead key and mode lock (2026-08-26)

The Shortcuts help paragraph still described Right Shift only as the
hiragana ↔ Manyōshū toggle, and mentioned only the Windows
`Ctrl+Alt+Right Shift` lock chord. It now matches the engine: in Direct
input a Right Shift tap arms the macron dead key; in Japanese modes it
still toggles Manyōshū; double-tap Left Shift locks the mode on all
platforms (Windows can also use `Ctrl+Alt+Right Shift`). Updated
`config_dialog_shortcuts_tab.cc` and the FR/JA `config_dialog_*.qtts` /
`.qm` catalogs.

### Settings: clarify Emoticon vs. Emoji conversion with an example (2026-08-15)

[#10](https://github.com/marinaMoji/marinaMoji/issues/10): the two "special
conversions" checkboxes (顔文字変換/Emoticon and 絵文字変換/Emoji) were
easy to mix up from the label alone. Added a `toolTip` to each in
`gui/config_dialog/config_dialog.ui` with a concrete example: Emoticon is
text-based faces like `(T_T)`, `＼(^o^)／`; Emoji is pictograph characters
like `😀`, `🐶` — each tooltip also points at the other checkbox by name so
the distinction is visible without needing both tooltips open at once.
Added matching `<source>`/`<translation>` entries to
`config_dialog_{en,fr,ja}.qtts` and regenerated the corresponding `.qm`
catalogs with `lrelease` (verified via `strings`/UTF-16 decode that all
three landed in the compiled binaries). Couldn't build the actual GUI
target locally to see the tooltip rendered (`//gui/config_dialog:config_dialog`
fails here on a pre-existing, unrelated Qt toolchain gap — the Bazel-fetched
`qt_mac` repository doesn't have `libexec/uic`/`QtCore.framework` on this
machine) — validated `config_dialog.ui` and all three `.qtts` as well-formed
XML instead, and matched the existing `text` property's exact tag structure
for the new `toolTip` property.

### Symbols Palette: close on Escape or on focus loss, all three platforms (2026-08-15)

Leaving the palette open without clicking a symbol left it stuck on screen
permanently on Linux (Ubuntu/Wayland), reportedly triggering a compositor
error — an always-on-top, undecorated, never-focusable window with no way to
dismiss it. Root cause on all three platforms is the same design choice: the
palette window deliberately never takes keyboard focus/activation (GTK
`accept_focus=FALSE`, macOS `NSWindowStyleMaskNonactivatingPanel`, Windows
`WS_EX_NOACTIVATE` + `SW_SHOWNA`), so it doesn't interrupt the text field
being composed in — but that also means it can never receive an Escape key
press directly, and "click outside to dismiss" can't rely on the window
losing focus the normal way, since it never has it.

- **Linux** (`unix/ibus/mozc_engine.cc`, `unix/ibus/mozc_toolbar.{h,cc}`):
  Escape is intercepted early in `ProcessKeyEventInternal` — since the
  palette window can't receive it, it has to be caught in the engine's
  normal key pipeline instead, via a new `MozcToolbarHideSymbolsPalette()`.
  "Click outside" is handled in `FocusOut`, which now closes the palette
  unconditionally before its existing (unrelated) toolbar-hide-scheduling
  check — as a side effect this also unblocks that check, which previously
  stayed blocked forever once the palette opened, since it explicitly skips
  scheduling the toolbar hide while the palette is visible.
- **macOS** (`mac/mozc_toolbar.mm`): added `-cancelOperation:` (the standard
  NSResponder hook for Escape) and `-windowDidResignKey:` on
  `MozcSymbolsPaletteWindowController`, both calling a new shared
  `-dismissPalette` (extracted from the existing "close after inserting a
  symbol, unless pinned" path). This works because the panel *is* made key
  on open (`-symbolsClicked:`'s `makeKeyAndOrderFront:`) despite being
  non-activating — nonactivating panels can become key for their own
  controls without stealing app activation from the composing field's app,
  so both Escape and losing key status route to us reliably.
- **Windows** (`win32/tip/tip_keyevent_handler.cc`): added
  `TryCloseSymbolsPaletteOnEscape`, intercepted in `OnKey` the same way as
  the existing marina number-row shortcuts, directly flipping
  `TipPrivateContext::symbols_palette_visible()` and forcing a layout
  refresh (`TipEditSession::OnLayoutChangedAsync`) — no round trip to
  `mozc_server`, matching how `SHOW_SYMBOLS_PALETTE`/`HIDE_SYMBOLS_PALETTE`
  are already local-only UI signals never forwarded to the session
  (`win32/tip/tip_edit_session.cc`). "Click outside" needed **no code
  change**: `OnKillThreadFocus` → `TipUiHandlerConventional::OnFocusChange`
  already sends a `RendererCommand` with no `application_info` on real
  focus loss, and `SymbolsPaletteWindow::OnUpdate` already treats that as
  "close the palette" — that path just wasn't being exercised by Escape
  because Escape doesn't change focus at all.

**Verification:** `//mac:mozc_toolbar` builds clean. The Linux and Windows
changes could not be compile-verified on this host (GTK headers and the
Win32/TSF toolchain both unavailable on macOS) — brace/paren balance and
every touched dependency were checked by hand, but both need a real
Linux/Windows build before merging, same limitation as the other Linux/
Windows fixes in this batch.

### Diagnosed: new kaeriten shortcuts not taking effect was a stale Bazel build, not a code bug (2026-08-15)

Reported after the `;jo`/`;c`/`;g`/`;to` remap (#21, above): the new shortcuts
didn't work when actually typed on Linux. Traced end-to-end through the real
`composer::Table` (not just the display-only shortcut list) and found the
compiled-in `system://kaeriten.tsv` resource — embedded at build time via
`base/gen_config_file_stream_data.py` into `config_file_stream_data.inc` —
was serving the **old** `;u`/`;m`/`;d`/`;t` mapping under this repo's test
build configuration (`bazel-out/*-ST-*/`), while a plain `bazel build` of
the same genrule, and the default `bazel-out/*-fastbuild/` config, both
correctly reflected the new mapping already committed to
`data/preedit/kaeriten.tsv`. I.e. the source and default build were correct
throughout; one specific cached build-graph configuration had a stale
`config_file_stream_data.inc` left over from before the remap. `bazel clean`
followed by a full rebuild resolved it — every config now agrees.

Given this affects the same file (`data/preedit/kaeriten.tsv`), and Linux
package builds are also plain Bazel builds subject to the same staleness
risk, this most likely explains the Linux report directly: rebuild from a
clean state before repackaging.

Added `TableTest.KaeritenShortcuts` (`composer/table_test.cc`) as a
permanent regression test — it initializes a real `Table` through
`InitializeWithRequestAndConfig` (the production path, not synthetic test
data) and checks every current kaeriten shortcut resolves correctly, and
that none of the four retired `;u`/`;m`/`;d`/`;t` inputs still resolve. This
is the first test coverage of the kaeriten table through the actual
composer, rather than just the TSV-parsing helpers or the shortcuts-display
list — it would have caught this class of staleness (or a real mapping
regression) immediately.

### Symbols Palette: added ヶ to the Symbols tab (2026-08-15)

[#19](https://github.com/marinaMoji/marinaMoji/issues/19): ヶ (katakana
small ke, as in 三ヶ日) isn't a repetition mark, so it doesn't belong on the
Odoriji tab, but it's common enough in place names to deserve one-click
access alongside the `xke` romaji chord. Added to the three duplicated
`BuildDefaultGeneralSymbols`/`kGeneralSymbols` literal lists that back the
Symbols Palette's "Symbols" tab: `unix/ibus/mozc_toolbar.cc`,
`mac/mozc_toolbar.mm`, `renderer/win32/symbols_palette_window.cc`. Also
noted in `docs/SYMBOLS_PALETTE.md`. In passing: the Windows list uses
`－` (fullwidth hyphen-minus, `\xFF0D`) at the position where mac/Linux use
`×` (multiplication sign, U+00D7) — a pre-existing mismatch, left alone
since it's out of scope here.

### Linux: odoriji palette flashed top-left and vanished when opened from the IME menu (2026-08-15)

[#20](https://github.com/marinaMoji/marinaMoji/issues/20): `MozcEngine::FocusOut`
(`unix/ibus/mozc_engine.cc`) unconditionally hides the candidate window and
calls `RevertSession` on every focus loss. Clicking "Odoriji" in the ibus
panel/property menu — a separate surface from the focused text field —
tends to bounce keyboard focus off and back, so `FocusOut` fires right after
`PropertyActivate` shows the palette. `Session::Revert` (`session/session.cc`)
is a genuine no-op for the odoriji palette when there's no preedit (it only
touches undo-context/converter state in `PRECOMPOSITION`), so the palette
stays alive server-side — but `FocusOut`'s own `Hide()` call tears it down
client-side anyway, orphaning it until the next real keystroke (e.g. Space)
resyncs client and server state. That resync is what made the bug look like
"press Space once and it works": the underlying session was fine the whole
time, only the client's window got prematurely hidden. Also explains the
top-left flash: candidate window positioning is fully delegated to ibus
(`IBusCandidateWindowHandler::UpdateCursorRect` is a no-op by design), which
falls back to a default position when the palette opens without a
recently-established cursor context — as happens when triggered from the
menu rather than a real keystroke.

Fix: added `odoriji_property_show_time_` (`unix/ibus/mozc_engine.h`), set
when the property-menu handler sends `SHOW_ODORIJI_PALETTE`. `FocusOut`
skips its `Hide()`/`RevertSession()` calls if it lands within 500ms of that
timestamp, treating it as the spurious focus bounce rather than a genuine
focus change — everything else in `FocusOut` (toolbar-hide scheduling,
`ResetContentType`, `SyncData`, tracked-modifier release) still runs
normally. Follows the same "don't tear down a just-opened palette on a
focus blip" precedent already used for the Symbols Palette
(`!MozcToolbarIsSymbolsPaletteVisible()`, one line above), and the same
debounce-window shape already used elsewhere in this file (300ms
autorepeat suppression, 150ms toolbar-hide delay).

### Linux: Ctrl+Shift+5 only toggled Hiragana→ASCII, not the reverse (2026-08-15)

[#13](https://github.com/marinaMoji/marinaMoji/issues/13): `MozcEngine::ProcessKeyEventInternal`
(`unix/ibus/mozc_engine.cc`) only called `DispatchMarinaNumberRowShortcut` —
which already handles both toggle directions correctly via
`TURN_ON_IME`/`TURN_OFF_IME` — *after* the "IME inactive, forward to
application" early-return gate. That gate only lets a key through while
inactive if it's in the keymap's `DirectInput` table, and `Ctrl Shift 5`
isn't (only backtick is, for plain `IMEOn`). So with the IME off (ASCII),
Ctrl+Shift+5 never reached the dispatcher at all and was forwarded straight
to the focused application; with the IME on (Hiragana), the gate doesn't
apply and the toggle worked. Moved the dispatch call above the gate so it
runs unconditionally, matching `win32/tip/tip_keyevent_handler.cc`'s `OnKey`
(added during the recent Windows number-row port), whose "not gated on
`open`" comment already claimed this was how ibus behaved — it wasn't, until
now.

### Kaeriten shortcuts: fix `;t` prefix collision, remap to readings, drop duplicate default tables (2026-08-15)

[#21](https://github.com/marinaMoji/marinaMoji/issues/21): `;t` (丁) was a
strict prefix of `;te` (天) and `;ti` (地) in `data/preedit/kaeriten.tsv`, so
pressing space right after `;t` committed 丁 even when typing toward `;te`/`;ti`.
Remapped the colliding/less-intuitive entries to equal-length, reading-based
keys: `;jo` 上 (was `;u`), `;c` 中 (was `;m`), `;g` 下 (was `;d`), `;to` 丁 (was
`;t`) — mirrors the existing `;te`/`;ti` pattern, so no entry is a prefix of
another.

While auditing this, found the same default-shortcut list hardcoded three
times beyond the actual source of truth: `unix/ibus/mozc_toolbar.cc`,
`mac/mozc_toolbar.mm`, and `session/marina_shortcut_list_util.cc` each had a
literal `FillDefaultKaeritenShortcuts` array used only as a fallback when
`composer::LoadKaeritenShortcutEntries` returned empty. Since
`data/preedit/kaeriten.tsv` is compiled into every process via
`config_file_stream`'s embedded-data generation (`base/gen_config_file_stream_data.py`),
that fallback path is unreachable in practice — it just meant three
hand-copied literals to keep in sync (or, as here, forget to). Removed all
three; the tsv (overridable per-user via `config.custom_kaeriten_table`,
already wired to the "Edit kaeriten shortcuts..." dialog) is now the sole
source, with a `LOG(ERROR)` in each call site if it's ever actually empty
instead of a silent stale substitute.

### Linux: user symbols didn't appear in the Symbols Palette until reboot (2026-08-15)

[#18](https://github.com/marinaMoji/marinaMoji/issues/18): `ShowSymbolsPalette()`
in `unix/ibus/mozc_toolbar.cc` caches the whole palette window as a static
singleton and only builds the "User" tab (from `user_symbols.txt`) the first
time it's opened after `mozc_toolbar` starts; every later click just re-raised
the same cached window, so symbols added later via Preferences were saved
correctly but never re-read until the long-lived toolbar process itself
restarted. macOS and Windows were unaffected — both already rebuild/reload the
palette on every open. Added `RefreshUserSymbolsTab()`, which rebuilds just
the User tab's notebook page from disk before raising the cached window.

### Windows: avoid the StickyKeys popup our own Shift-tap shortcuts trigger (2026-08-09)

The Left/Right Shift tap gestures (mode toggle, hiragana/manyōshū toggle,
macron dead key) are exactly the "press Shift 5 times" pattern Windows uses
to offer turning StickyKeys on, so switching modes briskly could pop up that
system dialog mid-typing. New `win32/base/sticky_keys_util.{h,cc}`
(`StickyKeysUtil`) wraps `SystemParametersInfo(SPI_*STICKYKEYS)` to disable
just that activation hotkey -- never StickyKeys itself -- for the lifetime of
the renderer process (`renderer/win32/win32_renderer_main.cc`), restoring the
previous setting on exit (also via the destructor as a safety net). It is
this one long-lived, single-instance process (unlike the TIP DLL, which loads
into every focused application) that makes a clean disable/restore lifecycle
possible.

This only stops the popup; it does not touch StickyKeys itself, which is a
deliberate accessibility choice for some users -- and if it's already on, a
plain Shift tap latches Shift for the next key (so a macron vowel can come out
capitalized). `gui/config_dialog/config_dialog_shortcuts_tab.cc` now detects
that case (Windows only, via `StickyKeysUtil::IsCurrentlyOn`) and shows a
warning with a button to open Ease of Access keyboard settings, rather than
silently overriding it.

### Windows: docket button did nothing; macron placeholder redrawn (2026-08-09)

Second on-hardware round. Two fixes from the same session:

`LAUNCH_DOCKET_DIALOG` was missing from both allowlists on the Windows
renderer→TIP path, so clicking the toolbar's docket button was silently
dropped and the dialog never opened. The command type was added to
`protocol/commands.proto`, `session/session.cc`, `client/client.cc` and
`win32/base/keyevent_handler.cc` when the docket landed, but not to
`renderer/renderer_server.cc`'s `SendCommand` switch (which returns false for
unlisted types before the PostMessage) or
`win32/tip/tip_edit_session.cc`'s `OnRendererCallbackAsync`. Both now list it
next to `LAUNCH_CONFIG_DIALOG`/`LAUNCH_DICTIONARY_TOOL`. Worth remembering
that a new toolbar→session command needs *five* edits, not three.

The armed-macron placeholder changed from `◌̄` (U+25CC DOTTED CIRCLE +
U+0304 COMBINING MACRON) to a plain `¯` (U+00AF MACRON). The dotted circle is
the textbook way to display a diacritic with no base character, and it looks
right on Linux/macOS, but Windows renders it at full glyph size *beside* the
bar rather than under it — a big circle followed by a stray macron.

### Docket: a review queue for unregistered committed vocabulary (2026-08-08)

Added the **docket** — a persistent queue of dictionary-unknown compounds
committed in passing (e.g. 大元宮/daigenguu), reviewed later in a new
`docket_tool` table UI with per-row Yes/No/Never triage, replacing what the
Windows toolbar's "Add Word" button opens (`Ctrl+Shift+0`'s single-entry
dialog is unchanged). Grew out of `LaunchWordRegisterDialog`'s existing
single-slot commit-buffer prefill, which is fine for "register this right
now" but gets overwritten before there's leisure to deal with it. See
[docs/DOCKET.md](docs/DOCKET.md) for the full design.

New: `dictionary/docket_store.{h,cc}` (locked JSON store, mirrors
`UserDictionaryStorage`'s `ProcessMutex` pattern), `gui/docket/` (the review
dialog, built without a `.ui`/`moc` step since it needs neither). Touched:
`engine/engine.{h,cc}` (`IsKnownWord`/`RecordDocketCandidate`, backed by
`Modules::GetDictionary()`/`GetUserDictionary()`/`GetPosMatcher()`),
`session/session.cc` (`CommitInternal` gate, reusing `lid`/`rid` already
carried on `commands::Result.tokens`), `protocol/commands.proto`
(`DOCKET_DIALOG` tool mode), `renderer/win32/toolbar_window.cc` (button
repoint + a presence-dot badge — deliberately not a digit count, since GDI
text in the toolbar's raw alpha-blended pixel buffer needs its own
alpha-channel bookkeeping to composite correctly).

### Windows: first on-hardware bug round (English installer + diagnostics)

First real install of a CI artifact on Windows hardware (2026-08-08). The
build is broadly functional; four bugs came back. One is fixed, one is
diagnosed but needs a design decision, and two are instrumented rather than
guessed at.

**Fixed — installer was entirely in Japanese** (`win32/installer/
installer_marinamoji_64bit.wxs`). The `<Package>` element still carried
upstream Mozc's `Language="1041" Codepage="932"` (Japanese / Shift-JIS), and
all four user-visible strings — the Windows-version gate, the
administrator-privileges gate, the ARM64 gate, and the
newer-version-installed error — were Japanese text inherited unchanged from
upstream. On an English Windows the install and uninstall dialogs came up in
Japanese. Switched to `1033`/`1252` and translated the strings. Note this
makes it an English-only MSI: a genuinely multilingual installer needs WiX
`.wxl` localization files and a per-culture build, which is a larger change
tracked separately.

**Diagnosed, not yet fixed — macron vowels dead on Dvorak.**
`Ctrl+Alt+O` on a Dvorak machine typed nothing and fell through to the host
app (Notepad opened its Open dialog). Root cause is a **double translation**:
`win32/base/keyboard_layout_tables.h` documents its premise as "Windows
assigns VK_A..VK_Z by physical key position (not by printed character)", and
that premise is false for Dvorak and AZERTY, where Windows remaps virtual-key
codes to follow the *printed* character. So with the OS layout set to Dvorak
*and* marinaMoji's `MarinaKeyboardLayout` also set to Dvorak, the key that
types `o` reports `VK_O`, and `RomajiKeyboardLayoutEmulator::
GetCharacterForKeyDown` then maps `VK_O` through the Dvorak table as though
it were a physical QWERTY-O key, yielding a different letter entirely. No
macron rule matches and the chord passes through to the application.
Interestingly `WINDOWS_TESTING.md` already had this right (Part 3.2: "Windows
assigns virtual-key codes by the character a key produces"); it is the code's
own header comment that is wrong.

- **Workaround, no rebuild needed**: set marinaMoji's keyboard layout to *OS
  default* whenever the OS layout already is the layout you want. The
  emulator exists for the opposite case (wanting AZERTY behaviour on a
  US-layout machine), and is actively harmful when the two agree.
- **The real fix** is to index the layout tables by **scan code** (genuinely
  physical and layout-independent) rather than by virtual key. `VirtualKey`
  (`win32/base/keyboard.h`) does not currently carry a scan code, so this
  means plumbing it through the TIP key path — a real refactor of the most
  test-sensitive code in the port, deliberately not attempted blind with no
  Windows toolchain here.

**Related, separate, also not fixed — `RIGHT_ALT` is never emitted on
Windows.** `grep` finds zero `RIGHT_ALT` in `win32/`, while `unix/ibus`
emits it in three places (`key_event_handler.cc:222`, `key_translator.cc:402`,
`mozc_engine.cc:514`) — with a comment at `key_event_handler.cc:215-218`
about this *specifically for Dvorak*. `KeyParser` maps the `RightAlt` token
to both `ALT` and `RIGHT_ALT`, so the 20 `Ctrl RightAlt …` rows per keymap
TSV can never match on Windows; they are dead weight there. The comment at
`win32/base/keyevent_handler.cc:429-430` claiming left/right Alt fidelity "is
not required by any marina shortcut today" is contradicted by those rows.
Not fixed this pass because `KeyEventUtil::NormalizeModifiers` strips
`RIGHT_ALT` on some paths and not others, so adding the emission could change
which keymap row wins and regress the lowercase macrons that currently work
— needs a Windows build to verify, not a guess.

**Instrumented — Symbols Palette insert, odoriji palette flicker, shortcuts
button.** Three reported failures that could not be diagnosed from source
alone, so rather than guess, added temporary `OutputDebugString` tracing at
the three points that would distinguish the candidate causes. All sites are
marked `marinaMoji TEMPORARY (2026-08-08)` with removal instructions.

- `renderer/renderer_server.cc` — `[marinaMoji/renderer]`: logs the target
  HWND, our PID, payload size, and whether `SendMessageTimeout` actually
  succeeded, distinguishing "never sent" from "sent but rejected."
- `win32/tip/tip_text_service.cc` — `[marinaMoji/tip]`: the `WM_COPYDATA`
  handler now reports **each rejection gate separately** (null struct, wrong
  tag, empty payload, over the size cap, failed sender check) instead of one
  silent compound `if`. This specifically covers the possibility that the
  new `IsTrustedRendererSender` check from the entry below is itself the
  thing dropping legitimate inserts — e.g. if `GetProcessInitialNtPath` or
  `GetNtPath` fails under a sandboxed host application.
- `renderer/win32/toolbar_window.cc` — `[marinaMoji/toolbar]`: logs the three
  visibility bits plus previous state on every `RendererCommand`, which
  should show whether a palette is being closed by a follow-up command that
  simply omits its info field (the race already flagged in
  `renderer_server.cc`) or whether the show request never arrives.

Read with Sysinternals DebugView, run as administrator with "Capture Global
Win32" enabled — required to see output from the TIP, which runs in-process
inside whatever application has focus. See `WINDOWS_TESTING.md` Part 6.

### Windows: verify sender of the TIP's renderer-callback window

A third review pass (Explore agent + manual verification) found that fixing
the WM_COPYDATA UIPI-filter bug two rounds back had an unintended side
effect: `TipTextServiceImpl`'s renderer-callback window
(`win32/tip/tip_text_service.cc`) now accepts `WM_COPYDATA` from *any*
process at or below the box's integrity level, not just
`marinamoji_renderer.exe`. `kMessageReceiverClassName` and the symbol-text
copy-data tag are plain public constants (`base/const.h`), so any other
process could `FindWindow` the class and send a spoofed Symbols-Palette
"commit," inserting arbitrary text into whatever the user is currently
typing into -- a password field, an elevated installer prompt, anything.
The registered-message path (candidate clicks, mode switches) has the same
lack of sender validation but a much smaller blast radius (only affects
mozc's own in-session state), and structurally can't carry a sender handle
in-band the way `WM_COPYDATA` can -- left as a known, documented residual
gap rather than redesigned this pass.

- `renderer/renderer_server.cc`: `RendererServerSendCommand::SendCommand`'s
  `WM_COPYDATA` call now puts this process's own PID in `wParam` (was
  `nullptr`) instead of leaving it empty.
- `win32/tip/tip_text_service.cc`: new `IsTrustedRendererSender(DWORD)`
  resolves that PID's *initial* process image path via
  `WinUtil::GetProcessInitialNtPath` (NT path, so a later same-name
  substitution doesn't fool it) and compares it against
  `SystemUtil::GetRendererPath()`. `RendererCallbackWidnowProc` now requires
  this to pass, plus a 4096-byte cap on the inserted text, before calling
  `OnRendererSymbolTextCallback`.
- This is **not** a cryptographic guarantee -- a sender can claim any PID it
  likes, and if that PID happens to belong to a real
  `marinamoji_renderer.exe` (discoverable without special privilege), the
  check passes even though the claimed PID isn't actually who sent the
  message. It raises the bar from "any process, trivially" to "a process
  that already knows how to find a running renderer," which is the
  practical ceiling reachable without redesigning this channel around a
  shared secret carried over the existing (already-authenticated) TIP<->
  renderer IPC connection -- worth doing before a wider release, not done
  this pass.
- Untested against a real Windows build -- no Windows compiler available
  here, same caveat as everything else in this file.

### Windows: auto-updater downloaded-installer integrity checks

`renderer/win32/marina_auto_update.cc` downloaded the update MSI over HTTPS
and ran it straight away: no hash check against release metadata, no
signature check (the UI copy already admits the build is unsigned), and the
download loop treated `WinHttpQueryDataAvailable`/`WinHttpReadData` returning
0 as "done" even though that's indistinguishable from a connection that
dropped mid-transfer -- a truncated download could still get executed as a
"success."

- **Truncation check**: `OpenSuccessfulGet()` now also reads the response's
  `Content-Length` header; `WriteBodyToFile()` takes it as an expected byte
  count and fails if the total actually written doesn't match. `DownloadToFile()`
  deletes the partial file on that failure rather than leaving it for the
  caller to launch.
- **Hash check**: GitHub has published a `digest` (`sha256:...`) field on
  release assets since 2024. `base/marina_github_releases.{h,cc}` now parses
  it into `MarinaGitHubAsset::digest_sha256` and exposes
  `FindMarinaMsiSha256Digest()` alongside the existing
  `FindMarinaMsiDownloadUrl()` (both now share one internal asset lookup so
  they can't disagree on which asset they mean). `marina_auto_update.cc`
  hashes the downloaded file with BCrypt (`Sha256HexOfFile()`, new `bcrypt`
  win32-lib target) and deletes it on a mismatch. When GitHub hasn't
  published a digest for a given asset (older releases), the check is
  skipped rather than treated as an error -- there's nothing to compare
  against, and refusing every pre-2024 release's installer would be worse
  than not checking.
- This is **not** a substitute for code signing -- it only guards against a
  corrupted/truncated transfer, since the digest itself is fetched over the
  same GitHub API channel as the download. The SmartScreen warning in the
  install-offer dialog (from the unsigned-build decision above) is still the
  only thing standing between the user and an unverified publisher at
  present.
- Added test coverage for the new digest parsing/lookup path
  (`marina_semver_test.cc`, `marina_github_releases_test.cc`). The WinHTTP/
  BCrypt plumbing in `marina_auto_update.cc` itself is untested here, same
  caveat as everything else in this file -- no Windows compiler available.

### Windows: indicator DPI handling and installer sync-task rollback

Two more items off the same "gaps" list as the round below.

- **Indicator DPI** (`renderer/win32/indicator_window.cc`): the mode-switch
  indicator balloon read its DPI scaling once at construction
  (`GetDPIScaling()`/`dpi_scaling_`) and never again, unlike the toolbar and
  sync overlay, which both got `WM_DPICHANGED` handling in the round below.
  Effect: drag the window (or its monitor) to a display with a different
  scale factor and the indicator's sprites stay sized for the old DPI.
  Added a `WM_DPICHANGED` handler that recomputes `dpi_scaling_` from the new
  DPI and reloads all six mode sprites, mirroring `ToolbarWindow::OnDpiChanged`
  / `LoadIcons()`.
- **Installer sync-task rollback** (`win32/installer/installer_marinamoji_64bit.wxs`,
  `win32/custom_action/custom_action.{h,cc,def}`): every other state-mutating
  install step (`RegisterTIP64`, `RestoreServiceState`, ...) has a paired
  `Execute="rollback"` action, but `RegisterSyncTask` -- which creates the
  `marinamoji_sync.exe --daemon` Task Scheduler logon task -- didn't. It also
  ran as `Execute="commit"`, which sits outside the rollback transaction
  entirely. Effect: a failed or aborted install/upgrade could leave the sync
  logon task registered with nothing else installed to back it. Switched
  `RegisterSyncTask` to `Execute="deferred"` and added
  `RegisterSyncTaskRollback` (a thin wrapper around the existing
  `UnregisterSyncTask`), scheduled `Before="RegisterSyncTask"`, matching the
  `RegisterTIP64`/`RegisterTIPRollback64` pattern. Untested against a real
  MSI build -- no Windows toolchain available here.

### Windows: docs, test coverage, sync overlay, and toolbar hide follow-ups

Second pass on the same review as the bug-fix/perf entry below, working
through the "gaps" list that pass had deliberately left untouched.

- **Docs**: `docs/build_marinamoji_on_windows.md` still opened with "marinaMoji
  does not yet ship a Windows port" and pointed every command at
  `google/mozc`; fixed the banner (now points at
  [WINDOWS_PORT_PLAN.md](docs/WINDOWS_PORT_PLAN.md)) and every clone/output/
  GitHub Actions reference to use this repo and `marinaMoji64.msi`.
  `docs/WINDOWS_PORT_PLAN.md`'s status block still said Phase 4 (toolbar)
  hadn't started and that the Symbols Palette/Shortcuts buttons were
  disabled placeholders; both were true when written but false since the
  toolbar parity pass. Corrected in place (old entries kept, with an
  "Update (2026-08-07)" note) rather than rewritten, so the doc still reads
  as a history. Same treatment for the sync-QA checklist item that claimed
  "no Windows TIP-side implementation at all" for input-blocking during
  sync -- `win32/base/sync_lock_util` implements exactly that.
- **Tests**: added `renderer/win32/marina_localized_string_test.cc`, the
  first test for any of the ~3,300 lines of new Windows UI code from this
  branch. Checks that a sample of "MM.*" keys resolve to a non-empty,
  actually-translated string in all three languages, that Japanese wording
  differs from English (catches an untranslated copy-paste), and the
  unknown-key/null-key fallback paths. Broader coverage (`PickIconSizeTier`,
  `ClampToVisibleArea`, the `toolbar.conf` round-trip) would need those
  helpers exposed from anonymous-namespace/private scope first -- left as a
  follow-up rather than done as a blind refactor with no Windows compiler
  available to verify it.
- **Sync overlay multi-monitor** (`renderer/win32/sync_overlay_window.cc`):
  the "synchronising…" overlay always centred on the *primary* monitor at
  the *primary's* DPI (`GetDpiForPoint(0, 0)` / `SPI_GETWORKAREA`), so on a
  multi-monitor setup it could appear on a screen the user isn't even
  looking at. Added `TargetScreenPoint()` (center of the foreground
  window's rect) and route both the DPI lookup and
  `GetWorkingAreaFromPoint()` through it, refreshing font/layout in
  `UpdateLayout()` if the target monitor's DPI changed -- the same pattern
  the toolbar already used for its own drag handling.
- **Toolbar delayed hide** (`renderer/win32/toolbar_window.{h,cc}`): the
  toolbar hid immediately on any focus-loss signal (`ShowToolbar` bit
  clearing in `OnUpdate()`), unlike `unix/ibus`'s 150ms grace period
  (`MozcToolbarScheduleHideDelayed`). Windows 11 focus transitions (e.g.
  Alt+Tab bouncing through an intermediate window) can flicker the toolbar
  as a result. Added a matching `SchedulePendingHide()`/
  `CancelPendingHide()` pair on a `WM_TIMER`, composing with the existing
  `menu_open_`-deferred-hide logic unchanged (a still-open context menu at
  the end of the delay still defers via the existing path). The public
  `Hide()` entry point (used for a hard hide-all, e.g. renderer shutdown)
  stays immediate, matching `unix/ibus`'s split between
  `MozcToolbarHide()` (instant) and the delayed variant.

### Windows: bug fixes and hot-path perf found in a full-code review pass

A fresh review of `src/win32/` and `src/renderer/win32/` against the mac and
Linux/ibus implementations, done after the toolbar/sync/macron/auto-update
work above had all landed. Three real bugs and three hot-path perf issues
fixed; a longer list of untouched gaps (test coverage, multi-monitor sync
overlay, stale docs, etc.) recorded in ShareDocs for later triage rather
than done here. Full writeup: ShareDocs
`documentation/Implementation/Windows_Improvement_Opportunities.md`.

**Bugs:**

- `win32/tip/tip_text_service.cc`: Symbols Palette text commits travel
  renderer→TIP via `WM_COPYDATA`. A comment claimed `WM_COPYDATA` is on
  Windows' default UIPI-allowed message list and skipped the
  `ChangeMessageFilterEx` call the neighbouring registered message gets --
  backwards; `WM_COPYDATA` is MSDN's canonical example of a message that
  *needs* the filter call to cross an integrity-level boundary. Effect: every
  Kaeriten/Symbols/User palette insertion silently failed whenever the
  focused application ran elevated (admin PowerShell, an elevated editor,
  etc.), because the medium-IL renderer's message never reached the high-IL
  TIP. Odoriji was unaffected (different, already-filtered transport). Fixed
  by adding the missing `ChangeMessageFilter(..., WM_COPYDATA)` call.
- `renderer/renderer_server.cc`: the toolbar/palette/shortcuts round-trip
  added in this branch used plain `SendMessage` (synchronous) into a window
  owned by the *focused application's* process, unlike upstream's
  `PostMessage`-only design. A stalled host app (Word mid-save, Excel
  recalculating, any temporarily-hung process) would freeze the entire
  renderer UI -- toolbar, candidate window, every palette, for every
  application -- with no way back. Switched both call sites to
  `SendMessageTimeout` with `SMTO_ABORTIFHUNG` (500ms), keeping the
  synchronous ordering these commands need while bounding the damage to one
  hung app.
- Investigated and **not a bug**: "Hide toolbar" (the toolbar's own context
  menu) looked one-way at first read, since nothing on the toolbar itself
  can turn it back on. It isn't -- the TSF language bar's existing "Tool"
  menu already has a `kToolbarVisibility` entry
  (`win32/tip/tip_lang_bar.cc`/`tip_text_service.cc`) that correctly flips
  `SaveToolbarVisiblePreference(!LoadToolbarVisiblePreference())` both ways,
  predating this review. Real open question, moved to the Windows testing
  checklist rather than code: Windows 11 hides the classic language bar by
  default (consolidated into the taskbar input indicator), so this toggle's
  practical reachability needs on-hardware confirmation, not a code fix.

**Perf (all three are per-keystroke or per-update costs that scale with how
much the user types, inside the host application's process):**

- `renderer/win32/toolbar_window.cc`: `OnUpdate()` (called on every
  `RendererCommand`, i.e. every keystroke while the toolbar is visible) was
  re-reading `AppsUseLightTheme` from the registry on every call. The value
  is already tracked correctly via `WM_SETTINGCHANGE`
  (`OnSettingChange()`), so the per-update poll was pure redundancy. Removed.
- `renderer/win32/toolbar_window.{h,cc}`: `LoadIcons()` re-read and
  WIC-decoded all seven toolbar PNGs from disk on every mode/theme change
  and every re-show, so e.g. toggling hiragana↔direct hit the disk each
  time. Added `GetOrLoadCachedIcon()` + an `icon_disk_cache_` map keyed on
  the resolved icon path, so each distinct (name, size) is decoded once for
  the life of the renderer process. `icon_cache_`/`logo_cache_` changed from
  owning `wil::unique_hbitmap` to non-owning `HBITMAP` borrowed from the
  cache (ownership now lives in `icon_disk_cache_`, which outlives any
  single `LoadIcons()` call).
- `win32/base/sync_lock_util.cc`: `IsSyncLockActive()` is polled from both
  `OnTestKey` and `OnKey` on the TSF thread with a 250ms TTL, so a sustained
  typist caused ~4 `sync.status.json` opens/second *whether or not the user
  has ever configured sync*. Added a much-longer-TTL (10s) gate on
  `sync.conf`'s existence -- free for users who never open the Sync tab,
  since that file is only ever written by explicit user action in the
  config dialog.

### Decision: Windows ships unsigned; Microsoft Store ruled out

No code change — recorded here because it determines what we release.

The Windows `.exe` ships **unsigned** for now, with the SmartScreen warning
documented in the README. Code signing comes later via
[SignPath Foundation](https://signpath.org/), which is free for open-source
projects and signs the existing MSI unchanged. SignPath require an existing
release history and don't accept brand-new projects, so shipping first and
applying later is the correct order rather than a compromise.

**The Microsoft Store was investigated and ruled out.** It cannot supply free
signing for this project, for two independent reasons:

- Microsoft only re-signs **MSIX** packages during certification. An MSI/EXE
  Store submission [must already be signed](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/code-signing-options)
  with a CA-chained certificate.
- MSIX cannot host a TSF text service at all. Per Microsoft's
  [MSIX preparation docs](https://learn.microsoft.com/en-us/windows/msix/desktop/desktop-to-uwp-prepare):
  *"Your app's modules are loaded in-process to processes that are not in your
  Windows app package. This isn't permitted, which means that in-process
  extensions, like shell extensions, aren't supported."* A TIP DLL is loaded
  in-process into every application that takes text input — architecturally the
  same shape as a shell extension. Packaged COM does not help: it exposes
  **out-of-process** servers only, and explicitly "will not work for
  application extensions that rely upon directly reading the registry", which
  is how TSF profile registration works. MSIX also blocks the HKLM writes that
  registration needs, and the Store rejects apps requiring elevation for any
  part of their functionality.

Sparse packages (`allowExternalContent`) don't rescue it either: Microsoft
signs only the MSIX package, never the external content, so the actual
binaries would remain unsigned.

A Store listing may still be worth doing later purely for discoverability, as
a plain MSI/EXE submission once a SignPath certificate exists. It is not a
route to obtaining one.

### Windows: self-hosted auto-update, on the same model as macOS

Windows previously had no update mechanism at all: `win32/installer/`
produces an unsigned `.msi` with no update path, and the "Decision: Windows
ships unsigned" entry above ruled out the Microsoft Store as a source of one
(the Store only gives free signing/auto-update to MSIX packages, and MSIX
cannot host a TSF text service). **That ruling is about the Store
specifically and has no bearing on this feature** — this mirrors macOS's own
`marina_auto_update.mm`, which has nothing to do with the App Store either:
both are a plain HTTPS poll of GitHub Releases plus a one-click
download-and-launch of the installer, entirely self-hosted, entirely free.

Reused as-is, unmodified: `base/marina_github_releases.{h,cc}` (JSON parsing,
version comparison) and `base/marina_update_throttle.{h,cc}` (24h throttle,
persisted under the user profile dir) were already platform-agnostic — mac
was simply the only caller. Added Windows-equivalent asset lookup alongside
the existing mac-only functions, without touching them:
`FindMarinaMsiDownloadUrl()` and `MarinaHostWindowsArchToken()` ("x64" /
"arm64"), matching the `marinaMoji-<tag>-<arch>.msi` naming
`.github/workflows/release.yaml` actually publishes (confirmed by reading
the workflow, not assumed — the README says ".exe" but the real artifact is
an `.msi`). Covered by a new `base/marina_github_releases_test.cc`, the
first tests this file has had; **passes on macOS**, so the parsing/lookup
logic behind this feature is verified by execution.

**Deliberately hosted in the renderer, not the TIP** — this needed a real
architectural decision, not just a port:

- `TaskDialogIndirect` (used for the update-offer prompt) requires the
  *process's* manifest to declare comctl32 v6. The renderer's own
  (`mozc_renderer.exe.manifest`) already does, because the toolbar work
  earlier in this session depends on it. The TIP DLL has no such guarantee:
  it loads in-process into every application that takes text input --
  Notepad, Chrome, banking software, sandboxed app-container processes --
  and their manifests aren't ours to control. A TaskDialog call there would
  be unreliable at best.
- It also keeps a network stack (WinHTTP) out of a component that runs
  inside arbitrary, possibly low-integrity host processes -- a materially
  larger trust footprint than putting it in a single process we own.

New `renderer/win32/marina_auto_update.{h,cc}`:

- WinHTTP for both the GitHub API call and the `.msi` download -- not the
  `curl.exe`-subprocess pattern `base/marina_curl_fetch.cc` uses on macOS.
  A TIP-hosted design would have needed subprocess invocation with untrusted
  data (a GitHub-served URL) in the arguments, and Windows command-line
  quoting is a real bug class if done by hand (unlike POSIX `popen`, where
  no shell is invoked once arguments are pre-quoted); avoided entirely by
  not shelling out. (This turned out to be moot once the design moved to
  the renderer, but WinHTTP remains the more robust choice there too: no
  dependency on `curl.exe` being on PATH, no subprocess overhead.)
- `TaskDialogIndirect` for the update offer (Download & Install… / Open
  release page / Later), mirroring mac's three-button `NSAlert`.
- Launch via `WinUtil::ShellExecuteInSystemDir(L"open", path, nullptr)`
  (already used by `Process::OpenBrowser`) -- triggers the UAC elevation
  prompt for the MSI's custom actions, the same consent step as macOS
  Installer.app's password prompt. Since the MSI is unsigned for now (see
  above), SmartScreen may also warn first; the dialog copy says so.
- Trigger: mac hooks `activateServer:`, which fires on every focus change
  into any app using the IME -- there is no safe Windows analogue given the
  TIP constraints above. Instead, a background thread starts once at
  `WindowManager::Initialize()` (renderer startup) and re-tests the 24h
  throttle every 2h for as long as the renderer stays alive, so a process
  that never restarts still notices the next day's window. The throttle
  makes both triggers cheap no-ops outside their window; this is an
  adaptation of *when* to check to Windows' process model, not "more
  checking."
- `AutoUpdateChecker::Stop()` (called from `WindowManager::DestroyAllWindows()`)
  signals and detaches rather than joins: `RunCheckOnce()` can be mid-flight
  in network I/O with timeouts up to several tens of seconds, and process
  shutdown must not wait on that. (Header comment matches this — it does not
  claim to join.)

Also closed the matching gap in the Qt Settings dialog, which is shared
cross-platform code and had partially rotted on Windows: the manual "Check
for updates…" button already detected newer releases on Windows (the
check itself, `gui/base/github_update_checker.cc`'s `CheckForUpdates()`,
already ran `curl` via `QProcess`'s safe argv-list form, cross-platform,
with no code change needed), but `DownloadAndOpenInstaller()` was `#if
defined(__APPLE__)`-only, and `onUpdateAvailable`'s auto-check-on-dialog-open
was `#ifdef __APPLE__`-only despite the check beneath it being generic --
so opening Settings on Windows never auto-checked, and a manual check that
found an update could only fall back to opening the browser. Added the
Windows branches: `QProcess` + `curl` (the same safe argv pattern already
used for the check) to download, then `QDesktopServices::openUrl` on a
`file://` URL to launch. The "Automatically check for updates (once a day)"
checkbox is now shown on Windows as well as macOS (it was previously
`#ifdef __APPLE__`-only while the renderer checker already read
`auto_check_for_updates`, which defaults to true — so Windows users would
have been prompted with no UI to turn the check off).

**Review fix (2026-08-07):** `OpenSuccessfulGet` originally returned only the
request `HINTERNET` while destroying the session and connection handles at
function exit. In WinHTTP, closing a parent handle indirectly invalidates
its children (`ERROR_INVALID_HANDLE` on later reads), so the GitHub poll and
`.msi` download would have failed silently after every successful HTTP
handshake. It now returns a `WinHttpGet` that owns the full
session → connect → request chain for the lifetime of the body read /
file write; destructors close in reverse declaration order (request,
connect, session).

Files changed: `base/marina_github_releases.{h,cc}` (additive; existing mac
functions untouched), `gui/base/github_update_checker.{h,cc}`,
`gui/config_dialog/config_dialog.cc`, `protocol/config.proto` (doc comment
only -- `auto_check_for_updates` was already a shared field, just
undocumented for Windows), `renderer/win32/window_manager.{h,cc}`, and the
`BUILD.bazel` files for `base`, `bazel/win32` (new `winhttp` target), and
`renderer/win32`.

New files: `renderer/win32/marina_auto_update.{h,cc}`,
`base/marina_github_releases_test.cc`.

macOS and Linux are untouched -- `marina_curl_fetch.cc`'s `__APPLE__` branch
and `marina_auto_update.mm` were not modified.

**Verification:** `base/marina_github_releases_test.cc` passes on macOS
(new coverage for previously-untested parsing/lookup logic).
`config_cc_proto`, `marina_semver`, and `mac:mozc_toolbar` still build
clean, confirming the proto comment edit and the additive
`marina_github_releases.cc` changes didn't disturb the mac build.
**`gui/` targets (`github_update_checker`, `config_dialog`) could not be
built even for macOS in this environment** -- the local Qt SDK checkout is
incomplete (confirmed pre-existing and unrelated to this change: the
identical failure reproduces on the pre-change tree). The
`renderer/win32/marina_auto_update.cc` WinHTTP/TaskDialog code is new API
surface for this codebase and could not be compiled at all (no MSVC
toolchain, as throughout this session) -- checked via Bazel graph queries,
a `somepath` confirmation that it links into `marinamoji_renderer.exe`, and
a declaration/definition cross-check. **Awaiting Windows CI build +
on-laptop smoke test** (update prompt, download/install, Settings
auto-check checkbox, shutdown while a check is in flight).

### Windows: uppercase macron vowels (ĀĒĪŌŪ) were unreachable

`Ctrl+Alt+Shift+`vowel produced nothing on Windows, at **every** keyboard
layout — not just the non-QWERTY layouts this was originally suspected to
affect. Lowercase `ā ē ī ō ū` worked; the uppercase forms did not.

Cause: the macron rules in the keymap TSVs are written `Ctrl Alt Shift A` ..
`Ctrl Alt Shift U`, and `KeyParser::ParseKeyVector` stores a single-glyph
token verbatim, so those rules carry an *uppercase* `key_code`. But the
alphabet path in [`keyevent_handler.cc`](src/win32/base/keyevent_handler.cc)
reports `lower_char` whenever Ctrl is held and — unlike the
Shift-without-Ctrl branch — leaves `SHIFT` in the modifier set. The resulting
event (`key_code='a'`, `{CTRL, ALT, SHIFT}`) matches no rule at all. There are
no lowercase-plus-Shift macron rows, so the chord was inert rather than firing
some other command.

The bug only bites with CapsLock **off**: with CapsLock on, the CAPS branch
emits `lower_char` and `KeyEventUtil::NormalizeModifiers` flips the case back,
which happens to produce a match.

Fixed by reporting `upper_char` for `Ctrl+Alt+Shift+`vowel, mirroring the
`macron_shift` fixup in `mac/KeyCodeMap.mm` and restricted to the same five
vowels so no other `Ctrl+Alt+Shift+`letter binding changes shape. The test is
on the produced character rather than the virtual key, because under a fixed
romaji layout (`MarinaKeyboardLayout`) the character comes from that layout's
table and it is the character, not the physical key, that the keymap matches.

No Linux-style workaround is needed: `key_translator.cc:341` remaps a Hiragana
*keysym* that X11 can produce for these chords, and Windows has no keysym
layer — it delivers virtual-key codes directly.

Two tests added:

- `session/keymap_test.cc` — `MarinaMacronVowelsRequireUppercaseKeyCode` pins
  the contract cross-platform: uppercase matches, lowercase-plus-SHIFT (the
  buggy shape) does not, lowercase-without-Shift still matches. **This one
  runs on macOS and passes**, so the premise of the fix is verified by
  execution rather than inference.
- `win32/base/keyevent_handler_test.cc` — `MarinaMacronVowelUppercaseKeyCode`
  covers the Windows handler itself across all five vowels, the no-Shift case,
  and two non-vowels (to prove the fixup is scoped). Windows CI only.

macOS and Linux are untouched.

**Verification:** the cross-platform test passes locally, along with
`session_test` and `key_parser_test`. The Windows handler and its test could
not be compiled here (no MSVC toolchain) — Bazel graph queries pass, but the
Windows test is unrun until CI.

### Windows: keystrokes no longer leak into documents during a sync

**This is a data-integrity fix, not a cosmetic one.** While marinaMojiSync
rewrites user data it takes a global lock on the session handler
(`sync/sync_runner.cc` → `Client::BeginSyncLock`), after which
`SessionHandler::SendKey`/`TestSendKey`/`SendCommand` all fail with
`Output::SYNC_LOCKED` and **no `consumed` field**
([`session_handler.cc:441`](src/session/session_handler.cc)). macOS and Linux
guard against this — macOS with a `sync.status.json` poller
(`mac/sync_overlay.mm`), Linux with both that poller *and* an explicit
`SYNC_LOCKED` check ([`mozc_engine.cc:758`](src/unix/ibus/mozc_engine.cc)).

Windows had neither. The missing `consumed` field made
[`keyevent_handler.cc:1114`](src/win32/base/keyevent_handler.cc) set
`result.succeeded = false`, which made
[`tip_keyevent_handler.cc`](src/win32/tip/tip_keyevent_handler.cc) set
`*eaten = FALSE` — handing the keystroke to the application unprocessed. The
user-visible effect: during any sync run, typing Japanese inserted raw romaji
(`nihongo` instead of にほんご) into the document, with no beep, no overlay,
and no indication why. Sync is scheduled as a logon task on Windows
(`win32/base/task_scheduler_util.cc`), so this was reachable in normal use.

Fixed with the same two-layer defence Linux uses:

- **Proactive** — new `win32/base/sync_lock_util.{h,cc}` exposes
  `IsSyncLockActive()`, wrapping `sync::IsSyncRunning()` with a 250 ms TTL
  cache (matching the mac/Linux poll interval). The cache matters: this is
  called per key event, on the TSF thread, inside the host application's
  process, so an uncached read would put disk I/O in the input hot path.
  Guards added to **both** `OnTestKey` and `OnKey` in
  `win32/tip/tip_keyevent_handler.cc` — TSF consults `OnTestKey` first and
  routes the key to the application itself if the IME declines it, so a guard
  in `OnKey` alone would never see the keystroke.
- **Reactive** — both `result.succeeded == false` paths in
  `tip_keyevent_handler.cc` now check for `Output::SYNC_LOCKED` and claim the
  key, covering a lock taken in between polls. That path also invalidates the
  cache so the proactive guard takes over from the very next key.
- **Audible feedback** — `NotifySyncBlockedInput()` issues a rate-limited
  `MessageBeep` (1 s throttle, mirroring `SyncOverlayFlashBlockedInput()` on
  mac and Linux), on key-down only.

Also added the missing visible overlay: new
`renderer/win32/sync_overlay_window.{h,cc}`, a borderless, click-through,
always-on-top window centred on the work area showing the sync message.
Hosted in the renderer rather than the TIP because the TIP DLL loads into
every application process (same reasoning as the floating toolbar), and it
polls `sync.status.json` on a 250 ms `WM_TIMER` exactly as the mac/Linux
watchers do — so it needs no IPC and stays visible for the whole sync rather
than only when a key is pressed. Deliberately excluded from
`WindowManager::HideAllWindows()`: it reports that input is being held, which
is precisely the situation where the IME has no focus. It uses a uniform
`LWA_ALPHA` translucency plus a rounded region rather than mac/Linux's opaque
label over a 55 %-alpha backdrop, since matching that exactly would require
compositing text into a premultiplied DIB and GDI text drawing does not
maintain the alpha channel.

macOS and Linux are untouched. (Noted while investigating, not changed:
macOS relies solely on its proactive poll, so it has a narrow race if a sync
begins between the poll and a keystroke — microseconds of exposure versus the
whole sync duration on Windows.)

New files: `win32/base/sync_lock_util.{h,cc}`,
`renderer/win32/sync_overlay_window.{h,cc}`. Modified:
`win32/tip/tip_keyevent_handler.cc`, `renderer/win32/window_manager.{h,cc}`,
`base/const.h`, and the `BUILD.bazel` files for `sync` (visibility),
`win32/base`, `win32/tip`, and `renderer/win32`.

**Verification:** same constraint as below — the Windows files could not be
compiled here (no MSVC toolchain). Checked via Bazel graph queries on all new
targets, `somepath` confirmation that the overlay links into
`marinamoji_renderer.exe` and that `sync_lock_util` reaches the TIP,
declaration-vs-definition cross-checks, sync API signature checks, and
dep-ordering checks. **Needs a real Windows build and a manual test against a
running sync before it is trusted.**

### Windows floating toolbar: parity pass with macOS, plus fixes

The Windows toolbar (`renderer/win32/toolbar_window.cc`) and Symbols Palette
(`renderer/win32/symbols_palette_window.cc`) were compared against the macOS
implementation (`mac/mozc_toolbar.mm`) and brought up to parity, with a
number of pre-existing bugs fixed along the way. **macOS and Linux/GTK
toolbar code is untouched** — the shared pieces below are new, Windows-only
modules, not refactors of the mac/Linux implementations.

Bugs fixed:

- Symbols Palette: window size no longer omits the non-client area
  (caption/borders), which was clipping the bottom row of symbols.
- Symbols Palette: content taller than the window now scrolls instead of
  being silently cut off (e.g. a long `user_symbols.txt`).
- Symbols Palette: child controls now get an explicit `WM_SETFONT` (shell UI
  font, enlarged for symbol glyphs) instead of falling back to the legacy
  bitmap `SYSTEM_FONT`, which rendered CJK/symbol glyphs poorly.
- Symbols Palette: full per-monitor DPI scaling (previously all metrics were
  raw, unscaled pixels).
- Symbols Palette: dark mode is now respected (background, text, and common
  controls via `DarkMode_Explorer` theming); previously always light.
- Toolbar: DPI is now re-read after a drag and on `WM_DPICHANGED`, so moving
  the toolbar to a monitor with a different scale factor rescales it.
  Previously only `WM_DISPLAYCHANGE` (a resolution change) triggered a
  refresh.
- Toolbar: icon-tier selection now rounds ties up (was rounding down),
  fixing under-scaled icons at 125% and 175% Windows scaling.
- Toolbar: `SavePosition()` no longer truncates `toolbar.conf` down to just
  `x=`/`y=`, which was silently dropping the `toolbar_visible` key written
  by the TIP from a different process.
- Toolbar: a position restored from `toolbar.conf` is now clamped back onto
  a currently-attached monitor, so unplugging the monitor the toolbar was on
  can no longer strand it off-screen with no way to drag it back.
- Toolbar: a `Hide()` suppressed while the mode menu is open is now
  re-applied once the menu closes, instead of being dropped — previously the
  toolbar could stay on screen indefinitely after a focus change during menu
  use.
- Toolbar: renamed the `LoadIcon` helper to `LoadToolbarIcon` — it was
  silently colliding with the `<winuser.h>` `LoadIcon`/`LoadIconW` macro.
- `win32/base/toolbar_config.cc`: `LoadToolbarVisiblePreference()` is now
  cached with a 1-second TTL instead of hitting disk on every renderer
  update (i.e. every keystroke, on the TSF thread, inside the host
  application's process). The TTL keeps cross-process propagation working
  (the TIP loads separately into every application).

UX/feature parity added:

- Toolbar: hover and pressed-state highlighting on all six buttons (custom
  GDI-composited, since the toolbar has no child HWNDs).
- Toolbar: tooltips on every button, via a `TOOLTIPS_CLASS` control.
- Toolbar: an `IAccessible` (MSAA) implementation
  (`renderer/win32/toolbar_accessible.{h,cc}`) exposing the toolbar as a
  `ROLE_SYSTEM_TOOLBAR` with six `ROLE_SYSTEM_PUSHBUTTON` children — the
  toolbar was previously invisible to screen readers/UI Automation, since it
  draws everything into one composited bitmap. `accDoDefaultAction` posts
  back to the toolbar's own thread (MSAA calls arrive on an RPC thread).
- Toolbar: right-click context menu (Dictionary Tool, Keyboard Shortcuts,
  Settings, Hide toolbar) — previously the Dictionary Tool and "hide
  toolbar" were unreachable from the toolbar itself.
- Toolbar and Symbols Palette: localized strings (EN/FR/JA), via new
  `renderer/win32/marina_localized_string.{h,cc}` — previously all UI text
  was hardcoded English literals. Mirrors the `MM.*` keys used by
  `mac/Resources/{en,fr,ja}.lproj/Localizable.strings` so wording stays in
  step across platforms, without sharing code (this file is Windows-only).
- **New: Keyboard Shortcuts viewer for Windows**
  (`renderer/win32/shortcuts_window.{h,cc}`), reachable from the toolbar's
  Shortcuts button and its context menu. Mirrors macOS's
  `MozcShortcutsWindowController` (Script / Composition / Kaeriten tabs).
  Supporting plumbing:
  - New `session/marina_shortcut_list_util.{h,cc}` (Windows-only,
    `visibility = ["//win32/tip:__pkg__"]`): builds the three shortcut
    lists from the effective keymap table, marina number-row bindings, and
    kaeriten table. Modelled on macOS's private helpers in
    `mac/mozc_toolbar.mm` but implemented separately — reads keymap tables
    via `ConfigFileStream`'s `system://` scheme rather than loose files,
    and de-duplicates `(command, key)` pairs. Has its own test suite
    (`marina_shortcut_list_util_test.cc`, 9 cases).
  - New `RendererCommand::ApplicationInfo::ShortcutsInfo` proto message
    (`protocol/renderer_command.proto`), populated TIP-side
    (`win32/tip/tip_ui_handler_conventional.cc`'s `FillShortcutsInfo`) since
    the renderer deliberately doesn't link config/keymap parsing.
  - New `SessionCommand` types `SHOW_SHORTCUTS_WINDOW` /
    `HIDE_SHORTCUTS_WINDOW` (local UI-visibility signals, intercepted in
    `win32/tip/tip_edit_session.cc`, same pattern as the existing
    `SHOW_SYMBOLS_PALETTE`/`HIDE_SYMBOLS_PALETTE`) and a new
    `TipPrivateContext::shortcuts_window_visible()` flag.
- New `SessionCommand::LAUNCH_DICTIONARY_TOOL` (wired into
  `session/session.cc`'s `Session::LaunchDictionaryTool`) and
  `SessionCommand::HIDE_TOOLBAR` (writes the `toolbar_visible` preference
  from the TIP side), both reachable from the toolbar's new context menu.
- `renderer/renderer_server.cc`: allowlisted and routed the four new
  `SessionCommand` types above through the existing renderer→TIP channel.

Files changed: `renderer/win32/toolbar_window.{h,cc}`,
`renderer/win32/symbols_palette_window.{h,cc}`,
`renderer/win32/window_manager.{h,cc}`, `renderer/renderer_server.cc`,
`session/session.cc`, `win32/base/toolbar_config.cc`,
`win32/tip/tip_edit_session.cc`, `win32/tip/tip_private_context.{h,cc}`,
`win32/tip/tip_ui_handler_conventional.cc`, `protocol/commands.proto`,
`protocol/renderer_command.proto`, `base/const.h`, plus the `BUILD.bazel`
files for `bazel/win32`, `composer`, `renderer/win32`, `session`, and
`win32/tip`.

New files: `renderer/win32/marina_localized_string.{h,cc}`,
`renderer/win32/toolbar_accessible.{h,cc}`,
`renderer/win32/shortcuts_window.{h,cc}`,
`session/marina_shortcut_list_util.{h,cc}`,
`session/marina_shortcut_list_util_test.cc`.

**Verification:** the cross-platform pieces (both edited protos, `session`
and `session_test`, `renderer_server`, `mac:mozc_toolbar`, and
`marina_shortcut_list_util` with its new 9-test suite) were built and
tested on macOS. The Windows-only files could not be compiled in this
environment (no MSVC toolchain available to Bazel here) — they were instead
checked via Bazel `BUILD`-graph queries on every touched target, a
`somepath` check confirming the new shortcuts window links into
`marinamoji_renderer.exe`, a declaration-vs-definition cross-check across
all three window classes, a localization-key audit, a generated-proto
accessor check against the built `.pb.h`, and a dep-ordering check across
all `BUILD.bazel` lists touched. **This is not a substitute for an actual
Windows build**, which should happen before this is trusted.
