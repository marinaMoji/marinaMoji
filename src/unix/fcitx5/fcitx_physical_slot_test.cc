// Copyright 2010-2021, Google Inc.
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are
// met:
//
//     * Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//     * Redistributions in binary form must reproduce the above
// copyright notice, this list of conditions and the following disclaimer
// in the documentation and/or other materials provided with the
// distribution.
//     * Neither the name of Google Inc. nor the names of its
// contributors may be used to endorse or promote products derived from
// this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#include "unix/fcitx5/fcitx_physical_slot.h"

#include <cstdint>
#include <optional>

#include "protocol/config.pb.h"
#include "testing/gunit.h"

namespace fcitx {
namespace {

using ::mozc::config::MarinaPhysicalSlot;

TEST(FcitxPhysicalSlotTest, NumberRow) {
  // X11 keycodes 10..19 are the keys 1..9 and 0.
  for (uint32_t keycode = 10; keycode <= 19; ++keycode) {
    EXPECT_EQ(FcitxKeycodeToPhysicalSlot(keycode),
              static_cast<MarinaPhysicalSlot>(
                  static_cast<int>(MarinaPhysicalSlot::MARINA_SLOT_1) +
                  static_cast<int>(keycode - 10)))
        << keycode;
  }
  EXPECT_EQ(FcitxKeycodeToPhysicalSlot(49),
            MarinaPhysicalSlot::MARINA_SLOT_GRAVE);
}

TEST(FcitxPhysicalSlotTest, OtherKeysAreNotSlots) {
  for (uint32_t keycode = 0; keycode < 256; ++keycode) {
    if ((keycode >= 10 && keycode <= 19) || keycode == 49) {
      continue;
    }
    // Includes Escape (9), Backspace (22) and F (41).
    EXPECT_EQ(FcitxKeycodeToPhysicalSlot(keycode), std::nullopt) << keycode;
  }
}

}  // namespace
}  // namespace fcitx
