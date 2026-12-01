# KAGE glyph data

`kage_glyphs.tsv` is the stroke data the character composer uses to draw a
structure that has no Unicode character (for example ⿰木巻) as one new glyph.
Each line is `name<TAB>KAGE data`: a GlyphWiki glyph name such as `u6728` and its
strokes in the [KAGE format](https://glyphwiki.org/wiki/GlyphWiki:KAGEデータ仕様).
Glyphs place other glyphs with `99:` records, so the file is closed under that
relation.

`kage_layout.tsv` says how GlyphWiki itself places components: for each
operator, position and component, the variant glyph it uses (`u6728-01` is 木
on the left, `u5fc3-04` is 心 at the bottom) and the median box. It is learned
by `build_kage_data.py` from the characters whose IDS is one operator over
single components, so a composed glyph gets the same narrowed 木 and flattened 心
as the real ones. A component it does not know is placed by plain defaults.

Some rows carry a seventh column, the *sibling* component. Those are context
overrides: 目 next to 金 may be `u76ee-02`, while the global 目-on-the-right
entry is `u76ee-j`.

`kage_subtrees.tsv` maps a nested IDS fragment to the GlyphWiki glyph used for
it (often a `cdp-…` piece or a compound such as `u2ff1-u53e3-u2bda7`). When the
composer meets that nested slot, it draws the ready-made glyph instead of
synthesizing one. Rebuild layout and/or subtrees (no glyph rewrite) with:

```bash
python3 build_kage_data.py --glyphs kage_glyphs.tsv --layout-only \
    --layout-out kage_layout.tsv --subtrees-out kage_subtrees.tsv \
    --ids ../character_composer/ids_table.tsv
```

## Licence

The data is from [GlyphWiki](https://glyphwiki.org/)'s public dump, which its
authors release as free software: anyone may use, copy and distribute it, with
or without modification, commercially or not, without warranty. The text is in
`LICENSE.GlyphWiki`. No attribution is required; this notice records where it
comes from.

The code that reads it, `src/kage`, is a different matter: it is GPL-3.0-or-later.

## What is in it

The GlyphWiki glyphs whose base code point is in the Kangxi and CJK radicals,
hiragana, katakana, CJK Extension A, the Unified Ideographs or the compatibility
ideographs — including positional variants such as `u6728-01` (木 on the left)
and `u5fc3-04` (心 at the bottom) — plus every glyph those place, recursively.
A leaf outside these blocks has no strokes here, and the composer draws that
structure from the components as text instead.

Also in it: the glyph of each character listed in `extra_chars.txt`, with
every glyph it places. These are the characters of the IDS table, outside the
blocks above, that the composer could not otherwise draw from their components
(7,779, mostly in Extensions B to J). A search result that no installed font
can show is drawn from this data, so it is never just a code point. The list
is what `//gui/character_composer:character_composer_real_data_test` writes
to `undrawn.txt` (in its test outputs); after a data update, run that test,
copy the file here, rebuild, and run the test again. The `@N` render parameter on a
reference is dropped: the default form is drawn.

## Rebuild

Needs a GlyphWiki dump (`dump_newest_only.txt` from
<https://glyphwiki.org/wiki/GlyphWiki:Dump>) or a `{name: data}` JSON of it.

```bash
python3 build_kage_data.py --glyphs dump_newest_only.txt --out kage_glyphs.tsv \
    --layout-out kage_layout.tsv --subtrees-out kage_subtrees.tsv \
    --ids ../character_composer/ids_table.tsv --extra-chars extra_chars.txt
```

The extra characters only add glyphs: the layout and subtree tables are
learned from the block glyphs alone.

The checked-in file was built from the 2026-09-23 dump through the Grognard
editor's `kageCore.json`, which is the same data in JSON. The extra characters
were added on 2026-12-01 from that same file, so the glyphs already there are
unchanged.

## Related data

- **IDS ↔ character** (lookup, break-apart): `../character_composer/` (CHISE /
  cjkvi, GPL-2).
- **Readings, stroke count, Unihan variants, gloss** (UI only):
  `../character_info/` (Unihan). Do not fold that into these KAGE files.
