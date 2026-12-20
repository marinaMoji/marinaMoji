// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: BSD-3-Clause

#include "gui/character_composer/glyph_coverage.h"

#include <QFontDatabase>
#include <QGlyphRun>
#include <QList>
#include <QPainterPath>
#include <QRawFont>
#include <QRegularExpression>
#include <QTextLayout>
#include <QTextLine>
#include <algorithm>
#include <cstdint>
#include <utility>

namespace mozc {
namespace gui {
namespace {

// Variation selectors modify the glyph before them; they have none of their
// own.
bool IsVariationSelector(char32_t cp) {
  return (cp >= 0xFE00 && cp <= 0xFE0F) || (cp >= 0xE0100 && cp <= 0xE01EF);
}

// Selectors worth picking a font for. Emoji presentation (U+FE0E, U+FE0F) is
// left to the emoji font and the system fallback.
bool IsIdeographicSelector(char32_t cp) {
  return (cp >= 0xFE00 && cp <= 0xFE0D) || (cp >= 0xE0100 && cp <= 0xE01EF);
}

// (base, selector) pairs of |text|, in order.
std::vector<std::pair<char32_t, char32_t>> IdeographicSequences(
    const QString &text) {
  std::vector<std::pair<char32_t, char32_t>> sequences;
  char32_t prev = 0;
  for (const char32_t cp : text.toUcs4()) {
    if (IsIdeographicSelector(cp) && prev != 0 && !IsVariationSelector(prev)) {
      sequences.emplace_back(prev, cp);
    }
    prev = cp;
  }
  return sequences;
}

// Big-endian readers for 'cmap'; out-of-range reads give 0, which every
// caller treats as "no such entry".
uint32_t ReadBE(const QByteArray &data, qsizetype offset, int bytes) {
  if (offset < 0 || offset + bytes > data.size()) return 0;
  uint32_t value = 0;
  for (int i = 0; i < bytes; ++i) {
    value = (value << 8) | static_cast<uint8_t>(data[offset + i]);
  }
  return value;
}

// Offset of the format 14 subtable (platform 0, encoding 5), or -1.
qsizetype Format14Offset(const QByteArray &cmap) {
  const uint32_t count = ReadBE(cmap, 2, 2);
  for (uint32_t i = 0; i < count; ++i) {
    const qsizetype record = 4 + 8 * static_cast<qsizetype>(i);
    if (ReadBE(cmap, record, 2) != 0 || ReadBE(cmap, record + 2, 2) != 5) {
      continue;
    }
    const qsizetype offset = ReadBE(cmap, record + 4, 4);
    if (offset > 0 && ReadBE(cmap, offset, 2) == 14) return offset;
  }
  return -1;
}

QStringList FamiliesOf(const QFont &font) {
  QStringList families = font.families();
  if (families.isEmpty()) families.append(font.family());
  return families;
}

std::vector<QRawFont> LoadRawFonts(const QStringList &families,
                                   QStringList *loaded) {
  const QStringList installed = QFontDatabase::families();
  std::vector<QRawFont> fonts;
  for (const QString &family : families) {
    if (!installed.contains(family, Qt::CaseInsensitive)) continue;
    QFont probe(family);
    probe.setPixelSize(16);
    const QRawFont raw = QRawFont::fromFont(probe);
    if (!raw.isValid()) continue;
    fonts.push_back(raw);
    if (loaded != nullptr) loaded->append(family);
  }
  return fonts;
}

// A font's cmap can claim a character whose glyph is empty (or Qt can lay it
// out in a font that cannot paint it), which shows as a blank cell instead of
// an amber one. Lay |text| out in |font| as the composer will paint it and
// require every glyph to have an outline.
bool PaintsInk(const QFont &font, const QString &text) {
  QTextLayout layout(text, font);
  layout.beginLayout();
  QTextLine line = layout.createLine();
  if (line.isValid()) line.setLineWidth(1.0e6);
  layout.endLayout();
  if (!line.isValid()) return false;
  bool any = false;
  for (const QGlyphRun &run : layout.glyphRuns()) {
    const QRawFont raw = run.rawFont();
    for (const quint32 glyph : run.glyphIndexes()) {
      if (glyph == 0) return false;
      if (raw.isValid() && raw.pathForGlyph(glyph).isEmpty()) return false;
      any = true;
    }
  }
  return any;
}

GlyphCoverage::Result Verified(const QFont &font, const QString &text,
                               GlyphCoverage::Result result) {
  if (result.drawable && !PaintsInk(font, text)) result.drawable = false;
  return result;
}

}  // namespace

VariationGlyph LookupVariationSequence(const QByteArray &cmap, char32_t base,
                                       char32_t selector) {
  VariationGlyph result;
  const qsizetype table = Format14Offset(cmap);
  if (table < 0) return result;
  const uint32_t records = ReadBE(cmap, table + 6, 4);
  for (uint32_t i = 0; i < records; ++i) {
    const qsizetype record = table + 10 + 11 * static_cast<qsizetype>(i);
    if (record + 11 > cmap.size()) return result;
    if (ReadBE(cmap, record, 3) != selector) continue;
    // Default UVS: ranges of bases whose sequence is the default glyph.
    if (const uint32_t offset = ReadBE(cmap, record + 3, 4); offset != 0) {
      const qsizetype ranges = table + offset;
      const uint32_t count = ReadBE(cmap, ranges, 4);
      for (uint32_t k = 0; k < count; ++k) {
        const qsizetype range = ranges + 4 + 4 * static_cast<qsizetype>(k);
        if (range + 4 > cmap.size()) break;
        const uint32_t start = ReadBE(cmap, range, 3);
        const uint32_t extra = ReadBE(cmap, range + 3, 1);
        if (base >= start && base <= start + extra) {
          result.kind = VariationGlyph::kDefault;
          return result;
        }
      }
    }
    // Non-default UVS: bases whose sequence has a glyph of its own.
    if (const uint32_t offset = ReadBE(cmap, record + 7, 4); offset != 0) {
      const qsizetype mappings = table + offset;
      const uint32_t count = ReadBE(cmap, mappings, 4);
      for (uint32_t k = 0; k < count; ++k) {
        const qsizetype mapping =
            mappings + 4 + 5 * static_cast<qsizetype>(k);
        if (mapping + 5 > cmap.size()) break;
        if (ReadBE(cmap, mapping, 3) == base) {
          result.kind = VariationGlyph::kGlyph;
          result.glyph = ReadBE(cmap, mapping + 3, 2);
          return result;
        }
      }
    }
    return result;
  }
  return result;
}

bool CmapHasVariationSequence(const QByteArray &cmap, char32_t base,
                              char32_t selector) {
  return LookupVariationSequence(cmap, base, selector).kind !=
         VariationGlyph::kNone;
}

QList<quint32> VariationGlyphIndexes(const QRawFont &raw,
                                     const QString &text) {
  QList<quint32> glyphs;
  if (!raw.isValid()) return glyphs;
  const QByteArray cmap = raw.fontTable("cmap");
  const QList<uint> cps = text.toUcs4();
  for (qsizetype i = 0; i < cps.size(); ++i) {
    const char32_t cp = cps[i];
    if (IsVariationSelector(cp)) continue;
    quint32 glyph = 0;
    if (i + 1 < cps.size() && IsIdeographicSelector(cps[i + 1])) {
      const VariationGlyph variant =
          LookupVariationSequence(cmap, cp, cps[i + 1]);
      if (variant.kind == VariationGlyph::kNone) return {};
      if (variant.kind == VariationGlyph::kGlyph) glyph = variant.glyph;
    }
    if (glyph == 0) {
      const QList<quint32> nominal =
          raw.glyphIndexesForString(QString::fromUcs4(&cp, 1));
      if (nominal.size() != 1 || nominal.front() == 0) return {};
      glyph = nominal.front();
    }
    glyphs.append(glyph);
  }
  return glyphs;
}

QStringList WideCoverageFamilies() {
  static const QStringList families = [] {
    // ExtB-capable fonts first. HanaMinB is not tagged as Japanese in
    // fontconfig, so QFontDatabase::Japanese will not list it — Qt's default
    // merging therefore skips it even when gedit/fontconfig would use it.
    static const char *const kPreferred[] = {
        "HanaMinB",          "HanaMinA",         "Jigmo3",
        "Jigmo2",            "Jigmo",            "BabelStone Han",
        "Plangothic P2",     "Plangothic P1",    "Noto Serif CJK JP",
        "Noto Serif CJK SC", "Noto Serif CJK TC", "Noto Sans CJK JP",
        "Source Han Serif",  "Source Han Sans",  "SimSun-ExtB",
        "MingLiU-ExtB",      "MingLiU_HKSCS-ExtB", "PingFang HK",
        "PingFang TC",       "PingFang SC",      "Songti SC",
        "Songti TC",         "TW-Sung-Ext-B",    "TW-Sung",
    };
    const QStringList installed = QFontDatabase::families();
    QStringList out;
    for (const char *name : kPreferred) {
      const QString family = QString::fromLatin1(name);
      if (installed.contains(family, Qt::CaseInsensitive) &&
          !out.contains(family)) {
        out.append(family);
      }
    }
    static const QRegularExpression kHanLike(
        QStringLiteral(
            "Hana|Jigmo|CJK|\\bHan\\b|Sung|Ming|Song|Plangothic|Heiti"),
        QRegularExpression::CaseInsensitiveOption);
    for (const QString &family : installed) {
      if (!out.contains(family) && kHanLike.match(family).hasMatch()) {
        out.append(family);
      }
    }
    return out;
  }();
  return families;
}

QFont WideCoverageFirst(QFont font) {
  QStringList families = WideCoverageFamilies();
  for (const QString &family : FamiliesOf(font)) {
    if (!families.contains(family, Qt::CaseInsensitive)) {
      families.append(family);
    }
  }
  font.setFamilies(families);
  return font;
}

QFont WithWideCoverage(QFont font) {
  QStringList families = FamiliesOf(font);
  for (const QString &family : WideCoverageFamilies()) {
    if (!families.contains(family, Qt::CaseInsensitive)) {
      families.append(family);
    }
  }
  font.setFamilies(families);
  return font;
}

GlyphCoverage::GlyphCoverage(const QFont &font)
    : font_(WideCoverageFirst(font)), ui_families_(FamiliesOf(font)) {
  own_fonts_ = LoadRawFonts(FamiliesOf(font_), nullptr);
  usable_ = Compute(QStringLiteral("木")).drawable;
}

GlyphCoverage::Result GlyphCoverage::Check(const QString &text) {
  if (!usable_) return Result();
  const auto it = cache_.constFind(text);
  if (it != cache_.constEnd()) return *it;
  Result result = Compute(text);
  result.variation_family = FindVariationFamily(text);
  cache_.insert(text, result);
  return result;
}

QString GlyphCoverage::FindVariationFamily(const QString &text) {
  const std::vector<std::pair<char32_t, char32_t>> sequences =
      IdeographicSequences(text);
  if (sequences.empty()) return QString();
  if (!cmaps_loaded_) {
    cmaps_loaded_ = true;
    LoadExtraFonts();
    QStringList families = ui_families_;
    for (const QString &family : FamiliesOf(font_) + extra_families_) {
      if (!families.contains(family, Qt::CaseInsensitive)) {
        families.append(family);
      }
    }
    QStringList loaded;
    const std::vector<QRawFont> fonts = LoadRawFonts(families, &loaded);
    for (size_t i = 0; i < fonts.size(); ++i) {
      QByteArray cmap = fonts[i].fontTable("cmap");
      if (Format14Offset(cmap) >= 0) {
        variation_cmaps_.emplace_back(loaded[i], std::move(cmap));
      }
    }
  }
  QString best;
  size_t best_count = 0;
  for (const auto &[family, cmap] : variation_cmaps_) {
    const size_t count = static_cast<size_t>(std::count_if(
        sequences.begin(), sequences.end(), [&cmap](const auto &sequence) {
          return CmapHasVariationSequence(cmap, sequence.first,
                                          sequence.second);
        }));
    if (count == sequences.size()) return family;
    if (count > best_count) {
      best = family;
      best_count = count;
    }
  }
  return best;
}

QFont GlyphCoverage::FontFor(QFont base, const QString &text) {
  base = WithWideCoverage(base);
  const Result result = Check(text);
  if (result.extra_family.isEmpty() && result.variation_family.isEmpty()) {
    return base;
  }
  QStringList families = FamiliesOf(base);
  if (!result.extra_family.isEmpty() &&
      !families.contains(result.extra_family, Qt::CaseInsensitive)) {
    families.append(result.extra_family);
  }
  if (!result.variation_family.isEmpty()) {
    families.removeAll(result.variation_family);
    families.prepend(result.variation_family);
  }
  base.setFamilies(families);
  return base;
}

bool GlyphCoverage::QtDraws(const QFont &font, const QString &text) {
  QTextLayout layout(text, font);
  layout.beginLayout();
  QTextLine line = layout.createLine();
  if (line.isValid()) line.setLineWidth(1.0e6);
  layout.endLayout();
  if (!line.isValid()) return false;
  // Font merging puts each glyph in the first font, of |font|'s families and
  // then the system's fallbacks, that has it. Glyph 0 (.notdef) is what is
  // left when none does. On Linux, "system fallbacks" often miss ExtB fonts
  // that are not in |font|'s family list — hence WithWideCoverage.
  bool any = false;
  for (const QGlyphRun &run : layout.glyphRuns()) {
    for (const quint32 glyph : run.glyphIndexes()) {
      if (glyph == 0) return false;
      any = true;
    }
  }
  return any;
}

GlyphCoverage::Result GlyphCoverage::Compute(const QString &text) {
  std::vector<char32_t> cps;
  QString base;
  for (const char32_t cp : text.toUcs4()) {
    if (IsVariationSelector(cp)) continue;
    cps.push_back(cp);
    base.append(QString::fromUcs4(&cp, 1));
  }
  Result result;
  if (cps.empty()) return result;

  // 1. The drawing font's own families (Qt merges them glyph by glyph).
  const bool own = std::all_of(cps.begin(), cps.end(), [this](char32_t cp) {
    return std::any_of(own_fonts_.begin(), own_fonts_.end(),
                       [cp](const QRawFont &raw) {
                         return raw.supportsCharacter(static_cast<uint>(cp));
                       });
  });
  if (own) return Verified(font_, base, std::move(result));

  // 2. Another installed Han font, named so that Qt uses it.
  LoadExtraFonts();
  for (size_t i = 0; i < extra_fonts_.size(); ++i) {
    const QRawFont &raw = extra_fonts_[i];
    if (std::all_of(cps.begin(), cps.end(), [&raw](char32_t cp) {
          return raw.supportsCharacter(static_cast<uint>(cp));
        })) {
      result.extra_family = extra_families_[i];
      QFont with_extra = font_;
      QStringList families = FamiliesOf(with_extra);
      families.append(result.extra_family);
      with_extra.setFamilies(families);
      return Verified(with_extra, base, std::move(result));
    }
  }

  // 3. Whatever Qt and the system fallback find.
  result.drawable = QtDraws(font_, base);
  return Verified(font_, base, std::move(result));
}

void GlyphCoverage::LoadExtraFonts() {
  if (extras_loaded_) return;
  extras_loaded_ = true;
  const QStringList own = FamiliesOf(font_);
  QStringList candidates;
  // Writing-system lists miss some ExtB fonts (e.g. HanaMinB); those are
  // already in |font_| via WideCoverageFamilies. Still scan JP/ZH/KO for
  // anything else installed.
  for (const QFontDatabase::WritingSystem system :
       {QFontDatabase::Japanese, QFontDatabase::TraditionalChinese,
        QFontDatabase::SimplifiedChinese, QFontDatabase::Korean}) {
    for (const QString &family : QFontDatabase::families(system)) {
      if (own.contains(family, Qt::CaseInsensitive) ||
          candidates.contains(family, Qt::CaseInsensitive)) {
        continue;
      }
      candidates.append(family);
    }
  }
  extra_fonts_ = LoadRawFonts(candidates, &extra_families_);
}

}  // namespace gui
}  // namespace mozc
