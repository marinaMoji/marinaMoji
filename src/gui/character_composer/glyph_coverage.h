// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: BSD-3-Clause
//
// Which characters the composer (and Linux candidate window) can actually
// show. Qt's automatic font fallback on Linux often misses ExtB fonts such as
// HanaMinB that fontconfig/gedit find; we name those families ourselves.

#ifndef MOZC_GUI_CHARACTER_COMPOSER_GLYPH_COVERAGE_H_
#define MOZC_GUI_CHARACTER_COMPOSER_GLYPH_COVERAGE_H_

#include <QByteArray>
#include <QFont>
#include <QHash>
#include <QList>
#include <QRawFont>
#include <QString>
#include <QStringList>
#include <cstdint>
#include <utility>
#include <vector>

namespace mozc {
namespace gui {

// Whether |cmap|, an OpenType 'cmap' table, maps the variation sequence
// |base| + |selector| (e.g. 遣 U+9063 + U+E0101) in its format 14 subtable,
// either to a glyph of its own or to the default glyph. A font without that
// entry still draws |base|, but as its default form: HarfBuzz drops the
// selector instead of looking for another font.
bool CmapHasVariationSequence(const QByteArray &cmap, char32_t base,
                              char32_t selector);

// What |cmap| maps the sequence |base| + |selector| to: nothing, the default
// glyph of |base|, or a glyph of its own.
struct VariationGlyph {
  enum Kind { kNone, kDefault, kGlyph };
  Kind kind = kNone;
  uint32_t glyph = 0;  // Set for kGlyph.
};
VariationGlyph LookupVariationSequence(const QByteArray &cmap, char32_t base,
                                       char32_t selector);

// One glyph index of |raw| per character of |text|, variation selectors
// dropped, where each ideographic variation sequence gets the glyph the font
// maps it to. Qt's text layout cannot do this: its HarfBuzz glyph callback
// ignores variation selectors and always returns the default glyph. Empty
// when |raw| lacks a character or a sequence of |text|.
QList<quint32> VariationGlyphIndexes(const QRawFont &raw, const QString &text);

// Preferred CJK / ExtB families (HanaMin, Jigmo, Noto CJK, …), then any other
// installed family whose name looks like Han. Only families present on this
// machine are returned. Used so Qt lays text out in a font that actually has
// the glyph — fontconfig would, but QTextLayout alone often will not.
QStringList WideCoverageFamilies();

// |font| with WideCoverageFamilies() appended after its own families.
QFont WithWideCoverage(QFont font);

// |font| with WideCoverageFamilies() placed BEFORE its own families, for cells
// that only show Han characters: the broadest fonts get first pick, so the UI
// font's partial CJK coverage (or a fallback Qt cannot paint) never decides.
QFont WideCoverageFirst(QFont font);

// A character counts as drawable when, in this order:
//  1. one of |font|'s own families (after WithWideCoverage) has a glyph;
//  2. another installed font made for Han text (Japanese first, then
//     Traditional and Simplified Chinese, then Korean) has one. Qt's fallback
//     may not reach that font, so Check() names it and FontFor() adds it;
//  3. Qt itself finds a glyph when it lays the character out in |font|,
//     which takes in the operating system's own font fallback (fontconfig,
//     Core Text, DirectWrite).
// Answers are cached per string. Fonts installed after the first check are
// only seen after a restart.
class GlyphCoverage {
 public:
  struct Result {
    bool drawable = true;
    // Set in case 2: the family to append to the drawing font.
    QString extra_family;
    // Set when |text| holds ideographic variation sequences (IVS, or a
    // U+FE00..FE0D standardized one; never the emoji selectors), e.g. the
    // kyujitai 遣󠄁: an installed family whose cmap maps them. Qt draws a
    // sequence in the first family that has the base character, which often
    // lacks the sequence and shows the shinjitai default; FontFor() puts this
    // family first.
    QString variation_family;
  };

  // Always widens |font| with WideCoverageFamilies() before checking.
  explicit GlyphCoverage(const QFont &font);

  // False when nothing draws even a common character (a machine with no CJK
  // fonts, or a headless test run): nothing can be told apart then, and
  // Check() calls everything drawable.
  bool usable() const { return usable_; }

  Result Check(const QString &text);
  bool Drawable(const QString &text) { return Check(text).drawable; }

  // |base| with wide-coverage families and any extra family Check(text)
  // names, so the glyph actually paints (not just avoids an amber plate).
  // A variation family goes before all others, so variation sequences show
  // the variant they select rather than the base character's default form.
  QFont FontFor(QFont base, const QString &text);

  // Case 3 alone: whether Qt lays |text| out in |font| without a missing
  // glyph. Exposed for tests.
  static bool QtDraws(const QFont &font, const QString &text);

 private:
  Result Compute(const QString &text);
  void LoadExtraFonts();
  // The first family, of the UI font's, |font_|'s and then the extra fonts,
  // whose cmap maps
  // every ideographic variation sequence in |text|; failing that, the one
  // that maps the most. Empty when |text| has none or no font maps any.
  QString FindVariationFamily(const QString &text);

  QFont font_;
  // The UI font's own families, searched first for variation sequences so
  // the variant keeps the style of the rest of the list where it can.
  QStringList ui_families_;
  std::vector<QRawFont> own_fonts_;
  bool extras_loaded_ = false;
  QStringList extra_families_;
  std::vector<QRawFont> extra_fonts_;  // parallel to |extra_families_|
  bool cmaps_loaded_ = false;
  // Family and 'cmap' table of every font that has a format 14 subtable.
  std::vector<std::pair<QString, QByteArray>> variation_cmaps_;
  bool usable_ = false;
  QHash<QString, Result> cache_;
};

}  // namespace gui
}  // namespace mozc

#endif  // MOZC_GUI_CHARACTER_COMPOSER_GLYPH_COVERAGE_H_
