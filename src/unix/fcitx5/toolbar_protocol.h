// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: Apache-2.0
//
// Messages between the Fcitx5 addon and its toolbar helper process: one per
// line, over the helper's stdin and stdout. No GTK or Fcitx dependency.
//
// Addon to helper:   show | hide | state <mode> <locked> <trad> <live>
// Helper to addon:   mode <mode> | toggle trad|live | insert <text>
//                    | odoriji <index> | composer open
//                    | composer result <text> | composer cancel

#ifndef MOZC_UNIX_FCITX5_TOOLBAR_PROTOCOL_H_
#define MOZC_UNIX_FCITX5_TOOLBAR_PROTOCOL_H_

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace marinamoji {
namespace toolbar {

inline constexpr char kHelperName[] = "marinamoji_toolbar";
inline constexpr size_t kMaxLineBytes = 4096;
inline constexpr size_t kMaxInsertBytes = 1024;
inline constexpr size_t kMaxComposerResultBytes = 32;
inline constexpr int kMaxMode = 7;  // commands::CompositionMode values.
inline constexpr int kMaxOdorijiIndex = 63;

enum class Command {
  kShow,
  kHide,
  kState,
  kMode,
  kToggleTraditional,
  kToggleLive,
  kInsert,
  kOdoriji,
  kComposerOpen,
  kComposerResult,
  kComposerCancel,
};

struct Message {
  Command command = Command::kHide;
  int number = 0;           // kState and kMode: the mode. kOdoriji: the index.
  bool locked = false;      // kState
  bool traditional = false;  // kState
  bool live = false;        // kState
  std::string text;         // kInsert and kComposerResult
};

// The line for |message|, ending with '\n'.
std::string Serialize(const Message &message);

// |line| has no trailing '\n'. Returns nullopt for anything unexpected: an
// unknown command, a number out of range, or text that is too long, empty,
// not UTF-8 or has control characters.
std::optional<Message> Parse(std::string_view line);

// Cuts a byte stream into lines, dropping those longer than kMaxLineBytes.
class LineBuffer {
 public:
  std::vector<std::string> Append(std::string_view data);

 private:
  std::string buffer_;
  bool discarding_ = false;
};

// Allows at most kMaxStarts helper starts in any kWindowMillis.
class StartLimiter {
 public:
  static constexpr size_t kMaxStarts = 3;
  static constexpr int64_t kWindowMillis = 60 * 1000;

  // Records a start and returns true if it is allowed at |now_millis|.
  bool Allow(int64_t now_millis);

 private:
  std::deque<int64_t> starts_;
};

}  // namespace toolbar
}  // namespace marinamoji

#endif  // MOZC_UNIX_FCITX5_TOOLBAR_PROTOCOL_H_
