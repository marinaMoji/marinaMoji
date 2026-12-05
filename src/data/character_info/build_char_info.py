#!/usr/bin/env python3
# Copyright 2026 marinaMoji contributors.
# SPDX-License-Identifier: BSD-3-Clause
"""Builds char_info.tsv from a Unicode Unihan unzip for the character composer.

Display-only metadata (readings, strokes, variants, gloss). Drawing data stays
in data/kage/; IDS lookup stays in data/character_composer/.

    python3 build_char_info.py --unihan /path/to/Unihan --out char_info.tsv
"""

from __future__ import annotations

import argparse
import collections
import pathlib
import re
import sys
import zipfile

# Same coverage as data/kage/build_kage_data.py when --composer-blocks is set.
COMPOSER_BLOCKS = [
    (0x2E80, 0x2FDF),
    (0x3040, 0x30FF),
    (0x3400, 0x4DBF),
    (0x4E00, 0x9FFF),
    (0xF900, 0xFAFF),
]

CP_RE = re.compile(r'^U\+([0-9A-Fa-f]{4,6})$')

# field -> which Unihan file usually holds it (any file may be scanned).
FIELDS = {
    'kTotalStrokes': 'strokes',
    'kMandarin': 'pinyin',
    'kJapaneseOn': 'ja_on',
    'kJapaneseKun': 'ja_kun',
    'kJapanese': 'ja_kana',
    'kRSUnicode': 'rs',
    'kDefinition': 'definition',
}

# Directional Japanese relations, kept apart from |variants| so the dialog can
# say which way they point (旧字体 -> 新字体).
JAPANESE_FORM_FIELDS = {
    'kJapaneseOldVariant': 'old_form',
    'kJapaneseNewVariant': 'new_form',
}

VARIANT_FIELDS = (
    'kZVariant',
    'kSemanticVariant',
    'kTraditionalVariant',
    'kSimplifiedVariant',
    'kCompatibilityVariant',
    'kSpecializedSemanticVariant',
)


def parse_cp(token: str) -> int | None:
    m = CP_RE.match(token.strip())
    return int(m.group(1), 16) if m else None


def load_unihan(directory: pathlib.Path) -> dict[int, dict[str, str]]:
    """Map code point -> {column_name: value} from every Unihan_*.txt in |directory|."""
    rows: dict[int, dict[str, str]] = collections.defaultdict(dict)
    files = sorted(directory.glob('Unihan_*.txt'))
    if not files:
        raise SystemExit(f'no Unihan_*.txt under {directory}')

    for path in files:
        with path.open(encoding='utf-8') as f:
            for line in f:
                if not line or line.startswith('#'):
                    continue
                parts = line.rstrip('\n').split('\t')
                if len(parts) < 3:
                    continue
                cp_s, field, value = parts[0], parts[1], parts[2]
                cp = parse_cp(cp_s)
                if cp is None:
                    continue
                if field in FIELDS:
                    col = FIELDS[field]
                    # First wins for multi-file duplicates; Unihan is consistent.
                    rows[cp].setdefault(col, value)
                elif field in JAPANESE_FORM_FIELDS or field in VARIANT_FIELDS:
                    col = JAPANESE_FORM_FIELDS.get(field, 'variants')
                    chars = []
                    for token in value.replace(',', ' ').split():
                        # Values look like "U+4E00<kMatthews>" or plain "U+4E00".
                        head = token.split('<', 1)[0]
                        other = parse_cp(head)
                        if other is not None:
                            try:
                                chars.append(chr(other))
                            except ValueError:
                                pass
                    if chars:
                        prev = rows[cp].get(col, '')
                        merged = []
                        for c in (prev.split() if prev else []) + chars:
                            if c not in merged:
                                merged.append(c)
                        rows[cp][col] = ' '.join(merged)
    return rows


# Variant tables from github.com/cjkvi/cjkvi-variants, read when --cjkvi-variants
# is given. Lines are "A,relation,B"; header lines have <name>/<rev> in the
# middle column. Relations are not directional here: each pair is listed both
# ways in |variants|.
CJKVI_VARIANT_FILES = ('cjkvi-variants.txt',)


def add_cjkvi_variants(rows: dict[int, dict[str, str]],
                       directory: pathlib.Path) -> int:
    """Adds the pairs in |directory|'s cjkvi variant tables to |rows|.

    Returns the number of (character, variant) links added.
    """
    added = 0
    for name in CJKVI_VARIANT_FILES:
        path = directory / name
        if not path.exists():
            raise SystemExit(f'missing {path}')
        with path.open(encoding='utf-8') as f:
            for line in f:
                if not line.strip() or line.startswith('#'):
                    continue
                parts = line.rstrip('\n').split(',')
                if (len(parts) != 3 or parts[1].startswith('<')
                        or len(parts[0]) != 1 or len(parts[2]) != 1
                        or parts[0] == parts[2]):
                    continue
                for a, b in ((parts[0], parts[2]), (parts[2], parts[0])):
                    # Only for characters that already have a row: this adds
                    # to what Unihan describes, it does not create new rows.
                    row = rows.get(ord(a))
                    if row is None:
                        continue
                    have = row.get('variants', '').split()
                    if b not in have:
                        row['variants'] = ' '.join(have + [b])
                        added += 1
    return added


def add_links(rows: dict[int, dict[str, str]], pairs) -> int:
    """Adds each (a, b) pair of characters to |variants| both ways.

    Only characters that already have a row get a link: this adds to what
    Unihan describes, it does not create rows. Returns the links added.
    """
    added = 0
    for a, b in pairs:
        if len(a) != 1 or len(b) != 1 or a == b:
            continue
        for x, y in ((a, b), (b, a)):
            row = rows.get(ord(x))
            if row is None or ord(y) not in rows:
                continue
            have = row.get('variants', '').split()
            if y not in have:
                row['variants'] = ' '.join(have + [y])
                added += 1
    return added


def add_tghb_variants(rows: dict[int, dict[str, str]],
                      path: pathlib.Path) -> int:
    """Links each 规范字 to its 繁体字 and 异体字 from tghb's variants.txt.

    |path| is mandel59/tongyongguifanhanzibiao variants.txt (CC0 data from the
    State Council's 通用规范汉字表). Columns: 序号, 规范字, 繁体字, 异体字, 註解.
    """
    pairs = []
    with path.open(encoding='utf-8') as f:
        next(f, None)  # header
        for line in f:
            cols = line.rstrip('\n').split('\t')
            if len(cols) >= 4:
                pairs += [(cols[1], cols[2]), (cols[1], cols[3])]
    return add_links(rows, pairs)


def add_nyukan_itaiji(rows: dict[int, dict[str, str]],
                      path: pathlib.Path) -> int:
    """Links 入管 簡体字等 to their 正字 (異体字) from 別表第四の一.

    |path| is nyukanseiji.json (@mandel59/nyukanseiji): MOJ notice 582 of
    2011, a government notice outside copyright. Only "table4_1" is read.
    Each entry is [簡体字等, 正字 (第1順位), 正字 (第2順位)?], hex code points.
    Table "table4_2" pairs with 類字 (look-alikes, not variants) and is not
    used.
    """
    import json
    data = dict(json.loads(path.read_text(encoding='utf-8')))
    pairs = []
    for entry in data['table4_1']:
        try:
            chars = [chr(int(h, 16)) for h in entry]
        except ValueError:
            continue
        pairs += [(chars[0], c) for c in chars[1:]]
    return add_links(rows, pairs)


# IVD collections, abbreviated in the |ivs_forms| column.
IVD_COLLECTIONS = {'Adobe-Japan1': 'A', 'Hanyo-Denshi': 'H', 'Moji_Joho': 'M',
                   'MSARG': 'S', 'KRName': 'K'}


def add_ivs_forms(rows: dict[int, dict[str, str]],
                  path: pathlib.Path) -> int:
    """Sets |ivs_forms| to how many forms each IVD collection registers.

    |path| is IVD_Sequences.txt (Unicode Ideographic Variation Database).
    Lines are "<base> <selector>; <collection>; <id>". The value looks like
    "A3 H2 M4": three Adobe-Japan1, two Hanyo-Denshi, four Moji_Joho
    sequences. Only characters that already have a row are annotated.
    Returns the number of rows annotated.
    """
    counts: dict[int, dict[str, set[str]]] = collections.defaultdict(
        lambda: collections.defaultdict(set))
    with path.open(encoding='utf-8') as f:
        for line in f:
            if not line.strip() or line.startswith('#'):
                continue
            parts = [p.strip() for p in line.split(';')]
            if len(parts) < 2 or parts[1] not in IVD_COLLECTIONS:
                continue
            seq = parts[0].split()
            if len(seq) != 2:
                continue
            base = parse_cp('U+' + seq[0])
            if base is not None:
                counts[base][parts[1]].add(seq[1])
    added = 0
    for cp, by_coll in counts.items():
        row = rows.get(cp)
        if row is None:
            continue
        row['ivs_forms'] = ' '.join(
            f'{abbr}{len(by_coll[name])}'
            for name, abbr in IVD_COLLECTIONS.items() if name in by_coll)
        added += 1
    return added


# Regional character lists, recorded in |lists|. A code means the character is
# positively on that list; an absent code means nothing is recorded, never that
# the region does not use the character.
LIST_CODES = ('cn', 'jo', 'jn', 'ke', 'kn', 'tw', 'hk')
LIST_FIELDS = {
    'kTGH': 'cn',
    'kJoyoKanji': 'jo',
    'kJinmeiyoKanji': 'jn',
    'kKoreanEducationHanja': 'ke',
    'kKoreanName': 'kn',
    'kHKGlyph': 'hk',
}
TAIWAN_SOURCE = '常用國字標準字體表'


def add_code(row: dict[str, str], code: str) -> None:
    have = set(row.get('lists', '').split()) | {code}
    row['lists'] = ' '.join(c for c in LIST_CODES if c in have)


def add_unihan_lists(rows: dict[int, dict[str, str]],
                     directory: pathlib.Path) -> int:
    """Adds the Unihan list fields to |lists|, for rows that already exist.

    A kJoyoKanji value of the form U+XXXX marks a stand-in for the listed
    character XXXX, not a listed character, and is skipped.
    """
    added = set()
    for path in sorted(directory.glob('Unihan_*.txt')):
        with path.open(encoding='utf-8') as f:
            for line in f:
                parts = line.rstrip('\n').split('\t')
                if len(parts) < 3 or parts[1] not in LIST_FIELDS:
                    continue
                if parts[1] == 'kJoyoKanji' and parts[2].startswith('U+'):
                    continue
                cp = parse_cp(parts[0])
                if cp in rows:
                    add_code(rows[cp], LIST_FIELDS[parts[1]])
                    added.add(cp)
    return len(added)


def add_taiwan_list(rows: dict[int, dict[str, str]],
                    directory: pathlib.Path) -> int:
    """Adds 'tw' to |lists| from the 全字庫 (CNS11643) open data.

    |directory| holds Properties.zip and MapingTables.zip from
    data.gov.tw dataset 5961.
    """
    with zipfile.ZipFile(directory / 'Properties.zip') as z:
        source = z.read('CNS_source.txt').decode('utf-8-sig')
    common = [line.split('\t')[0] for line in source.splitlines()
              if line.split('\t')[-1].startswith(TAIWAN_SOURCE)]
    with zipfile.ZipFile(directory / 'MapingTables.zip') as z:
        mapping = z.read('Unicode/CNS2UNICODE_Unicode BMP.txt').decode(
            'utf-8-sig')
    to_cp = dict(line.split('\t')[:2] for line in mapping.splitlines()
                 if '\t' in line)
    added = 0
    for cns in common:
        cp = int(to_cp[cns], 16)
        if cp in rows:
            add_code(rows[cp], 'tw')
            added += 1
    return added


# Source Han regional forms (Adobe CMaps). Source Han Sans/Serif keep one glyph
# pool for all five regions and one code point -> CID map per region, so two
# regions draw a character the same way exactly when their CIDs are equal. As
# in sxzz/hanji, regions count as the same when either the Sans or the Serif
# map says so: a difference seen in only one typeface is a design detail, not
# a regional one.
CMAP_REGIONS = ('CN', 'HK', 'TW', 'JP', 'KR')
CMAP_FAMILIES = ('Sans', 'Serif')
CMAP_RANGE_BLOCK = re.compile(r'begincidrange(.*?)endcidrange', re.S)
CMAP_RANGE_ENTRY = re.compile(r'<([0-9a-fA-F]+)>\s*<([0-9a-fA-F]+)>\s*(\d+)')
CMAP_CHAR_BLOCK = re.compile(r'begincidchar(.*?)endcidchar', re.S)
CMAP_CHAR_ENTRY = re.compile(r'<([0-9a-fA-F]+)>\s*(\d+)')


def parse_cmap(text: str) -> dict[int, int]:
    """Maps code point -> CID from an Adobe UniSourceHan*-UTF32-H CMap."""
    cids: dict[int, int] = {}
    for block in CMAP_RANGE_BLOCK.findall(text):
        for lo, hi, cid in CMAP_RANGE_ENTRY.findall(block):
            lo_i = int(lo, 16)
            for cp in range(lo_i, int(hi, 16) + 1):
                cids[cp] = int(cid) + cp - lo_i
    for block in CMAP_CHAR_BLOCK.findall(text):
        for cp, cid in CMAP_CHAR_ENTRY.findall(block):
            cids[int(cp, 16)] = int(cid)
    return cids


def region_forms(cp: int,
                 maps: dict[str, dict[str, dict[int, int]]]) -> str:
    """Groups the regions that draw |cp| alike, e.g. 'CN JP|HK TW|KR'.

    Only regions whose maps contain |cp| are listed. Empty when fewer than two
    regions have it or when all of them agree.
    """
    present = [r for r in CMAP_REGIONS
               if any(cp in maps[f][r] for f in CMAP_FAMILIES)]
    if len(present) < 2:
        return ''
    parent = {r: r for r in present}

    def find(r: str) -> str:
        while parent[r] != r:
            r = parent[r]
        return r

    for i, a in enumerate(present):
        for b in present[i + 1:]:
            for f in CMAP_FAMILIES:
                ca, cb = maps[f][a].get(cp), maps[f][b].get(cp)
                if ca is not None and ca == cb:
                    parent[find(b)] = find(a)
                    break
    groups: dict[str, list[str]] = {}
    for r in present:
        groups.setdefault(find(r), []).append(r)
    if len(groups) == 1:
        return ''
    return '|'.join(' '.join(g) for g in groups.values())


def add_region_forms(rows: dict[int, dict[str, str]],
                     directory: pathlib.Path) -> int:
    """Sets |region_forms| on rows whose regional glyphs differ.

    Reads UniSourceHan{Sans,Serif}{CN,HK,TW,JP,KR}-UTF32-H from |directory|.
    Only characters that already have a row are annotated. Returns the number
    of rows annotated.
    """
    maps: dict[str, dict[str, dict[int, int]]] = {}
    for f in CMAP_FAMILIES:
        maps[f] = {}
        for r in CMAP_REGIONS:
            path = directory / f'UniSourceHan{f}{r}-UTF32-H'
            if not path.exists():
                raise SystemExit(f'missing {path}')
            maps[f][r] = parse_cmap(path.read_text(encoding='utf-8'))
    added = 0
    for cp, row in rows.items():
        forms = region_forms(cp, maps)
        if forms:
            row['region_forms'] = forms
            added += 1
    return added


# GlyphWiki names a hand-made 異体字 glyph uXXXX-itaiji-NNN. When its data is
# only the placement of another character, that character is an itaiji of XXXX.
ITAIJI_NAME_RE = re.compile(r'^u([0-9a-f]{4,5})-itaiji-\d+$')
ALIAS_RE = re.compile(r'^99:0:0:0:0:200:200:u([0-9a-f]{4,5})(?:-[^:$@]*)?(?:@\d+)?$')


def add_glyphwiki_itaiji(rows: dict[int, dict[str, str]],
                         dump: pathlib.Path) -> int:
    """Adds GlyphWiki itaiji aliases from |dump| to |rows|, both ways.

    |dump| is dump_newest_only.txt. Only characters that already have a row
    get a link, and only when both lie in the composer's blocks: the rarer
    extension characters it reaches are mostly components, not variants.
    Returns the number of (character, variant) links added.
    """
    added = 0
    with dump.open(encoding='utf-8') as f:
        for line in f:
            parts = line.split('|', 2)
            if len(parts) < 3:
                continue
            m = ITAIJI_NAME_RE.match(parts[0].strip())
            if not m:
                continue
            target = ALIAS_RE.match(parts[2].strip())
            if not target:
                continue
            a, b = int(m.group(1), 16), int(target.group(1), 16)
            if a == b:
                continue
            for x, y in ((a, b), (b, a)):
                row = rows.get(x)
                if (row is None or rows.get(y) is None
                        or not in_composer_blocks(x)
                        or not in_composer_blocks(y)):
                    continue
                have = row.get('variants', '').split()
                if chr(y) not in have:
                    row['variants'] = ' '.join(have + [chr(y)])
                    added += 1
    return added


def first_strokes(raw: str) -> str:
    # kTotalStrokes can be "10" or "10 11" (source disagreement); take the first.
    return raw.split()[0] if raw else ''


def in_composer_blocks(cp: int) -> bool:
    return any(lo <= cp <= hi for lo, hi in COMPOSER_BLOCKS)


def write_tsv(rows: dict[int, dict[str, str]], out: pathlib.Path,
              composer_blocks: bool) -> int:
    columns = ('char', 'cp', 'strokes', 'pinyin', 'ja_on', 'ja_kun', 'rs',
               'definition', 'variants', 'ja_kana', 'old_form', 'new_form',
               'region_forms', 'ivs_forms', 'lists')
    n = 0
    with out.open('w', encoding='utf-8', newline='\n') as f:
        f.write('# Character display info for the marinaMoji character composer.\n')
        f.write('# Generated by build_char_info.py from Unicode Unihan. See README.md.\n')
        f.write('#' + '\t'.join(columns) + '\n')
        for cp in sorted(rows):
            if composer_blocks and not in_composer_blocks(cp):
                continue
            try:
                ch = chr(cp)
            except ValueError:
                continue
            info = rows[cp]
            # Skip code points that have none of the useful fields.
            if not any(info.get(c) for c in columns if c not in ('char', 'cp')):
                continue
            cells = {
                'char': ch,
                'cp': f'U+{cp:04X}',
                'strokes': first_strokes(info.get('strokes', '')),
                'pinyin': info.get('pinyin', ''),
                'ja_on': info.get('ja_on', ''),
                'ja_kun': info.get('ja_kun', ''),
                'rs': info.get('rs', ''),
                'definition': info.get('definition', ''),
                'variants': info.get('variants', ''),
                'ja_kana': info.get('ja_kana', ''),
                'old_form': info.get('old_form', ''),
                'new_form': info.get('new_form', ''),
                'region_forms': info.get('region_forms', ''),
                'ivs_forms': info.get('ivs_forms', ''),
                'lists': info.get('lists', ''),
            }
            f.write('\t'.join(cells[c] for c in columns) + '\n')
            n += 1
    return n


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--unihan', type=pathlib.Path, required=True,
                    help='directory containing Unihan_*.txt')
    ap.add_argument('--out', type=pathlib.Path, required=True)
    ap.add_argument('--composer-blocks', action='store_true',
                    help='only BMP radicals/kana/CJK blocks the composer draws')
    ap.add_argument('--cjkvi-variants', type=pathlib.Path,
                    help='directory with cjkvi-variants.txt (MIT, declared '
                         'by the kanji-database project; see README.md). '
                         'Do not add hydzd-variants.txt or '
                         'twedu-variants.txt')
    ap.add_argument('--tghb-variants', type=pathlib.Path,
                    help='tongyongguifanhanzibiao variants.txt (CC0; see '
                         'README.md)')
    ap.add_argument('--nyukan-seiji', type=pathlib.Path,
                    help='nyukanseiji.json, table4_1 only (government '
                         'notice; see README.md)')
    ap.add_argument('--ivd', type=pathlib.Path,
                    help='IVD_Sequences.txt (Unicode-3.0; see README.md)')
    ap.add_argument('--source-han-cmaps', type=pathlib.Path,
                    help='directory with the ten Adobe UniSourceHan{Sans,'
                         'Serif}{CN,HK,TW,JP,KR}-UTF32-H CMaps (BSD-3; see '
                         'README.md)')
    ap.add_argument('--glyphwiki-itaiji', type=pathlib.Path,
                    help='GlyphWiki dump_newest_only.txt (see README.md)')
    ap.add_argument('--cns11643', type=pathlib.Path,
                    help='directory with Properties.zip and MapingTables.zip '
                         '(OGDL-Taiwan 1.0; see README.md)')
    args = ap.parse_args()

    rows = load_unihan(args.unihan)
    added = add_unihan_lists(rows, args.unihan)
    print(f'{added} characters on a Unihan list', file=sys.stderr)
    if args.cns11643:
        added = add_taiwan_list(rows, args.cns11643)
        print(f'{added} characters on the Taiwan list', file=sys.stderr)
    if args.cjkvi_variants:
        added = add_cjkvi_variants(rows, args.cjkvi_variants)
        print(f'{added} cjkvi variant links added', file=sys.stderr)
    if args.tghb_variants:
        added = add_tghb_variants(rows, args.tghb_variants)
        print(f'{added} tghb variant links added', file=sys.stderr)
    if args.nyukan_seiji:
        added = add_nyukan_itaiji(rows, args.nyukan_seiji)
        print(f'{added} nyukan variant links added', file=sys.stderr)
    if args.ivd:
        added = add_ivs_forms(rows, args.ivd)
        print(f'{added} characters with IVS forms', file=sys.stderr)
    if args.source_han_cmaps:
        added = add_region_forms(rows, args.source_han_cmaps)
        print(f'{added} characters with regional forms', file=sys.stderr)
    if args.glyphwiki_itaiji:
        added = add_glyphwiki_itaiji(rows, args.glyphwiki_itaiji)
        print(f'{added} GlyphWiki itaiji links added', file=sys.stderr)
    n = write_tsv(rows, args.out, args.composer_blocks)
    print(f'{n} characters -> {args.out}', file=sys.stderr)


if __name__ == '__main__':
    main()
