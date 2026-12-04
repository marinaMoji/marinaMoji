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

#include <optional>

#include "session/marina_number_row_bindings_util.h"
#include "unix/fcitx5/fcitx_physical_slot.h"

namespace fcitx {
namespace {

using ::mozc::commands::CompositionMode;
using ::mozc::commands::Output;
using ::mozc::commands::SessionCommand;
using ::mozc::config::MarinaNumberRowAction;
using ::mozc::config::MarinaPhysicalSlot;
using ::mozc::config::MarinaShortcutModifier;

bool SendSessionCommand(MozcClientInterface* client, SessionCommand command,
                        Output* output) {
  return client != nullptr && client->SendCommand(command, output);
}

bool EnsureImeOn(bool is_open, CompositionMode original_composition_mode,
                 MozcClientInterface* client, Output* output) {
  if (is_open) {
    return true;
  }
  SessionCommand on_command;
  on_command.set_type(SessionCommand::TURN_ON_IME);
  const CompositionMode mode =
      original_composition_mode == CompositionMode::DIRECT
          ? CompositionMode::HIRAGANA
          : original_composition_mode;
  on_command.set_composition_mode(mode);
  return SendSessionCommand(client, on_command, output);
}

MarinaShortcutResult Send(MozcClientInterface* client,
                          const SessionCommand& command, Output* output) {
  return SendSessionCommand(client, command, output)
             ? MarinaShortcutResult::kSent
             : MarinaShortcutResult::kNotShortcut;
}

}  // namespace

MarinaShortcutResult DispatchMarinaNumberRowShortcut(
    uint32_t keycode, bool ctrl, bool alt, bool shift, bool is_autorepeat,
    bool is_open, CompositionMode original_composition_mode,
    const mozc::config::Config& config, MozcClientInterface* client,
    Output* output) {
  // Ctrl+Alt (AltGr on many layouts) is not a marina binding.
  if (!ctrl || alt) {
    return MarinaShortcutResult::kNotShortcut;
  }

  const std::optional<MarinaPhysicalSlot> slot =
      FcitxKeycodeToPhysicalSlot(keycode);
  if (!slot.has_value()) {
    return MarinaShortcutResult::kNotShortcut;
  }

  const MarinaShortcutModifier modifier =
      FcitxModifiersToMarinaModifier(ctrl, shift);

  const std::optional<MarinaNumberRowAction> action =
      mozc::session::FindMarinaActionForPhysicalSlot(config, modifier, *slot);
  if (!action.has_value()) {
    return MarinaShortcutResult::kNotShortcut;
  }

  // Claim the chord either way so a held key does not type the digit; do not
  // fire SessionCommands on OS key-repeat (same policy as Windows TIP).
  if (is_autorepeat) {
    return MarinaShortcutResult::kRepeat;
  }

  SessionCommand command;
  switch (*action) {
    case MarinaNumberRowAction::MARINA_NR_HIRAGANA_DIRECT:
      if (!is_open) {
        command.set_type(SessionCommand::TURN_ON_IME);
        command.set_composition_mode(CompositionMode::HIRAGANA);
        return Send(client, command, output);
      }
      command.set_type(SessionCommand::TURN_OFF_IME);
      return Send(client, command, output);

    case MarinaNumberRowAction::MARINA_NR_MANYOSHU_HIRAGANA:
      if (!EnsureImeOn(is_open, original_composition_mode, client, output)) {
        return MarinaShortcutResult::kNotShortcut;
      }
      command.set_type(SessionCommand::SWITCH_COMPOSITION_MODE);
      if (original_composition_mode == CompositionMode::MANYOSHU) {
        command.set_composition_mode(CompositionMode::HIRAGANA);
      } else {
        command.set_composition_mode(CompositionMode::MANYOSHU);
      }
      return Send(client, command, output);

    case MarinaNumberRowAction::MARINA_NR_ODORIJI_DEFAULT:
      if (!EnsureImeOn(is_open, original_composition_mode, client, output)) {
        return MarinaShortcutResult::kNotShortcut;
      }
      command.set_type(SessionCommand::INSERT_ODORIJI_DEFAULT);
      return Send(client, command, output);

    case MarinaNumberRowAction::MARINA_NR_ODORIJI_PALETTE:
      if (!EnsureImeOn(is_open, original_composition_mode, client, output)) {
        return MarinaShortcutResult::kNotShortcut;
      }
      command.set_type(SessionCommand::SHOW_ODORIJI_PALETTE);
      return Send(client, command, output);

    case MarinaNumberRowAction::MARINA_NR_TRADITIONAL_KANJI:
      command.set_type(SessionCommand::TOGGLE_TRADITIONAL_KANJI);
      return Send(client, command, output);

    case MarinaNumberRowAction::MARINA_NR_LIVE_CONVERSION:
      command.set_type(SessionCommand::TOGGLE_LIVE_CONVERSION);
      return Send(client, command, output);

    case MarinaNumberRowAction::MARINA_NR_RELATED_CHARACTERS:
      command.set_type(SessionCommand::REQUEST_CONVERT_RELATED);
      return Send(client, command, output);

    case MarinaNumberRowAction::MARINA_NR_COMPONENT_SEARCH:
      command.set_type(SessionCommand::REQUEST_CONVERT_COMPONENTS);
      return Send(client, command, output);

    case MarinaNumberRowAction::MARINA_NR_WORD_REGISTER:
      command.set_type(SessionCommand::LAUNCH_WORD_REGISTER_DIALOG);
      return Send(client, command, output);

    default:
      return MarinaShortcutResult::kNotShortcut;
  }
}

}  // namespace fcitx
