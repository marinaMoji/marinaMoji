// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: BSD-3-Clause
//
// Goes through every character a "Find by components" search can list, with
// the shipped data (data/character_composer, data/kage) and the fonts
// installed on this machine. Tagged "manual": it needs the GPL tables and its
// answer depends on the installed fonts.
//
// For each character it checks what its results tile shows:
//  - a font can draw it: the glyph actually paints (not a blank cell);
//  - no font can: the tile has a drawing (not only its code point), which
//    holds for every character whatever the fonts;
// and that it has a stroke count, so it never lands in a "?" group.

#include <QApplication>
#include <QColor>
#include <QFont>
#include <QImage>
#include <QPainter>
#include <QString>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_set.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_split.h"
#include "base/file_util.h"
#include "base/strings/unicode.h"
#include "composer_ids/ids_table.h"
#include "gui/character_composer/composer_kage.h"
#include "gui/character_composer/glyph_coverage.h"
#include "testing/gunit.h"
#include "testing/mozctest.h"

namespace mozc {
namespace gui {
namespace {

QString FromUtf8(std::string_view s) {
  return QString::fromUtf8(s.data(), static_cast<int>(s.size()));
}

// Whether |text| leaves any ink in a 42 px results cell drawn in |font|.
bool Paints(const QFont &font, const QString &text) {
  QImage image(42, 42, QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::white);
  QPainter p(&image);
  p.setFont(font);
  p.setPen(Qt::black);
  p.drawText(image.rect(), Qt::AlignCenter, text);
  p.end();
  for (int y = 0; y < image.height(); ++y) {
    const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
    for (int x = 0; x < image.width(); ++x) {
      if (qGray(line[x]) < 160) return true;
    }
  }
  return false;
}

TEST(CharacterComposerRealDataTest, EverySearchResultShowsSomething) {
  static int argc = 1;
  static char name[] = "character_composer_real_data_test";
  static char *argv[] = {name, nullptr};
  QApplication app(argc, argv);

  const std::string ids_path = testing::GetSourceFileOrDie(
      {"data", "character_composer", "ids_table.tsv"});
  auto table =
      composer_ids::IdsTable::LoadFromDirectory(FileUtil::Dirname(ids_path));
  ASSERT_TRUE(table.ok()) << table.status();
  ASSERT_TRUE(table->has_stroke_counts());
  const std::string glyphs_path = testing::GetSourceFileOrDie(
      {"data", "kage", "kage_glyphs.tsv"});
  const std::unique_ptr<KageResources> kage =
      KageResources::LoadFromDirectory(FileUtil::Dirname(glyphs_path));
  ASSERT_NE(kage, nullptr);

  GlyphCoverage coverage(QApplication::font());
  if (!coverage.usable()) GTEST_SKIP() << "no installed font draws 木";
  // The results list's font (CharacterComposerDialog::BuildUi).
  QFont results_font = QApplication::font();
  results_font.setPointSize(results_font.pointSize() + 7);
  results_font = WideCoverageFirst(results_font);

  const absl::StatusOr<std::string> tsv = FileUtil::GetContents(ids_path);
  ASSERT_TRUE(tsv.ok()) << tsv.status();
  absl::flat_hash_set<std::string> seen;
  size_t searchable = 0, drawable = 0, missing_font = 0, drawn = 0;
  std::vector<std::string> blank, code_point_only, no_strokes;
  for (const std::string_view line : absl::StrSplit(*tsv, '\n')) {
    const std::vector<std::string_view> f = absl::StrSplit(line, '\t');
    // A search lists characters that decompose.
    if (f.size() != 2 || f[0] == f[1]) continue;
    const std::string ch(f[1]);
    if (!seen.insert(ch).second) continue;
    ++searchable;
    if (!table->StrokeCount(ch).has_value()) no_strokes.push_back(ch);
    const QString text = FromUtf8(ch);
    const GlyphCoverage::Result result = coverage.Check(text);
    if (result.drawable) {
      ++drawable;
      const QFont font = result.extra_family.isEmpty()
                             ? results_font
                             : coverage.FontFor(results_font, text);
      if (!Paints(font, text)) blank.push_back(ch);
      continue;
    }
    ++missing_font;
    if (CharacterOutlines(ch, table->FindDecompositions(ch), *kage, 1000)) {
      ++drawn;
    } else {
      code_point_only.push_back(ch);
    }
  }
  // Whatever the fonts: every character has a drawing for when none has it.
  std::vector<std::string> undrawn;
  for (const std::string &ch : seen) {
    if (!CharacterOutlines(ch, table->FindDecompositions(ch), *kage, 1000)) {
      undrawn.push_back(ch);
    }
  }
  std::sort(undrawn.begin(), undrawn.end());
  if (const char *dir = std::getenv("TEST_UNDECLARED_OUTPUTS_DIR")) {
    // One character per line, for build_kage_data.py --extra-chars.
    std::ofstream out(std::string(dir) + "/undrawn.txt");
    for (const std::string &ch : undrawn) out << ch << "\n";
  }

  const auto print = [](const char *label, const std::vector<std::string> &v) {
    std::cout << label << " (" << v.size() << "):";
    for (size_t i = 0; i < v.size() && i < 200; ++i) {
      const std::u32string cps = strings::Utf8ToUtf32(v[i]);
      std::cout << " " << v[i] << " U+" << std::hex << std::uppercase
                << (cps.empty() ? 0 : static_cast<uint32_t>(cps[0]))
                << std::dec;
    }
    std::cout << std::endl;
  };
  std::cout << searchable << " searchable characters: " << drawable
            << " drawn by a font, " << missing_font << " with no font ("
            << drawn << " with a drawing, " << code_point_only.size()
            << " shown by code point)" << std::endl;
  print("Drawable but blank", blank);
  print("Code point only", code_point_only);
  print("No stroke count", no_strokes);
  print("No drawing with any fonts", undrawn);
  EXPECT_TRUE(blank.empty());
  EXPECT_TRUE(code_point_only.empty());
  EXPECT_TRUE(undrawn.empty());
  EXPECT_TRUE(no_strokes.empty());
}

}  // namespace
}  // namespace gui
}  // namespace mozc
