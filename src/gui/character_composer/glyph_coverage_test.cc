// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: BSD-3-Clause

#include "gui/character_composer/glyph_coverage.h"

#include <QByteArray>
#include <cstdint>

#include "testing/gunit.h"

namespace mozc {
namespace gui {
namespace {

void Put(QByteArray *out, uint32_t value, int bytes) {
  for (int i = bytes - 1; i >= 0; --i) {
    out->append(static_cast<char>((value >> (8 * i)) & 0xFF));
  }
}

// A 'cmap' table holding only a format 14 subtable with two selectors:
//  U+FE00:  default UVS range U+8C48 (the base glyph is the variant);
//  U+E0101: non-default UVS 遣 U+9063 -> glyph 42.
QByteArray Format14Cmap() {
  QByteArray subtable;
  constexpr uint32_t kRecords = 2;
  constexpr uint32_t kHeader = 10 + 11 * kRecords;
  constexpr uint32_t kDefaultOffset = kHeader;          // 4 + 4 bytes
  constexpr uint32_t kNonDefaultOffset = kHeader + 8;   // 4 + 5 bytes
  constexpr uint32_t kLength = kNonDefaultOffset + 9;
  Put(&subtable, 14, 2);
  Put(&subtable, kLength, 4);
  Put(&subtable, kRecords, 4);
  Put(&subtable, 0xFE00, 3);
  Put(&subtable, kDefaultOffset, 4);
  Put(&subtable, 0, 4);
  Put(&subtable, 0xE0101, 3);
  Put(&subtable, 0, 4);
  Put(&subtable, kNonDefaultOffset, 4);
  // Default UVS table.
  Put(&subtable, 1, 4);
  Put(&subtable, 0x8C48, 3);
  Put(&subtable, 0, 1);
  // Non-default UVS table.
  Put(&subtable, 1, 4);
  Put(&subtable, 0x9063, 3);
  Put(&subtable, 42, 2);

  QByteArray cmap;
  Put(&cmap, 0, 2);   // version
  Put(&cmap, 1, 2);   // numTables
  Put(&cmap, 0, 2);   // platform: Unicode
  Put(&cmap, 5, 2);   // encoding: variation sequences
  Put(&cmap, 12, 4);  // offset
  cmap.append(subtable);
  return cmap;
}

TEST(GlyphCoverageTest, CmapHasVariationSequence) {
  const QByteArray cmap = Format14Cmap();
  // Non-default mapping: the kyujitai 遣󠄁.
  EXPECT_TRUE(CmapHasVariationSequence(cmap, 0x9063, 0xE0101));
  // Default mapping.
  EXPECT_TRUE(CmapHasVariationSequence(cmap, 0x8C48, 0xFE00));
  // Base or selector the font does not list.
  EXPECT_FALSE(CmapHasVariationSequence(cmap, 0x9063, 0xE0100));
  EXPECT_FALSE(CmapHasVariationSequence(cmap, 0x9064, 0xE0101));
  EXPECT_FALSE(CmapHasVariationSequence(cmap, 0x9063, 0xFE00));
}

TEST(GlyphCoverageTest, CmapWithoutFormat14OrTruncated) {
  EXPECT_FALSE(CmapHasVariationSequence(QByteArray(), 0x9063, 0xE0101));
  QByteArray truncated = Format14Cmap();
  truncated.chop(6);
  EXPECT_FALSE(CmapHasVariationSequence(truncated, 0x9063, 0xE0101));
  // The default range is still whole.
  EXPECT_TRUE(CmapHasVariationSequence(truncated, 0x8C48, 0xFE00));
}

}  // namespace
}  // namespace gui
}  // namespace mozc
