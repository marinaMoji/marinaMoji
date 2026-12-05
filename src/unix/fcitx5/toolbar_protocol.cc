// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: Apache-2.0

#include "unix/fcitx5/toolbar_protocol.h"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace marinamoji {
namespace toolbar {
namespace {

bool IsValidUtf8(std::string_view s) {
  size_t i = 0;
  while (i < s.size()) {
    const unsigned char c = s[i];
    size_t length = 1;
    uint32_t value = c;
    uint32_t minimum = 0;
    if (c >= 0x80) {
      if ((c & 0xE0) == 0xC0) {
        length = 2, value = c & 0x1F, minimum = 0x80;
      } else if ((c & 0xF0) == 0xE0) {
        length = 3, value = c & 0x0F, minimum = 0x800;
      } else if ((c & 0xF8) == 0xF0) {
        length = 4, value = c & 0x07, minimum = 0x10000;
      } else {
        return false;
      }
    }
    if (i + length > s.size()) {
      return false;
    }
    for (size_t j = 1; j < length; ++j) {
      const unsigned char next = s[i + j];
      if ((next & 0xC0) != 0x80) {
        return false;
      }
      value = (value << 6) | (next & 0x3F);
    }
    if (value < minimum || value > 0x10FFFF ||
        (value >= 0xD800 && value <= 0xDFFF)) {
      return false;
    }
    i += length;
  }
  return true;
}

bool IsValidText(std::string_view text, size_t max_bytes) {
  if (text.empty() || text.size() > max_bytes || !IsValidUtf8(text)) {
    return false;
  }
  for (const unsigned char c : text) {
    if ((c < 0x20 && c != '\t') || c == 0x7F) {
      return false;
    }
  }
  return true;
}

std::optional<int> ParseNumber(std::string_view s, int max) {
  int value = 0;
  const auto [end, error] =
      std::from_chars(s.data(), s.data() + s.size(), value);
  if (s.empty() || error != std::errc() || end != s.data() + s.size() ||
      value < 0 || value > max) {
    return std::nullopt;
  }
  return value;
}

// Removes and returns the first space-separated word of |*rest|.
std::string_view TakeWord(std::string_view *rest) {
  const size_t space = rest->find(' ');
  const std::string_view word = rest->substr(0, space);
  *rest = space == std::string_view::npos ? std::string_view()
                                          : rest->substr(space + 1);
  return word;
}

}  // namespace

std::string Serialize(const Message &message) {
  const auto flag = [](bool value) { return value ? " 1" : " 0"; };
  switch (message.command) {
    case Command::kShow:
      return "show\n";
    case Command::kHide:
      return "hide\n";
    case Command::kState:
      return "state " + std::to_string(message.number) + flag(message.locked) +
             flag(message.traditional) + flag(message.live) + "\n";
    case Command::kMode:
      return "mode " + std::to_string(message.number) + "\n";
    case Command::kToggleTraditional:
      return "toggle trad\n";
    case Command::kToggleLive:
      return "toggle live\n";
    case Command::kInsert:
      return "insert " + message.text + "\n";
    case Command::kOdoriji:
      return "odoriji " + std::to_string(message.number) + "\n";
    case Command::kComposerOpen:
      return "composer open\n";
    case Command::kComposerResult:
      return "composer result " + message.text + "\n";
    case Command::kComposerCancel:
      return "composer cancel\n";
  }
  return "";
}

std::optional<Message> Parse(std::string_view line) {
  if (line.size() > kMaxLineBytes) {
    return std::nullopt;
  }
  Message message;
  std::string_view rest = line;
  const std::string_view verb = TakeWord(&rest);

  const auto text_message = [&](Command command,
                                size_t max_bytes) -> std::optional<Message> {
    if (!IsValidText(rest, max_bytes)) {
      return std::nullopt;
    }
    message.command = command;
    message.text = std::string(rest);
    return message;
  };

  if (verb == "insert") {
    return text_message(Command::kInsert, kMaxInsertBytes);
  }
  if (verb == "composer") {
    if (line == "composer open") {
      message.command = Command::kComposerOpen;
      return message;
    }
    if (line == "composer cancel") {
      message.command = Command::kComposerCancel;
      return message;
    }
    if (TakeWord(&rest) == "result") {
      return text_message(Command::kComposerResult, kMaxComposerResultBytes);
    }
    return std::nullopt;
  }
  if (verb == "mode" || verb == "odoriji") {
    const bool is_mode = verb == "mode";
    const std::optional<int> number =
        ParseNumber(rest, is_mode ? kMaxMode : kMaxOdorijiIndex);
    if (!number) {
      return std::nullopt;
    }
    message.command = is_mode ? Command::kMode : Command::kOdoriji;
    message.number = *number;
    return message;
  }
  if (verb == "state") {
    const std::optional<int> mode = ParseNumber(TakeWord(&rest), kMaxMode);
    const std::optional<int> locked = ParseNumber(TakeWord(&rest), 1);
    const std::optional<int> traditional = ParseNumber(TakeWord(&rest), 1);
    const std::optional<int> live = ParseNumber(rest, 1);
    if (!mode || !locked || !traditional || !live) {
      return std::nullopt;
    }
    message.command = Command::kState;
    message.number = *mode;
    message.locked = *locked != 0;
    message.traditional = *traditional != 0;
    message.live = *live != 0;
    return message;
  }
  if (line == "show") {
    message.command = Command::kShow;
  } else if (line == "hide") {
    message.command = Command::kHide;
  } else if (line == "toggle trad") {
    message.command = Command::kToggleTraditional;
  } else if (line == "toggle live") {
    message.command = Command::kToggleLive;
  } else {
    return std::nullopt;
  }
  return message;
}

std::vector<std::string> LineBuffer::Append(std::string_view data) {
  std::vector<std::string> lines;
  for (const char c : data) {
    if (c == '\n') {
      if (!discarding_) {
        lines.push_back(buffer_);
      }
      buffer_.clear();
      discarding_ = false;
    } else if (!discarding_) {
      if (buffer_.size() >= kMaxLineBytes) {
        buffer_.clear();
        discarding_ = true;
      } else {
        buffer_.push_back(c);
      }
    }
  }
  return lines;
}

bool StartLimiter::Allow(int64_t now_millis) {
  while (!starts_.empty() && now_millis - starts_.front() >= kWindowMillis) {
    starts_.pop_front();
  }
  if (starts_.size() >= kMaxStarts) {
    return false;
  }
  starts_.push_back(now_millis);
  return true;
}

}  // namespace toolbar
}  // namespace marinamoji
