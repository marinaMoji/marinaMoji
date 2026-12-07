// Copyright 2012~2013, Weng Xuetian <wengxt@gmail.com>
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

#include "unix/fcitx5/mozc_state.h"

#include <fcitx-utils/capabilityflags.h>
#include <fcitx-utils/key.h>
#include <fcitx-utils/keysym.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/stringutils.h>
#include <fcitx-utils/utf8.h>
#include <fcitx/candidatelist.h>
#include <fcitx/event.h>
#include <fcitx/inputpanel.h>
#include <fcitx/text.h>
#include <fcitx/userinterface.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "base/process.h"
#include "base/vlog.h"
#include "composer_ids/composer_result.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "unix/fcitx5/fcitx_key_event_handler.h"
#include "unix/fcitx5/i18nwrapper.h"
#include "unix/fcitx5/marina_number_row_dispatcher.h"
#include "unix/fcitx5/mozc_engine.h"
#include "unix/fcitx5/mozc_response_parser.h"
#include "unix/fcitx5/surrounding_text_util.h"
#include "unix/ibus/marina_localized_string.h"

namespace fcitx {
namespace {

bool HasModifier(const mozc::commands::KeyEvent& key,
                 mozc::commands::KeyEvent::ModifierKey modifier) {
  for (int i = 0; i < key.modifier_keys_size(); ++i) {
    if (key.modifier_keys(i) == modifier) {
      return true;
    }
  }
  return false;
}

// Modifier-only events that must reach the server even in DIRECT (IBus parity).
// Left Shift: Direct ↔ Hiragana. Right Shift: macron / Manyōshū. Ctrl+Left
// Shift: related toggle path. Ctrl+Alt+Right Shift also tags RIGHT_SHIFT.
bool IsShiftTapForSession(const mozc::commands::KeyEvent& key) {
  if (key.has_key_code() || key.has_special_key()) {
    return false;
  }
  if (HasModifier(key, mozc::commands::KeyEvent::RIGHT_SHIFT)) {
    return true;
  }
  if (HasModifier(key, mozc::commands::KeyEvent::LEFT_SHIFT)) {
    return true;
  }
  return false;
}

bool IsRightShiftAlone(const mozc::commands::KeyEvent& key) {
  if (key.has_key_code() || key.has_special_key()) {
    return false;
  }
  return HasModifier(key, mozc::commands::KeyEvent::RIGHT_SHIFT);
}

}  // namespace

MozcState::MozcState(InputContext* ic, MozcEngine* engine)
    : ic_(ic), engine_(engine), handler_(std::make_unique<KeyEventHandler>()) {
  // mozc::Logging::SetVerboseLevel(1);
  MOZC_VLOG(1) << "MozcState created.";

  if (GetClient()->EnsureConnection()) {
    UpdatePreeditMethod(/*update_ui=*/false);
  }

  std::string error;
  mozc::commands::Output raw_response;
  if (TrySendCompositionMode(
          ToCompositionMode(*engine_->config().initialMode), &raw_response,
          &error)) {
    if (raw_response.has_mode()) {
      SetCompositionMode(raw_response.mode(), /*updateUI=*/false);
    }
  }
}

MozcState::~MozcState() { MOZC_VLOG(1) << "MozcState destroyed."; }

void MozcState::UpdatePreeditMethod(bool update_ui) {
  mozc::config::Config config;
  if (!GetClient()->GetConfig(&config)) {
    LOG(ERROR) << "GetConfig failed";
    return;
  }
  preedit_method_ = config.has_preedit_method() ? config.preedit_method()
                                                : mozc::config::Config::ROMAN;
  std::string error;
  mozc::commands::Output raw_response;
  mozc::commands::CompositionMode mode = composition_mode_;
  if (TrySendCommand(mozc::commands::SessionCommand::GET_STATUS, &raw_response,
                     &error)) {
    if (raw_response.has_status()) {
      if (raw_response.status().activated()) {
        mode = raw_response.status().mode();
      } else {
        mode = mozc::commands::DIRECT;
      }
      if (raw_response.status().has_left_shift_direct_lock()) {
        left_shift_direct_lock_ =
            raw_response.status().left_shift_direct_lock();
      }
    }
  }
  composition_mode_ = mode;
  if (update_ui) {
    engine_->compositionModeUpdated(ic_);
  }
}

bool MozcState::TrySendKeyEvent(InputContext* ic,
                                const mozc::commands::KeyEvent& event,
                                mozc::commands::Output* out,
                                std::string* out_error,
                                bool allow_macron_completion) {
  DCHECK(out);
  DCHECK(out_error);

  // Call EnsureConnection just in case MozcState::MozcConnection() fails
  // to establish the server connection.
  auto* client = GetClient();
  if (!client->EnsureConnection()) {
    *out_error = "EnsureConnection failed";
    MOZC_VLOG(1) << "EnsureConnection failed";
    return false;
  }

  // Shift taps are session-level (not SessionCommands): Left = Direct toggle,
  // Right = macron/Manyōshū. They must reach the server from DIRECT, same as
  // IBus is_shift_toggle bypass of the inactive/Direct gate. A pending macron
  // dead key also lets the next real key through so the vowel can commit āēīōū.
  if ((composition_mode_ == mozc::commands::DIRECT) &&
      !client->IsDirectModeCommand(event) && !IsShiftTapForSession(event) &&
      !allow_macron_completion) {
    MOZC_VLOG(1) << "In DIRECT mode. Not consumed.";
    return false;  // not consumed.
  }

  mozc::commands::Context context;
  SurroundingTextInfo surrounding_text_info;
  if (GetSurroundingText(ic, &surrounding_text_info,
                         engine_->clipboardAddon())) {
    context.set_preceding_text(surrounding_text_info.preceding_text);
    context.set_following_text(surrounding_text_info.following_text);
  }

  MOZC_VLOG(1) << "TrySendKeyEvent: " << event.DebugString();
  if (!client->SendKeyWithContext(event, context, out)) {
    *out_error = "SendKey failed";
    MOZC_VLOG(1) << "ERROR";
    return false;
  }
  MOZC_VLOG(1) << "OK: " << out->DebugString();
  return true;
}

bool MozcState::TrySendClick(int32_t unique_id, mozc::commands::Output* out,
                             std::string* out_error) const {
  DCHECK(out);
  DCHECK(out_error);

  mozc::commands::SessionCommand command;
  command.set_type(mozc::commands::SessionCommand::SELECT_CANDIDATE);
  command.set_id(unique_id);
  return TrySendRawCommand(command, out, out_error);
}

bool MozcState::TrySendCompositionMode(mozc::commands::CompositionMode mode,
                                       mozc::commands::Output* out,
                                       std::string* out_error) const {
  DCHECK(out);
  DCHECK(out_error);

  // UI "Katakana" is MANYOSHU (replaces stock full katakana).
  if (mode == mozc::commands::FULL_KATAKANA) {
    mode = mozc::commands::MANYOSHU;
  }

  mozc::commands::SessionCommand command;
  if (mode == mozc::commands::DIRECT) {
    command.set_type(mozc::commands::SessionCommand::TURN_OFF_IME);
    command.set_composition_mode(composition_mode_);
  } else {
    command.set_type(mozc::commands::SessionCommand::SWITCH_COMPOSITION_MODE);
    command.set_composition_mode(mode);
  }
  return TrySendRawCommand(command, out, out_error);
}

bool MozcState::TrySendCommand(mozc::commands::SessionCommand::CommandType type,
                               mozc::commands::Output* out,
                               std::string* out_error) const {
  DCHECK(out);
  DCHECK(out_error);

  mozc::commands::SessionCommand command;
  command.set_type(type);
  return TrySendRawCommand(command, out, out_error);
}

bool MozcState::TrySendRawCommand(const mozc::commands::SessionCommand& command,
                                  mozc::commands::Output* out,
                                  std::string* out_error) const {
  MOZC_VLOG(1) << "TrySendRawCommand: " << command.DebugString();
  if (!GetClient()->SendCommand(command, out)) {
    *out_error = "SendCommand failed";
    MOZC_VLOG(1) << "ERROR";
    return false;
  }
  MOZC_VLOG(1) << "OK: " << out->DebugString();
  return true;
}

// This function is called when users press or release a key.
bool MozcState::ProcessKeyEvent(KeySym sym, uint32_t keycode, KeyStates state,
                                bool layout_is_jp, bool is_key_up) {
  SyncComposerInputMode();
  auto normalized_key = Key(sym, state).normalize();
  if (displayUsage_) {
    if (is_key_up) {
      return true;
    }

    if (normalized_key.check(Key(FcitxKey_Escape))) {
      displayUsage_ = false;
      std::string error;
      mozc::commands::Output raw_response;
      if (TrySendCommand(mozc::commands::SessionCommand::NONE, &raw_response,
                         &error)) {
        return ParseResponse(raw_response);
      }
      displayUsage_ = true;
    }
    return true;
  }

  if (*engine_->config().expandMode == ExpandMode::Hotkey &&
      normalized_key.check(*engine_->config().expand)) {
    if (!title_.empty() || !description_.empty()) {
      DisplayUsage();
      return true;
    }
  }

  // marinaMoji: Ctrl(+Shift)+number-row bindings (shared with IBus/Windows).
  // Prefer KeyState::Repeat when available (Fcitx ≥5.0.4); else debounce ~300ms.
  if (!is_key_up) {
    const bool ctrl = state.test(KeyState::Ctrl);
    const bool alt = state.test(KeyState::Alt);
    const bool shift = state.test(KeyState::Shift);
    if (ctrl && !alt) {
      mozc::config::Config config;
      if (GetClient()->GetConfig(&config)) {
        const int64_t now_ms = absl::ToUnixMillis(absl::Now());
        const bool is_autorepeat = marina_repeat_guard_.IsRepeat(
            keycode, state.test(KeyState::Repeat), now_ms);
        const bool is_open = composition_mode_ != mozc::commands::DIRECT;
        mozc::commands::Output raw_response;
        const MarinaShortcutResult result = DispatchMarinaNumberRowShortcut(
            keycode, ctrl, alt, shift, is_autorepeat, is_open,
            composition_mode_, config, GetClient(), &raw_response);
        if (result != MarinaShortcutResult::kNotShortcut) {
          marina_repeat_guard_.Record(keycode, now_ms);
          // IBus runs GetKeyEvent *before* the dispatcher, so the digit clears
          // pending modifier-only state. We dispatch first; without Clear(),
          // the later Shift/Ctrl key-up is treated as a Left-Shift tap and
          // immediately undoes TURN_OFF_IME (Ctrl+Shift+5 looks like a no-op).
          handler_->Clear();
          return result == MarinaShortcutResult::kRepeat ||
                 ParseResponse(raw_response);
        }
      }
    }
  }

  mozc::commands::KeyEvent event;
  std::optional<std::string> compose;
  do {
    if (!is_key_up &&
        !state.testAny(KeyStates{KeyState::Ctrl, KeyState::Super})) {
      compose = engine_->instance()->processComposeString(ic_, sym);
      if (!compose) {
        return true;
      }
      if (!compose->empty()) {
        auto length = utf8::lengthValidated(*compose);
        if (length == utf8::INVALID_LENGTH) {
          return true;
        }
        if (!handler_->GetKeyEvent(*compose, preedit_method_, layout_is_jp,
                                   &event)) {
          return false;
        }
        break;
      }
    }
    if (!handler_->GetKeyEvent(sym, keycode, state, preedit_method_,
                               layout_is_jp, is_key_up, &event)) {
      return false;
    }
  } while (false);

  // IBus parity: read before clearing. The key that completes a pending macron
  // must still pass the DIRECT gate below.
  const bool macron_was_pending = macron_dead_key_pending_;
  if (!is_key_up && (event.has_key_code() || event.has_special_key())) {
    macron_dead_key_pending_ = false;
  }

  std::string error;
  mozc::commands::Output raw_response;
  if (!TrySendKeyEvent(ic_, event, &raw_response, &error,
                       macron_was_pending)) {
    // TODO(yusukes): Show |error|.
    if (compose && !compose->empty()) {
      ic_->commitString(*compose);
      Reset();
      return true;
    }
    return false;  // not consumed.
  }

  const bool consumed = ParseResponse(raw_response);
  // Arm from the server's answer (consumed Right Shift in Direct), not from
  // our idea of the mode — same as IBus mozc_engine. KeyEventHandler sends
  // modifier-only taps on key *up*, so do not require !is_key_up here: that
  // skipped arming and the following vowel was blocked by the DIRECT gate.
  if (IsRightShiftAlone(event) && raw_response.consumed()) {
    macron_dead_key_pending_ = true;
  }
  return consumed;
}

// This function is called from SCIM framework when users click the candidate
// window.
void MozcState::SelectCandidate(int32_t id) {
  if (id == kBadCandidateId) {
    LOG(ERROR) << "The clicked candidate doesn't have unique ID.";
    return;
  }
  MOZC_VLOG(1) << "select_candidate, id=" << id;

  std::string error;
  mozc::commands::Output raw_response;
  if (!TrySendClick(id, &raw_response, &error)) {
    LOG(ERROR) << "IPC failed. error=" << error;
    SetAuxString(mozc::ibus::MarinaLocalizedString("MM.EngineError"));
    DrawAll();
  } else {
    ParseResponse(raw_response);
  }
}

// This function is called from SCIM framework.
void MozcState::Reset() {
  MOZC_VLOG(1) << "resetim";
  std::string error;
  mozc::commands::Output raw_response;
  if (TrySendCommand(mozc::commands::SessionCommand::REVERT, &raw_response,
                     &error)) {
    engine_->parser()->ParseResponse(raw_response, ic_);
  }
  macron_dead_key_pending_ = false;
  ClearAll();  // just in case.
  DrawAll();
  engine_->instance()->resetCompose(ic_);
}

bool MozcState::Paging(bool prev) {
  MOZC_VLOG(1) << "paging";
  std::string error;
  mozc::commands::SessionCommand::CommandType command =
      prev ? mozc::commands::SessionCommand::CONVERT_PREV_PAGE
           : mozc::commands::SessionCommand::CONVERT_NEXT_PAGE;
  mozc::commands::Output raw_response;
  if (TrySendCommand(command, &raw_response, &error)) {
    return ParseResponse(raw_response);
  }
  return false;
}

// This function is called when the ic gets focus.
void MozcState::FocusIn() {
  MOZC_VLOG(1) << "MozcState::FocusIn()";

  UpdatePreeditMethod();
  SyncComposerInputMode();
  DrawAll();
}

void MozcState::SyncComposerInputMode() {
  mozc::commands::SessionCommand command;
  // Sessions may be shared between input contexts, so the engine remembers
  // which one was turned on.
  MozcClientInterface* const client = GetClient();
  if (mozc::composer_ids::IsComposerFocused()) {
    if (composition_mode_ != mozc::commands::DIRECT) {
      return;
    }
    command.set_type(mozc::commands::SessionCommand::TURN_ON_IME);
    command.set_composition_mode(mozc::commands::HIRAGANA);
    engine_->set_composer_client(client);
  } else if (engine_->composer_client() == client) {
    engine_->set_composer_client(nullptr);
    command.set_type(mozc::commands::SessionCommand::TURN_OFF_IME);
  } else {
    return;
  }
  std::string error;
  mozc::commands::Output raw_response;
  if (TrySendRawCommand(command, &raw_response, &error) &&
      raw_response.has_status()) {
    SetCompositionMode(raw_response.status().activated()
                           ? raw_response.status().mode()
                           : mozc::commands::DIRECT,
                       /*updateUI=*/true);
  }
}

// This function is called when the ic loses focus.
void MozcState::FocusOut(const InputContextEvent& event) {
  MOZC_VLOG(1) << "MozcState::FocusOut()";
  std::string error;
  mozc::commands::Output raw_response;

  const auto command =
      (event.type() == EventType::InputContextSwitchInputMethod)
          ? mozc::commands::SessionCommand::SUBMIT
          : mozc::commands::SessionCommand::REVERT;

  if (TrySendCommand(command, &raw_response, &error)) {
    engine_->parser()->ParseResponse(raw_response, ic_);
  }
  macron_dead_key_pending_ = false;
  ClearAll();  // just in case.
  DrawAll();
  engine_->instance()->resetCompose(ic_);
}

bool MozcState::ParseResponse(const mozc::commands::Output& raw_response) {
  auto oldMode = composition_mode_;
  ClearAll();
  const bool consumed = engine_->parser()->ParseResponse(raw_response, ic_);
  if (!consumed) {
    MOZC_VLOG(1) << "The input was not consumed by Mozc.";
  }
  OpenUrl();
  DrawAll();
  // A toggle, whether from a shortcut or the menu, returns the new config.
  if (raw_response.has_config()) {
    engine_->togglesUpdated(ic_);
  }
  if (oldMode != composition_mode_ && aux_.empty() && preedit_.empty() &&
      !ic_->inputPanel().candidateList()) {
    engine_->instance()->showInputMethodInformation(ic_);
  }
  // Left Shift, a shortcut or a keymap command may just have turned the IME off.
  if (composition_mode_ == mozc::commands::DIRECT) {
    SyncComposerInputMode();
  }
  return consumed;
}

void MozcState::SetResultString(const std::string& result_string) {
  ic_->commitString(result_string);
}

void MozcState::SetPreeditInfo(Text preedit_info) {
  preedit_ = std::move(preedit_info);
}

void MozcState::SetAuxString(const std::string& str) { aux_ = str; }

void MozcState::SetCompositionMode(mozc::commands::CompositionMode mode,
                                   bool updateUI) {
  composition_mode_ = mode;
  DCHECK(composition_mode_ < mozc::commands::NUM_OF_COMPOSITIONS);
  if (updateUI) {
    engine_->compositionModeUpdated(ic_);
  }
}

void MozcState::SendCompositionMode(mozc::commands::CompositionMode mode) {
  if (mode == mozc::commands::DIRECT &&
      mozc::composer_ids::IsComposerFocused()) {
    return;
  }
  std::string error;
  mozc::commands::Output raw_response;
  if (TrySendCompositionMode(mode, &raw_response, &error)) {
    engine_->parser()->ParseResponse(raw_response, ic_);
  }
}

void MozcState::SetUrl(const std::string& url) { url_ = url; }

void MozcState::ClearAll() {
  SetPreeditInfo(Text());
  SetAuxString("");
  ic_->inputPanel().reset();
  url_.clear();
}

void MozcState::DrawAll() {
  std::string aux;
  if (!aux_.empty()) {
    aux += "[";
    aux += aux_;
    aux += "]";
  }
  if (ic_->capabilityFlags().test(CapabilityFlag::Preedit)) {
    Text preedit = preedit_;
    if (*engine_->config().preeditCursorPositionAtBeginning) {
      preedit.setCursor(0);
    }
    ic_->inputPanel().setClientPreedit(preedit);
    if (!aux_.empty()) {
      ic_->inputPanel().setAuxUp(Text(aux));
    }
  } else {
    Text preedit = preedit_;
    if (!preedit.empty()) {
      preedit.append(" ");
      preedit.append(aux);
      ic_->inputPanel().setPreedit(preedit);
    } else if (!aux_.empty()) {
      ic_->inputPanel().setAuxUp(Text(aux));
    }
  }
  ic_->updatePreedit();
  ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
}

void MozcState::OpenUrl() {
  if (url_.empty()) {
    return;
  }
  mozc::Process::OpenBrowser(url_);
  url_.clear();
}

bool MozcState::SendCommand(
    const mozc::commands::SessionCommand& session_command,
    mozc::commands::Output* new_output) {
  std::string error;
  return TrySendRawCommand(session_command, new_output, &error);
}

void MozcState::SetUsage(const std::string& title,
                         const std::string& description) {
  title_ = title;
  description_ = description;
}

void MozcState::DisplayUsage() {
  displayUsage_ = true;

  ic_->inputPanel().reset();
  auto candidateList = std::make_unique<DisplayOnlyCandidateList>();

  auto lines = stringutils::split(description_, "\n");
  candidateList->setLayoutHint(CandidateLayoutHint::Vertical);
  candidateList->setContent(lines);
  ic_->inputPanel().setCandidateList(std::move(candidateList));
  auto str = title_ + " [" + _("Press Escape to go back") + "]";
  ic_->inputPanel().setAuxUp(Text(str));
  ic_->updatePreedit();
  ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
}

MozcClientInterface* MozcState::GetClient() const {
  if (!client_) {
    client_ = engine_->pool()->requestClient(ic_);
  }
  return client_.get();
}

void MozcState::ReleaseClient() { client_.reset(); }

}  // namespace fcitx
