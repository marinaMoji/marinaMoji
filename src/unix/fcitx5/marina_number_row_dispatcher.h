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

#ifndef MOZC_UNIX_FCITX5_MARINA_NUMBER_ROW_DISPATCHER_H_
#define MOZC_UNIX_FCITX5_MARINA_NUMBER_ROW_DISPATCHER_H_

#include <cstdint>

#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "unix/fcitx5/mozc_client_interface.h"

namespace fcitx {

// Tells a held shortcut from a new press. Fcitx before 5.0.4 has no
// KeyState::Repeat, so the same key again within kDebounceMs also counts.
class MarinaShortcutRepeatGuard {
 public:
  static constexpr int64_t kDebounceMs = 300;

  bool IsRepeat(uint32_t keycode, bool repeat_state, int64_t now_ms) const {
    return repeat_state ||
           (keycode == keycode_ && now_ms - time_ms_ < kDebounceMs);
  }
  // Call for every event that was a shortcut, repeats included, so that a held
  // key stays suppressed.
  void Record(uint32_t keycode, int64_t now_ms) {
    keycode_ = keycode;
    time_ms_ = now_ms;
  }

 private:
  uint32_t keycode_ = 0;
  int64_t time_ms_ = 0;
};

enum class MarinaShortcutResult {
  // Not a shortcut (or the server could not be reached): handle as usual.
  kNotShortcut,
  // A repeat of a shortcut: swallow the key. |output| is untouched and must
  // not be parsed.
  kRepeat,
  // A command was sent and |output| holds the response.
  kSent,
};

MarinaShortcutResult DispatchMarinaNumberRowShortcut(
    uint32_t keycode, bool ctrl, bool alt, bool shift, bool is_autorepeat,
    bool is_open, mozc::commands::CompositionMode original_composition_mode,
    const mozc::config::Config& config, MozcClientInterface* client,
    mozc::commands::Output* output);

}  // namespace fcitx

#endif  // MOZC_UNIX_FCITX5_MARINA_NUMBER_ROW_DISPATCHER_H_
