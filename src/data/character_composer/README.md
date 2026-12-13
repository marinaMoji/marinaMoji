# Character composer data (GPL-2.0-or-later; Unicode License)

**This directory is not BSD-licensed.** Unlike the rest of marinaMoji, the IDS
data files here (`ids_table.tsv`, `radical_forms.tsv`) are derived from the
CHISE IDS project and are licensed under the **GNU General Public License,
version 2 or (at your option) any later version**. The full text is in
`LICENSE.GPL-2.0`. `stroke_counts.tsv` comes from the Unicode Unihan database
and is under the **Unicode License v3**, whose text is in `LICENSE.Unicode`.

| File | Contents |
|------|----------|
| `ids_table.tsv` | 101,298 `IDS<TAB>character` pairs: an ideographic description sequence and the encoded character it describes (`⿰言某` → 謀). |
| `radical_forms.tsv` | 26 radical families (人 亻 ⺅ 𠆢, 言 訁 …), tab-separated, base form first, then 34 `@` lines (`@ 手 ⿰0 扌`): the form a radical takes at a position, from `radical_auto.json`. |
| `stroke_counts.tsv` | 102,999 `character<TAB>count[,count...]` lines: total stroke counts from the Unicode Unihan database (Unicode 18.0, `kTotalStrokes`; Unicode License v3, see `LICENSE.Unicode`), used by the stroke filter of "Find characters containing…". A character with several regional counts lists them all. A character it has no count for gets the sum of its components' counts (IdsTable::StrokeCount). Optional: the composer works without it. Rebuild with `build_stroke_counts.py --unihan Unihan_IRGSources.txt --out stroke_counts.tsv`. |
| `cjkvi-ids-README.md` | Upstream README (conventions and licence statement). |
| `LICENSE.GPL-2.0` | GPL version 2, for `ids_table.tsv` and `radical_forms.tsv`. |
| `LICENSE.Unicode` | Unicode License v3 (from <https://www.unicode.org/license.txt>), for `stroke_counts.tsv`. |

## Provenance

Built by `build_ids_data.py`, a Python port of two scripts from the Grognard
editor (`build-ids-unicode-index.mjs`, `build-radical-forms.mjs`), from:

- `ids.txt` in <https://github.com/cjkvi/cjkvi-ids>, commit
  `86b4d16159f0079437870408f0ca186e529015db` (2019-02-07, the last one). It is
  derived from the CHISE project (<http://www.chise.org/>); its README says it
  "follows CHISE's terms".
- `IDS-UCS-Ext-G.txt`, `-H.txt` and `-I.txt` in <https://github.com/chise/ids>,
  commit `ac35413635608512f5e10187812cfab3b6ea47c1` (2026-10-06), for the
  Extension G–I blocks that cjkvi-ids does not cover. Its README says "GPL
  version 2, or any later version".
- GlyphWiki's `kageCore.json` (from the Grognard project, built from the
  GlyphWiki dump, which is free to use with no attribution), used only to drop a
  radical form from `radical_forms.tsv` when GlyphWiki cannot draw it.
- `radical_families.json` (here), the list of radical forms, written by hand in
  the Grognard project. marinaMoji added the 羊 family (羊 𦍌 ⺶ ⺷ ⺸ 𦍋): the
  data writes 盖, 美, 義 … with 𦍌, and searching for 羊 should find them.

Rebuild:

```bash
python3 build_ids_data.py \
    --ids cjkvi-ids/ids.txt chise-ids/IDS-UCS-Ext-G.txt \
          chise-ids/IDS-UCS-Ext-H.txt chise-ids/IDS-UCS-Ext-I.txt \
    --kage-core kageCore.json --families radical_families.json --out-dir .
```

Rules of the conversion: comment lines and `@` annotation columns are skipped; a
trailing `[GTKV]`-style regional tag is stripped; an IDS that refers to a
component with no Unicode character (`&CDP-xxxx;`) is skipped; the first-listed
form of a duplicate IDS wins. A few Extension G/H lines are kept as upstream
has them although they are not clean IDS (digits, private-use characters,
`a / b` alternatives); the composer never matches or offers those.

`radical_auto.json` is Grognard's generated "this radical takes this form in this
position" table (`auto` in its `radicalForms.json`), copied as it is: 34 rules
over 25 radicals. The scripts that mine GlyphWiki for it are not ported; the
composer uses the rules to show 扌 when 手 is typed on the left of ⿰. They also
tell the two 阝 apart: it belongs to both the 阜 and the 邑 family, and the data
writes it the same way in 防 (⿰阝方, こざとへん) and 郡 (⿰君阝, おおざと), so
the composer takes it as 阜 where a rule draws 阜 as 阝 (left of ⿰) and as 邑
where a rule draws 邑 as 阝 (right of ⿰, right of ⿲); elsewhere as 阜.

## How marinaMoji uses it

The files are installed as plain data beside `mozc_server`
(`<server dir>/character_composer/`) and read at run time by the character
composer in `mozc_tool`. They are **not** compiled or linked into any marinaMoji
binary. The composer code (`src/composer_ids`, `src/gui/character_composer`)
remains BSD-3-Clause. If the files are missing the composer still builds IDS
strings; only the character lookup is unavailable.

Anyone who redistributes marinaMoji must keep this directory, its licence texts
(`LICENSE.GPL-2.0`, `LICENSE.Unicode`) and this notice together with the data
files.
