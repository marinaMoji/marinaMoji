// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: Apache-2.0

#include "unix/fcitx5/toolbar_protocol.h"

#include <optional>
#include <string>
#include <vector>

#include "testing/gunit.h"

namespace marinamoji {
namespace toolbar {
namespace {

TEST(ToolbarProtocolTest, RoundTripsEveryCommand) {
  for (const Command command :
       {Command::kShow, Command::kHide, Command::kState, Command::kMode,
        Command::kToggleTraditional, Command::kToggleLive, Command::kInsert,
        Command::kOdoriji, Command::kComposerOpen, Command::kComposerResult,
        Command::kComposerCancel}) {
    Message message;
    message.command = command;
    message.number = 3;
    message.live = true;
    message.text = "々 a b";
    std::string line = Serialize(message);
    ASSERT_FALSE(line.empty());
    ASSERT_EQ(line.back(), '\n');
    line.pop_back();
    const std::optional<Message> parsed = Parse(line);
    ASSERT_TRUE(parsed.has_value()) << line;
    EXPECT_EQ(parsed->command, command) << line;
    EXPECT_EQ(Serialize(*parsed), line + "\n");
  }
}

TEST(ToolbarProtocolTest, ParsesState) {
  const std::optional<Message> parsed = Parse("state 1 0 1 0");
  ASSERT_TRUE(parsed.has_value());
  EXPECT_EQ(parsed->number, 1);
  EXPECT_FALSE(parsed->locked);
  EXPECT_TRUE(parsed->traditional);
  EXPECT_FALSE(parsed->live);
}

TEST(ToolbarProtocolTest, RejectsBadLines) {
  for (const char *line :
       {"", "quit", "show ", "show now", "mode", "mode -1", "mode 8",
        "mode 1x", "odoriji 64", "state 1 0 1", "state 1 0 1 2",
        "state 1 0 1 0 0", "toggle", "toggle all", "insert", "insert ",
        "insert a\rb", "insert \x1b", "insert \xff", "insert \xc0\xaf",
        "insert \xed\xa0\x80", "insert \xe3\x80", "composer",
        "composer result", "composer result "}) {
    EXPECT_FALSE(Parse(line).has_value()) << line;
  }
}

TEST(ToolbarProtocolTest, LimitsTextLength) {
  EXPECT_TRUE(Parse("insert " + std::string(kMaxInsertBytes, 'a')));
  EXPECT_FALSE(Parse("insert " + std::string(kMaxInsertBytes + 1, 'a')));
  EXPECT_FALSE(Parse("composer result " +
                     std::string(kMaxComposerResultBytes + 1, 'a')));
}

TEST(ToolbarProtocolTest, LineBufferJoinsAndDropsOverlongLines) {
  LineBuffer buffer;
  EXPECT_TRUE(buffer.Append("sh").empty());
  EXPECT_EQ(buffer.Append("ow\nhide\nmo"),
            (std::vector<std::string>{"show", "hide"}));
  EXPECT_EQ(buffer.Append("de 1\n"), (std::vector<std::string>{"mode 1"}));
  EXPECT_TRUE(buffer.Append(std::string(kMaxLineBytes + 1, 'a')).empty());
  EXPECT_EQ(buffer.Append("tail\nshow\n"), (std::vector<std::string>{"show"}));
}

TEST(ToolbarProtocolTest, LimitsRestarts) {
  StartLimiter limiter;
  EXPECT_TRUE(limiter.Allow(0));
  EXPECT_TRUE(limiter.Allow(1));
  EXPECT_TRUE(limiter.Allow(2));
  EXPECT_FALSE(limiter.Allow(3));
  EXPECT_FALSE(limiter.Allow(StartLimiter::kWindowMillis - 1));
  EXPECT_TRUE(limiter.Allow(StartLimiter::kWindowMillis));
}

}  // namespace
}  // namespace toolbar
}  // namespace marinamoji
