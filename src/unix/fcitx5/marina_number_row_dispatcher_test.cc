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

#include "unix/fcitx5/marina_number_row_dispatcher.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "testing/gunit.h"
#include "unix/fcitx5/mozc_client_interface.h"

namespace fcitx {
namespace {

using ::mozc::commands::CompositionMode;
using ::mozc::commands::Output;
using ::mozc::commands::SessionCommand;

// X11 keycodes.
constexpr uint32_t kEscape = 9;
constexpr uint32_t kDigit1 = 10;
constexpr uint32_t kDigit3 = 12;
constexpr uint32_t kDigit4 = 13;
constexpr uint32_t kDigit5 = 14;
constexpr uint32_t kF = 41;

class FakeClient : public MozcClientInterface {
 public:
  bool EnsureConnection() override { return true; }
  bool SendKeyWithContext(const mozc::commands::KeyEvent&,
                          const mozc::commands::Context&, Output*) override {
    return false;
  }
  bool SendCommandWithContext(const SessionCommand& command,
                              const mozc::commands::Context&,
                              Output* output) override {
    sent.push_back(command);
    output->set_consumed(true);
    return succeed;
  }
  bool IsDirectModeCommand(const mozc::commands::KeyEvent&) const override {
    return false;
  }
  bool GetConfig(mozc::config::Config*) override { return true; }
  void set_client_capability(const mozc::commands::Capability&) override {}
  bool SyncData() override { return true; }
  bool LaunchTool(const std::string&, std::string_view) override {
    return true;
  }
  bool LaunchToolWithProtoBuf(const Output&) override { return true; }

  std::vector<SessionCommand> sent;
  bool succeed = true;
};

class DispatcherTest : public ::testing::Test {
 protected:
  // Ctrl+Shift+key with the default bindings.
  MarinaShortcutResult Press(uint32_t keycode, bool is_open = true,
                             CompositionMode mode = CompositionMode::HIRAGANA,
                             bool is_repeat = false, bool ctrl = true,
                             bool alt = false) {
    return DispatchMarinaNumberRowShortcut(keycode, ctrl, alt, /*shift=*/true,
                                           is_repeat, is_open, mode, config_,
                                           &client_, &output_);
  }

  mozc::config::Config config_;
  FakeClient client_;
  Output output_;
};

TEST_F(DispatcherTest, IgnoresOtherChords) {
  EXPECT_EQ(Press(kEscape), MarinaShortcutResult::kNotShortcut);
  EXPECT_EQ(Press(kF), MarinaShortcutResult::kNotShortcut);
  EXPECT_EQ(Press(kDigit3, true, CompositionMode::HIRAGANA, false,
                  /*ctrl=*/false),
            MarinaShortcutResult::kNotShortcut);
  // AltGr.
  EXPECT_EQ(Press(kDigit3, true, CompositionMode::HIRAGANA, false,
                  /*ctrl=*/true, /*alt=*/true),
            MarinaShortcutResult::kNotShortcut);
  EXPECT_TRUE(client_.sent.empty());
}

TEST_F(DispatcherTest, SendsCommand) {
  EXPECT_EQ(Press(kDigit3), MarinaShortcutResult::kSent);
  ASSERT_EQ(client_.sent.size(), 1);
  EXPECT_EQ(client_.sent[0].type(), SessionCommand::TOGGLE_TRADITIONAL_KANJI);
  EXPECT_TRUE(output_.consumed());
}

TEST_F(DispatcherTest, RepeatIsSwallowedWithoutResponse) {
  EXPECT_EQ(Press(kDigit3, true, CompositionMode::HIRAGANA, /*is_repeat=*/true),
            MarinaShortcutResult::kRepeat);
  EXPECT_TRUE(client_.sent.empty());
  EXPECT_FALSE(output_.has_consumed());
}

TEST_F(DispatcherTest, TogglesImeOnAndOff) {
  EXPECT_EQ(Press(kDigit5), MarinaShortcutResult::kSent);
  EXPECT_EQ(Press(kDigit5, /*is_open=*/false, CompositionMode::DIRECT),
            MarinaShortcutResult::kSent);
  ASSERT_EQ(client_.sent.size(), 2);
  EXPECT_EQ(client_.sent[0].type(), SessionCommand::TURN_OFF_IME);
  EXPECT_EQ(client_.sent[1].type(), SessionCommand::TURN_ON_IME);
  EXPECT_EQ(client_.sent[1].composition_mode(), CompositionMode::HIRAGANA);
}

TEST_F(DispatcherTest, TurnsImeOnBeforeInserting) {
  EXPECT_EQ(Press(kDigit1, /*is_open=*/false, CompositionMode::DIRECT),
            MarinaShortcutResult::kSent);
  ASSERT_EQ(client_.sent.size(), 2);
  EXPECT_EQ(client_.sent[0].type(), SessionCommand::TURN_ON_IME);
  EXPECT_EQ(client_.sent[1].type(), SessionCommand::INSERT_ODORIJI_DEFAULT);
}

TEST_F(DispatcherTest, TogglesManyoshu) {
  EXPECT_EQ(Press(kDigit4), MarinaShortcutResult::kSent);
  EXPECT_EQ(Press(kDigit4, true, CompositionMode::MANYOSHU),
            MarinaShortcutResult::kSent);
  ASSERT_EQ(client_.sent.size(), 2);
  EXPECT_EQ(client_.sent[0].composition_mode(), CompositionMode::MANYOSHU);
  EXPECT_EQ(client_.sent[1].composition_mode(), CompositionMode::HIRAGANA);
}

TEST_F(DispatcherTest, UnreachableServerLeavesKeyAlone) {
  client_.succeed = false;
  EXPECT_EQ(Press(kDigit3), MarinaShortcutResult::kNotShortcut);
}

TEST(MarinaShortcutRepeatGuardTest, Debounce) {
  MarinaShortcutRepeatGuard guard;
  EXPECT_FALSE(guard.IsRepeat(kDigit3, false, 1000));
  EXPECT_TRUE(guard.IsRepeat(kDigit3, /*repeat_state=*/true, 1000));
  guard.Record(kDigit3, 1000);
  EXPECT_TRUE(guard.IsRepeat(kDigit3, false, 1299));
  EXPECT_FALSE(guard.IsRepeat(kDigit3, false, 1300));
  EXPECT_FALSE(guard.IsRepeat(kDigit4, false, 1001));
  // A held key keeps extending the window.
  guard.Record(kDigit3, 1299);
  EXPECT_TRUE(guard.IsRepeat(kDigit3, false, 1500));
}

}  // namespace
}  // namespace fcitx
