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

// Session class of Mozc server.

#include "session/session.h"

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/container/flat_hash_set.h"
#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/strings/str_replace.h"
#include "absl/strings/string_view.h"
#include "absl/time/time.h"
#include "base/clock.h"
#include "base/file_util.h"
#include "base/font_coverage.h"
#include "base/japanese_util.h"
#include "base/port.h"
#include "base/strings/unicode.h"
#include "base/system_util.h"
#include "base/util.h"
#include "config/config_handler.h"
#include "composer/composer.h"
#include "composer/key_event_util.h"
#include "composer/table.h"
#include "composer_ids/char_info.h"
#include "composer_ids/component_candidates.h"
#include "composer_ids/ids_table.h"
#include "engine/engine_converter.h"
#include "engine/engine_converter_interface.h"
#include "engine/engine_interface.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "session/ime_context.h"
#include "session/key_event_transformer.h"
#include "session/keymap.h"
#include "session/odoriji_palette.h"
#include "transliteration/transliteration.h"

#ifdef __APPLE__
#include <TargetConditionals.h>  // for TARGET_OS_IPHONE
#endif                           // __APPLE__

namespace mozc {
namespace session {
namespace {

using ::mozc::engine::ConversionPreferences;
using ::mozc::engine::EngineConverter;
using ::mozc::engine::EngineConverterInterface;

engine::EngineConverter* GetEngineConverter(
    engine::EngineConverterInterface* converter) {
  return dynamic_cast<engine::EngineConverter*>(converter);
}

void ManyoshuCandidateNext(engine::EngineConverterInterface* converter,
                           const composer::Composer& composer) {
  if (EngineConverter* ec = GetEngineConverter(converter)) {
    ec->CandidateNextSkipManyoshuDuplicates(composer);
  } else {
    converter->CandidateNext(composer);
  }
}

void ManyoshuCandidatePrev(engine::EngineConverterInterface* converter) {
  if (EngineConverter* ec = GetEngineConverter(converter)) {
    ec->CandidatePrevSkipManyoshuDuplicates();
  } else {
    converter->CandidatePrev();
  }
}

void ManyoshuCandidateNextPage(engine::EngineConverterInterface* converter,
                               const composer::Composer& composer) {
  if (EngineConverter* ec = GetEngineConverter(converter)) {
    ec->CandidateNextPageSkipManyoshuDuplicates(composer);
  } else {
    converter->CandidateNextPage();
  }
}

void ManyoshuCandidatePrevPage(engine::EngineConverterInterface* converter,
                               const composer::Composer& composer) {
  if (EngineConverter* ec = GetEngineConverter(converter)) {
    ec->CandidatePrevPageSkipManyoshuDuplicates(composer);
  } else {
    converter->CandidatePrevPage();
  }
}

void ManyoshuSkipDuplicateFocusIfNeeded(
    engine::EngineConverterInterface* converter,
    const composer::Composer& composer) {
  if (EngineConverter* ec = GetEngineConverter(converter)) {
    ec->SkipManyoshuDuplicateFocusForward(composer);
  }
}

// Maximum size of multiple undo stack.
const size_t kMultipleUndoMaxSize = 10;

std::string LeftShiftDirectLockPath() {
  return FileUtil::JoinPath(SystemUtil::GetUserProfileDirectory(),
                            "left_shift_direct_lock.txt");
}

bool LoadLeftShiftDirectLock() {
  const absl::StatusOr<std::string> contents =
      FileUtil::GetContents(LeftShiftDirectLockPath());
  if (!contents.ok()) {
    return false;
  }
  return *contents == "1";
}

void PersistLeftShiftDirectLock(bool locked) {
  FileUtil::SetContents(LeftShiftDirectLockPath(), locked ? "1" : "0")
      .IgnoreError();
}

// Set input mode if the current input mode is not the given mode.
void SwitchInputMode(const transliteration::TransliterationType mode,
                     composer::Composer* composer) {
  if (composer->GetInputMode() != mode) {
    composer->SetInputMode(mode);
  }
  composer->SetNewInput();
}

// Set input mode to the |composer| if the input mode of |composer| is not
// the given |mode|.
void ApplyCompositionMode(const commands::CompositionMode mode,
                          composer::Composer* composer) {
  switch (mode) {
    case commands::HIRAGANA:
      SwitchInputMode(transliteration::HIRAGANA, composer);
      composer->SetOutputMode(transliteration::HIRAGANA);
      break;
    case commands::FULL_KATAKANA:
      SwitchInputMode(transliteration::FULL_KATAKANA, composer);
      composer->SetOutputMode(transliteration::FULL_KATAKANA);
      break;
    case commands::HALF_KATAKANA:
      SwitchInputMode(transliteration::HALF_KATAKANA, composer);
      composer->SetOutputMode(transliteration::HALF_KATAKANA);
      break;
    case commands::FULL_ASCII:
      SwitchInputMode(transliteration::FULL_ASCII, composer);
      break;
    case commands::HALF_ASCII:
      SwitchInputMode(transliteration::HALF_ASCII, composer);
      break;
    case commands::MANYOSHU:
      // Same as HIRAGANA for composer; session uses manyoshu_mode_ for display.
      SwitchInputMode(transliteration::HIRAGANA, composer);
      composer->SetOutputMode(transliteration::HIRAGANA);
      break;
    default:
      LOG(DFATAL) << "ime on with invalid mode";
  }
}

// Manyōshū mode types in hiragana but displays preedit/candidates/results as
// katakana.  Output() applied this after PopOutput; composition typing uses
// OutputComposition and must apply the same conversion.
void ApplyManyoshuDisplayConversion(commands::Output* output) {
  if (output == nullptr) {
    return;
  }
  // Show preedit as katakana (composer produced hiragana).
  if (output->has_preedit()) {
    commands::Preedit* preedit = output->mutable_preedit();
    for (int i = 0; i < preedit->segment_size(); ++i) {
      std::string* value = preedit->mutable_segment(i)->mutable_value();
      *value = japanese_util::HiraganaToKatakana(*value);
    }
  }
  // Committed result: convert hiragana to katakana so final text matches display.
  if (output->has_result()) {
    commands::Result* result = output->mutable_result();
    result->set_value(japanese_util::HiraganaToKatakana(result->value()));
  }
  // Convert candidate values to katakana and deduplicate by that value
  // (keep first occurrence; このもの and コノモノ collapse to one コノモノ).
  if (output->has_candidate_window()) {
    commands::CandidateWindow* cw = output->mutable_candidate_window();
    absl::flat_hash_set<std::string> seen;
    absl::flat_hash_map<uint32_t, uint32_t> page_index_to_canonical;
    std::vector<commands::CandidateWindow::Candidate> kept;
    for (int i = 0; i < cw->candidate_size(); ++i) {
      const commands::CandidateWindow::Candidate& src = cw->candidate(i);
      const std::string value_katakana =
          japanese_util::HiraganaToKatakana(src.value());
      const uint32_t src_index = src.index();
      if (seen.insert(value_katakana).second) {
        commands::CandidateWindow::Candidate c = src;
        c.set_value(value_katakana);
        page_index_to_canonical[src_index] = src_index;
        kept.push_back(std::move(c));
      } else {
        for (const auto& k : kept) {
          if (k.value() == value_katakana) {
            page_index_to_canonical[src_index] = k.index();
            break;
          }
        }
      }
    }
    if (cw->has_focused_index()) {
      uint32_t new_focused = cw->focused_index();
      if (const auto it = page_index_to_canonical.find(cw->focused_index());
          it != page_index_to_canonical.end()) {
        new_focused = it->second;
      }
      cw->set_focused_index(new_focused);
    }
    constexpr absl::string_view kShortcutDigits = "123456789";
    for (size_t j = 0; j < kept.size() && j < kShortcutDigits.size(); ++j) {
      kept[j].mutable_annotation()->set_shortcut(
          std::string(1, kShortcutDigits[j]));
    }
    cw->clear_candidate();
    for (auto& c : kept) {
      *cw->add_candidate() = std::move(c);
    }
    // Preserve cw->size(); page dedupe must not shrink the global count.
  }
}

// Return true if the specified key event consists of any modifier key only.
bool IsPureModifierKeyEvent(const commands::KeyEvent& key) {
  if (key.has_key_code()) {
    return false;
  }
  if (key.has_special_key()) {
    return false;
  }
  if (key.modifier_keys_size() == 0) {
    return false;
  }
  return true;
}

bool IsPureSpaceKey(const commands::KeyEvent& key) {
  if (key.has_key_code()) {
    return false;
  }
  if (key.modifier_keys_size() > 0) {
    return false;
  }
  if (!key.has_special_key()) {
    return false;
  }
  if (key.special_key() != commands::KeyEvent::SPACE) {
    return false;
  }
  return true;
}

// Set session state to the given state and also update related status.
void SetSessionState(const ImeContext::State state, ImeContext* context) {
  const ImeContext::State prev_state = context->state();
  context->set_state(state);
  switch (state) {
    case ImeContext::DIRECT:
    case ImeContext::PRECOMPOSITION:
      context->mutable_composer()->Reset();
      break;
    case ImeContext::CONVERSION:
      context->mutable_composer()->ResetInputMode();
      break;
    case ImeContext::COMPOSITION:
      if (prev_state == ImeContext::PRECOMPOSITION) {
        // Notify the start of composition to the converter so that internal
        // state can be refreshed by the client context (especially by
        // preceding text).
        context->mutable_converter()->OnStartComposition(
            context->client_context());
      }
      break;
    default:
      // Do nothing.
      break;
  }
}

void SetStateToPredompositionAndCancel(ImeContext* context) {
  SetSessionState(ImeContext::PRECOMPOSITION, context);
  // mutable_converter's internal state should be updated by calling Cancel().
  // Internal state contains:
  // - candidate list
  // - result text to commit
  if (!context->mutable_converter()->CheckState(
          EngineConverterInterface::COMPOSITION)) {
    context->mutable_converter()->Cancel();
  }
}

commands::CompositionMode ToCompositionMode(
    mozc::transliteration::TransliterationType type) {
  commands::CompositionMode mode = commands::HIRAGANA;
  switch (type) {
    case transliteration::HIRAGANA:
      mode = commands::HIRAGANA;
      break;
    case transliteration::FULL_KATAKANA:
      mode = commands::FULL_KATAKANA;
      break;
    case transliteration::HALF_KATAKANA:
      mode = commands::HALF_KATAKANA;
      break;
    case transliteration::FULL_ASCII:
      mode = commands::FULL_ASCII;
      break;
    case transliteration::HALF_ASCII:
      mode = commands::HALF_ASCII;
      break;
    default:
      LOG(ERROR) << "Unknown input mode: " << type;
      // use HIRAGANA as a default.
  }
  return mode;
}

ImeContext::State GetEffectiveStateForTestSendKey(const commands::KeyEvent& key,
                                                  ImeContext::State state) {
  if (!key.has_activated()) {
    return state;
  }
  if (state == ImeContext::DIRECT && key.activated()) {
    // Indirect IME On found.
    return ImeContext::PRECOMPOSITION;
  }
  if (state != ImeContext::DIRECT && !key.activated()) {
    // Indirect IME Off found.
    return ImeContext::DIRECT;
  }
  return state;
}

}  // namespace

Session::Session(const EngineInterface& engine)
    : context_(CreateContext(engine)),
      left_shift_mode_lock_(LoadLeftShiftDirectLock()) {}

std::unique_ptr<ImeContext> Session::CreateContext(
    const EngineInterface& engine) const {
  auto context = std::make_unique<ImeContext>(engine.CreateEngineConverter());
  context->set_create_time(Clock::GetAbslTime());

  // marinaMoji: start in Hiragana (precomposition) on all platforms,
  // matching Linux IbusConfig::IsActiveOnLaunch() and Mac's default.
  // Stock Mozc used DIRECT on Windows; the TIP also forces IME-on at
  // Activate (tip_text_service.cc) so TSF open/close stays consistent.
  context->set_state(ImeContext::PRECOMPOSITION);

  // TODO(team): Remove #if based behavior change for cascading window.
  // Tests for session layer (session_handler_scenario_test, etc) can be
  // unstable.
  if constexpr (port::IsIos() || port::IsLinuxBase() || port::IsWasm()) {
    context->mutable_converter()->set_use_cascading_window(false);
  }

  return context;
}

void Session::PushUndoContext() {
  // Copy the current context and push it to the undo stack.
  undo_contexts_.emplace_back(std::make_unique<ImeContext>(*context_));
  // If the stack size exceeds the limitation, purge the oldest entries.
  while (undo_contexts_.size() > kMultipleUndoMaxSize) {
    undo_contexts_.pop_front();
  }
  DCHECK_LE(undo_contexts_.size(), kMultipleUndoMaxSize);
}

void Session::PopUndoContext() {
  if (!HasUndoContext()) {
    return;
  }
  context_ = std::move(undo_contexts_.back());
  undo_contexts_.pop_back();
}

void Session::ClearUndoContext() { undo_contexts_.clear(); }

bool Session::HasUndoContext() const { return !undo_contexts_.empty(); }

void Session::MaybeSetUndoStatus(commands::Command* command) const {
  if (HasUndoContext()) {
    command->mutable_output()->mutable_status()->set_undo_available(true);
  }
}

void Session::EnsureIMEIsOn() {
  if (context_->state() == ImeContext::DIRECT) {
    SetSessionState(ImeContext::PRECOMPOSITION, context_.get());
  }
}

bool Session::SendCommand(commands::Command* command) {
  UpdateTime();
  UpdatePreferences(command);
  if (!command->input().has_command()) {
    return false;
  }
  TransformInput(command->mutable_input());

  const commands::SessionCommand& session_command = command->input().command();
  bool result = false;
  if (session_command.type() ==
      commands::SessionCommand::SWITCH_COMPOSITION_MODE) {
    if (!session_command.has_composition_mode()) {
      return false;
    }
    switch (session_command.composition_mode()) {
      case commands::DIRECT:
        // TODO(komatsu): Implement here.
        break;
      case commands::HIRAGANA:
        result = CompositionModeHiragana(command);
        break;
      case commands::FULL_KATAKANA:
        result = CompositionModeFullKatakana(command);
        break;
      case commands::HALF_ASCII:
        result = CompositionModeHalfASCII(command);
        break;
      case commands::FULL_ASCII:
        result = CompositionModeFullASCII(command);
        break;
      case commands::HALF_KATAKANA:
        result = CompositionModeHalfKatakana(command);
        break;
      case commands::MANYOSHU:
        result = CompositionModeManyoshu(command);
        break;
      default:
        LOG(ERROR) << "Unknown mode: " << session_command.composition_mode();
        break;
    }
    MaybeSetUndoStatus(command);
    return result;
  }

  DCHECK_EQ(false, result);
  switch (command->input().command().type()) {
    case commands::SessionCommand::NONE:
      result = DoNothing(command);
      break;
    case commands::SessionCommand::REVERT:
      result = Revert(command);
      break;
    case commands::SessionCommand::SUBMIT:
      result = Commit(command);
      break;
    case commands::SessionCommand::SELECT_CANDIDATE:
      result = SelectCandidate(command);
      break;
    case commands::SessionCommand::SUBMIT_CANDIDATE:
      result = CommitCandidate(command);
      break;
    case commands::SessionCommand::HIGHLIGHT_CANDIDATE:
      result = HighlightCandidate(command);
      break;
    case commands::SessionCommand::GET_STATUS:
      result = GetStatus(command);
      break;
    case commands::SessionCommand::CONVERT_REVERSE:
      result = ConvertReverse(command);
      break;
    case commands::SessionCommand::CONVERT_RELATED:
      result = ConvertRelated(command);
      break;
    case commands::SessionCommand::CONVERT_COMPONENTS:
      result = ConvertComponents(command);
      break;
    case commands::SessionCommand::REQUEST_CONVERT_RELATED:
      result = RequestConvertRelated(command);
      break;
    case commands::SessionCommand::REQUEST_CONVERT_COMPONENTS:
      result = RequestConvertComponents(command);
      break;
    case commands::SessionCommand::UNDO:
      result = Undo(command);
      break;
    case commands::SessionCommand::RESET_CONTEXT:
      result = ResetContext(command);
      break;
    case commands::SessionCommand::MOVE_CURSOR:
      result = MoveCursorTo(command);
      break;
    case commands::SessionCommand::SWITCH_INPUT_FIELD_TYPE:
      result = SwitchInputFieldType(command);
      break;
    case commands::SessionCommand::UNDO_OR_REWIND:
      result = UndoOrRewind(command);
      break;
    case commands::SessionCommand::COMMIT_RAW_TEXT:
      result = CommitRawText(command);
      break;
    case commands::SessionCommand::CONVERT_PREV_PAGE:
      result = ConvertPrevPage(command);
      break;
    case commands::SessionCommand::CONVERT_NEXT_PAGE:
      result = ConvertNextPage(command);
      break;
    case commands::SessionCommand::TURN_ON_IME:
      result = MakeSureIMEOn(command);
      break;
    case commands::SessionCommand::TURN_OFF_IME:
      result = MakeSureIMEOff(command);
      break;
    case commands::SessionCommand::DELETE_CANDIDATE_FROM_HISTORY:
      result = DeleteCandidateFromHistory(command);
      break;
    case commands::SessionCommand::STOP_KEY_TOGGLING:
      result = StopKeyToggling(command);
      break;
    case commands::SessionCommand::UPDATE_COMPOSITION:
      result = UpdateComposition(command);
      break;
    case commands::SessionCommand::REQUEST_NWP: {
      ConversionPreferences conversion_preferences =
          context_->converter().conversion_preferences();
      conversion_preferences.request_suggestion =
          command->input().request_suggestion();
      // Resets converter's state (e.g. previous segments).
      // NWP will be generated from surrounding text given by the client.
      context_->mutable_converter()->Reset();
      result = context_->mutable_converter()->Suggest(
          context_->composer(), command->input().context(),
          conversion_preferences);
      if (result) {
        Output(command);
      }
      break;
    }
    case commands::SessionCommand::TOGGLE_TRADITIONAL_KANJI:
      result = ToggleTraditionalKanji(command);
      break;
    case commands::SessionCommand::TOGGLE_LIVE_CONVERSION:
      result = ToggleLiveConversion(command);
      break;
    case commands::SessionCommand::TOGGLE_PRIVACY_MODE:
      result = TogglePrivacyMode(command);
      break;
    case commands::SessionCommand::SHOW_ODORIJI_PALETTE:
      result = ShowOdorijiPalette(command);
      break;
    case commands::SessionCommand::TOGGLE_FULL_HALF_WIDTH:
      result = ToggleFullHalfWidth(command);
      break;
    case commands::SessionCommand::INSERT_ODORIJI_DEFAULT:
      result = InsertOdorijiDefault(command);
      break;
    case commands::SessionCommand::LAUNCH_WORD_REGISTER_DIALOG:
      result = LaunchWordRegisterDialog(command);
      break;
    case commands::SessionCommand::LAUNCH_CONFIG_DIALOG:
      result = LaunchConfigDialog(command);
      break;
    case commands::SessionCommand::LAUNCH_DICTIONARY_TOOL:
      result = LaunchDictionaryTool(command);
      break;
    case commands::SessionCommand::INSERT_MACRON_VOWEL: {
      const absl::string_view text = command->input().command().text();
      if (text.size() == 1) {
        command->mutable_input()->mutable_key()->set_key_code(
            static_cast<uint32_t>(text[0]));
      }
      result = InsertMacronVowel(command);
      break;
    }
    case commands::SessionCommand::INSERT_SYMBOL_TEXT:
      result = InsertSymbolText(command);
      break;
    default:
      LOG(WARNING) << "Unknown command" << command->ShortDebugString();
      result = DoNothing(command);
      break;
  }
  MaybeSetUndoStatus(command);
  return result;
}

namespace {
// Right Shift alone (modifier-only with RIGHT_SHIFT, no Ctrl): toggle
// Hiragana/Manyoshu. Detected here so it works regardless of keymap lookup or
// client encoding. Ctrl is excluded so Ctrl+Alt+Right Shift can be used for
// IsCtrlAltRightShiftAlone (mode lock) below without also firing this toggle.
bool IsRightShiftAlone(const commands::KeyEvent& key) {
  if (key.has_key_code() || key.has_special_key()) {
    return false;
  }
  bool has_right_shift = false;
  bool has_ctrl = false;
  for (int i = 0; i < key.modifier_keys_size(); ++i) {
    const commands::KeyEvent::ModifierKey mod = key.modifier_keys(i);
    if (mod == commands::KeyEvent::RIGHT_SHIFT) {
      has_right_shift = true;
    }
    if (mod == commands::KeyEvent::CTRL || mod == commands::KeyEvent::LEFT_CTRL ||
        mod == commands::KeyEvent::RIGHT_CTRL) {
      has_ctrl = true;
    }
  }
  return has_right_shift && !has_ctrl;
}

// Left Shift alone (modifier-only with LEFT_SHIFT): toggle Japanese/direct input.
bool IsLeftShiftAlone(const commands::KeyEvent& key) {
  if (key.has_key_code() || key.has_special_key()) {
    return false;
  }
  bool has_left_shift = false;
  bool has_ctrl = false;
  for (int i = 0; i < key.modifier_keys_size(); ++i) {
    const commands::KeyEvent::ModifierKey mod = key.modifier_keys(i);
    if (mod == commands::KeyEvent::LEFT_SHIFT) {
      has_left_shift = true;
    }
    if (mod == commands::KeyEvent::CTRL || mod == commands::KeyEvent::LEFT_CTRL ||
        mod == commands::KeyEvent::RIGHT_CTRL) {
      has_ctrl = true;
    }
  }
  return has_left_shift && !has_ctrl;
}

// Ctrl+Left Shift alone: toggle mode lock for Left Shift direct toggle.
bool IsLeftShiftDirectEligibleMode(const commands::CompositionMode mode) {
  return mode == commands::HIRAGANA || mode == commands::FULL_KATAKANA ||
         mode == commands::MANYOSHU || mode == commands::DIRECT;
}

commands::CompositionMode VisibleCompositionModeForLeftShift(
    const commands::Command& command, const ImeContext& context,
    bool manyoshu_mode) {
  if (context.state() == ImeContext::DIRECT) {
    return commands::DIRECT;
  }
  if (command.input().has_key() && command.input().key().has_mode() &&
      command.input().key().mode() != commands::DIRECT) {
    return command.input().key().mode();
  }
  if (manyoshu_mode) {
    return commands::MANYOSHU;
  }
  return ToCompositionMode(context.composer().GetInputMode());
}

// TEMPORARY escape hatch (RC): bare F12 toggles the Left Shift mode lock in
// any state, with no eligibility checks, so a stuck lock can always be cleared
// (or set) from the keyboard. Remove once the stuck-lock root cause is
// confirmed fixed. On Mac laptops it needs fn unless "Use F1, F2, etc. keys as
// standard function keys" is on.
bool IsBareF12(const commands::KeyEvent& key) {
  return key.has_special_key() && key.special_key() == commands::KeyEvent::F12 &&
         key.modifier_keys_size() == 0;
}

// Ctrl+Alt+Right Shift alone: toggle mode lock for the Left Shift direct
// toggle. Windows reserves plain Ctrl+Shift (either side) system-wide for the
// "Switch Input Language" hotkey, intercepted by the shell before any
// keystroke reaches this text service; on at least some systems Ctrl+Right
// Shift alone is also bound to a keyboard-layout-switch hotkey. Three
// modifiers together are not a default OS or Mozc keymap binding.
bool IsCtrlAltRightShiftAlone(const commands::KeyEvent& key) {
  if (key.has_key_code() || key.has_special_key()) {
    return false;
  }
  bool has_right_shift = false;
  bool has_ctrl = false;
  bool has_alt = false;
  for (int i = 0; i < key.modifier_keys_size(); ++i) {
    const commands::KeyEvent::ModifierKey mod = key.modifier_keys(i);
    if (mod == commands::KeyEvent::RIGHT_SHIFT) {
      has_right_shift = true;
    }
    if (mod == commands::KeyEvent::CTRL || mod == commands::KeyEvent::LEFT_CTRL ||
        mod == commands::KeyEvent::RIGHT_CTRL) {
      has_ctrl = true;
    }
    if (mod == commands::KeyEvent::ALT || mod == commands::KeyEvent::LEFT_ALT ||
        mod == commands::KeyEvent::RIGHT_ALT) {
      has_alt = true;
    }
  }
  return has_right_shift && has_ctrl && has_alt;
}
}  // namespace

bool Session::TestSendKey(commands::Command* command) {
  UpdateTime();
  UpdatePreferences(command);
  TransformInput(command->mutable_input());

  if (context_->state() == ImeContext::NONE) {
    // This must be an error.
    LOG(ERROR) << "Invalid state: NONE";
    return false;
  }

  const commands::KeyEvent& key = command->input().key();

  // While the odoriji palette is visible, report its keys as consumed so
  // that TSF on Windows delivers them to SendKey instead of echoing them
  // back to the application (which would commit the palette's preedit).
  if (odoriji_palette_visible_ && OdorijiPalette::WouldConsumeKey(key)) {
    return DoNothing(command);
  }

  // The shift-alone toggles are dispatched at the top of SendKey, bypassing
  // the keymap. Report them as consumed here as well: on Windows the TSF
  // client gates the real key event on this test phase
  // (KeyEventHandler::ImeProcessKey sets should_be_eaten from
  // output.consumed()), so an echo-back here means OnKeyUp — and therefore
  // SendKey's toggle — never runs. Whether the key-up is ultimately passed
  // through to the application is still decided by the Toggle* handlers in
  // SendKey.
  if (IsRightShiftAlone(key) || IsCtrlAltRightShiftAlone(key) ||
      IsLeftShiftAlone(key) || IsBareF12(key)) {
    return DoNothing(command);
  }

  // A macron dead key (AltGr+umlaut) was just consumed by SendKey; report the
  // following vowel key as consumed too so SendKey actually gets to run its
  // macron_dead_key_pending_ check (line ~869) instead of this key being
  // echoed straight through to the application.
  if (macron_dead_key_pending_ && key.has_key_code()) {
    switch (key.key_code()) {
      case 'a': case 'e': case 'i': case 'o': case 'u':
      case 'A': case 'E': case 'I': case 'O': case 'U':
        return DoNothing(command);
      default:
        break;
    }
  }

  // Likewise for the keys that cancel the pending macron: SendKey must see them
  // to clear the state and the on-screen placeholder.
  if (macron_dead_key_pending_ && key.has_special_key() &&
      (key.special_key() == commands::KeyEvent::ESCAPE ||
       key.special_key() == commands::KeyEvent::BACKSPACE)) {
    return DoNothing(command);
  }

  // To support indirect IME on/off by using KeyEvent::activated, use effective
  // state instead of directly using context_->state().
  const ImeContext::State state =
      GetEffectiveStateForTestSendKey(key, context_->state());

  const keymap::KeyMapManager* keymap = &context_->GetKeyMapManager();

  // Direct input
  if (state == ImeContext::DIRECT) {
    keymap::DirectInputState::Commands key_command;
    if (!keymap->GetCommandDirect(key, &key_command) ||
        key_command == keymap::DirectInputState::NONE) {
      return EchoBack(command);
    }
    return DoNothing(command);
  }

  // Precomposition
  if (state == ImeContext::PRECOMPOSITION) {
    keymap::PrecompositionState::Commands key_command;
    const bool is_suggestion =
        context_->converter().CheckState(EngineConverterInterface::SUGGESTION);
    const bool result =
        is_suggestion ? keymap->GetCommandZeroQuerySuggestion(key, &key_command)
                      : keymap->GetCommandPrecomposition(key, &key_command);
    if (!result || key_command == keymap::PrecompositionState::NONE) {
      // Clear undo context just in case. b/5529702.
      // Note that the undo context will not be cleared in
      // EchoBackAndClearUndoContext if the key event consists of modifier keys
      // only.
      return EchoBackAndClearUndoContext(command);
    }
    // If the input_style is DIRECT_INPUT, KeyEvent is not consumed
    // and done echo back.  It works only when key_string is equal to
    // key_code.  We should fix this limitation when the as_is flag is
    // used for rather than numpad characters.
    if (key_command == keymap::PrecompositionState::INSERT_CHARACTER &&
        key.input_style() == commands::KeyEvent::DIRECT_INPUT) {
      return EchoBack(command);
    }

    // TODO(komatsu): This is a hack to work around the problem with
    // the inconsistency between TestSendKey and SendKey.
    switch (key_command) {
      case keymap::PrecompositionState::INSERT_SPACE:
        if (!IsFullWidthInsertSpace(command->input()) && IsPureSpaceKey(key)) {
          return EchoBackAndClearUndoContext(command);
        }
        return DoNothing(command);
      case keymap::PrecompositionState::INSERT_ALTERNATE_SPACE:
        if (IsFullWidthInsertSpace(command->input()) && IsPureSpaceKey(key)) {
          return EchoBackAndClearUndoContext(command);
        }
        return DoNothing(command);
      case keymap::PrecompositionState::INSERT_HALF_SPACE:
        if (IsPureSpaceKey(key)) {
          return EchoBackAndClearUndoContext(command);
        }
        return DoNothing(command);
      case keymap::PrecompositionState::INSERT_FULL_SPACE:
        return DoNothing(command);
      default:
        // Do nothing.
        break;
    }

    if (key_command == keymap::PrecompositionState::REVERT) {
      return Revert(command);
    }

    // If undo context is empty, echoes back the key event so that it can be
    // handled by the application. b/5553298
    if (key_command == keymap::PrecompositionState::UNDO && !HasUndoContext()) {
      return EchoBack(command);
    }

    return DoNothing(command);
  }

  // Do nothing.
  return DoNothing(command);
}

bool Session::SendKey(commands::Command* command) {
  UpdateTime();
  UpdatePreferences(command);
  TransformInput(command->mutable_input());
  // To support indirect IME on/off by using KeyEvent::activated, use effective
  // state instead of directly using context_->state().
  HandleIndirectImeOnOff(command);

  std::string odoriji_commit_result;
  if (odoriji_palette_visible_ &&
      OdorijiPalette::HandleKey(command->input().key(), command,
                                &odoriji_palette_visible_,
                                &odoriji_focused_index_,
                                &odoriji_default_index_,
                                &odoriji_commit_result)) {
    Output(command);
    if (!odoriji_commit_result.empty()) {
      commands::Result* result = command->mutable_output()->mutable_result();
      result->set_type(commands::Result::STRING);
      result->set_value(odoriji_commit_result);
    }
    command->mutable_output()->set_consumed(true);
    return true;
  }

  // Right Shift alone: toggle Hiragana / Manyōshū (project katakana). Handle at
  // top level so it works in all states and regardless of keymap/client encoding.
  // Skip while the odoriji palette is open: the Shift release of Ctrl+Shift+2
  // would otherwise be a Left/Right Shift tap and close the palette.
  if (!odoriji_palette_visible_ &&
      IsRightShiftAlone(command->input().key())) {
    // In Direct input / ASCII the Hiragana-Manyōshū toggle is meaningless, so
    // the tap is repurposed as the macron dead key instead.
    if (IsMacronEligibleContext()) {
      return ArmMacronDeadKey(command);
    }
    return ToggleManyoshuHiragana(command);
  }

  if (!odoriji_palette_visible_ &&
      IsCtrlAltRightShiftAlone(command->input().key())) {
    return ToggleLeftShiftModeLock(command);
  }
  if (!odoriji_palette_visible_ && IsBareF12(command->input().key())) {
    return ToggleLeftShiftModeLockAnyState(command);
  }
  if (!odoriji_palette_visible_ &&
      IsLeftShiftAlone(command->input().key())) {
    return HandleLeftShiftTap(command);
  }

  // Macron dead key (AltGr+umlaut, or Right Shift tap): next key a/e/i/o/u → ā ē ī ō ū
  if (macron_dead_key_pending_) {
    // Escape/Backspace back out of the pending state without inserting.
    // Backspace clears the placeholder only; it never deletes the previously
    // committed character.
    if (command->input().has_key() &&
        command->input().key().has_special_key() &&
        (command->input().key().special_key() == commands::KeyEvent::ESCAPE ||
         command->input().key().special_key() ==
             commands::KeyEvent::BACKSPACE)) {
      return CancelMacronDeadKey(command);
    }
    macron_dead_key_pending_ = false;
    if (command->input().has_key() && command->input().key().has_key_code()) {
      const uint32_t code = command->input().key().key_code();
      switch (code) {
        case 'a': case 'e': case 'i': case 'o': case 'u':
        case 'A': case 'E': case 'I': case 'O': case 'U':
          return InsertMacronVowel(command);
        default:
          break;
      }
    }
  }

  bool result = false;
  switch (context_->state()) {
    case ImeContext::DIRECT:
      result = SendKeyDirectInputState(command);
      break;

    case ImeContext::PRECOMPOSITION:
      result = SendKeyPrecompositionState(command);
      break;

    case ImeContext::COMPOSITION:
      result = SendKeyCompositionState(command);
      break;

    case ImeContext::CONVERSION:
      result = SendKeyConversionState(command);
      break;

    case ImeContext::NONE:
      result = false;
      break;
  }

  MaybeSetUndoStatus(command);
  return result;
}

bool Session::UpdateCompositionInternal(commands::Command* command) {
  command->mutable_output()->set_consumed(true);

  context_->mutable_composer()->Reset();
  // Use the top entry for now.
  context_->mutable_composer()->SetCompositionsForHandwriting(
      command->input().command().composition_events());
  ClearUndoContext();
  SetSessionState(ImeContext::COMPOSITION, context_.get());

  if (Suggest(command->input())) {
    Output(command);
    return true;
  }

  OutputComposition(command);
  return true;
}

bool Session::UpdateComposition(commands::Command* command) {
  bool result = false;
  switch (context_->state()) {
    case ImeContext::DIRECT:
      result = EchoBackAndClearUndoContext(command);
      break;

    case ImeContext::PRECOMPOSITION:
      [[fallthrough]];
    case ImeContext::COMPOSITION:
      result = UpdateCompositionInternal(command);
      break;

    case ImeContext::CONVERSION:
      result = false;
      break;

    case ImeContext::NONE:
      result = false;
      break;
  }
  return result;
}

bool Session::SendKeyDirectInputState(commands::Command* command) {
  keymap::DirectInputState::Commands key_command;
  const keymap::KeyMapManager* keymap = &context_->GetKeyMapManager();
  if (!keymap->GetCommandDirect(command->input().key(), &key_command)) {
    // marinaMoji: the Windows client sends printable direct-mode keys here
    // when a fixed romaji keyboard layout is selected, with the character
    // already resolved against that layout (including dead-key composition).
    // Commit the resolved text as-is. Keymap commands above and the macron
    // dead key (handled before state dispatch in SendKey) take priority.
    const commands::KeyEvent& key = command->input().key();
    if (key.marina_direct_insert()) {
      std::string text;
      if (key.has_key_string()) {
        text = key.key_string();
      } else if (key.has_key_code()) {
        text = Util::CodepointToUtf8(key.key_code());
      }
      if (!text.empty()) {
        CommitStringDirectly(text, text, command);
        return true;
      }
    }
    return EchoBackAndClearUndoContext(command);
  }

  switch (key_command) {
    case keymap::DirectInputState::IME_ON:
      return IMEOn(command);
    case keymap::DirectInputState::COMPOSITION_MODE_HIRAGANA:
      return CompositionModeHiragana(command);
    case keymap::DirectInputState::COMPOSITION_MODE_FULL_KATAKANA:
      return CompositionModeFullKatakana(command);
    case keymap::DirectInputState::COMPOSITION_MODE_HALF_KATAKANA:
      return CompositionModeHalfKatakana(command);
    case keymap::DirectInputState::COMPOSITION_MODE_FULL_ALPHANUMERIC:
      return CompositionModeFullASCII(command);
    case keymap::DirectInputState::COMPOSITION_MODE_HALF_ALPHANUMERIC:
      return CompositionModeHalfASCII(command);
    case keymap::DirectInputState::NONE:
      return EchoBackAndClearUndoContext(command);
    case keymap::DirectInputState::RECONVERT:
      return RequestConvertReverse(command);
    case keymap::DirectInputState::CONVERT_RELATED:
      return RequestConvertRelated(command);
    case keymap::DirectInputState::CONVERT_COMPONENTS:
      return RequestConvertComponents(command);
    case keymap::DirectInputState::LAUNCH_WORD_REGISTER_DIALOG:
      return LaunchWordRegisterDialog(command);
    case keymap::DirectInputState::INSERT_MACRON_VOWEL:
      return InsertMacronVowel(command);
    case keymap::DirectInputState::SET_MACRON_DEAD_KEY:
      macron_dead_key_pending_ = true;
      command->mutable_output()->set_consumed(true);
      return true;
  }
  return false;
}

bool Session::SendKeyPrecompositionState(commands::Command* command) {
  keymap::PrecompositionState::Commands key_command;
  const keymap::KeyMapManager* keymap = &context_->GetKeyMapManager();
  const bool result =
      context_->converter().CheckState(EngineConverterInterface::SUGGESTION)
          ? keymap->GetCommandZeroQuerySuggestion(command->input().key(),
                                                  &key_command)
          : keymap->GetCommandPrecomposition(command->input().key(),
                                             &key_command);

  if (!result) {
    return EchoBackAndClearUndoContext(command);
  }

  // Update the client context (if any) for later use. Note that the client
  // context is updated only here. In other words, we will stop updating the
  // client context once a conversion starts (mainly for performance reasons).
  if (command->has_input() && command->input().has_context()) {
    *context_->mutable_client_context() = command->input().context();
  } else {
    context_->mutable_client_context()->Clear();
  }

  switch (key_command) {
    case keymap::PrecompositionState::INSERT_CHARACTER:
      return InsertCharacter(command);
    case keymap::PrecompositionState::INSERT_SPACE:
      return InsertSpace(command);
    case keymap::PrecompositionState::INSERT_ALTERNATE_SPACE:
      return InsertSpaceToggled(command);
    case keymap::PrecompositionState::INSERT_HALF_SPACE:
      return InsertSpaceHalfWidth(command);
    case keymap::PrecompositionState::INSERT_FULL_SPACE:
      return InsertSpaceFullWidth(command);
    case keymap::PrecompositionState::TOGGLE_ALPHANUMERIC_MODE:
      return ToggleAlphanumericMode(command);
    case keymap::PrecompositionState::TOGGLE_HIRAGANA_DIRECT:
      return ToggleHiraganaDirect(command);
    case keymap::PrecompositionState::TOGGLE_TRADITIONAL_KANJI:
      return ToggleTraditionalKanji(command);
    case keymap::PrecompositionState::TOGGLE_LIVE_CONVERSION:
      return ToggleLiveConversion(command);
    case keymap::PrecompositionState::SHOW_ODORIJI_PALETTE:
      return ShowOdorijiPalette(command);
    case keymap::PrecompositionState::INSERT_ODORIJI_DEFAULT:
      return InsertOdorijiDefault(command);
    case keymap::PrecompositionState::TOGGLE_FULL_HALF_WIDTH:
      return ToggleFullHalfWidth(command);
    case keymap::PrecompositionState::TOGGLE_MANYOSHU_HIRAGANA:
      return ToggleManyoshuHiragana(command);
    case keymap::PrecompositionState::INSERT_MACRON_VOWEL:
      return InsertMacronVowel(command);
    case keymap::PrecompositionState::SET_MACRON_DEAD_KEY:
      macron_dead_key_pending_ = true;
      command->mutable_output()->set_consumed(true);
      return true;
    case keymap::PrecompositionState::REVERT:
      return Revert(command);
    case keymap::PrecompositionState::UNDO:
      return RequestUndo(command);
    case keymap::PrecompositionState::IME_OFF:
      return IMEOff(command);
    case keymap::PrecompositionState::IME_ON:
      return DoNothing(command);

    case keymap::PrecompositionState::COMPOSITION_MODE_HIRAGANA:
      return CompositionModeHiragana(command);
    case keymap::PrecompositionState::COMPOSITION_MODE_FULL_KATAKANA:
      return CompositionModeFullKatakana(command);
    case keymap::PrecompositionState::COMPOSITION_MODE_HALF_KATAKANA:
      return CompositionModeHalfKatakana(command);
    case keymap::PrecompositionState::COMPOSITION_MODE_FULL_ALPHANUMERIC:
      return CompositionModeFullASCII(command);
    case keymap::PrecompositionState::COMPOSITION_MODE_HALF_ALPHANUMERIC:
      return CompositionModeHalfASCII(command);
    case keymap::PrecompositionState::COMPOSITION_MODE_SWITCH_KANA_TYPE:
      return CompositionModeSwitchKanaType(command);

    case keymap::PrecompositionState::LAUNCH_CONFIG_DIALOG:
      return LaunchConfigDialog(command);
    case keymap::PrecompositionState::LAUNCH_DICTIONARY_TOOL:
      return LaunchDictionaryTool(command);
    case keymap::PrecompositionState::LAUNCH_WORD_REGISTER_DIALOG:
      return LaunchWordRegisterDialog(command);

    // For zero query suggestion
    case keymap::PrecompositionState::CANCEL:
      // It is a little kind of abuse of the EditCancel command.  It
      // would be nice to make a new command when EditCancel is
      // extended or the requirement of this command is added.
      return EditCancel(command);
    case keymap::PrecompositionState::CANCEL_AND_IME_OFF:
      // The same to keymap::PrecompositionState::CANCEL.
      return EditCancelAndIMEOff(command);
    // For zero query suggestion
    case keymap::PrecompositionState::COMMIT_FIRST_SUGGESTION:
      return CommitFirstSuggestion(command);
    // For zero query suggestion
    case keymap::PrecompositionState::PREDICT_AND_CONVERT:
      return PredictAndConvert(command);

    case keymap::PrecompositionState::NONE:
      return EchoBackAndClearUndoContext(command);
    case keymap::PrecompositionState::RECONVERT:
      return RequestConvertReverse(command);
    case keymap::PrecompositionState::CONVERT_RELATED:
      return RequestConvertRelated(command);
    case keymap::PrecompositionState::CONVERT_COMPONENTS:
      return RequestConvertComponents(command);

    case keymap::PrecompositionState::IME_ACTION:
      return ImeAction(command);
  }
  return false;
}

bool Session::SendKeyCompositionState(commands::Command* command) {
  keymap::CompositionState::Commands key_command;
  const keymap::KeyMapManager* keymap = &context_->GetKeyMapManager();
  const bool result =
      context_->converter().CheckState(EngineConverterInterface::SUGGESTION)
          ? keymap->GetCommandSuggestion(command->input().key(), &key_command)
          : keymap->GetCommandComposition(command->input().key(), &key_command);

  if (!result) {
    return DoNothing(command);
  }

  switch (key_command) {
    case keymap::CompositionState::INSERT_CHARACTER:
      return InsertCharacter(command);

    case keymap::CompositionState::COMMIT:
      return Commit(command);

    case keymap::CompositionState::COMMIT_FIRST_SUGGESTION:
      return CommitFirstSuggestion(command);

    case keymap::CompositionState::CONVERT:
      return Convert(command);

    case keymap::CompositionState::CONVERT_WITHOUT_HISTORY:
      return ConvertWithoutHistory(command);

    case keymap::CompositionState::PREDICT_AND_CONVERT:
      return PredictAndConvert(command);

    case keymap::CompositionState::DEL:
      return Delete(command);

    case keymap::CompositionState::BACKSPACE:
      return Backspace(command);

    case keymap::CompositionState::INSERT_SPACE:
      return InsertSpace(command);

    case keymap::CompositionState::INSERT_ALTERNATE_SPACE:
      return InsertSpaceToggled(command);

    case keymap::CompositionState::INSERT_HALF_SPACE:
      return InsertSpaceHalfWidth(command);

    case keymap::CompositionState::INSERT_FULL_SPACE:
      return InsertSpaceFullWidth(command);

    case keymap::CompositionState::MOVE_CURSOR_LEFT:
      return MoveCursorLeft(command);

    case keymap::CompositionState::MOVE_CURSOR_RIGHT:
      return MoveCursorRight(command);

    case keymap::CompositionState::MOVE_CURSOR_TO_BEGINNING:
      return MoveCursorToBeginning(command);

    case keymap::CompositionState::MOVE_MOVE_CURSOR_TO_END:
      return MoveCursorToEnd(command);

    case keymap::CompositionState::CANCEL:
      return EditCancel(command);

    case keymap::CompositionState::CANCEL_AND_IME_OFF:
      return EditCancelAndIMEOff(command);

    case keymap::CompositionState::UNDO:
      return RequestUndo(command);

    case keymap::CompositionState::IME_OFF:
      return IMEOff(command);

    case keymap::CompositionState::IME_ON:
      return DoNothing(command);

    case keymap::CompositionState::CONVERT_TO_HIRAGANA:
      return ConvertToHiragana(command);

    case keymap::CompositionState::CONVERT_TO_FULL_KATAKANA:
      return ConvertToFullKatakana(command);

    case keymap::CompositionState::CONVERT_TO_HALF_KATAKANA:
      return ConvertToHalfKatakana(command);

    case keymap::CompositionState::CONVERT_TO_HALF_WIDTH:
      return ConvertToHalfWidth(command);

    case keymap::CompositionState::CONVERT_TO_FULL_ALPHANUMERIC:
      return ConvertToFullASCII(command);

    case keymap::CompositionState::CONVERT_TO_HALF_ALPHANUMERIC:
      return ConvertToHalfASCII(command);

    case keymap::CompositionState::SWITCH_KANA_TYPE:
      return SwitchKanaType(command);

    case keymap::CompositionState::DISPLAY_AS_HIRAGANA:
      return DisplayAsHiragana(command);

    case keymap::CompositionState::DISPLAY_AS_FULL_KATAKANA:
      return DisplayAsFullKatakana(command);

    case keymap::CompositionState::DISPLAY_AS_HALF_KATAKANA:
      return DisplayAsHalfKatakana(command);

    case keymap::CompositionState::TRANSLATE_HALF_WIDTH:
      return TranslateHalfWidth(command);

    case keymap::CompositionState::TRANSLATE_FULL_ASCII:
      return TranslateFullASCII(command);

    case keymap::CompositionState::TRANSLATE_HALF_ASCII:
      return TranslateHalfASCII(command);

    case keymap::CompositionState::TOGGLE_ALPHANUMERIC_MODE:
      return ToggleAlphanumericMode(command);
    case keymap::CompositionState::TOGGLE_HIRAGANA_DIRECT:
      return ToggleHiraganaDirect(command);
    case keymap::CompositionState::TOGGLE_TRADITIONAL_KANJI:
      return ToggleTraditionalKanji(command);
    case keymap::CompositionState::TOGGLE_LIVE_CONVERSION:
      return ToggleLiveConversion(command);
    case keymap::CompositionState::SHOW_ODORIJI_PALETTE:
      return ShowOdorijiPalette(command);
    case keymap::CompositionState::INSERT_ODORIJI_DEFAULT:
      return InsertOdorijiDefault(command);
    case keymap::CompositionState::TOGGLE_FULL_HALF_WIDTH:
      return ToggleFullHalfWidth(command);
    case keymap::CompositionState::TOGGLE_MANYOSHU_HIRAGANA:
      return ToggleManyoshuHiragana(command);
    case keymap::CompositionState::INSERT_MACRON_VOWEL:
      return InsertMacronVowel(command);
    case keymap::CompositionState::SET_MACRON_DEAD_KEY:
      macron_dead_key_pending_ = true;
      command->mutable_output()->set_consumed(true);
      return true;
    case keymap::CompositionState::LAUNCH_WORD_REGISTER_DIALOG:
      return LaunchWordRegisterDialog(command);
    case keymap::CompositionState::COMPOSITION_MODE_HIRAGANA:
      return CompositionModeHiragana(command);

    case keymap::CompositionState::COMPOSITION_MODE_FULL_KATAKANA:
      return CompositionModeFullKatakana(command);

    case keymap::CompositionState::COMPOSITION_MODE_HALF_KATAKANA:
      return CompositionModeHalfKatakana(command);

    case keymap::CompositionState::COMPOSITION_MODE_FULL_ALPHANUMERIC:
      return CompositionModeFullASCII(command);

    case keymap::CompositionState::COMPOSITION_MODE_HALF_ALPHANUMERIC:
      return CompositionModeHalfASCII(command);

    case keymap::CompositionState::NONE:
      return DoNothing(command);
  }
  return false;
}

bool Session::SendKeyConversionState(commands::Command* command) {
  keymap::ConversionState::Commands key_command;
  const keymap::KeyMapManager* keymap = &context_->GetKeyMapManager();
  const bool result =
      context_->converter().CheckState(EngineConverterInterface::PREDICTION)
          ? keymap->GetCommandPrediction(command->input().key(), &key_command)
          : keymap->GetCommandConversion(command->input().key(), &key_command);

  if (!result) {
    return DoNothing(command);
  }

  // Two-step commit's "conversion was just accepted" flag only changes what
  // the next Enter, Space, or typed character does. Any other conversion key
  // drops it.
  if (key_command != keymap::ConversionState::COMMIT &&
      key_command != keymap::ConversionState::CONVERT_NEXT &&
      key_command != keymap::ConversionState::INSERT_CHARACTER) {
    two_step_candidate_dismissed_ = false;
  }

  switch (key_command) {
    case keymap::ConversionState::INSERT_CHARACTER:
      return InsertCharacter(command);

    case keymap::ConversionState::INSERT_SPACE:
      return InsertSpace(command);

    case keymap::ConversionState::INSERT_ALTERNATE_SPACE:
      return InsertSpaceToggled(command);

    case keymap::ConversionState::INSERT_HALF_SPACE:
      return InsertSpaceHalfWidth(command);

    case keymap::ConversionState::INSERT_FULL_SPACE:
      return InsertSpaceFullWidth(command);

    case keymap::ConversionState::COMMIT:
      if (ConfirmConversionSelection(command)) {
        return true;
      }
      return Commit(command);

    case keymap::ConversionState::COMMIT_SEGMENT:
      return CommitSegment(command);

    case keymap::ConversionState::CONVERT_NEXT:
      return ConvertNext(command);

    case keymap::ConversionState::CONVERT_PREV:
      return ConvertPrev(command);

    case keymap::ConversionState::CONVERT_NEXT_PAGE:
      return ConvertNextPage(command);

    case keymap::ConversionState::CONVERT_PREV_PAGE:
      return ConvertPrevPage(command);

    case keymap::ConversionState::PREDICT_AND_CONVERT:
      return PredictAndConvert(command);

    case keymap::ConversionState::SEGMENT_FOCUS_LEFT:
      return SegmentFocusLeft(command);

    case keymap::ConversionState::SEGMENT_FOCUS_RIGHT:
      return SegmentFocusRight(command);

    case keymap::ConversionState::SEGMENT_FOCUS_FIRST:
      return SegmentFocusLeftEdge(command);

    case keymap::ConversionState::SEGMENT_FOCUS_LAST:
      return SegmentFocusLast(command);

    case keymap::ConversionState::SEGMENT_WIDTH_EXPAND:
      return SegmentWidthExpand(command);

    case keymap::ConversionState::SEGMENT_WIDTH_SHRINK:
      return SegmentWidthShrink(command);

    case keymap::ConversionState::CANCEL:
      return ConvertCancel(command);

    case keymap::ConversionState::CANCEL_AND_IME_OFF:
      return EditCancelAndIMEOff(command);

    case keymap::ConversionState::UNDO:
      return RequestUndo(command);

    case keymap::ConversionState::IME_OFF:
      return IMEOff(command);

    case keymap::ConversionState::IME_ON:
      return DoNothing(command);

    case keymap::ConversionState::CONVERT_TO_HIRAGANA:
      return ConvertToHiragana(command);

    case keymap::ConversionState::CONVERT_TO_FULL_KATAKANA:
      return ConvertToFullKatakana(command);

    case keymap::ConversionState::CONVERT_TO_HALF_KATAKANA:
      return ConvertToHalfKatakana(command);

    case keymap::ConversionState::CONVERT_TO_HALF_WIDTH:
      return ConvertToHalfWidth(command);

    case keymap::ConversionState::CONVERT_TO_FULL_ALPHANUMERIC:
      return ConvertToFullASCII(command);

    case keymap::ConversionState::CONVERT_TO_HALF_ALPHANUMERIC:
      return ConvertToHalfASCII(command);

    case keymap::ConversionState::SWITCH_KANA_TYPE:
      return SwitchKanaType(command);

    case keymap::ConversionState::DISPLAY_AS_HIRAGANA:
      return DisplayAsHiragana(command);

    case keymap::ConversionState::DISPLAY_AS_FULL_KATAKANA:
      return DisplayAsFullKatakana(command);

    case keymap::ConversionState::DISPLAY_AS_HALF_KATAKANA:
      return DisplayAsHalfKatakana(command);

    case keymap::ConversionState::TRANSLATE_HALF_WIDTH:
      return TranslateHalfWidth(command);

    case keymap::ConversionState::TRANSLATE_FULL_ASCII:
      return TranslateFullASCII(command);

    case keymap::ConversionState::TRANSLATE_HALF_ASCII:
      return TranslateHalfASCII(command);

    case keymap::ConversionState::TOGGLE_ALPHANUMERIC_MODE:
      return ToggleAlphanumericMode(command);
    case keymap::ConversionState::TOGGLE_HIRAGANA_DIRECT:
      return ToggleHiraganaDirect(command);

    case keymap::ConversionState::TOGGLE_TRADITIONAL_KANJI:
      return ToggleTraditionalKanji(command);
    case keymap::ConversionState::TOGGLE_LIVE_CONVERSION:
      return ToggleLiveConversion(command);
    case keymap::ConversionState::SHOW_ODORIJI_PALETTE:
      return ShowOdorijiPalette(command);
    case keymap::ConversionState::INSERT_ODORIJI_DEFAULT:
      return InsertOdorijiDefault(command);
    case keymap::ConversionState::TOGGLE_FULL_HALF_WIDTH:
      return ToggleFullHalfWidth(command);
    case keymap::ConversionState::TOGGLE_MANYOSHU_HIRAGANA:
      return ToggleManyoshuHiragana(command);
    case keymap::ConversionState::INSERT_MACRON_VOWEL:
      return InsertMacronVowel(command);
    case keymap::ConversionState::SET_MACRON_DEAD_KEY:
      macron_dead_key_pending_ = true;
      command->mutable_output()->set_consumed(true);
      return true;
    case keymap::ConversionState::COMPOSITION_MODE_HIRAGANA:
      return CompositionModeHiragana(command);

    case keymap::ConversionState::COMPOSITION_MODE_FULL_KATAKANA:
      return CompositionModeFullKatakana(command);

    case keymap::ConversionState::COMPOSITION_MODE_HALF_KATAKANA:
      return CompositionModeHalfKatakana(command);

    case keymap::ConversionState::COMPOSITION_MODE_FULL_ALPHANUMERIC:
      return CompositionModeFullASCII(command);

    case keymap::ConversionState::COMPOSITION_MODE_HALF_ALPHANUMERIC:
      return CompositionModeHalfASCII(command);

    case keymap::ConversionState::REPORT_BUG:
      return ReportBug(command);

    case keymap::ConversionState::DELETE_SELECTED_CANDIDATE:
      return DeleteCandidateFromHistory(command);

    case keymap::ConversionState::LAUNCH_WORD_REGISTER_DIALOG:
      return LaunchWordRegisterDialog(command);

    case keymap::ConversionState::NONE:
      return DoNothing(command);
  }
  return false;
}

void Session::UpdatePreferences(commands::Command* command) {
  DCHECK(command);
  const config::Config& config = command->input().config();
  if (command->input().has_capability()) {
    *context_->mutable_client_capability() = command->input().capability();
  }

  // Update config values modified temporarily.
  // TODO(team): Stop using config for temporary modification.
  if (config.has_selection_shortcut()) {
    context_->mutable_converter()->set_selection_shortcut(
        config.selection_shortcut());
  }

  if constexpr (port::IsIos() || port::IsLinuxBase() || port::IsWasm()) {
    context_->mutable_converter()->set_use_cascading_window(false);
  } else {
    if (config.has_use_cascading_window()) {
      context_->mutable_converter()->set_use_cascading_window(
          config.use_cascading_window());
    }
  }
}

bool Session::IMEOn(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  ClearUndoContext();

  SetSessionState(ImeContext::PRECOMPOSITION, context_.get());
  if (command->input().has_key() && command->input().key().has_mode()) {
    ApplyCompositionMode(command->input().key().mode(),
                         context_->mutable_composer());
  }
  OutputMode(command);
  return true;
}

bool Session::IMEOff(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  ClearUndoContext();

  Commit(command);

  // Reset the context.
  context_->mutable_converter()->Reset();

  SetSessionState(ImeContext::DIRECT, context_.get());
  OutputMode(command);
  return true;
}

bool Session::MakeSureIMEOn(mozc::commands::Command* command) {
  if (command->input().has_command() &&
      command->input().command().has_composition_mode() &&
      (command->input().command().composition_mode() == commands::DIRECT)) {
    // This is invalid and unsupported usage.
    return false;
  }

  command->mutable_output()->set_consumed(true);
  if (context_->state() == ImeContext::DIRECT) {
    ClearUndoContext();
    SetSessionState(ImeContext::PRECOMPOSITION, context_.get());
  }
  if (command->input().has_command() &&
      command->input().command().has_composition_mode()) {
    const commands::CompositionMode mode =
        command->input().command().composition_mode();
    if (mode == commands::MANYOSHU) {
      SwitchInputMode(transliteration::HIRAGANA,
                      context_->mutable_composer());
      context_->mutable_composer()->SetOutputMode(transliteration::HIRAGANA);
      manyoshu_mode_ = true;
    } else {
      ApplyCompositionMode(mode, context_->mutable_composer());
      manyoshu_mode_ = false;
    }
  }
  OutputMode(command);
  return true;
}

bool Session::MakeSureIMEOff(mozc::commands::Command* command) {
  if (command->input().has_command() &&
      command->input().command().has_composition_mode() &&
      (command->input().command().composition_mode() == commands::DIRECT)) {
    // This is invalid and unsupported usage.
    return false;
  }

  command->mutable_output()->set_consumed(true);
  if (context_->state() != ImeContext::DIRECT) {
    ClearUndoContext();
    Commit(command);
    // Reset the context.
    context_->mutable_converter()->Reset();
    SetSessionState(ImeContext::DIRECT, context_.get());
  }
  if (command->input().has_command() &&
      command->input().command().has_composition_mode()) {
    const commands::CompositionMode mode =
        command->input().command().composition_mode();
    if (mode == commands::MANYOSHU) {
      SwitchInputMode(transliteration::HIRAGANA,
                      context_->mutable_composer());
      manyoshu_mode_ = true;
    } else {
      ApplyCompositionMode(mode, context_->mutable_composer());
      manyoshu_mode_ = false;
    }
  }
  OutputMode(command);
  return true;
}

bool Session::EchoBack(commands::Command* command) {
  command->mutable_output()->set_consumed(false);
  context_->mutable_converter()->Reset();
  OutputKey(command);
  return true;
}

bool Session::EchoBackAndClearUndoContext(commands::Command* command) {
  command->mutable_output()->set_consumed(false);

  // Don't clear undo context when KeyEvent has a modifier key only.
  // TODO(hsumita): A modifier key may be assigned to another functions.
  //                ex) InsertSpace
  //                We need to check it outside of this function.
  const commands::KeyEvent& key_event = command->input().key();
  if (!IsPureModifierKeyEvent(key_event)) {
    ClearUndoContext();
  }

  return EchoBack(command);
}

bool Session::DoNothing(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  // Keep the odoriji candidate window in last_output while the palette is
  // open. Without this, TestSendKey / no-op paths in PRECOMPOSITION return an
  // empty Output and the Windows TIP can drop the list on the next key.
  if (odoriji_palette_visible_) {
    Output(command);
    return true;
  }
  // Quick hack for zero query suggestion.
  // Caveats: Resetting converter causes b/8703702 on Windows.
  // Basically we should not *do* something in DoNothing.
  // TODO(komatsu): Fix this.
  if (context_->GetRequest().zero_query_suggestion() &&
      context_->converter().IsActive() &&
      (context_->state() == ImeContext::PRECOMPOSITION)) {
    context_->mutable_converter()->Reset();
    Output(command);
  }
  if (context_->state() & (ImeContext::COMPOSITION | ImeContext::CONVERSION)) {
    Output(command);
  }
  return true;
}

bool Session::Revert(commands::Command* command) {
  if (context_->state() == ImeContext::PRECOMPOSITION) {
    const commands::KeyEvent& key = command->input().key();
    // Precomposition Backspace → Revert is for deleting committed text (echo-back)
    // when there is no reading. If the composer still has input, delete one
    // character instead of wiping IBus preedit via echo-back (Linux/GNOME).
    if (key.has_special_key() &&
        key.special_key() == commands::KeyEvent::BACKSPACE &&
        !context_->composer().Empty()) {
      return Backspace(command);
    }
    context_->mutable_converter()->Revert();
    return EchoBackAndClearUndoContext(command);
  }

  if (!(context_->state() &
        (ImeContext::COMPOSITION | ImeContext::CONVERSION))) {
    return DoNothing(command);
  }

  command->mutable_output()->set_consumed(true);
  ClearUndoContext();
  // Same as EditCancel: reverse conversion must put source_text back when the
  // IME already deleted the selection. Linux IBus FocusOut → RevertSession
  // used to cancel without restoring, leaving an empty buffer after reconvert.
  TryCancelConvertReverse(command);

  SetStateToPredompositionAndCancel(context_.get());
  Output(command);
  return true;
}

bool Session::ResetContext(commands::Command* command) {
  if (context_->state() == ImeContext::PRECOMPOSITION) {
    context_->mutable_converter()->Reset();
    last_committed_expression_.clear();
    last_committed_reading_.clear();
    return EchoBackAndClearUndoContext(command);
  }

  command->mutable_output()->set_consumed(true);
  ClearUndoContext();

  context_->mutable_converter()->Reset();
  last_committed_expression_.clear();
  last_committed_reading_.clear();
  macron_dead_key_pending_ = false;
  keep_app_selection_ = false;

  SetStateToPredompositionAndCancel(context_.get());
  Output(command);
  return true;
}

void Session::SetTable(std::shared_ptr<const composer::Table> table) {
  if (!table) {
    return;
  }
  ClearUndoContext();
  context_->mutable_composer()->SetTable(std::move(table));
}

void Session::SetConfig(std::shared_ptr<const config::Config> config) {
  DCHECK(config);
  ClearUndoContext();
  context_->SetConfig(std::move(config));
}

void Session::SetRequest(std::shared_ptr<const commands::Request> request) {
  DCHECK(request);
  ClearUndoContext();
  context_->SetRequest(std::move(request));
}

void Session::SetKeyMapManager(
    std::shared_ptr<const mozc::keymap::KeyMapManager> key_map_manager) {
  DCHECK(key_map_manager);
  context_->SetKeyMapManager(key_map_manager);
}

bool Session::GetStatus(commands::Command* command) {
  OutputMode(command);
  return true;
}

bool Session::RequestConvertReverse(commands::Command* command) {
  if (context_->state() != ImeContext::PRECOMPOSITION &&
      context_->state() != ImeContext::DIRECT) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  Output(command);

  // Fill callback message.
  commands::SessionCommand* session_command =
      command->mutable_output()->mutable_callback()->mutable_session_command();
  session_command->set_type(commands::SessionCommand::CONVERT_REVERSE);
  return true;
}

bool Session::RequestConvertRelated(commands::Command* command) {
  if (context_->state() != ImeContext::PRECOMPOSITION &&
      context_->state() != ImeContext::DIRECT) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  Output(command);

  commands::SessionCommand* session_command =
      command->mutable_output()->mutable_callback()->mutable_session_command();
  session_command->set_type(commands::SessionCommand::CONVERT_RELATED);
  return true;
}

bool Session::ConvertRelated(commands::Command* command) {
  if (context_->state() != ImeContext::PRECOMPOSITION &&
      context_->state() != ImeContext::DIRECT) {
    return DoNothing(command);
  }

  const std::string& selected = command->input().command().text();
  if (!Util::IsValidUtf8(selected) || Util::CharsLen(selected) != 1) {
    return DoNothing(command);
  }
  for (ConstChar32Iterator iter(selected); !iter.Done(); iter.Next()) {
    if (!Util::IsAcceptableCharacterAsCandidate(iter.Get())) {
      return DoNothing(command);
    }
  }

  const composer_ids::CharInfoTable* table =
      composer_ids::CharInfoTable::GetDefault();
  if (table == nullptr) {
    return DoNothing(command);
  }
  std::vector<std::string> candidates = table->RelatedCandidates(selected);
  // Unless the user opted in, leave out characters no installed font can draw
  // (the candidate window would show them amber). The composer still lists
  // them.
  if (!config::ConfigHandler::GetSharedConfig()
           ->show_unrenderable_palette_candidates()) {
    std::erase_if(candidates, [](const std::string& value) {
      return !CanRenderText(value);
    });
  }
  if (candidates.empty()) {
    return DoNothing(command);
  }

  EngineConverter* converter = GetEngineConverter(context_->mutable_converter());
  if (converter == nullptr) {
    return DoNothing(command);
  }

  composer::Composer* composer = context_->mutable_composer();
  composer->Reset();
  ClearUndoContext();
  composer->InsertCharacterPreedit(selected);
  composer->set_source_text(selected);

  if (!converter->StartRelatedConversion(selected, candidates)) {
    return DoNothing(command);
  }

  keep_app_selection_ = true;
  command->mutable_output()->set_consumed(true);
  SetSessionState(ImeContext::CONVERSION, context_.get());
  converter->SetCandidateListVisible(true);
  Output(command);
  return true;
}

bool Session::RequestConvertComponents(commands::Command* command) {
  if (context_->state() != ImeContext::PRECOMPOSITION &&
      context_->state() != ImeContext::DIRECT) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  Output(command);

  commands::SessionCommand* session_command =
      command->mutable_output()->mutable_callback()->mutable_session_command();
  session_command->set_type(commands::SessionCommand::CONVERT_COMPONENTS);
  return true;
}

bool Session::ConvertComponents(commands::Command* command) {
  if (context_->state() != ImeContext::PRECOMPOSITION &&
      context_->state() != ImeContext::DIRECT) {
    return DoNothing(command);
  }

  const std::string& selected = command->input().command().text();
  const size_t char_len = Util::CharsLen(selected);
  if (!Util::IsValidUtf8(selected) || char_len < 1 ||
      char_len > composer_ids::kMaxComponentSelectionChars) {
    return DoNothing(command);
  }
  for (ConstChar32Iterator iter(selected); !iter.Done(); iter.Next()) {
    if (!Util::IsAcceptableCharacterAsCandidate(iter.Get())) {
      return DoNothing(command);
    }
  }

  const composer_ids::IdsTable* table = composer_ids::IdsTable::GetDefault();
  if (table == nullptr) {
    return DoNothing(command);
  }

  EngineConverter* converter = GetEngineConverter(context_->mutable_converter());
  if (converter == nullptr) {
    return DoNothing(command);
  }

  // Dictionary exact lookup needs Modules; session only has ConverterInterface.
  // BuildComponentCandidates merges IDS exact + FindContaining.
  const composer_ids::ComponentSearchResult search =
      composer_ids::BuildComponentCandidates(*table, selected,
                                             /*dictionary_values=*/{});
  if (search.candidates.empty()) {
    return DoNothing(command);
  }

  std::vector<std::string> values;
  std::vector<uint8_t> kinds;
  values.reserve(search.candidates.size());
  kinds.reserve(search.candidates.size());
  const bool show_unrenderable =
      config::ConfigHandler::GetSharedConfig()
          ->show_unrenderable_palette_candidates();
  for (const composer_ids::ComponentCandidate& c : search.candidates) {
    if (!show_unrenderable) {
      // Hide characters no installed font can draw (amber) unless the user
      // opted in. The composer shows them.
      if (!CanRenderText(c.value)) continue;
    }
    values.push_back(c.value);
    kinds.push_back(c.specimen_kind);
  }
  if (values.empty()) {
    return DoNothing(command);
  }

  composer::Composer* composer = context_->mutable_composer();
  composer->Reset();
  ClearUndoContext();
  composer->InsertCharacterPreedit(selected);
  composer->set_source_text(selected);

  if (!converter->StartRelatedConversion(selected, values)) {
    return DoNothing(command);
  }
  converter->SetSpecimenKinds(kinds);

  keep_app_selection_ = true;
  command->mutable_output()->set_consumed(true);
  SetSessionState(ImeContext::CONVERSION, context_.get());
  converter->SetCandidateListVisible(true);
  Output(command);
  return true;
}

bool Session::ConvertReverse(commands::Command* command) {
  if (context_->state() != ImeContext::PRECOMPOSITION &&
      context_->state() != ImeContext::DIRECT) {
    return DoNothing(command);
  }

  const std::string& composition = command->input().command().text();

  // Validate before requesting reverse conversion
  if (!strings::IsValidUtf8(composition)) {
    DLOG(INFO) << "Input is not valid text as utf8";
    return DoNothing(command);
  }
  for (const char32_t codepoint : Utf8AsChars32(composition)) {
    if (!Util::IsAcceptableCharacterAsCandidate(codepoint)) {
      DLOG(INFO)
          << "Input contains characters not suitable for reverse conversion";
      return DoNothing(command);
    }
  }

  std::string reading;
  if (!context_->mutable_converter()->GetReadingText(composition, &reading)) {
    LOG(ERROR) << "Failed to get reading text";
    return DoNothing(command);
  }

  composer::Composer* composer = context_->mutable_composer();
  composer->Reset();
  ClearUndoContext();
  std::vector<std::string> reading_characters;
  composer->InsertCharacterPreedit(reading);
  composer->set_source_text(composition);
  // start conversion here.
  if (!context_->mutable_converter()->Convert(*composer)) {
    LOG(ERROR) << "Failed to start conversion for reverse conversion";
    return false;
  }

  command->mutable_output()->set_consumed(true);

  SetSessionState(ImeContext::CONVERSION, context_.get());
  context_->mutable_converter()->SetCandidateListVisible(true);
  Output(command);
  return true;
}

bool Session::RequestUndo(commands::Command* command) {
  if (!(context_->state() &
        (ImeContext::PRECOMPOSITION | ImeContext::CONVERSION |
         ImeContext::COMPOSITION))) {
    return DoNothing(command);
  }

  // If undo context is empty, echoes back the key event so that it can be
  // handled by the application. b/5553298
  if (context_->state() == ImeContext::PRECOMPOSITION && !HasUndoContext()) {
    return EchoBack(command);
  }

  command->mutable_output()->set_consumed(true);
  Output(command);

  // Fill callback message.
  commands::SessionCommand* session_command =
      command->mutable_output()->mutable_callback()->mutable_session_command();
  session_command->set_type(commands::SessionCommand::UNDO);
  return true;
}

bool Session::Undo(commands::Command* command) {
  if (!(context_->state() &
        (ImeContext::PRECOMPOSITION | ImeContext::CONVERSION |
         ImeContext::COMPOSITION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);

  // Check the undo context
  if (!HasUndoContext()) {
    return DoNothing(command);
  }

  // Rollback the last user history.
  context_->mutable_converter()->Revert();

  size_t result_size = 0;
  int32_t cursor_offset = 0;
  if (context_->output().has_result()) {
    // Check the client's capability
    if (!(context_->client_capability().text_deletion() &
          commands::Capability::DELETE_PRECEDING_TEXT)) {
      return DoNothing(command);
    }
    result_size = Util::CharsLen(context_->output().result().value());
    cursor_offset = context_->output().result().cursor_offset();
  }

  PopUndoContext();

  if (result_size > 0) {
    commands::DeletionRange* range =
        command->mutable_output()->mutable_deletion_range();
    range->set_offset(-(static_cast<int32_t>(result_size) + cursor_offset));
    range->set_length(result_size);
  }

  Output(command);
  return true;
}

bool Session::SelectCandidateInternal(commands::Command* command) {
  // If the current state is not conversion, composition or
  // precomposition, the candidate window should not be shown.  (On
  // composition or precomposition, the window is able to be shown as
  // a suggestion window).
  if (!(context_->state() & (ImeContext::CONVERSION | ImeContext::COMPOSITION |
                             ImeContext::PRECOMPOSITION))) {
    return false;
  }
  if (!command->input().has_command() || !command->input().command().has_id()) {
    LOG(WARNING) << "input.command or input.command.id did not exist.";
    return false;
  }
  if (!context_->converter().IsActive()) {
    LOG(WARNING) << "converter is not active. (no candidates)";
    return false;
  }

  command->mutable_output()->set_consumed(true);

  context_->mutable_converter()->CandidateMoveToId(
      command->input().command().id(), context_->composer());
  SetSessionState(ImeContext::CONVERSION, context_.get());

  return true;
}

bool Session::SelectCandidate(commands::Command* command) {
  // Windows (and other) candidate windows send SELECT_CANDIDATE on click.
  // Odoriji is not a converter list, so handle it here the same way as
  // SUBMIT_CANDIDATE — otherwise the click is a no-op (issue #80).
  std::string odoriji_commit_result;
  if (OdorijiPalette::TryCommitCandidate(command, &odoriji_palette_visible_,
                                         &odoriji_default_index_,
                                         &odoriji_commit_result)) {
    Output(command);
    if (!odoriji_commit_result.empty()) {
      commands::Result* result = command->mutable_output()->mutable_result();
      result->set_type(commands::Result::STRING);
      result->set_value(odoriji_commit_result);
    }
    command->mutable_output()->set_consumed(true);
    return true;
  }

  if (!SelectCandidateInternal(command)) {
    return DoNothing(command);
  }
  Output(command);
  return true;
}

bool Session::CommitCandidate(commands::Command* command) {
  std::string odoriji_commit_result;
  if (OdorijiPalette::TryCommitCandidate(command, &odoriji_palette_visible_,
                                         &odoriji_default_index_,
                                         &odoriji_commit_result)) {
    Output(command);
    if (!odoriji_commit_result.empty()) {
      commands::Result* result = command->mutable_output()->mutable_result();
      result->set_type(commands::Result::STRING);
      result->set_value(odoriji_commit_result);
    }
    command->mutable_output()->set_consumed(true);
    return true;
  }

  if (!(context_->state() & (ImeContext::COMPOSITION | ImeContext::CONVERSION |
                             ImeContext::PRECOMPOSITION))) {
    return false;
  }
  const commands::Input& input = command->input();
  if (!input.has_command() || !input.command().has_id()) {
    LOG(WARNING) << "input.command or input.command.id did not exist.";
    return false;
  }
  if (!context_->converter().IsActive()) {
    LOG(WARNING) << "converter is not active. (no candidates)";
    return false;
  }
  command->mutable_output()->set_consumed(true);
  keep_app_selection_ = false;

  PushUndoContext();

  if (context_->state() & ImeContext::CONVERSION) {
    // There is a focused candidate so just select a candidate based on
    // input message and commit first segment.
    context_->mutable_converter()->CandidateMoveToId(input.command().id(),
                                                     context_->composer());
    CommitHeadToFocusedSegmentsInternal(command->input().context());
  } else {
    // No candidate is focused.
    size_t consumed_key_size = 0;
    if (context_->mutable_converter()->CommitSuggestionById(
            input.command().id(), context_->composer(),
            command->input().context(), &consumed_key_size)) {
      if (consumed_key_size < context_->composer().GetLength()) {
        // partial suggestion was committed.
        context_->mutable_composer()->DeleteRange(0, consumed_key_size);
        // Don't clear the undo context, which we've just updated.
        MoveCursorToEndInternal(command, false);
        // Copy the previous output for Undo.
        *context_->mutable_output() = command->output();
        return true;
      }
    }
  }

  if (!context_->converter().IsActive()) {
    // If the converter is not active (ie. the segment size was one.),
    // the state should be switched to precomposition.
    SetSessionState(ImeContext::PRECOMPOSITION, context_.get());

    // Get suggestion if zero_query_suggestion is set.
    // zero_query_suggestion is usually set where the client is a
    // mobile.
    if (context_->GetRequest().zero_query_suggestion()) {
      Suggest(command->input());
    }
  }
  Output(command);
  // Copy the previous output for Undo.
  *context_->mutable_output() = command->output();
  return true;
}

bool Session::HighlightCandidate(commands::Command* command) {
  // Mouse-move over the odoriji candidate window sends HIGHLIGHT_CANDIDATE.
  // Without this, SelectCandidateInternal fails (no converter list) and the
  // highlight never follows the pointer (issue #80).
  if (OdorijiPalette::TryHighlightCandidate(
          command, odoriji_palette_visible_, &odoriji_focused_index_)) {
    command->mutable_output()->set_consumed(true);
    Output(command);
    return true;
  }

  if (!SelectCandidateInternal(command)) {
    return false;
  }
  context_->mutable_converter()->SetCandidateListVisible(true);
  Output(command);
  return true;
}

bool Session::MaybeSelectCandidate(commands::Command* command) {
  if (context_->state() != ImeContext::CONVERSION) {
    return false;
  }
  // When using special romaji table (== The key event is from a virtual
  // keyboard), don't consume it as a shortcut selection operation.
  if (context_->GetRequest().special_romanji_table() !=
      commands::Request::DEFAULT_TABLE) {
    return false;
  }

  // Note that SHORTCUT_ASDFGHJKL should be handled even when the CapsLock is
  // enabled. This is why we need to normalize the key event here.
  // See b/5655743.
  commands::KeyEvent normalized_keyevent;
  KeyEventUtil::NormalizeModifiers(command->input().key(),
                                   &normalized_keyevent);

  // Check if the input character is in the shortcut.
  // TODO(komatsu): Support non ASCII characters such as Unicode and
  // special keys.
  const char shortcut = static_cast<char>(normalized_keyevent.key_code());
  return context_->mutable_converter()->CandidateMoveToShortcut(shortcut);
}

void Session::set_client_capability(commands::Capability capability) {
  *context_->mutable_client_capability() = std::move(capability);
}

void Session::set_application_info(commands::ApplicationInfo application_info) {
  *context_->mutable_application_info() = std::move(application_info);
}

const commands::ApplicationInfo& Session::application_info() const {
  return context_->application_info();
}

absl::Time Session::create_session_time() const {
  return context_->create_time();
}

absl::Time Session::last_command_time() const {
  return context_->last_command_time();
}

bool Session::InsertCharacter(commands::Command* command) {
  if (!command->input().has_key()) {
    LOG(ERROR) << "No key event: " << command->input().ShortDebugString();
    return false;
  }

  const commands::KeyEvent& key = command->input().key();

  if (key.input_style() == commands::KeyEvent::DIRECT_INPUT &&
      context_->state() == ImeContext::PRECOMPOSITION) {
    // If the key event represents a half width ascii character (ie.
    // key_code is equal to key_string), that key event is not
    // consumed and done echo back.
    // We must not call |EchoBackAndClearUndoContext| for a half-width space
    // here because it should be done in Session::TestSendKey or
    // Session::InsertSpaceHalfWidth. Note that the |key| comes from
    // Session::InsertSpaceHalfWidth and Session::InsertSpaceFullWidth is
    // different from the original key event.
    // For example, when the client sends a key command like
    //   {key.special_key(): HENKAN, key.modifier_keys(): [SHIFT]},
    // Session::InsertSpaceHalfWidth replaces it with
    //   {key.key_string(): " ", key.key_code(): ' '}
    // when you assign [Shift+HENKAN] to [InsertSpaceHalfWidth].
    // So |key.key_code() == ' '| does not always mean that the original key is
    // a space key w/o any modifier.
    // This is why we cannot call |EchoBackAndClearUndoContext| when
    // |key.key_code() == ' '|. This issue was found in b/5872031.
    if (key.key_string().size() == 1 && key.key_code() == key.key_string()[0] &&
        key.key_code() != ' ') {
      return EchoBackAndClearUndoContext(command);
    }

    context_->mutable_composer()->InsertCharacterKeyEvent(key);
    CommitCompositionDirectly(command);
    ClearUndoContext();  // UndoContext must be invalidated.
    return true;
  }

  command->mutable_output()->set_consumed(true);

  // Handle shortcut keys selecting a candidate from a list.
  if (MaybeSelectCandidate(command)) {
    Output(command);
    return true;
  }

  // Two-step commit accepted a candidate without inserting it. A following
  // character goes back to the reading, the way macOS Japanese does, instead
  // of inserting the conversion into the application.
  if (two_step_candidate_dismissed_ &&
      context_->state() == ImeContext::CONVERSION) {
    two_step_candidate_dismissed_ = false;
    context_->mutable_converter()->Cancel();
    SetSessionState(ImeContext::COMPOSITION, context_.get());
  }

  const std::string composition = context_->composer().GetQueryForConversion();
  bool should_commit = (context_->state() == ImeContext::CONVERSION);

  if (context_->GetRequest().space_on_alphanumeric() ==
          commands::Request::SPACE_OR_CONVERT_COMMITTING_COMPOSITION &&
      context_->state() == ImeContext::COMPOSITION &&
      // TODO(komatsu): Support FullWidthSpace
      composition.ends_with(' ')) {
    should_commit = true;
  }

  if (should_commit) {
    CommitNotTriggeringZeroQuerySuggest(command);
    if (key.input_style() == commands::KeyEvent::DIRECT_INPUT) {
      // Do ClearUndoContext() because it is a direct input.
      ClearUndoContext();
      context_->mutable_composer()->InsertCharacterKeyEvent(key);
      CommitCompositionDirectly(command);
      return true;
    }
  }

  context_->mutable_composer()->InsertCharacterKeyEvent(key);
  ClearUndoContext();
  if (context_->mutable_composer()->ShouldCommit()) {
    CommitCompositionDirectly(command);
    return true;
  }
  size_t length_to_commit = 0;
  if (context_->composer().ShouldCommitHead(&length_to_commit)) {
    return CommitHead(length_to_commit, command);
  }

  SetSessionState(ImeContext::COMPOSITION, context_.get());
  if (CanStartAutoConversion(key)) {
    return Convert(command);
  }

  if (Suggest(command->input())) {
    Output(command);
    return true;
  }

  OutputComposition(command);
  return true;
}

bool Session::IsFullWidthInsertSpace(const commands::Input& input) const {
  // If IME is off, any space has to be half-width.
  if (context_->state() == ImeContext::DIRECT) {
    return false;
  }

  // In this method, we should not update the actual input mode stored in
  // the composer even when |input| has a new input mode. Note that this
  // method can be called from TestSendKey, where internal input mode is
  // is not expected to be changed. This is one of the reasons why this
  // method is a const method.
  // On the other hand, this method should behave as if the new input mode
  // in |input| was applied. For example, this method should behave as if
  // the current input mode was HALF_KATAKANA in the following situation.
  //   composer's input mode: HIRAGANA
  //   input.key().mode()   : HALF_KATAKANA
  // To achieve this, we create a temporary composer object to which the
  // new input mode will be stored when |input| has a new input mode.
  auto get_input_mode = [this, &input]() {
    const bool has_mode = (input.has_key() && input.key().has_mode());
    if (!has_mode) {
      return context_->composer().GetInputMode();
    }

    // Copy the current composer state just in case.
    composer::Composer temporary_composer = context_->composer();
    ApplyCompositionMode(input.key().mode(), &temporary_composer);
    // Refer to this temporary composer in this method.
    return temporary_composer.GetInputMode();
  };

  // Check the current config and the current input status.
  bool is_full_width = false;
  switch (context_->GetConfig().space_character_form()) {
    case config::Config::FUNDAMENTAL_INPUT_MODE: {
      const transliteration::TransliterationType input_mode = get_input_mode();
      if (transliteration::T13n::IsInHalfAsciiTypes(input_mode) ||
          transliteration::T13n::IsInHalfKatakanaTypes(input_mode)) {
        is_full_width = false;
      } else {
        is_full_width = true;
      }
      break;
    }
    case config::Config::FUNDAMENTAL_FULL_WIDTH:
      is_full_width = true;
      break;
    case config::Config::FUNDAMENTAL_HALF_WIDTH:
      is_full_width = false;
      break;
    default:
      LOG(WARNING) << "Unknown input mode";
      is_full_width = false;
      break;
  }

  return is_full_width;
}

bool Session::InsertSpace(commands::Command* command) {
  if (IsFullWidthInsertSpace(command->input())) {
    return InsertSpaceFullWidth(command);
  } else {
    return InsertSpaceHalfWidth(command);
  }
}

bool Session::InsertSpaceToggled(commands::Command* command) {
  if (IsFullWidthInsertSpace(command->input())) {
    return InsertSpaceHalfWidth(command);
  } else {
    return InsertSpaceFullWidth(command);
  }
}

bool Session::InsertSpaceHalfWidth(commands::Command* command) {
  if (!(context_->state() &
        (ImeContext::PRECOMPOSITION | ImeContext::COMPOSITION |
         ImeContext::CONVERSION))) {
    return DoNothing(command);
  }

  if (context_->state() == ImeContext::PRECOMPOSITION) {
    // TODO(komatsu): This is a hack to work around the problem with
    // the inconsistency between TestSendKey and SendKey.
    if (IsPureSpaceKey(command->input().key())) {
      return EchoBackAndClearUndoContext(command);
    }
    // UndoContext will be cleared in |InsertCharacter| in this case.
  }

  const bool has_mode = command->input().key().has_mode();
  const commands::CompositionMode mode = command->input().key().mode();
  command->mutable_input()->clear_key();
  commands::KeyEvent* key_event = command->mutable_input()->mutable_key();
  key_event->set_key_code(' ');
  key_event->set_key_string(" ");
  key_event->set_input_style(commands::KeyEvent::DIRECT_INPUT);
  if (has_mode) {
    key_event->set_mode(mode);
  }
  return InsertCharacter(command);
}

bool Session::InsertSpaceFullWidth(commands::Command* command) {
  if (!(context_->state() &
        (ImeContext::PRECOMPOSITION | ImeContext::COMPOSITION |
         ImeContext::CONVERSION))) {
    return DoNothing(command);
  }

  if (context_->state() == ImeContext::PRECOMPOSITION) {
    // UndoContext will be cleared in |InsertCharacter| in this case.

    // TODO(komatsu): make sure if
    // |context_->mutable_converter()->Reset()| is necessary here.
    context_->mutable_converter()->Reset();
  }

  const bool has_mode = command->input().key().has_mode();
  const commands::CompositionMode mode = command->input().key().mode();
  command->mutable_input()->clear_key();
  commands::KeyEvent* key_event = command->mutable_input()->mutable_key();
  key_event->set_key_code(' ');
  key_event->set_key_string("　");  // full-width space
  key_event->set_input_style(commands::KeyEvent::DIRECT_INPUT);
  if (has_mode) {
    key_event->set_mode(mode);
  }
  return InsertCharacter(command);
}

bool Session::TryCancelConvertReverse(commands::Command* command) {
  // If source_text is set, it usually means this session started by a
  // reverse conversion.
  if (context_->composer().source_text().empty()) {
    return false;
  }
  // Related/components left the selection in the app; do not re-insert it.
  if (keep_app_selection_) {
    keep_app_selection_ = false;
    context_->mutable_composer()->set_source_text("");
    return true;
  }
  CommitSourceTextDirectly(command);
  return true;
}

bool Session::EditCancelOnPasswordField(commands::Command* command) {
  if (context_->composer().GetInputFieldType() != commands::Context::PASSWORD) {
    return false;
  }

  // In password mode, we should commit preedit and close keyboard
  // on Android.
  // TODO(matsuzakit): Remove this trick. b/5955618
  if (context_->composer().source_text().empty()) {
    CommitCompositionDirectly(command);
  } else {
    // Commits original text of reverse conversion.
    CommitSourceTextDirectly(command);
  }
  // Passes the key event through to MozcService.java
  // to continue the processes which are invoked by cancel operation.
  command->mutable_output()->set_consumed(false);

  return true;
}

bool Session::EditCancel(commands::Command* command) {
  if (EditCancelOnPasswordField(command)) {
    return true;
  }

  command->mutable_output()->set_consumed(true);

  TryCancelConvertReverse(command);

  SetStateToPredompositionAndCancel(context_.get());
  Output(command);
  return true;
}

bool Session::EditCancelAndIMEOff(commands::Command* command) {
  if (EditCancelOnPasswordField(command)) {
    return true;
  }

  if (!(context_->state() &
        (ImeContext::PRECOMPOSITION | ImeContext::COMPOSITION |
         ImeContext::CONVERSION))) {
    return DoNothing(command);
  }

  command->mutable_output()->set_consumed(true);

  TryCancelConvertReverse(command);

  ClearUndoContext();

  // Reset the context.
  context_->mutable_converter()->Reset();

  SetSessionState(ImeContext::DIRECT, context_.get());
  Output(command);
  return true;
}

bool Session::ConfirmConversionSelection(commands::Command* command) {
  if (!context_->GetConfig().use_two_step_commit()) {
    return false;
  }
  if (context_->state() != ImeContext::CONVERSION) {
    return false;
  }
  // The first Enter accepts the conversion and leaves it underlined. The
  // candidate window, when it is open, closes here. The second Enter falls
  // through to Commit and inserts the text. A reading that was never
  // converted stays in COMPOSITION, so this method does not see it and one
  // Enter still inserts that hiragana.
  if (two_step_candidate_dismissed_) {
    return false;
  }
  command->mutable_output()->set_consumed(true);
  context_->mutable_converter()->SetCandidateListVisible(false);
  two_step_candidate_dismissed_ = true;
  Output(command);
  return true;
}

bool Session::CommitInternal(commands::Command* command,
                             bool trigger_zero_query_suggest) {
  two_step_candidate_dismissed_ = false;
  if (!(context_->state() &
        (ImeContext::COMPOSITION | ImeContext::CONVERSION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);

  keep_app_selection_ = false;

  // Capture typed reading before Commit clears the composer.
  std::string reading_before_commit =
      context_->composer().GetQueryForConversion();
  if (reading_before_commit.empty()) {
    reading_before_commit = context_->composer().GetStringForPreedit();
    reading_before_commit.erase(
        std::remove(reading_before_commit.begin(), reading_before_commit.end(),
                    '|'),
        reading_before_commit.end());
  }

  PushUndoContext();

  if (context_->state() == ImeContext::COMPOSITION) {
    context_->mutable_converter()->CommitPreedit(context_->composer(),
                                                 command->input().context());
  } else {  // ImeContext::CONVERSION
    context_->mutable_converter()->Commit(context_->composer(),
                                          command->input().context());
  }

  SetSessionState(ImeContext::PRECOMPOSITION, context_.get());

  if (trigger_zero_query_suggest) {
    Suggest(command->input());
  }

  Output(command);
  // Copy the previous output for Undo.
  *context_->mutable_output() = command->output();
  // Store last commit buffer for word register prefill (retrieved in a later step).
  if (command->output().has_result() && !command->output().result().value().empty()) {
    last_committed_expression_ = command->output().result().value();
    last_committed_reading_ = reading_before_commit;
  }
  return true;
}

bool Session::Commit(commands::Command* command) {
  return CommitInternal(command,
                        context_->GetRequest().zero_query_suggestion());
}

bool Session::CommitNotTriggeringZeroQuerySuggest(commands::Command* command) {
  return CommitInternal(command, false);
}

bool Session::CommitHead(size_t count, commands::Command* command) {
  if (!(context_->state() &
        (ImeContext::COMPOSITION | ImeContext::PRECOMPOSITION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);

  // TODO(yamaguchi): Support undo feature.
  ClearUndoContext();

  size_t committed_size;
  context_->mutable_converter()->CommitHead(count, context_->composer(),
                                            &committed_size);
  context_->mutable_composer()->DeleteRange(0, committed_size);
  Output(command);
  return true;
}

bool Session::CommitFirstSuggestion(commands::Command* command) {
  if (!(context_->state() == ImeContext::COMPOSITION ||
        context_->state() == ImeContext::PRECOMPOSITION)) {
    return DoNothing(command);
  }
  if (!context_->converter().IsActive()) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);

  PushUndoContext();

  constexpr int kFirstIndex = 0;
  size_t committed_key_size = 0;
  context_->mutable_converter()->CommitSuggestionByIndex(
      kFirstIndex, context_->composer(), command->input().context(),
      &committed_key_size);

  SetSessionState(ImeContext::PRECOMPOSITION, context_.get());

  // Get suggestion if zero_query_suggestion is set.
  // zero_query_suggestion is usually set where the client is a mobile.
  if (context_->GetRequest().zero_query_suggestion()) {
    Suggest(command->input());
  }

  Output(command);
  // Copy the previous output for Undo.
  *context_->mutable_output() = command->output();
  return true;
}

bool Session::CommitSegment(commands::Command* command) {
  if (!(context_->state() & (ImeContext::CONVERSION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);

  PushUndoContext();

  size_t size;
  context_->mutable_converter()->CommitFirstSegment(
      context_->composer(), command->input().context(), &size);
  if (size > 0) {
    // Delete the key characters of the first segment from the preedit.
    context_->mutable_composer()->DeleteRange(0, size);
    // The number of segments should be more than one.
    DCHECK_GT(context_->composer().GetLength(), 0);
  }

  if (!context_->converter().IsActive()) {
    // If the converter is not active (ie. the segment size was one.),
    // the state should be switched to precomposition.
    SetSessionState(ImeContext::PRECOMPOSITION, context_.get());

    // Get suggestion if zero_query_suggestion is set.
    // zero_query_suggestion is usually set where the client is a mobile.
    if (context_->GetRequest().zero_query_suggestion()) {
      Suggest(command->input());
    }
  }
  Output(command);
  // Copy the previous output for Undo.
  *context_->mutable_output() = command->output();
  return true;
}

void Session::CommitHeadToFocusedSegmentsInternal(
    const commands::Context& context) {
  size_t size;
  context_->mutable_converter()->CommitHeadToFocusedSegments(
      context_->composer(), context, &size);
  if (size > 0) {
    // Delete the key characters of the first segment from the preedit.
    context_->mutable_composer()->DeleteRange(0, size);
    // The number of segments should be more than one.
    DCHECK_GT(context_->composer().GetLength(), 0);
  }
}

void Session::CommitCompositionDirectly(commands::Command* command) {
  const std::string composition = context_->composer().GetQueryForConversion();
  std::string conversion = context_->composer().GetStringForSubmission();
  if (manyoshu_mode_) {
    conversion = japanese_util::HiraganaToKatakana(conversion);
  }
  CommitStringDirectly(composition, conversion, command);
}

void Session::CommitSourceTextDirectly(commands::Command* command) {
  // We cannot use a reference since composer will be cleared on
  // CommitStringDirectly.
  absl::string_view copied_source_text = context_->composer().source_text();
  CommitStringDirectly(copied_source_text, copied_source_text, command);
}

void Session::CommitRawTextDirectly(commands::Command* command) {
  const std::string raw_text = context_->composer().GetRawString();
  CommitStringDirectly(raw_text, raw_text, command);
}

void Session::CommitStringDirectly(absl::string_view key,
                                   absl::string_view preedit,
                                   commands::Command* command) {
  if (key.empty() || preedit.empty()) {
    return;
  }

  command->mutable_output()->set_consumed(true);
  context_->mutable_converter()->Reset();

  commands::Result* result = command->mutable_output()->mutable_result();
  DCHECK(result != nullptr);
  result->set_type(commands::Result::STRING);
  result->mutable_key()->append(key);
  result->mutable_value()->append(preedit);
  // Stay in DIRECT when committing from DirectInput (e.g. InsertMacronVowel) so
  // OutputMode() sets status.mode() to DIRECT and the toolbar stays correct.
  if (context_->state() != ImeContext::DIRECT) {
    SetSessionState(ImeContext::PRECOMPOSITION, context_.get());
  }

  // Get suggestion if zero_query_suggestion is set.
  // zero_query_suggestion is usually set where the client is a mobile.
  if (context_->GetRequest().zero_query_suggestion()) {
    Suggest(command->input());
  }

  Output(command);
}

namespace {
bool SuppressSuggestion(const commands::Input& input) {
  if (!input.has_context()) {
    return false;
  }
  if (input.context().has_suppress_suggestion() &&
      input.context().suppress_suggestion()) {
    return true;
  }
  // If the target input field is in Chrome's Omnibox or Google
  // search box, the suggest window is hidden.
  for (size_t i = 0; i < input.context().experimental_features_size(); ++i) {
    const std::string& feature = input.context().experimental_features(i);
    if (feature == "chrome_omnibox" || feature == "google_search_box") {
      return true;
    }
  }
  return false;
}
}  // namespace

bool Session::Suggest(const commands::Input& input) {
  if (SuppressSuggestion(input)) {
    return false;
  }

  // |request_suggestion| is not supposed to always ensure suppressing
  // suggestion since this field is used for performance improvement
  // by skipping interim suggestions.  However, the implementation of
  // EngineConverter::Suggest does not perform suggest
  // whenever this flag is on.  So the caller should consider whether
  // this flag should be set or not.  Because the original logic was
  // implemented in Session::InserCharacter, we check the input.type()
  // is SEND_KEY assuming SEND_KEY results InsertCharacter (in most
  // cases).
  //
  // TODO(komatsu): Move the logic into EngineConverter.
  if (input.has_request_suggestion() &&
      input.type() == commands::Input::SEND_KEY) {
    ConversionPreferences conversion_preferences =
        context_->converter().conversion_preferences();
    conversion_preferences.request_suggestion = input.request_suggestion();
    return context_->mutable_converter()->Suggest(
        context_->composer(), input.context(), conversion_preferences);
  }

  return context_->mutable_converter()->Suggest(context_->composer(),
                                                input.context());
}

bool Session::ConvertToTransliteration(
    commands::Command* command,
    const transliteration::TransliterationType type) {
  if (!(context_->state() &
        (ImeContext::CONVERSION | ImeContext::COMPOSITION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);

  if (!context_->mutable_converter()->ConvertToTransliteration(
          context_->composer(), type)) {
    return false;
  }
  SetSessionState(ImeContext::CONVERSION, context_.get());
  Output(command);
  return true;
}

bool Session::ConvertToHiragana(commands::Command* command) {
  return ConvertToTransliteration(command, transliteration::HIRAGANA);
}

bool Session::ConvertToFullKatakana(commands::Command* command) {
  return ConvertToTransliteration(command, transliteration::FULL_KATAKANA);
}

bool Session::ConvertToHalfKatakana(commands::Command* command) {
  return ConvertToTransliteration(command, transliteration::HALF_KATAKANA);
}

bool Session::ConvertToFullASCII(commands::Command* command) {
  return ConvertToTransliteration(command, transliteration::FULL_ASCII);
}

bool Session::ConvertToHalfASCII(commands::Command* command) {
  return ConvertToTransliteration(command, transliteration::HALF_ASCII);
}

bool Session::SwitchKanaType(commands::Command* command) {
  if (!(context_->state() &
        (ImeContext::CONVERSION | ImeContext::COMPOSITION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);

  if (!context_->mutable_converter()->SwitchKanaType(context_->composer())) {
    return false;
  }
  SetSessionState(ImeContext::CONVERSION, context_.get());
  Output(command);
  return true;
}

bool Session::DisplayAsHiragana(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  if (context_->state() == ImeContext::CONVERSION) {
    return ConvertToHiragana(command);
  } else {  // context_->state() == ImeContext::COMPOSITION
    context_->mutable_composer()->SetOutputMode(transliteration::HIRAGANA);
    OutputComposition(command);
    return true;
  }
}

bool Session::DisplayAsFullKatakana(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  if (context_->state() == ImeContext::CONVERSION) {
    return ConvertToFullKatakana(command);
  } else {  // context_->state() == ImeContext::COMPOSITION
    context_->mutable_composer()->SetOutputMode(transliteration::FULL_KATAKANA);
    OutputComposition(command);
    return true;
  }
}

bool Session::DisplayAsHalfKatakana(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  if (context_->state() == ImeContext::CONVERSION) {
    return ConvertToHalfKatakana(command);
  } else {  // context_->state() == ImeContext::COMPOSITION
    context_->mutable_composer()->SetOutputMode(transliteration::HALF_KATAKANA);
    OutputComposition(command);
    return true;
  }
}

bool Session::TranslateFullASCII(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  if (context_->state() == ImeContext::CONVERSION) {
    return ConvertToFullASCII(command);
  } else {  // context_->state() == ImeContext::COMPOSITION
    context_->mutable_composer()->SetOutputMode(
        transliteration::T13n::ToggleFullAsciiTypes(
            context_->composer().GetOutputMode()));
    OutputComposition(command);
    return true;
  }
}

bool Session::TranslateHalfASCII(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  if (context_->state() == ImeContext::CONVERSION) {
    return ConvertToHalfASCII(command);
  } else {  // context_->state() == ImeContext::COMPOSITION
    context_->mutable_composer()->SetOutputMode(
        transliteration::T13n::ToggleHalfAsciiTypes(
            context_->composer().GetOutputMode()));
    OutputComposition(command);
    return true;
  }
}

bool Session::CompositionModeHiragana(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  manyoshu_mode_ = false;
  EnsureIMEIsOn();
  // The temporary mode should not be overridden.
  SwitchInputMode(transliteration::HIRAGANA, context_->mutable_composer());
  context_->mutable_composer()->SetOutputMode(transliteration::HIRAGANA);
  OutputFromState(command);
  return true;
}

bool Session::CompositionModeFullKatakana(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  manyoshu_mode_ = false;
  EnsureIMEIsOn();
  // The temporary mode should not be overridden.
  SwitchInputMode(transliteration::FULL_KATAKANA, context_->mutable_composer());
  context_->mutable_composer()->SetOutputMode(transliteration::FULL_KATAKANA);
  OutputFromState(command);
  return true;
}

bool Session::CompositionModeHalfKatakana(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  manyoshu_mode_ = false;
  EnsureIMEIsOn();
  // The temporary mode should not be overridden.
  SwitchInputMode(transliteration::HALF_KATAKANA, context_->mutable_composer());
  context_->mutable_composer()->SetOutputMode(transliteration::HALF_KATAKANA);
  OutputFromState(command);
  return true;
}

bool Session::CompositionModeFullASCII(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  manyoshu_mode_ = false;
  EnsureIMEIsOn();
  // The temporary mode should not be overridden.
  SwitchInputMode(transliteration::FULL_ASCII, context_->mutable_composer());
  OutputFromState(command);
  return true;
}

bool Session::CompositionModeHalfASCII(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  manyoshu_mode_ = false;
  EnsureIMEIsOn();
  // The temporary mode should not be overridden.
  SwitchInputMode(transliteration::HALF_ASCII, context_->mutable_composer());
  OutputFromState(command);
  return true;
}

bool Session::CompositionModeManyoshu(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  manyoshu_mode_ = true;
  EnsureIMEIsOn();
  SwitchInputMode(transliteration::HIRAGANA, context_->mutable_composer());
  context_->mutable_composer()->SetOutputMode(transliteration::HIRAGANA);
  OutputFromState(command);
  return true;
}

bool Session::ToggleHiraganaKatakana(commands::Command* command) {
  // Right Shift alone toggles Hiragana ↔ Full Katakana during Japanese input.
  if (context_->state() == ImeContext::DIRECT) {
    command->mutable_output()->set_consumed(false);
    OutputFromState(command);
    return true;
  }
  const transliteration::TransliterationType input_mode =
      context_->composer().GetInputMode();
  if (input_mode == transliteration::HALF_ASCII ||
      input_mode == transliteration::FULL_ASCII) {
    command->mutable_output()->set_consumed(false);
    OutputFromState(command);
    return true;
  }
  manyoshu_mode_ = false;
  if (context_->composer().GetInputMode() == transliteration::FULL_KATAKANA) {
    CompositionModeHiragana(command);
  } else {
    CompositionModeFullKatakana(command);
  }
  command->mutable_output()->set_consumed(false);
  return true;
}

bool Session::ToggleManyoshuHiragana(commands::Command* command) {
  // Right Shift alone (or Ctrl+Shift+4) toggles Hiragana ↔ Manyōshū.
  // In Latin / wide Latin (or direct input), pass Shift through to the app.
  if (context_->state() == ImeContext::DIRECT) {
    command->mutable_output()->set_consumed(false);
    OutputFromState(command);
    return true;
  }
  const transliteration::TransliterationType input_mode =
      context_->composer().GetInputMode();
  if (input_mode == transliteration::HALF_ASCII ||
      input_mode == transliteration::FULL_ASCII) {
    command->mutable_output()->set_consumed(false);
    OutputFromState(command);
    return true;
  }
  if (manyoshu_mode_) {
    CompositionModeHiragana(command);
  } else {
    CompositionModeManyoshu(command);
  }
  // Do not consume Right Shift release so the app receives the key-up and
  // modifier state (Shift) is cleared (avoids stuck capitals/selection).
  command->mutable_output()->set_consumed(false);
  return true;
}

bool Session::CompositionModeSwitchKanaType(commands::Command* command) {
  if (context_->state() != ImeContext::PRECOMPOSITION) {
    return DoNothing(command);
  }

  command->mutable_output()->set_consumed(true);

  transliteration::TransliterationType current_type =
      context_->composer().GetInputMode();
  transliteration::TransliterationType next_type;

  switch (current_type) {
    case transliteration::HIRAGANA:
      next_type = transliteration::FULL_KATAKANA;
      break;

    case transliteration::FULL_KATAKANA:
      next_type = transliteration::HALF_KATAKANA;
      break;

    case transliteration::HALF_KATAKANA:
      next_type = transliteration::HIRAGANA;
      break;

    case transliteration::HALF_ASCII:
    case transliteration::FULL_ASCII:
      next_type = current_type;
      break;

    default:
      LOG(ERROR) << "Unknown input mode: " << current_type;
      // don't change input mode
      next_type = current_type;
      break;
  }

  // The temporary mode should not be overridden.
  SwitchInputMode(next_type, context_->mutable_composer());
  if (next_type == transliteration::HIRAGANA ||
      next_type == transliteration::FULL_KATAKANA ||
      next_type == transliteration::HALF_KATAKANA) {
    context_->mutable_composer()->SetOutputMode(next_type);
  }
  OutputFromState(command);
  return true;
}

bool Session::ConvertToHalfWidth(commands::Command* command) {
  if (!(context_->state() &
        (ImeContext::CONVERSION | ImeContext::COMPOSITION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);

  if (!context_->mutable_converter()->ConvertToHalfWidth(
          context_->composer())) {
    return false;
  }
  SetSessionState(ImeContext::CONVERSION, context_.get());
  Output(command);
  return true;
}

bool Session::TranslateHalfWidth(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  if (context_->state() == ImeContext::CONVERSION) {
    return ConvertToHalfWidth(command);
  } else {  // context_->state() == ImeContext::COMPOSITION
    const transliteration::TransliterationType type =
        context_->composer().GetOutputMode();
    if (type == transliteration::HIRAGANA ||
        type == transliteration::FULL_KATAKANA ||
        type == transliteration::HALF_KATAKANA) {
      context_->mutable_composer()->SetOutputMode(
          transliteration::HALF_KATAKANA);
    } else if (type == transliteration::FULL_ASCII) {
      context_->mutable_composer()->SetOutputMode(transliteration::HALF_ASCII);
    } else if (type == transliteration::FULL_ASCII_UPPER) {
      context_->mutable_composer()->SetOutputMode(
          transliteration::HALF_ASCII_UPPER);
    } else if (type == transliteration::FULL_ASCII_LOWER) {
      context_->mutable_composer()->SetOutputMode(
          transliteration::HALF_ASCII_LOWER);
    } else if (type == transliteration::FULL_ASCII_CAPITALIZED) {
      context_->mutable_composer()->SetOutputMode(
          transliteration::HALF_ASCII_CAPITALIZED);
    } else {
      // transliteration::HALF_ASCII_something
      return TranslateHalfASCII(command);
    }
    OutputComposition(command);
    return true;
  }
}

bool Session::LaunchConfigDialog(commands::Command* command) {
  // Do not use DoNothing here: when it calls Output() (composition,
  // conversion, zero-query suggestion, odoriji palette) the launch flag
  // still survives FillOutput, but matching LaunchDictionaryTool keeps the
  // keymap / MaybeSpawnTool path simple and avoids surprising side effects.
  command->mutable_output()->set_launch_tool_mode(
      commands::Output::CONFIG_DIALOG);
  command->mutable_output()->set_consumed(true);
  OutputMode(command);
  return true;
}

bool Session::LaunchDictionaryTool(commands::Command* command) {
  command->mutable_output()->set_launch_tool_mode(
      commands::Output::DICTIONARY_TOOL);
  ClearUndoContext();
  context_->mutable_converter()->Reset();
  context_->mutable_composer()->Reset();
  if (context_->state() != ImeContext::DIRECT) {
    SetSessionState(ImeContext::PRECOMPOSITION, context_.get());
  }
  command->mutable_output()->set_consumed(true);
  OutputMode(command);
  return true;
}

namespace {
void AddWordRegisterReadingCandidateIfNew(
    commands::Output* output, const std::string& reading) {
  if (reading.empty()) {
    return;
  }
  for (int i = 0; i < output->word_register_reading_candidates_size(); ++i) {
    if (output->word_register_reading_candidates(i) == reading) {
      return;
    }
  }
  output->add_word_register_reading_candidates(reading);
}
}  // namespace

bool Session::LaunchWordRegisterDialog(commands::Command* command) {
  commands::Output* const output = command->mutable_output();

  std::string expression;
  std::string stored_reading;
  std::string composer_preedit;
  bool from_history_palette = false;
  if (context_->converter().IsActive() &&
      context_->converter().GetCurrentConversionResult(&expression) &&
      !expression.empty()) {
    from_history_palette = context_->converter().CheckState(
        EngineConverterInterface::SUGGESTION |
        EngineConverterInterface::PREDICTION);
    if (auto* converter = dynamic_cast<engine::EngineConverter*>(
            context_->mutable_converter())) {
      converter->GetFocusedCandidateReadingKey(&stored_reading);
    }
    composer_preedit = context_->composer().GetStringForPreedit();
    composer_preedit.erase(std::remove(composer_preedit.begin(),
                                       composer_preedit.end(), '|'),
                            composer_preedit.end());
  } else if (!last_committed_expression_.empty()) {
    expression = last_committed_expression_;
    stored_reading = last_committed_reading_;
  }

  ClearUndoContext();
  context_->mutable_converter()->Reset();
  context_->mutable_composer()->Reset();
  if (context_->state() != ImeContext::DIRECT) {
    SetSessionState(ImeContext::PRECOMPOSITION, context_.get());
  }

  output->set_launch_tool_mode(commands::Output::WORD_REGISTER_DIALOG);
  output->set_consumed(true);
  if (!expression.empty()) {
    output->set_word_register_expression(expression);
    if (from_history_palette) {
      // History/prediction palette: use the reading stored with the candidate,
      // not the partial query the user is currently typing (e.g. "だい").
      AddWordRegisterReadingCandidateIfNew(output, stored_reading);
      if (stored_reading.empty()) {
        AddWordRegisterReadingCandidateIfNew(output, composer_preedit);
      }
    } else {
      AddWordRegisterReadingCandidateIfNew(output, composer_preedit);
      AddWordRegisterReadingCandidateIfNew(output, stored_reading);
    }
  }
  OutputMode(command);
  return true;
}

bool Session::UndoOrRewind(commands::Command* command) {
  // Undo is prioritized over rewind otherwise the undo operation for
  // partial commit doesn't work (rewind always consumes the event).
  if (HasUndoContext()) {
    return Undo(command);
  }

  // Rewind if the state is in composition.
  if (!(context_->state() & ImeContext::COMPOSITION)) {
    // Mozc decoder doesn't do anything for UNDO_OR_REWIND.
    // Echo back the event to the client to give it a chance to delegate
    // undo operation to the app.
    return EchoBack(command);
  }

  command->mutable_output()->set_consumed(true);
  context_->mutable_composer()->InsertCommandCharacter(
      composer::Composer::REWIND);
  ClearUndoContext();

  // InsertCommandCharacter method updates the preedit text
  // so we need to update suggest candidates.
  if (Suggest(command->input())) {
    Output(command);
    return true;
  }
  OutputComposition(command);
  return true;
}

bool Session::StopKeyToggling(commands::Command* command) {
  if (!(context_->state() & ImeContext::COMPOSITION)) {
    return DoNothing(command);
  }

  command->mutable_output()->set_consumed(true);
  context_->mutable_composer()->InsertCommandCharacter(
      composer::Composer::STOP_KEY_TOGGLING);
  ClearUndoContext();

  // Since the output should not be changed on STOP_KEY_TOGGLING,
  // The last output is used instead of calling the converter operations.
  Output(command);
  return true;
}

bool Session::ToggleAlphanumericMode(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  context_->mutable_composer()->ToggleInputMode();

  OutputFromState(command);
  return true;
}

bool Session::ToggleHiraganaDirect(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  if (context_->state() == ImeContext::DIRECT) {
    return CompositionModeHiragana(command);
  }
  return IMEOff(command);
}

bool Session::ToggleLeftShiftDirect(commands::Command* command) {
  if (context_->GetConfig().disable_left_shift_direct_toggle()) {
    command->mutable_output()->set_consumed(false);
    OutputFromState(command);
    return true;
  }
  if (left_shift_mode_lock_) {
    command->mutable_output()->set_consumed(false);
    OutputFromState(command);
    return true;
  }

  const commands::CompositionMode visible =
      VisibleCompositionModeForLeftShift(*command, *context_, manyoshu_mode_);

  if (context_->state() == ImeContext::DIRECT) {
    if (!IsLeftShiftDirectEligibleMode(saved_japanese_mode_) ||
        saved_japanese_mode_ == commands::DIRECT) {
      command->mutable_output()->set_consumed(false);
      OutputFromState(command);
      return true;
    }
    command->mutable_output()->set_consumed(true);
    ClearUndoContext();
    SetSessionState(ImeContext::PRECOMPOSITION, context_.get());
    manyoshu_mode_ = (saved_japanese_mode_ == commands::MANYOSHU);
    ApplyCompositionMode(saved_japanese_mode_, context_->mutable_composer());
    OutputFromState(command);
    return true;
  }

  if (!IsLeftShiftDirectEligibleMode(visible)) {
    command->mutable_output()->set_consumed(false);
    OutputFromState(command);
    return true;
  }

  saved_japanese_mode_ = visible;
  // IMEOff() reads manyoshu_mode_ (via OutputMode) to report the mode being
  // left in status(); clear it only after that so a Manyoshu->Direct toggle
  // still reports MANYOSHU (matching saved_japanese_mode_) instead of the
  // underlying Hiragana composer mode.
  IMEOff(command);
  manyoshu_mode_ = false;
  // Do not consume Left Shift release so the app receives the key-up.
  command->mutable_output()->set_consumed(false);
  return true;
}

bool Session::ToggleLeftShiftModeLock(commands::Command* command) {
  // An engaged lock must always be clearable: the lock is persisted across
  // sessions and layout switches, so the mode the client reports now (e.g.
  // half-width alphanumeric after an Eisu key) or a config change since may
  // make the eligibility checks below fail, leaving the user stuck.
  if (left_shift_mode_lock_) {
    command->mutable_output()->set_consumed(true);
    left_shift_mode_lock_ = false;
    PersistLeftShiftDirectLock(false);
    OutputFromState(command);
    return true;
  }
  if (context_->GetConfig().disable_left_shift_direct_toggle()) {
    command->mutable_output()->set_consumed(false);
    OutputFromState(command);
    return true;
  }
  const commands::CompositionMode visible =
      VisibleCompositionModeForLeftShift(*command, *context_, manyoshu_mode_);
  if (!IsLeftShiftDirectEligibleMode(visible)) {
    command->mutable_output()->set_consumed(false);
    OutputFromState(command);
    return true;
  }
  command->mutable_output()->set_consumed(true);
  left_shift_mode_lock_ = !left_shift_mode_lock_;
  PersistLeftShiftDirectLock(left_shift_mode_lock_);
  OutputFromState(command);
  return true;
}

bool Session::ToggleLeftShiftModeLockAnyState(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  left_shift_mode_lock_ = !left_shift_mode_lock_;
  PersistLeftShiftDirectLock(left_shift_mode_lock_);
  OutputFromState(command);
  return true;
}

namespace {
// Two Left Shift taps closer together than this count as a double tap. Long
// enough to be comfortable, short enough that two *deliberate* mode toggles
// are never merged -- toggling twice in under half a second is a no-op anyway.
constexpr absl::Duration kLeftShiftDoubleTapWindow = absl::Milliseconds(500);
}  // namespace

bool Session::HandleLeftShiftTap(commands::Command* command) {
  const absl::Time now = context_->last_command_time();
  const absl::Time previous = last_left_shift_tap_time_;
  last_left_shift_tap_time_ = now;

  if (previous == absl::InfinitePast() ||
      now - previous > kLeftShiftDoubleTapWindow) {
    return ToggleLeftShiftDirect(command);
  }

  // Second tap of a pair. Reset so a third tap starts a fresh pair instead of
  // pairing with this one.
  last_left_shift_tap_time_ = absl::InfinitePast();
  if (!left_shift_mode_lock_) {
    // Currently unlocked, so the first tap of the pair already flipped the
    // mode. Flip it back, so that a double tap locks the mode the user was
    // actually in rather than the one they just bounced through. When already
    // locked the first tap was a no-op (ToggleLeftShiftDirect returns early),
    // so there is nothing to undo.
    ToggleLeftShiftDirect(command);
  }
  return ToggleLeftShiftModeLock(command);
}

bool Session::ToggleTraditionalKanji(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  config::Config config = config::ConfigHandler::GetCopiedConfig();
  config.set_use_traditional_kanji(!config.use_traditional_kanji());
  config::ConfigHandler::SetConfig(std::move(config));
  context_->SetConfig(config::ConfigHandler::GetSharedConfig());
  // Return updated config so clients (e.g. IBus property) can sync UI state.
  *command->mutable_output()->mutable_config() =
      config::ConfigHandler::GetCopiedConfig();
  // Kyū/shin applies on the next conversion; avoid PopOutput/OpenCC here (can
  // freeze clients when the toolbar or Ctrl+Shift+3/F toggles during conversion).
  OutputComposition(command);
  return true;
}

bool Session::ToggleLiveConversion(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  config::Config config = config::ConfigHandler::GetCopiedConfig();
  config.set_use_live_conversion(!config.use_live_conversion());
  config::ConfigHandler::SetConfig(std::move(config));
  context_->SetConfig(config::ConfigHandler::GetSharedConfig());
  *command->mutable_output()->mutable_config() =
      config::ConfigHandler::GetCopiedConfig();
  // Live rewrite applies on the next keystroke; keep the toggle path light
  // (same freeze-avoidance pattern as ToggleTraditionalKanji).
  OutputComposition(command);
  return true;
}

bool Session::TogglePrivacyMode(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  const bool enable_privacy =
      !config::ConfigHandler::GetSharedConfig()->incognito_mode();
  config::ConfigHandler::SetIncognitoModeInMemory(enable_privacy);
  context_->SetConfig(config::ConfigHandler::GetSharedConfig());
  *command->mutable_output()->mutable_config() =
      config::ConfigHandler::GetCopiedConfig();
  OutputFromState(command);
  return true;
}

bool Session::ShowOdorijiPalette(commands::Command* command) {
  // In Direct input nothing consumes the palette's selection, so it would just
  // follow the cursor until the mode changed.
  if (context_->state() == ImeContext::DIRECT) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  OdorijiPalette::Show(&odoriji_palette_visible_, &odoriji_focused_index_);
  Output(command);
  return true;
}

bool Session::InsertOdorijiDefault(commands::Command* command) {
  // Optional |id|: Symbols Palette Odoriji tab sends the clicked index so the
  // character is inserted and becomes the new Ctrl+Shift+1 default. Without
  // |id|, insert the current default (Ctrl+Shift+1). Uses CommitStringDirectly
  // so this works in Direct input too — the old SHOW+SUBMIT path needed the
  // odoriji candidate window armed, which Direct no longer does.
  if (command->input().command().has_id()) {
    const int id = command->input().command().id();
    if (id >= 0 && static_cast<size_t>(id) < OdorijiPalette::kCount) {
      odoriji_default_index_ = id;
    }
  }
  const absl::string_view text = OdorijiPalette::GetCharacter(
      static_cast<size_t>(odoriji_default_index_));
  CommitStringDirectly(text, text, command);
  return true;
}

namespace {
// U+00AF MACRON. Shown as a one-character preedit while the macron dead key
// is armed. This used to be U+25CC DOTTED CIRCLE + U+0304 COMBINING MACRON,
// the textbook way to display a diacritic with no base character, but on
// Windows the dotted circle renders at full glyph size next to the bar rather
// than under it -- visually a big circle followed by a stray macron. The
// spacing macron is a single glyph, present in every Latin-1 font, and reads
// as "a macron is waiting" on its own.
constexpr absl::string_view kMacronPendingPlaceholder = "\xC2\xAF";

void SetMacronPendingPreedit(commands::Command* command) {
  commands::Preedit* preedit = command->mutable_output()->mutable_preedit();
  preedit->Clear();
  preedit->set_cursor(1);
  commands::Preedit::Segment* segment = preedit->add_segment();
  segment->set_annotation(commands::Preedit::Segment::UNDERLINE);
  segment->set_value(std::string(kMacronPendingPlaceholder));
  segment->set_value_length(1);
}
}  // namespace

bool Session::IsMacronEligibleContext() const {
  // Direct input only. InsertMacronVowel itself also accepts ASCII composition
  // modes, but there Right Shift alone is deliberately passed through to the
  // application (see RightShiftAloneIgnoresAsciiCompositionMode), so the dead
  // key is not armed from a tap in those modes.
  return context_->state() == ImeContext::DIRECT;
}

bool Session::ArmMacronDeadKey(commands::Command* command) {
  macron_dead_key_pending_ = true;
  // OutputFromState first so mode/status are populated, then overwrite the
  // preedit with the placeholder: in Direct input there is no composer preedit
  // to build on, so the placeholder is synthesized rather than composed.
  OutputFromState(command);
  SetMacronPendingPreedit(command);
  command->mutable_output()->set_consumed(true);
  return true;
}

bool Session::CancelMacronDeadKey(commands::Command* command) {
  macron_dead_key_pending_ = false;
  // OutputFromState emits an empty preedit here, which clears the placeholder.
  OutputFromState(command);
  command->mutable_output()->set_consumed(true);
  return true;
}

bool Session::InsertMacronVowel(commands::Command* command) {
  // In Direct input, always allow macron; in other states require ASCII mode.
  if (context_->state() != ImeContext::DIRECT) {
    const transliteration::TransliterationType mode =
        context_->composer().GetInputMode();
    if (mode != transliteration::HALF_ASCII && mode != transliteration::FULL_ASCII) {
      return InsertCharacter(command);
    }
  }
  if (!command->input().has_key() || !command->input().key().has_key_code()) {
    return InsertCharacter(command);
  }
  const uint32_t code = command->input().key().key_code();
  // UTF-8 bytes for macron vowels (avoid u8"" to stay compatible with C++20 char8_t).
  const char* macron = nullptr;
  switch (code) {
    case 'a': macron = "\xC4\x81"; break;   // ā U+0101
    case 'e': macron = "\xC4\x93"; break;   // ē U+0113
    case 'i': macron = "\xC4\xAB"; break;   // ī U+012B
    case 'o': macron = "\xC5\x8D"; break;   // ō U+014D
    case 'u': macron = "\xC5\xAB"; break;   // ū U+016B
    case 'A': macron = "\xC4\x80"; break;   // Ā U+0100
    case 'E': macron = "\xC4\x92"; break;   // Ē U+0112
    case 'I': macron = "\xC4\xAA"; break;   // Ī U+012A
    case 'O': macron = "\xC5\x8C"; break;   // Ō U+014C
    case 'U': macron = "\xC5\xAA"; break;   // Ū U+016A
    default: return InsertCharacter(command);
  }
  absl::string_view s(macron);
  CommitStringDirectly(s, s, command);
  return true;
}

bool Session::InsertSymbolText(commands::Command* command) {
  // marinaMoji: Symbols Palette (Kaeriten/Symbols/User tabs) commit. Unlike
  // InsertMacronVowel, any non-empty text is accepted as-is -- the palette
  // is the source of truth for what's offered, not this method.
  const absl::string_view text = command->input().command().text();
  if (text.empty()) {
    command->mutable_output()->set_consumed(false);
    return false;
  }
  CommitStringDirectly(text, text, command);
  return true;
}

bool Session::ToggleFullHalfWidth(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  const transliteration::TransliterationType mode =
      context_->composer().GetOutputMode();
  if (context_->state() == ImeContext::CONVERSION) {
    if (transliteration::T13n::IsInFullAsciiTypes(mode)) {
      return ConvertToHalfASCII(command);
    }
    if (transliteration::T13n::IsInHalfAsciiTypes(mode)) {
      return ConvertToFullASCII(command);
    }
    OutputFromState(command);
    return true;
  }
  if (context_->state() == ImeContext::COMPOSITION ||
      context_->state() == ImeContext::PRECOMPOSITION) {
    if (transliteration::T13n::IsInFullAsciiTypes(mode)) {
      context_->mutable_composer()->SetOutputMode(
          transliteration::T13n::ToggleHalfAsciiTypes(mode));
      OutputComposition(command);
      return true;
    }
    if (transliteration::T13n::IsInHalfAsciiTypes(mode)) {
      context_->mutable_composer()->SetOutputMode(
          transliteration::T13n::ToggleFullAsciiTypes(mode));
      OutputComposition(command);
      return true;
    }
  }
  OutputFromState(command);
  return true;
}

bool Session::DeleteCandidateFromHistory(commands::Command* command) {
  std::optional<int> id = std::nullopt;
  if (command->input().has_command() && command->input().command().has_id()) {
    id = command->input().command().id();
  }
  if (!context_->mutable_converter()->DeleteCandidateFromHistory(id)) {
    return DoNothing(command);
  }
  return ConvertCancel(command);
}

bool Session::Convert(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  const std::string composition = context_->composer().GetQueryForConversion();

  // TODO(komatsu): Make a function like ConvertOrSpace.
  // Handle a space key on the ASCII composition mode.
  if (context_->state() == ImeContext::COMPOSITION &&
      (context_->composer().GetInputMode() == transliteration::HALF_ASCII ||
       context_->composer().GetInputMode() == transliteration::FULL_ASCII) &&
      command->input().key().has_special_key() &&
      command->input().key().special_key() == commands::KeyEvent::SPACE) {
    // TODO(komatsu): Consider FullWidth Space too.
    if (!composition.ends_with(' ') ||
        context_->composer().GetLength() != context_->composer().GetCursor()) {
      if (context_->GetRequest().space_on_alphanumeric() ==
          commands::Request::COMMIT) {
        // Space is committed with the composition
        context_->mutable_composer()->InsertCharacterPreedit(" ");
        // Don't push the context to the undo context here.
        // It'll be done in Commit() below.
        return Commit(command);
      } else {
        // SPACE_OR_CONVERT_KEEPING_COMPOSITION or
        // SPACE_OR_CONVERT_COMMITTING_COMPOSITION.

        // If the last character is not space, space is inserted to the
        // composition.
        command->mutable_input()->mutable_key()->set_key_code(' ');
        return InsertCharacter(command);
      }
    }

    if (!composition.empty()) {
      DCHECK_EQ(' ', composition[composition.size() - 1]);
      // Delete the last space.
      context_->mutable_composer()->Backspace();
      ClearUndoContext();
    }
  }

  if (!context_->mutable_converter()->Convert(context_->composer(),
                                              context_->client_context())) {
    LOG(ERROR) << "Conversion failed for some reasons.";
    OutputComposition(command);
    return true;
  }

  SetSessionState(ImeContext::CONVERSION, context_.get());
  if (manyoshu_mode_) {
    ManyoshuSkipDuplicateFocusIfNeeded(context_->mutable_converter(),
                                       context_->composer());
  }
  Output(command);
  return true;
}

bool Session::ConvertWithoutHistory(commands::Command* command) {
  command->mutable_output()->set_consumed(true);

  ConversionPreferences preferences =
      context_->converter().conversion_preferences();
  preferences.use_history = false;
  if (!context_->mutable_converter()->Convert(
          context_->composer(), context_->client_context(), preferences)) {
    LOG(ERROR) << "Conversion failed for some reasons.";
    OutputComposition(command);
    return true;
  }

  SetSessionState(ImeContext::CONVERSION, context_.get());
  if (manyoshu_mode_) {
    ManyoshuSkipDuplicateFocusIfNeeded(context_->mutable_converter(),
                                       context_->composer());
  }
  Output(command);
  return true;
}

bool Session::CommitIfPassword(commands::Command* command) {
  if (context_->composer().GetInputFieldType() == commands::Context::PASSWORD) {
    CommitCompositionDirectly(command);
    return true;
  }
  return false;
}

bool Session::MoveCursorRight(commands::Command* command) {
  // In future, we may want to change the strategy of committing, to support
  // more flexible behavior.
  // - If the composing text has some "pending toggling character(s) at the
  //   end", we'd like to "fix" the toggling state, but not to commit.
  // - Otherwise (i.e. if there is no such character(s)), we'd like to commit
  //   (considering the use cases, probably we'd like to apply it only for
  //   alphabet mode).
  // Before supporting it, we'll need to support auto fixing by waiting
  // a period. Also, it is necessary to support displaying the current toggling
  // state (otherwise, users would be confused).
  // So, to keep users out from such confusion, we only commit if the current
  // composing mode doesn't has toggling state. Clients has the responsibility
  // to check if the keyboard has toggling state or not. Note that the server
  // should know the current table has toggling state or not. However,
  // a client may NOT want to auto committing even if the composition mode
  // doesn't have the toggling state, so the server just relies on the flag
  // passed from the client.
  // TODO(hidehiko): Support it, when it is prioritized.
  if (context_->GetRequest().crossing_edge_behavior() ==
          commands::Request::COMMIT_WITHOUT_CONSUMING &&
      context_->composer().GetLength() == context_->composer().GetCursor()) {
    Commit(command);

    // Do not consume.
    command->mutable_output()->set_consumed(false);
    return true;
  }

  command->mutable_output()->set_consumed(true);
  if (CommitIfPassword(command)) {
    return true;
  }
  context_->mutable_composer()->MoveCursorRight();
  ClearUndoContext();
  if (Suggest(command->input())) {
    Output(command);
    return true;
  }
  OutputComposition(command);
  return true;
}

bool Session::MoveCursorLeft(commands::Command* command) {
  if (context_->GetRequest().crossing_edge_behavior() ==
          commands::Request::COMMIT_WITHOUT_CONSUMING &&
      context_->composer().GetCursor() == 0) {
    CommitNotTriggeringZeroQuerySuggest(command);

    // Move the cursor to the beginning of the values.
    command->mutable_output()->mutable_result()->set_cursor_offset(
        -static_cast<int32_t>(
            Util::CharsLen(command->output().result().value())));

    // Do not consume.
    command->mutable_output()->set_consumed(false);
    return true;
  }

  command->mutable_output()->set_consumed(true);
  if (CommitIfPassword(command)) {
    return true;
  }
  context_->mutable_composer()->MoveCursorLeft();
  ClearUndoContext();
  if (Suggest(command->input())) {
    Output(command);
    return true;
  }
  OutputComposition(command);
  return true;
}

bool Session::MoveCursorToEnd(commands::Command* command) {
  return MoveCursorToEndInternal(command, true);
}

bool Session::MoveCursorToEndInternal(commands::Command* command,
                                      bool clear_undo) {
  command->mutable_output()->set_consumed(true);
  if (CommitIfPassword(command)) {
    return true;
  }
  context_->mutable_composer()->MoveCursorToEnd();
  if (clear_undo) {
    ClearUndoContext();
  }
  if (Suggest(command->input())) {
    Output(command);
    return true;
  }
  OutputComposition(command);
  return true;
}

bool Session::MoveCursorTo(commands::Command* command) {
  // This method moves the cursor *inside* the composition text.
  // Therefore on PRECOMPOSITION state, where there is no composition text,
  // this method shouldn't consume the event but send back it to the client.
  if (context_->state() == ImeContext::PRECOMPOSITION) {
    return EchoBack(command);
  }
  if (context_->state() != ImeContext::COMPOSITION) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  if (CommitIfPassword(command)) {
    return true;
  }
  context_->mutable_composer()->MoveCursorTo(
      command->input().command().cursor_position());
  ClearUndoContext();
  if (Suggest(command->input())) {
    Output(command);
    return true;
  }
  OutputComposition(command);
  return true;
}

bool Session::MoveCursorToBeginning(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  if (CommitIfPassword(command)) {
    return true;
  }
  context_->mutable_composer()->MoveCursorToBeginning();
  ClearUndoContext();
  if (Suggest(command->input())) {
    Output(command);
    return true;
  }
  OutputComposition(command);
  return true;
}

bool Session::Delete(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  context_->mutable_composer()->Delete();
  ClearUndoContext();
  if (context_->mutable_composer()->Empty()) {
    SetStateToPredompositionAndCancel(context_.get());
    Output(command);
  } else if (Suggest(command->input())) {
    Output(command);
  } else {
    OutputComposition(command);
  }
  return true;
}

bool Session::Backspace(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  context_->mutable_composer()->Backspace();
  ClearUndoContext();
  if (context_->mutable_composer()->Empty()) {
    SetStateToPredompositionAndCancel(context_.get());
    Output(command);
  } else if (Suggest(command->input())) {
    Output(command);
  } else {
    OutputComposition(command);
  }
  return true;
}

bool Session::SegmentFocusRight(commands::Command* command) {
  if (!(context_->state() & (ImeContext::CONVERSION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  context_->mutable_converter()->SegmentFocusRight();
  Output(command);
  return true;
}

bool Session::SegmentFocusLast(commands::Command* command) {
  if (!(context_->state() & (ImeContext::CONVERSION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  context_->mutable_converter()->SegmentFocusLast();
  Output(command);
  return true;
}

bool Session::SegmentFocusLeft(commands::Command* command) {
  if (!(context_->state() & (ImeContext::CONVERSION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  context_->mutable_converter()->SegmentFocusLeft();
  Output(command);
  return true;
}

bool Session::SegmentFocusLeftEdge(commands::Command* command) {
  if (!(context_->state() & (ImeContext::CONVERSION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  context_->mutable_converter()->SegmentFocusLeftEdge();
  Output(command);
  return true;
}

bool Session::SegmentWidthExpand(commands::Command* command) {
  if (!(context_->state() & (ImeContext::CONVERSION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  context_->mutable_converter()->SegmentWidthExpand(context_->composer());
  Output(command);
  return true;
}

bool Session::SegmentWidthShrink(commands::Command* command) {
  if (!(context_->state() & (ImeContext::CONVERSION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  context_->mutable_converter()->SegmentWidthShrink(context_->composer());
  Output(command);
  return true;
}

bool Session::ReportBug(commands::Command* command) {
  return DoNothing(command);
}

bool Session::ConvertNext(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  // The first Enter of two-step commit closed the list without changing the
  // candidate. Space opens that same list again. The Space after that moves
  // to the next candidate, as it does when two-step commit is off.
  if (two_step_candidate_dismissed_ &&
      context_->state() == ImeContext::CONVERSION) {
    two_step_candidate_dismissed_ = false;
    context_->mutable_converter()->SetCandidateListVisible(true);
    Output(command);
    return true;
  }
  if (manyoshu_mode_) {
    ManyoshuCandidateNext(context_->mutable_converter(), context_->composer());
  } else {
    context_->mutable_converter()->CandidateNext(context_->composer());
  }
  Output(command);
  return true;
}

bool Session::ConvertNextPage(commands::Command* command) {
  if (!(context_->state() & (ImeContext::CONVERSION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  if (manyoshu_mode_) {
    ManyoshuCandidateNextPage(context_->mutable_converter(),
                              context_->composer());
  } else {
    context_->mutable_converter()->CandidateNextPage();
  }
  Output(command);
  return true;
}

bool Session::ConvertPrev(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  if (manyoshu_mode_) {
    ManyoshuCandidatePrev(context_->mutable_converter());
  } else {
    context_->mutable_converter()->CandidatePrev();
  }
  Output(command);
  return true;
}

bool Session::ConvertPrevPage(commands::Command* command) {
  if (!(context_->state() & (ImeContext::CONVERSION))) {
    return DoNothing(command);
  }
  command->mutable_output()->set_consumed(true);
  if (manyoshu_mode_) {
    ManyoshuCandidatePrevPage(context_->mutable_converter(),
                              context_->composer());
  } else {
    context_->mutable_converter()->CandidatePrevPage();
  }
  Output(command);
  return true;
}

bool Session::ConvertCancel(commands::Command* command) {
  command->mutable_output()->set_consumed(true);

  // Related/components: one Escape dismisses the palette and leaves the
  // original selection in the application (no composition to fall back to).
  if (keep_app_selection_) {
    keep_app_selection_ = false;
    context_->mutable_composer()->set_source_text("");
    SetStateToPredompositionAndCancel(context_.get());
    Output(command);
    return true;
  }

  SetSessionState(ImeContext::COMPOSITION, context_.get());
  context_->mutable_converter()->Cancel();
  if (Suggest(command->input())) {
    Output(command);
  } else {
    OutputComposition(command);
  }
  return true;
}

bool Session::PredictAndConvert(commands::Command* command) {
  if (context_->state() == ImeContext::CONVERSION) {
    return ConvertNext(command);
  }

  command->mutable_output()->set_consumed(true);
  if (context_->mutable_converter()->Predict(context_->composer(),
                                             context_->client_context())) {
    SetSessionState(ImeContext::CONVERSION, context_.get());
    Output(command);
  } else {
    OutputComposition(command);
  }
  return true;
}

namespace {
// UTF-8 for 々 (U+3005 iteration mark), used in dictionary candidates/results.
constexpr char kOdorijiIterationMark[] = "\xe3\x80\x85";

void ReplaceOdorijiInCandidateWindow(commands::CandidateWindow* cw,
                                     absl::string_view replacement) {
  if (!cw) return;
  for (int i = 0; i < cw->candidate_size(); ++i) {
    std::string value = absl::StrReplaceAll(
        cw->candidate(i).value(),
        {{kOdorijiIterationMark, replacement}});
    cw->mutable_candidate(i)->set_value(std::move(value));
  }
  if (cw->has_sub_candidate_window()) {
    ReplaceOdorijiInCandidateWindow(cw->mutable_sub_candidate_window(),
                                    replacement);
  }
}

void ReplaceOdorijiInOutput(commands::Output* output, int default_index) {
  if (!output) return;
  absl::string_view replacement(
      OdorijiPalette::GetCharacter(static_cast<size_t>(default_index)));
  // Preedit: composition shown after candidate selection, before Enter (stage between selection and commit).
  if (output->has_preedit()) {
    commands::Preedit* preedit = output->mutable_preedit();
    for (int i = 0; i < preedit->segment_size(); ++i) {
      std::string value = absl::StrReplaceAll(
          preedit->segment(i).value(),
          {{kOdorijiIterationMark, replacement}});
      preedit->mutable_segment(i)->set_value(std::move(value));
    }
  }
  if (output->has_result()) {
    std::string value = absl::StrReplaceAll(
        output->result().value(),
        {{kOdorijiIterationMark, replacement}});
    output->mutable_result()->set_value(std::move(value));
  }
  if (output->has_candidate_window()) {
    ReplaceOdorijiInCandidateWindow(output->mutable_candidate_window(),
                                    replacement);
  }
}
}  // namespace

void Session::OutputFromState(commands::Command* command) {
  if (context_->state() == ImeContext::DIRECT) {
    OutputMode(command);
    return;
  }
  Output(command);
}

void Session::Output(commands::Command* command) {
  OutputMode(command);
  context_->mutable_converter()->PopOutput(context_->composer(),
                                           command->mutable_output());
  if (odoriji_palette_visible_) {
    OdorijiPalette::OverlayOutput(command->mutable_output(),
                                  odoriji_focused_index_);
  }
  // Manyōshū: katakana-ize remaining kana only. Live-conversion kanji in the
  // preedit is left alone (HiraganaToKatakana does not touch kanji).
  if (manyoshu_mode_) {
    ApplyManyoshuDisplayConversion(command->mutable_output());
  }
  // Replace 々 (iteration mark) in dictionary candidates and results with the
  // user's default odoriji from the Odoriji Palette (like manyoshu display conversion).
  // Skip when the odoriji palette is visible so we don't alter the palette's own list.
  if (!odoriji_palette_visible_) {
    ReplaceOdorijiInOutput(command->mutable_output(), odoriji_default_index_);
  }
  // Related/components: keep the document selection visible. A replacing
  // preedit would hide or duplicate it; clients delete only on commit.
  if (keep_app_selection_) {
    command->mutable_output()->clear_preedit();
  }
}

void Session::OutputMode(commands::Command* command) const {
  const commands::CompositionMode mode = manyoshu_mode_
      ? commands::MANYOSHU
      : ToCompositionMode(context_->composer().GetInputMode());
  // Manyōshū keeps the composer in hiragana (display conversion only). Clients
  // that treat comeback_mode as the TSF/logical mode would otherwise keep
  // reporting HIRAGANA after a Katakana pick, so the indicator only updates
  // on the next keystroke. Hiragana/katakana proper change the composer, so
  // they already flip comeback_mode immediately.
  const commands::CompositionMode comeback_mode =
      manyoshu_mode_
          ? commands::MANYOSHU
          : ToCompositionMode(context_->composer().GetComebackInputMode());

  commands::Output* output = command->mutable_output();
  commands::Status* status = output->mutable_status();
  if (context_->state() == ImeContext::DIRECT) {
    output->set_mode(commands::DIRECT);
    status->set_activated(false);
  } else {
    output->set_mode(mode);
    status->set_activated(true);
  }
  // Keep the selected composition mode in status even while the IME is
  // inactive. Clients use |activated| to determine whether composition is
  // enabled and |mode| to display the mode that will be restored on re-enable.
  status->set_mode(mode);
  status->set_comeback_mode(comeback_mode);
  status->set_left_shift_direct_lock(left_shift_mode_lock_);
  status->set_use_traditional_kanji(
      config::ConfigHandler::GetSharedConfig()->use_traditional_kanji());
  status->set_use_live_conversion(
      config::ConfigHandler::GetSharedConfig()->use_live_conversion());
}

void Session::OutputComposition(commands::Command* command) const {
  OutputMode(command);
  context_->converter().FillPreedit(
      context_->composer(), command->mutable_output()->mutable_preedit());
  if (manyoshu_mode_) {
    ApplyManyoshuDisplayConversion(command->mutable_output());
  }
}

void Session::OutputKey(commands::Command* command) const {
  OutputMode(command);
  commands::KeyEvent* key = command->mutable_output()->mutable_key();
  *key = command->input().key();
}

namespace {
// return
// ((key_code == static_cast<uint32_t>('.') ||
//       key_string == "." || key_string == "．" ||
//   key_string == "。" || key_string == "｡") &&
//  (config.auto_conversion_key() &
//   config::Config::AUTO_CONVERSION_KUTEN)) ||
// ((key_code == static_cast<uint32_t>(',') ||
//       key_string == "," || key_string == "，" ||
//   key_string == "、" || key_string == "､") &&
//  (config.auto_conversion_key() &
//   config::Config::AUTO_CONVERSION_TOUTEN)) ||
// ((key_code == static_cast<uint32_t>('?') ||
//   key_string == "?" || key_string == "？") &&
//  (config.auto_conversion_key() &
//   config::Config::AUTO_CONVERSION_QUESTION_MARK)) ||
// ((key_code == static_cast<uint32_t>('!') ||
//   key_string == "!" || key_string == "！") &&
//  (config.auto_conversion_key() &
//   config::Config::AUTO_CONVERSION_EXCLAMATION_MARK));
bool IsValidKey(const config::Config& config, const uint32_t key_code,
                absl::string_view key_string) {
  return (((key_code == static_cast<uint32_t>('.') && key_string.empty()) ||
           key_string == "." || key_string == "．" || key_string == "。" ||
           key_string == "｡") &&
          (config.auto_conversion_key() &
           config::Config::AUTO_CONVERSION_KUTEN)) ||
         (((key_code == static_cast<uint32_t>(',') && key_string.empty()) ||
           key_string == "," || key_string == "，" || key_string == "、" ||
           key_string == "､") &&
          (config.auto_conversion_key() &
           config::Config::AUTO_CONVERSION_TOUTEN)) ||
         (((key_code == static_cast<uint32_t>('?') && key_string.empty()) ||
           key_string == "?" || key_string == "？") &&
          (config.auto_conversion_key() &
           config::Config::AUTO_CONVERSION_QUESTION_MARK)) ||
         (((key_code == static_cast<uint32_t>('!') && key_string.empty()) ||
           key_string == "!" || key_string == "！") &&
          (config.auto_conversion_key() &
           config::Config::AUTO_CONVERSION_EXCLAMATION_MARK));
}
}  // namespace

bool Session::CanStartAutoConversion(
    const commands::KeyEvent& key_event) const {
  if (!context_->GetConfig().use_auto_conversion()) {
    return false;
  }

  // Disable if the input comes from non-standard user keyboards, like numpad.
  // http://b/issue?id=2932067
  if (key_event.input_style() != commands::KeyEvent::FOLLOW_MODE) {
    return false;
  }

  // This is a tentative workaround for the bug http://b/issue?id=2932028
  // When user types <Shift Down>O<Shift Up>racle<Shift Down>!<Shift Up>,
  // The final "!" must be half-width, however, due to the limitation
  // of converter interface, we don't have a good way to change it halfwidth, as
  // the default preference of "!" is fullwidth. Basically, the converter is
  // not composition-mode-aware.
  // We simply disable the auto conversion feature if the mode is ASCII.
  // We conclude that disabling this feature is better in this situation.
  // TODO(taku): fix the behavior. Converter module needs to be fixed.
  if (key_event.mode() == commands::HALF_ASCII ||
      key_event.mode() == commands::FULL_ASCII) {
    return false;
  }

  // We should NOT check key_string. http://b/issue?id=3217992

  // Auto conversion is not triggered if the composition is empty or
  // only one character, or the cursor is not in the end of the
  // composition.
  const size_t length = context_->composer().GetLength();
  if (length <= 1 || length != context_->composer().GetCursor()) {
    return false;
  }

  const uint32_t key_code = key_event.key_code();

  const std::string preedit = context_->composer().GetStringForPreedit();
  const absl::string_view last_char =
      Util::Utf8SubString(preedit, length - 1, 1);
  if (last_char.empty()) {
    return false;
  }

  // Check last character as user may change romaji table,
  // For instance, if user assigns "." as "foo", we don't
  // want to invoke auto_conversion.
  if (!IsValidKey(context_->GetConfig(), key_code, last_char)) {
    return false;
  }

  // Check the previous character of last_character.
  // when |last_prev_char| is number, we don't invoke auto_conversion
  // if the same invoke key is repeated, do not conversion.
  // http://b/issue?id=2932118
  const absl::string_view last_prev_char =
      Util::Utf8SubString(preedit, length - 2, 1);
  if (last_prev_char.empty() || last_prev_char == last_char ||
      Util::NUMBER == Util::GetScriptType(last_prev_char)) {
    return false;
  }

  return true;
}

void Session::UpdateTime() {
  context_->set_last_command_time(Clock::GetAbslTime());
}

void Session::TransformInput(commands::Input* input) {
  if (input->has_key()) {
    context_->key_event_transformer().TransformKeyEvent(input->mutable_key());
  }
}

bool Session::SwitchInputFieldType(commands::Command* command) {
  command->mutable_output()->set_consumed(true);
  context_->mutable_composer()->SetInputFieldType(
      command->input().context().input_field_type());
  Output(command);
  return true;
}

bool Session::HandleIndirectImeOnOff(commands::Command* command) {
  const commands::KeyEvent& key = command->input().key();
  if (!key.has_activated()) {
    return true;
  }
  const ImeContext::State state = context_->state();
  if (state == ImeContext::DIRECT && key.activated()) {
    // Indirect IME On found.
    commands::Command on_command;
    on_command = *command;
    if (!IMEOn(&on_command)) {
      return false;
    }
  } else if (state != ImeContext::DIRECT && !key.activated()) {
    // Indirect IME Off found.
    commands::Command off_command;
    off_command = *command;
    if (!IMEOff(&off_command)) {
      return false;
    }
  }
  return true;
}

bool Session::ImeAction(commands::Command* command) {
  if (context_->state() != ImeContext::PRECOMPOSITION ||
      context_->composer().GetInputFieldType() != commands::Context::NORMAL) {
    return false;
  }

  // ImeAction is triggered when the mobile-specific IME action buttons such as
  // Search, Go, or Next, are tapped. After a user finishes an IME session, they
  // might still perform manual edits using the Backspace key. To sync these
  // edits with the converter, we call CommitContext. Typical use case is the
  // partial-revert on user history training.
  context_->mutable_converter()->CommitContext(context_->composer(),
                                               command->input().context());

  return true;
}

bool Session::CommitRawText(commands::Command* command) {
  if (context_->composer().GetLength() == 0) {
    return false;
  }
  CommitRawTextDirectly(command);
  return true;
}

// TODO(komatsu): delete this function.
composer::Composer* Session::get_internal_composer_only_for_unittest() {
  return context_->mutable_composer();
}

const ImeContext& Session::context() const { return *context_; }

}  // namespace session
}  // namespace mozc
