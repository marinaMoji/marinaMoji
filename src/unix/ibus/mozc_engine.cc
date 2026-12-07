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

#include "unix/ibus/mozc_engine.h"

#include <glib.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/flags/flag.h"
#include "absl/log/log.h"
#include "absl/strings/str_split.h"
#include "absl/strings/string_view.h"
#include "absl/time/time.h"
#include "base/clock.h"
#include "base/const.h"
#include "base/file_util.h"
#include "base/system_util.h"
#include "base/util.h"
#include "base/vlog.h"
#include "composer_ids/composer_result.h"
#include "client/client.h"
#include "client/marina_setup_wizard.h"
#include "protocol/candidate_window.pb.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "renderer/renderer_client.h"
#include "unix/ibus/candidate_window_handler.h"
#include "unix/ibus/engine_registrar.h"
#include "unix/ibus/ibus_candidate_window_handler.h"
#include "unix/ibus/ibus_config.h"
#include "unix/ibus/ibus_debug_log.h"
#include "unix/ibus/ibus_wrapper.h"
#include "unix/ibus/ibus_physical_slot.h"
#include "unix/ibus/key_event_handler.h"
#include "unix/ibus/key_translator.h"
#include "unix/ibus/marina_number_row_dispatcher.h"
#include "unix/ibus/message_translator.h"
#include "unix/ibus/path_util.h"
#include "unix/ibus/mozc_toolbar.h"
#include "unix/ibus/preedit_handler.h"
#include "unix/ibus/property_handler.h"
#include "unix/ibus/selection_text_resolver.h"
#include "unix/ibus/surrounding_text_util.h"
#include "unix/ibus/sync_overlay.h"
#include "sync/sync_activity.h"

ABSL_FLAG(bool, use_mozc_renderer, true,
          "The engine tries to use mozc_renderer if available.");

namespace mozc {
namespace ibus {
namespace {

// The ID for candidates which are not associated with texts.
const int32_t kBadCandidateId = -1;

// Default UI locale
constexpr char kMozcDefaultUILocale[] = "en_US.UTF-8";

// for every 5 minutes, call SyncData
const absl::Duration kSyncDataInterval = absl::Minutes(5);

// How long after the IME-menu "Odoriji" property is activated a FocusOut is
// treated as the spurious focus bounce from clicking the panel menu itself,
// rather than a genuine focus change. See odoriji_property_show_time_.
const absl::Duration kOdorijiPropertyFocusOutGrace = absl::Milliseconds(500);

  // Ctrl+Shift+7/8 and Reconversion (menu or key): candidate window / panel
  // menu can bounce focus for a beat. Suppress Hide/Revert so IBus does not
  // PREEDIT_COMMIT into a half-deleted buffer (stray newline) or RevertSession
  // a just-started reverse conversion after delete_surrounding (empty buffer).
const absl::Duration kRelatedCandidatesFocusOutGrace =
    absl::Milliseconds(600);

// How long after the IME-menu "Odoriji" property is activated a FocusIn or
// set_cursor_location is still taken as "focus came back from the menu", and
// so as the cue to re-show the palette on the text surface. Longer than the
// grace above: the menu is dismissed by the click, but the app may take a
// moment to get the input focus (and the caret rect) back.
const absl::Duration kOdorijiPropertyReshowWindow = absl::Seconds(3);

// How long a CommitToolbarText queued during FocusOut is kept for the next
// FocusIn. LibreOffice on Linux often restores IBus focus well after the
// toolbar's short retry loop has given up.
const absl::Duration kPendingToolbarCommitGrace = absl::Seconds(60);

// When the panel click does not bounce focus, there is no second FocusIn.
// After this delay, try to paint the deferred palette once if a caret rect is
// still usable (issue #25). Short enough to feel instant; long enough that a
// bounce's FocusIn usually wins first.
constexpr guint kOdorijiDeferredShowTimeoutMsec = 80;

const char* kUILocaleEnvNames[] = {
    "LC_ALL",
    "LC_MESSAGES",
    "LANG",
};

std::string GetEnv(const char* envname) {
  const char* result = ::getenv(envname);
  return result != nullptr ? std::string(result) : "";
}

std::string GetMessageLocale() {
  for (size_t i = 0; i < std::size(kUILocaleEnvNames); ++i) {
    const std::string result = GetEnv(kUILocaleEnvNames[i]);
    if (!result.empty()) {
      return result;
    }
  }
  return kMozcDefaultUILocale;
}

struct SurroundingTextInfo {
  SurroundingTextInfo() : relative_selected_length(0) {}
  int32_t relative_selected_length;
  std::string preceding_text;
  std::string selection_text;
  std::string following_text;
  // Full surrounding string and caret (character offsets). Used by the Wayland
  // selection fallbacks when cursor_pos == anchor_pos.
  std::string surrounding_text;
  uint cursor_pos = 0;
  uint anchor_pos = 0;
};

bool GetSurroundingText(IbusEngineWrapper* engine, SurroundingTextInfo* info) {
  if (!(engine->CheckCapabilities(IBUS_CAP_SURROUNDING_TEXT))) {
    MOZC_VLOG(1) << "Give up CONVERT_REVERSE due to client_capabilities: "
                 << engine->GetCapabilities();
    return false;
  }
  uint cursor_pos = 0;
  uint anchor_pos = 0;
  const absl::string_view surrounding_text =
      engine->GetSurroundingText(&cursor_pos, &anchor_pos);

  if (!SurroundingTextUtil::GetSafeDelta(cursor_pos, anchor_pos,
                                         &info->relative_selected_length)) {
    LOG(ERROR) << "Too long text selection.";
    return false;
  }

  // あい[うえ]お
  //     ^1   ^2
  //
  // [, ]: selection boundary (not actual characters).
  // 1: pos1 (cursor_pos or anchor_pos)
  // 2: pos2 (pos1 + selection_length)
  //
  // surrounding_text = "あいうえお"
  // preceding_text = "あい"
  // selection_text = "うえ"
  // following_text = "お"

  const size_t pos1 = std::min(cursor_pos, anchor_pos);
  const size_t selection_length = abs(info->relative_selected_length);
  const size_t pos2 = pos1 + selection_length;
  const size_t text_length = Util::CharsLen(surrounding_text);

  if (text_length < pos2) {
    LOG(ERROR) << "selection is out of surrounding_text: ('" << surrounding_text
               << "', " << pos2 << ").";
    return false;
  }

  info->surrounding_text = std::string(surrounding_text);
  info->cursor_pos = cursor_pos;
  info->anchor_pos = anchor_pos;
  Util::Utf8SubString(surrounding_text, 0, pos1, &(info->preceding_text));
  Util::Utf8SubString(surrounding_text, pos1, selection_length,
                      &(info->selection_text));
  Util::Utf8SubString(surrounding_text, pos2, text_length - pos2,
                      &(info->following_text));
  return true;
}

SurroundingSnapshot ToSurroundingSnapshot(const SurroundingTextInfo& info,
                                          bool available) {
  SurroundingSnapshot snapshot;
  snapshot.available = available;
  if (!available) {
    return snapshot;
  }
  snapshot.cursor_pos = info.cursor_pos;
  snapshot.anchor_pos = info.anchor_pos;
  snapshot.relative_selected_length = info.relative_selected_length;
  snapshot.surrounding_text = info.surrounding_text;
  snapshot.selection_text = info.selection_text;
  return snapshot;
}

std::unique_ptr<client::ClientInterface> CreateAndConfigureClient() {
  std::unique_ptr<client::ClientInterface> client(
      client::ClientFactory::NewClient());
  // Currently client capability is fixed.
  commands::Capability capability;
  capability.set_text_deletion(commands::Capability::DELETE_PRECEDING_TEXT);
  client->set_client_capability(capability);
  return client;
}

std::optional<absl::string_view> GetMapValue(
    const absl::flat_hash_map<std::string, std::string>& map,
    absl::string_view key) {
  absl::flat_hash_map<std::string, std::string>::const_iterator it =
      map.find(key);
  if (it == map.end()) {
    return std::nullopt;
  }
  return absl::string_view(it->second);
}

bool IsWaylandSession(
    const absl::flat_hash_map<std::string, std::string>& env) {
  return env.contains("WAYLAND_DISPLAY");
}

std::vector<std::string> GetCurrentDesktops(
    const absl::flat_hash_map<std::string, std::string>& env) {
  const std::optional<absl::string_view> env_xdg_current_desktop =
      GetMapValue(env, "XDG_CURRENT_DESKTOP");
  if (!env_xdg_current_desktop.has_value()) {
    return {};
  }
  // $XDG_CURRENT_DESKTOP is a colon-separated list.
  // https://specifications.freedesktop.org/desktop-entry-spec/desktop-entry-spec-latest.html#recognized-keys
  return absl::StrSplit(env_xdg_current_desktop.value(), ':');
}

void UpdateEnvironMap(absl::flat_hash_map<std::string, std::string>& env,
                      const char* envname) {
  const char* result = ::getenv(envname);
  if (result == nullptr) {
    return;
  }
  env.insert_or_assign(envname, result);
}

bool UseMozcCandidateWindow(const IbusConfig& ibus_config) {
  if (!absl::GetFlag(FLAGS_use_mozc_renderer)) {
    return false;
  }

  const std::string renderer_path =
      FileUtil::JoinPath(SystemUtil::GetServerDirectory(), "mozc_renderer");
  if (absl::Status s = FileUtil::FileExists(renderer_path); !s.ok()) {
    LOG(ERROR) << s;
    return false;
  }

  absl::flat_hash_map<std::string, std::string> env;
  UpdateEnvironMap(env, "MOZC_IBUS_CANDIDATE_WINDOW");
  UpdateEnvironMap(env, "XDG_CURRENT_DESKTOP");
  UpdateEnvironMap(env, "WAYLAND_DISPLAY");

  return CanUseMozcCandidateWindow(ibus_config, env);
}

}  // namespace

MozcEngine::MozcEngine()
    : last_sync_time_(Clock::GetAbslTime()),
      key_event_handler_(std::make_unique<KeyEventHandler>()),
      client_(CreateAndConfigureClient()),
      preedit_handler_(std::make_unique<PreeditHandler>()),
      use_mozc_candidate_window_(false),
      mozc_candidate_window_handler_(renderer::RendererClient::Create()),
      preedit_method_(config::Config::ROMAN) {
  ibus_config_.Initialize();
  use_mozc_candidate_window_ = UseMozcCandidateWindow(ibus_config_);
  if (use_mozc_candidate_window_) {
    mozc_candidate_window_handler_.RegisterGSettingsObserver();
  }
  property_handler_ = std::make_unique<PropertyHandler>(
      std::make_unique<LocaleBasedMessageTranslator>(GetMessageLocale()),
      ibus_config_.IsActiveOnLaunch(), client_.get(),
      MozcToolbarAvailable());

  // Toolbar on by default for new install; load saved preference if present.
  if (MozcToolbarAvailable()) {
    toolbar_visible_ = MozcToolbarLoadVisiblePreference();
  }

  // TODO(yusukes): write a unit test to check if the capability is set
  // as expected.
}

MozcEngine::~MozcEngine() { SyncData(true); }

void MozcEngine::CandidateClicked(IbusEngineWrapper* engine, uint index,
                                  uint button, uint state) {
  if (index >= unique_candidate_ids_.size()) {
    return;
  }
  const int32_t id = unique_candidate_ids_[index];
  if (id == kBadCandidateId) {
    return;
  }
  commands::Output output;
  commands::SessionCommand command;
  command.set_type(commands::SessionCommand::SELECT_CANDIDATE);
  command.set_id(id);
  client_->SendCommand(command, &output);
  UpdateAll(engine, output);
}

void MozcEngine::CursorDown(IbusEngineWrapper* engine) {
  // TODO(mazda): Implement this.
}

void MozcEngine::CursorUp(IbusEngineWrapper* engine) {
  // TODO(mazda): Implement this.
}

void MozcEngine::Disable(IbusEngineWrapper* engine) {
  LogLifecycle("disable", engine);
  CancelOdorijiDeferredShowTimeout();
  odoriji_show_pending_ = false;
  odoriji_menu_saw_focus_out_ = false;
  deferred_candidate_output_.reset();
  pending_toolbar_commit_.clear();
  pending_toolbar_commit_time_ = absl::InfinitePast();
  if (MozcToolbarAvailable()) {
    MozcToolbarHide();
  }
  sync::RecordImeDeactivated();
  RevertSession(engine);
  GetCandidateWindowHandler(engine)->Hide(engine);
  ReleaseTrackedModifiers(engine);
}

namespace {
commands::CompositionMode ConvertCompositionMode(
    ibus::Engine::CompositionMode mode) {
  switch (mode) {
    case ibus::Engine::DIRECT:
      return commands::DIRECT;
    case ibus::Engine::HIRAGANA:
      return commands::HIRAGANA;
    case ibus::Engine::FULL_KATAKANA:
      // Redirect full katakana to manyoshu (menu still shows "Katakana").
      return commands::MANYOSHU;
    case ibus::Engine::HALF_ASCII:
      return commands::HALF_ASCII;
    case ibus::Engine::FULL_ASCII:
      return commands::FULL_ASCII;
    case ibus::Engine::HALF_KATAKANA:
      return commands::HALF_KATAKANA;
    case ibus::Engine::MANYOSHU:
      return commands::MANYOSHU;
    default:
      return commands::NUM_OF_COMPOSITIONS;
  }
}
}  // namespace

void MozcEngine::Enable(IbusEngineWrapper* engine) {
  LogLifecycle("enable", engine);
  // Launch mozc_server
  client_->EnsureConnection();
  mozc::client::MaybeLaunchSetupWizard(client_.get());
  UpdatePreeditMethod();

  // When ibus-mozc is disabled by the "next input method" hot key, ibus-daemon
  // does not call MozcEngine::Disable(). Call RevertSession() here so the
  // mozc_server could discard a preedit string before the hot key is pressed
  // (crosbug.com/4596).
  RevertSession(engine);

  engine->EnableSurroundingText();

  commands::CompositionMode mode = ConvertCompositionMode(
      ibus_config_.GetCompositionMode(engine->GetName()));

  if (mode == commands::NUM_OF_COMPOSITIONS) {
    // Do nothing.
  } else {
    commands::SessionCommand command;
    if (mode == commands::DIRECT) {
      command.set_type(commands::SessionCommand::TURN_OFF_IME);
    } else {
      command.set_type(commands::SessionCommand::TURN_ON_IME);
      command.set_composition_mode(mode);
    }
    commands::Output output;
    if (!client_->SendCommand(command, &output)) {
      LOG(ERROR) << "SendCommand failed";
    }
    property_handler_->Update(engine, output);
  }
}

void MozcEngine::FocusIn(IbusEngineWrapper* engine) {
  LogLifecycle("focus_in", engine);
  LogClientCapabilities(engine);
  if (IsIbusDebugLogEnabled()) {
    const IbusEngineWrapper::Rectangle cursor = engine->GetCursorArea();
    MaybeLogIbusDebug("engine.lifecycle",
                      "cursor_at_focus_in x=%d y=%d w=%d h=%d surround_stale=%d",
                      cursor.x, cursor.y, cursor.width, cursor.height,
                      surround_stale_after_echo_back_ ? 1 : 0);
  }
  current_engine_ = engine->GetEngine();
  // A new focus target (another window, or the character composer) must not
  // inherit the previous preedit's left edge.
  mozc_candidate_window_handler_.ClearCursorPositionCache();
  engine_focused_ = true;
  property_handler_->Register(engine);
  if (MozcToolbarAvailable()) {
    property_handler_->UpdateToolbarLabel(engine, toolbar_visible_);
    // Remember which document app is active so composer Insert can raise it
    // again on Wayland (gedit) after the XWayland composer closes.
    MozcToolbarRememberFocusApp();
  }
  UpdatePreeditMethod();
  if (MozcToolbarAvailable() && toolbar_visible_) {
    MozcToolbarShow(this);
  }
  // Focus is back on a text surface after the panel menu closed: this is the
  // first moment the palette can be drawn where the caret is instead of at the
  // menu's (or a zero) rect. Also flushes a typed odoriji that was deferred
  // for lack of a caret rect (issue #25).
  if (!MaybeReshowOdorijiPalette(engine)) {
    MaybeFlushDeferredCandidateWindow(engine);
  }
  SyncComposerInputMode(engine);
  // Character composer (and similar) queued an insert while unfocused.
  MaybeFlushPendingToolbarCommit(engine);
}

void MozcEngine::SyncComposerInputMode(IbusEngineWrapper* engine) {
  commands::SessionCommand command;
  if (composer_ids::IsComposerFocused()) {
    if (property_handler_->IsActivated()) {
      return;
    }
    command.set_type(commands::SessionCommand::TURN_ON_IME);
    commands::CompositionMode mode =
        property_handler_->GetOriginalCompositionMode();
    if (mode == commands::DIRECT || mode == commands::HALF_ASCII) {
      mode = commands::HIRAGANA;
    }
    command.set_composition_mode(mode);
    composer_turned_ime_on_ = true;
  } else if (composer_turned_ime_on_) {
    composer_turned_ime_on_ = false;
    command.set_type(commands::SessionCommand::TURN_OFF_IME);
  } else {
    return;
  }
  commands::Output output;
  if (!client_->SendCommand(command, &output)) {
    LOG(ERROR) << "SendCommand failed";
    return;
  }
  property_handler_->Update(engine, output);
  if (MozcToolbarAvailable()) {
    MozcToolbarUpdate(output);
  }
}

void MozcEngine::FocusOut(IbusEngineWrapper* engine) {
  LogLifecycle("focus_out", engine);
  engine_focused_ = false;

  const absl::Duration since_odoriji_property =
      Clock::GetAbslTime() - odoriji_property_show_time_;
  const bool suppress_for_odoriji_menu =
      since_odoriji_property < kOdorijiPropertyFocusOutGrace ||
      (odoriji_show_pending_ &&
       since_odoriji_property < kOdorijiPropertyReshowWindow);
  const bool suppress_for_related_candidates =
      related_candidates_show_time_ != absl::InfinitePast() &&
      Clock::GetAbslTime() - related_candidates_show_time_ <
          kRelatedCandidatesFocusOutGrace;

  if (suppress_for_related_candidates) {
    // Drop the IBus preedit *without* committing. Focus bounce after
    // delete_surrounding(0) otherwise PREEDIT_COMMITs into the hole and can
    // leave a stray newline; keeping the Mozc conversion + candidate list.
    // Same grace covers CONVERT_REVERSE (Reconversion menu / Reconvert key):
    // RevertSession would cancel the conversion *without* restoring
    // source_text, so a prior delete_surrounding left an empty buffer.
    // Also skip the toolbar hide — that brief gear flash is what users see.
    MaybeLogIbusDebug("engine.selection",
                      "focus_out_suppress_related_candidates");
    engine->ClearPreeditText();
    engine->HidePreeditText();
    property_handler_->ResetContentType(engine);
    ReleaseTrackedModifiers(engine);
    return;
  }

  // Losing IME focus means the user clicked (or tabbed) into a different
  // text field or application -- treat that as "clicked outside" the
  // palette and close it, the same way Escape does. Left open, an unpinned
  // palette that the user never clicks a symbol in has no way to close and
  // sits on screen indefinitely (an always-on-top, undecorated,
  // never-focusable window -- exactly the shape that can wedge some window
  // managers/compositors). A pinned palette is deliberately left open.
  // Do this before the toolbar-hide check below so a
  // focus-out that closes the palette also unblocks the toolbar's own hide.
  if (MozcToolbarAvailable()) {
    MozcToolbarHideSymbolsPalette();
  }

  if (MozcToolbarAvailable() && !MozcToolbarIsSymbolsPaletteVisible()) {
    // Always hide toolbar when engine loses focus (e.g. switching to another IME).
    MozcToolbarScheduleHideDelayed(150);
  }

  // Clicking the ibus panel menu's "Odoriji" item can bounce focus off the
  // text field and back, delivering a FocusOut right after the palette was
  // shown. The palette isn't a preedit, so RevertSession's PRECOMPOSITION
  // path leaves it alone server-side -- but Hide() below would still tear it
  // down client-side, orphaning it until the next real keystroke resyncs.
  // Skip both calls for a FocusOut landing in that narrow window, and for as
  // long as the palette is still waiting for focus (and a caret rect) to come
  // back from the menu -- on a slow compositor the bounce can outlast the
  // grace period below.
  if (odoriji_show_pending_) {
    // Menu bounce (or genuine leave while pending): the timeout must not paint
    // while the panel may still own the caret rect.
    odoriji_menu_saw_focus_out_ = true;
  }
  if (!suppress_for_odoriji_menu) {
    GetCandidateWindowHandler(engine)->Hide(engine);
    // Genuine focus loss: drop any candidate window waiting on a caret rect.
    CancelOdorijiDeferredShowTimeout();
    odoriji_show_pending_ = false;
    odoriji_menu_saw_focus_out_ = false;
    deferred_candidate_output_.reset();
    // Drop the previous app's caret. The character composer (Qt) often sends
    // an empty set_cursor_location first; substituting LibreOffice's last
    // caret then parks candidates far outside the dialog ("to the left").
    // Odoriji menu bounce keeps the caret above (suppress path).
    has_last_usable_cursor_area_ = false;
    mozc_candidate_window_handler_.ClearCursorPositionCache();
  }
  property_handler_->ResetContentType(engine);

  // Note that the preedit string (if any) will be committed by IBus runtime
  // because we are specifying |IBUS_ENGINE_PREEDIT_COMMIT| flag to
  // |ibus_engine_update_preedit_text_with_mode|. All we need to do here is
  // simply resetting the current session in case there is a non-empty
  // preedit text. Note that |RevertSession| is supposed to do nothing when
  // there is no preedit text.
  // See https://github.com/google/mozc/issues/255 for details.
  if (!suppress_for_odoriji_menu) {
    RevertSession(engine);
  }
  SyncData(false);
  ReleaseTrackedModifiers(engine);
}

void MozcEngine::PageDown(IbusEngineWrapper* engine) {
  // TODO(mazda,yusukes): Implement this to support arrow icons inside the Gtk+
  // candidate window.
}

void MozcEngine::PageUp(IbusEngineWrapper* engine) {
  // TODO(mazda,yusukes): Implement this to support arrow icons inside the Gtk+
  // candidate window.
}

namespace {

bool HasNonemptyPreedit(const commands::Output& output) {
  if (!output.has_preedit()) {
    return false;
  }
  for (int i = 0; i < output.preedit().segment_size(); ++i) {
    if (!output.preedit().segment(i).value().empty()) {
      return true;
    }
  }
  return false;
}

bool IsConfigOnlySessionOutput(const commands::Output& output) {
  return output.has_config() && !output.has_result() &&
         !output.has_candidate_window();
}

// True when UpdateAll should treat preedit visibility as changed.
bool ShouldUpdatePreeditTracking(const commands::Output& output) {
  if (output.has_preedit() || output.has_result()) {
    return true;
  }
  if (output.consumed() && !IsConfigOnlySessionOutput(output)) {
    return true;
  }
  return false;
}

bool IsRightShiftAlone(const commands::KeyEvent& key) {
  if (key.has_key_code() || key.has_special_key()) {
    return false;
  }
  for (int i = 0; i < key.modifier_keys_size(); ++i) {
    if (key.modifier_keys(i) == commands::KeyEvent::RIGHT_SHIFT) {
      return true;
    }
  }
  return false;
}

bool HasModifier(const commands::KeyEvent& key,
                 commands::KeyEvent::ModifierKey modifier) {
  for (int i = 0; i < key.modifier_keys_size(); ++i) {
    if (key.modifier_keys(i) == modifier) {
      return true;
    }
  }
  return false;
}

bool IsLeftShiftAlone(const commands::KeyEvent& key) {
  if (key.has_key_code() || key.has_special_key()) {
    return false;
  }
  bool has_left_shift = false;
  bool has_ctrl = false;
  for (int i = 0; i < key.modifier_keys_size(); ++i) {
    if (key.modifier_keys(i) == commands::KeyEvent::LEFT_SHIFT) {
      has_left_shift = true;
    }
    if (key.modifier_keys(i) == commands::KeyEvent::CTRL) {
      has_ctrl = true;
    }
  }
  return has_left_shift && !has_ctrl;
}

bool IsCtrlLeftShiftAlone(const commands::KeyEvent& key) {
  if (key.has_key_code() || key.has_special_key()) {
    return false;
  }
  bool has_left_shift = false;
  bool has_ctrl = false;
  for (int i = 0; i < key.modifier_keys_size(); ++i) {
    if (key.modifier_keys(i) == commands::KeyEvent::LEFT_SHIFT) {
      has_left_shift = true;
    }
    if (key.modifier_keys(i) == commands::KeyEvent::CTRL) {
      has_ctrl = true;
    }
  }
  return has_left_shift && has_ctrl;
}

bool IsBackspaceKeyEvent(const commands::KeyEvent& key) {
  return key.has_special_key() &&
         key.special_key() == commands::KeyEvent::BACKSPACE;
}

bool IsBackspaceIbusKey(uint keyval, uint keycode) {
  constexpr uint kBackSpaceKeyval = 0xff08;
  constexpr uint kBackSpaceKeycode = 14;
  return keyval == kBackSpaceKeyval || keycode == kBackSpaceKeycode;
}

void ApplyIbusModifiersToKey(uint modifiers, commands::KeyEvent* key) {
  if (modifiers & IBUS_SHIFT_MASK) {
    key->add_modifier_keys(commands::KeyEvent::SHIFT);
  }
  if (modifiers & IBUS_CONTROL_MASK) {
    key->add_modifier_keys(commands::KeyEvent::CTRL);
  }
  if (modifiers & IBUS_MOD1_MASK) {
    key->add_modifier_keys(commands::KeyEvent::ALT);
  }
  if (modifiers & (IBUS_MOD3_MASK | IBUS_MOD5_MASK)) {
    key->add_modifier_keys(commands::KeyEvent::RIGHT_ALT);
    key->add_modifier_keys(commands::KeyEvent::ALT);
  }
}

bool TrySynthesizeBackspaceKey(uint keyval, uint keycode, uint modifiers,
                             commands::KeyEvent* key) {
  if ((modifiers & IBUS_RELEASE_MASK) != 0) {
    return false;
  }
  if (!IsBackspaceIbusKey(keyval, keycode)) {
    return false;
  }
  key->Clear();
  key->set_special_key(commands::KeyEvent::BACKSPACE);
  ApplyIbusModifiersToKey(modifiers, key);
  return true;
}

// Mozc EchoBack (Revert after a commit) returns consumed=false so the app
// should see the real Backspace. Upstream ibus-mozc stops there.
//
// marinaMoji used to "help" by calling delete_surrounding_text or synthesising
// a Backspace press/release. Both kill gnome-terminal on Wayland:
//
// - delete_surrounding → SIGSEGV in GTK's text_input_delete_surrounding_text
//   when the client has no real surrounding buffer (LP#2051381 / mutter#3102).
//   The capability bit and even a non-empty retrieve are not trustworthy for
//   VTE: Wayland still advertises surrounding-text support.
// - forward_key → the terminal hands the synthetic event back to the engine
//   and the loop takes out gnome-terminal-server (issue #36).
//
// Default: decline (return false) and let IBus deliver the real key — same as
// upstream. MARINAMOJI_IBUS_ECHO_BACK_FORWARD=1 restores the old delete-or-
// forward behaviour for A/B testing only.
bool TryHandleEchoBackBackspace(IbusEngineWrapper* engine,
                                const commands::Output& output,
                                const commands::KeyEvent& key,
                                bool had_preedit_before, uint keyval,
                                uint keycode) {
  if (output.consumed() || !IsBackspaceKeyEvent(key)) {
    return false;
  }
  if (HasNonemptyPreedit(output) || had_preedit_before) {
    engine->HidePreeditText();
  }
  if (!ShouldForwardEchoBackWithoutSurroundingText()) {
    MaybeLogIbusDebug("engine.echoback", "decline_passthrough");
    return false;
  }
  // Opt-in legacy path (unsafe on VTE/Wayland).
  if (engine->CheckCapabilities(IBUS_CAP_SURROUNDING_TEXT)) {
    SurroundingTextInfo info;
    if (GetSurroundingText(engine, &info) && !info.preceding_text.empty()) {
      MaybeLogIbusDebug("engine.echoback", "delete_surrounding");
      engine->DeleteSurroundingText(-1, 1);
      return true;
    }
    MaybeLogIbusDebug("engine.echoback", "forward_surrounding_unusable");
    engine->ForwardBackspaceForEchoBack(keyval, keycode);
    return true;
  }
  MaybeLogIbusDebug("engine.echoback", "forward_no_surrounding_cap");
  engine->ForwardBackspaceForEchoBack(keyval, keycode);
  return true;
}

}  // namespace

bool MozcEngine::ProcessKeyEvent(IbusEngineWrapper* engine, uint keyval,
                                 uint keycode, uint modifiers) {
  const bool is_key_up = ((modifiers & IBUS_RELEASE_MASK) != 0);
  if (IsBackspaceIbusKey(keyval, keycode)) {
    // The Backspace fast paths in ProcessKeyEventInternal can return before
    // GetKeyEvent runs, so keep the release-failsafe tracking in sync here.
    key_event_handler_->NotifyKeyState(keyval, keycode, is_key_up);
  }
  const bool consumed =
      ProcessKeyEventInternal(engine, keyval, keycode, modifiers);
  if (!is_key_up && IsBackspaceIbusKey(keyval, keycode)) {
    backspace_down_consumed_ = consumed;
  }
  return consumed;
}

bool MozcEngine::ProcessKeyEventInternal(IbusEngineWrapper* engine,
                                         uint keyval, uint keycode,
                                         uint modifiers) {
  MOZC_VLOG(2) << "keyval: " << keyval << ", keycode: " << keycode
               << ", modifiers: " << modifiers;
  SyncComposerInputMode(engine);
  MaybeLogIbusDebug("engine.key",
                    "begin keyval=%u keycode=%u modifiers=0x%x release=%d "
                    "disabled=%d activated=%d mode=%d",
                    keyval, keycode, modifiers,
                    (modifiers & IBUS_RELEASE_MASK) != 0,
                    property_handler_->IsDisabled(),
                    property_handler_->IsActivated(),
                    property_handler_->GetOriginalCompositionMode());
  if (property_handler_->IsDisabled()) {
    MaybeLogIbusDebug("engine.key", "return_disabled_forward");
    return false;
  }

  // Consume Backspace release so IBus does not send Reset (RevertSession wipes
  // the whole preedit when process_key_event returned false on key-up) — but
  // only when the key-down was consumed too. If the press was forwarded to
  // the application, the release must follow it, or the application never
  // sees the key-up and Backspace sticks (client-side auto-repeat). With no
  // consumed press there is also no composition for Reset to wipe.
  if ((modifiers & IBUS_RELEASE_MASK) != 0 &&
      IsBackspaceIbusKey(keyval, keycode)) {
    MaybeLogIbusDebug("engine.key",
                      "return_backspace_release down_consumed=%d",
                      backspace_down_consumed_);
    return backspace_down_consumed_;
  }

  if (SyncOverlayIsActive()) {
    SyncOverlayFlashBlockedInput();
    GetCandidateWindowHandler(engine)->Hide(engine);
    MaybeLogIbusDebug("engine.key", "return_sync_overlay_consumed");
    return true;
  }

  // Consume Hiragana/ON key in Direct before GetKeyEvent so we catch the ghost
  // even when Translate would fail (e.g. unknown keysym).
  if (property_handler_->GetOriginalCompositionMode() == commands::DIRECT) {
    if (keyval == IBUS_Hiragana || keyval == IBUS_Hiragana_Katakana ||
        keyval == IBUS_Hangul) {
      MaybeLogIbusDebug("engine.key", "return_direct_switch_key_consumed");
      return true;  // Consume; do not send to server.
    }
  }

  // layout_is_jp is only used determine Kana input with US layout.
  const absl::string_view layout = ibus_config_.GetLayout(engine->GetName());
  const bool layout_is_jp = (layout != "us");

  commands::KeyEvent key;
  bool got_key = false;
  // Handle Backspace before GetKeyEvent: some IBus/GTK paths send a nonstandard
  // keysym on key-down (Translate/ProcessModifiers fail) but keycode 14.
  if (!(modifiers & IBUS_RELEASE_MASK) &&
      IsBackspaceIbusKey(keyval, keycode)) {
    got_key = TrySynthesizeBackspaceKey(keyval, keycode, modifiers, &key);
  }
  if (!got_key) {
    got_key = key_event_handler_->GetKeyEvent(
        keyval, keycode, modifiers, preedit_method_, layout_is_jp, &key);
  }
  if (!got_key) {
    got_key = TrySynthesizeBackspaceKey(keyval, keycode, modifiers, &key);
  }
  if (!got_key) {
    // Doesn't send a key event to mozc_server.
    MaybeLogIbusDebug("engine.key",
                      "return_no_key_forward keyval=%u keycode=%u "
                      "modifiers=0x%x",
                      keyval, keycode, modifiers);
    return false;
  }

  MOZC_VLOG(2) << key.ShortDebugString();
  MaybeLogIbusDebug(
      "engine.key",
      "translated keyval=%u keycode=%u modifiers=0x%x has_key_code=%d "
      "key_code=%u has_special=%d special=%d mods=%d shift=%d left_shift=%d "
      "right_shift=%d right_shift_alone=%d",
      keyval, keycode, modifiers, key.has_key_code(),
      key.has_key_code() ? key.key_code() : 0, key.has_special_key(),
      key.has_special_key() ? key.special_key() : 0,
      key.modifier_keys_size(), HasModifier(key, commands::KeyEvent::SHIFT),
      HasModifier(key, commands::KeyEvent::LEFT_SHIFT),
      HasModifier(key, commands::KeyEvent::RIGHT_SHIFT),
      IsRightShiftAlone(key));

  // The symbols palette window never accepts keyboard focus (so it doesn't
  // steal focus from the composing text field), which means it can never
  // receive Escape itself -- without this, a palette left open with nothing
  // clicked had no way to close via the keyboard at all. Consume Escape here
  // instead, for as long as MozcToolbarUpdate keeps the palette in sync.
  if (key.has_special_key() && key.special_key() == commands::KeyEvent::ESCAPE &&
      MozcToolbarAvailable() && MozcToolbarIsSymbolsPaletteVisible()) {
    MozcToolbarHideSymbolsPalette(/*force=*/true);
    MaybeLogIbusDebug("engine.key", "return_symbols_palette_escape_consumed");
    return true;
  }

  // In Direct input there are no Hiragana; the Hiragana/ON key would only
  // trigger IMEOn and switch mode. Consume any KANA or ON key (with or without
  // modifiers) so it never reaches the server. User switches to Hiragana via
  // toolbar or Ctrl+Shift+5.
  const bool switch_key =
      key.has_special_key() && !key.has_key_code() &&
      (key.special_key() == commands::KeyEvent::KANA ||
       key.special_key() == commands::KeyEvent::ON);
  if (switch_key &&
      property_handler_->GetOriginalCompositionMode() == commands::DIRECT) {
    MaybeLogIbusDebug("engine.key",
                      "return_direct_translated_switch_key_consumed");
    return true;  // Consume; do not send to server.
  }
  // Right Shift alone used to be forwarded here as "just a modifier key" in
  // Direct input. It now has to reach the server, where a tap in Direct arms
  // the macron dead key (Session::ArmMacronDeadKey). Holding Shift to type a
  // capital is a chord, not a tap, so it never produces this event and is
  // unaffected. The key-up is still forwarded to the application by the
  // modifier-release failsafe below, so Shift cannot get stuck.

  const bool is_shift_toggle = IsLeftShiftAlone(key) ||
                               IsCtrlLeftShiftAlone(key) ||
                               IsRightShiftAlone(key);
  // Read before clearing: the key that *completes* a pending macron must still
  // be let through by the gate below, even though it resolves the state.
  const bool macron_was_pending = macron_dead_key_pending_;
  if (key.has_key_code() || key.has_special_key()) {
    // A real key resolves the dead key: the server turns a vowel into the
    // macron and treats anything else as a cancel. Bare modifier events (e.g.
    // holding Shift for the capital form) leave it armed.
    macron_dead_key_pending_ = false;
  }
  // Not gated on IsActivated(): these shortcuts (e.g. Ctrl+Shift+5 to turn
  // Hiragana on, odoriji palette, Manyoshu) must reach the dispatcher from a
  // closed/direct state too, since they turn the IME on themselves via
  // EnsureImeOn/TURN_ON_IME when invoked while inactive. Gating this behind
  // the inactive-forward check below made the toggle one-directional: it
  // only ran once the IME was already active, so Hiragana->ASCII worked but
  // ASCII->Hiragana silently forwarded the keystroke to the application
  // instead (https://github.com/marinaMoji/marinaMoji/issues/13). Mirrors
  // win32/tip/tip_keyevent_handler.cc's OnKey, which dispatches this
  // unconditionally on |open| for the same reason.
  config::Config marina_config;
  if (!IsBackspaceKeyEvent(key) && client_->GetConfig(&marina_config)) {
    commands::Output marina_output;
    if (DispatchMarinaNumberRowShortcut(engine, keycode, modifiers,
                                        marina_config, property_handler_.get(),
                                        client_.get(), &marina_output)) {
      UpdateAll(engine, marina_output);
      MaybeLogIbusDebug("engine.key",
                        "return_number_row_shortcut_consumed consumed=%d",
                        marina_output.consumed());
      return true;
    }
  }

  if (!property_handler_->IsActivated() && !client_->IsDirectModeCommand(key) &&
      !is_shift_toggle && !macron_was_pending) {
    MaybeLogIbusDebug("engine.key", "return_inactive_forward");
    return false;
  }

  key.set_activated(property_handler_->IsActivated());
  key.set_mode(property_handler_->GetOriginalCompositionMode());

  commands::Context context;
  SurroundingTextInfo surrounding_text_info;
  if (GetSurroundingText(engine, &surrounding_text_info)) {
    context.set_preceding_text(surrounding_text_info.preceding_text);
    context.set_following_text(surrounding_text_info.following_text);
  }
  commands::Output output;
  if (!client_->SendKeyWithContext(key, context, &output)) {
    LOG(ERROR) << "SendKey failed";
    MaybeLogIbusDebug("engine.key", "send_key_failed");
    if (IsBackspaceKeyEvent(key)) {
      // Same default as TryHandleEchoBackBackspace: do not delete_surrounding
      // or synthesise a key (issue #36 / LP#2051381).
      if (ShouldForwardEchoBackWithoutSurroundingText()) {
        SurroundingTextInfo info;
        if (engine->CheckCapabilities(IBUS_CAP_SURROUNDING_TEXT) &&
            GetSurroundingText(engine, &info) && !info.preceding_text.empty()) {
          engine->DeleteSurroundingText(-1, 1);
          MaybeLogIbusDebug("engine.key",
                            "return_send_failed_backspace_deleted");
          return true;
        }
        engine->ForwardBackspaceForEchoBack(keyval, keycode);
        MaybeLogIbusDebug("engine.key",
                          "return_send_failed_backspace_echoed");
        return true;
      }
      MaybeLogIbusDebug("engine.key",
                        "return_send_failed_backspace_decline");
      return false;
    }
    MaybeLogIbusDebug("engine.key", "return_send_failed_forward");
    return false;
  }

  MOZC_VLOG(2) << output.ShortDebugString();
  MaybeLogIbusDebug("engine.key",
                    "server_output consumed=%d has_preedit=%d has_result=%d "
                    "has_candidates=%d error=%d",
                    output.consumed(), output.has_preedit(),
                    output.has_result(), output.has_candidate_window(),
                    output.error_code());

  if (output.error_code() == commands::Output::SYNC_LOCKED) {
    SyncOverlayFlashBlockedInput();
    GetCandidateWindowHandler(engine)->Hide(engine);
    MaybeLogIbusDebug("engine.key", "return_sync_locked_consumed");
    return true;
  }

  // Arm the macron dead key from the server's answer rather than from the
  // client's idea of the mode. With the IME switched off, IsActivated() is
  // false while GetOriginalCompositionMode() can still report Hiragana, so a
  // mode test here would miss exactly the Direct-input case this is for.
  // Session::ArmMacronDeadKey consumes the key; ToggleManyoshuHiragana
  // deliberately does not, so consumed() distinguishes them exactly.
  if (IsRightShiftAlone(key) && output.consumed()) {
    macron_dead_key_pending_ = true;
  }

  const bool had_preedit_before = had_preedit_;
  UpdateAll(engine, output);

  if (output.consumed()) {
    if (surround_stale_after_echo_back_) {
      MaybeLogIbusDebug("engine.lifecycle",
                        "surround_stale_after_echo_back cleared reason=consumed_key");
    }
    surround_stale_after_echo_back_ = false;
  }

  // Do not consume Right/Left Shift release so IBus forwards the key-up to the
  // app; otherwise Shift stays stuck (capitals, selection). Failsafe if the
  // session marks these consumed.
  if (output.consumed() && !key.has_key_code() && !key.has_special_key()) {
    if (IsRightShiftAlone(key) || IsLeftShiftAlone(key) ||
        IsCtrlLeftShiftAlone(key)) {
      // UpdateAll already ran above, so the macron placeholder preedit is on
      // screen; returning false here only forwards the Shift key-up to the
      // application as well, which is what keeps Shift from sticking.
      MaybeLogIbusDebug("engine.key",
                        "return_modifier_release_failsafe_forward");
      return false;
    }
  }
  if (surround_stale_after_echo_back_ && !output.consumed() &&
      IsBackspaceKeyEvent(key)) {
    // Surrounding text can lag after Enter echo-back. Never inject Left by
    // default — synthetic keys kill gnome-terminal (issue #36). Opt-in only.
    if (ShouldForwardEchoBackWithoutSurroundingText()) {
      constexpr uint kLeftKeyval = 0xff51;  // IBUS_Left
      engine->ForwardKeyEvent(kLeftKeyval, 0, 0);
      engine->ForwardKeyEvent(kLeftKeyval, 0, IBUS_RELEASE_MASK);
      MaybeLogIbusDebug("engine.key",
                        "return_stale_backspace_left_then_forward");
    } else {
      MaybeLogIbusDebug("engine.key",
                        "return_stale_backspace_forward_only");
    }
    return false;
  }
  if (TryHandleEchoBackBackspace(engine, output, key, had_preedit_before,
                                 keyval, keycode)) {
    MaybeLogIbusDebug("engine.key", "return_echo_back_backspace_consumed");
    return true;
  }
  if (IsBackspaceKeyEvent(key)) {
    const bool consume = output.consumed() &&
                         (HasNonemptyPreedit(output) || had_preedit_before);
    MaybeLogIbusDebug("engine.key", "return_backspace consume=%d", consume);
    return consume;
  }
  if (!output.consumed()) {
    if (key.has_special_key() &&
        key.special_key() == commands::KeyEvent::ENTER) {
      surround_stale_after_echo_back_ = true;
      MaybeLogIbusDebug("engine.lifecycle",
                        "surround_stale_after_echo_back set");
    }
  }
  MaybeLogIbusDebug("engine.key", "return_output_consumed consumed=%d",
                    output.consumed());
  return output.consumed();
}

void MozcEngine::PropertyActivate(IbusEngineWrapper* engine,
                                  const char* property_name,
                                  uint property_state) {
  // Hide/Show toolbar: toggle visibility, persist choice, and update menu label.
  if (property_name != nullptr && strcmp(property_name, "Toolbar") == 0 &&
      MozcToolbarAvailable()) {
    toolbar_visible_ = !toolbar_visible_;
    MozcToolbarSaveVisiblePreference(toolbar_visible_);
    if (toolbar_visible_) {
      MozcToolbarShow(this);
    } else {
      MozcToolbarHide();
    }
    property_handler_->UpdateToolbarLabel(engine, toolbar_visible_);
    return;
  }
  // Keyboard Shortcuts: the floating toolbar no longer has a button for it.
  if (property_name != nullptr &&
      strcmp(property_name, "Option.KeyboardShortcuts") == 0) {
    MozcShortcutsWindowShow();
    return;
  }
  // Reconversion: same path as the Reconvert key binding (CONVERT_REVERSE
  // callback → ResolveSelectionForCommand → surrounding / wl-paste / AT-SPI /
  // caret). On Wayland, selection often needs wl-clipboard (`wl-paste`).
  if (property_name != nullptr &&
      strcmp(property_name, "Option.Reconversion") == 0) {
    commands::Output output;
    commands::SessionCommand* session_command =
        output.mutable_callback()->mutable_session_command();
    session_command->set_type(commands::SessionCommand::CONVERT_REVERSE);
    ExecuteCallback(engine, output);
    return;
  }
  // Odoriji palette button: same as Ctrl+Shift+2 (open iteration marks palette).
  if (property_name != nullptr &&
      strcmp(property_name, "Option.OdorijiPalette") == 0) {
    commands::SessionCommand command;
    command.set_type(commands::SessionCommand::SHOW_ODORIJI_PALETTE);
    commands::Output output;
    if (client_->SendCommand(command, &output)) {
      odoriji_property_show_time_ = Clock::GetAbslTime();
      odoriji_show_pending_ = true;
      odoriji_menu_saw_focus_out_ = false;
      // Always defer the first paint. The engine often still holds the text
      // field's caret when the menu is clicked (so a "usable" check looks fine)
      // but FocusIn after the bounce then re-shows — that paint-then-move is
      // the remaining flash on #25. Stash the Output; FocusIn /
      // set_cursor_location / a short timeout (no-bounce only) paints it once.
      deferred_candidate_output_ = output;
      MaybeLogIbusDebug("engine.odoriji", "show_from_menu defer=1");
      commands::Output without_candidates = output;
      without_candidates.clear_candidate_window();
      UpdateAll(engine, without_candidates);
      ScheduleOdorijiDeferredShowTimeout();
    }
    return;
  }
  property_handler_->ProcessPropertyActivate(engine, property_name,
                                             property_state);
}

void MozcEngine::PropertyHide(IbusEngineWrapper* engine,
                              const char* property_name) {
  // We can ignore the signal.
}

void MozcEngine::PropertyShow(IbusEngineWrapper* engine,
                              const char* property_name) {
  // We can ignore the signal.
}

void MozcEngine::Reset(IbusEngineWrapper* engine) {
  LogLifecycle("reset", engine);
  // IBus/GTK sends Reset when process_key_event returns false (echo-back:
  // Enter, arrows, app shortcuts). RevertSession when preedit is clear breaks
  // the next Backspace delete (surrounding text). Disable/Enable still revert.
  (void)engine;
}

void MozcEngine::SetCapabilities(IbusEngineWrapper* engine, uint capabilities) {
  // Do nothing.
}

void MozcEngine::SetCursorLocation(IbusEngineWrapper* engine, int x, int y,
                                   int w, int h) {
  const bool had_stale = surround_stale_after_echo_back_;
  surround_stale_after_echo_back_ = false;
  if (IsIbusDebugLogEnabled() && had_stale) {
    MaybeLogIbusDebug("engine.lifecycle",
                      "set_cursor_location x=%d y=%d w=%d h=%d "
                      "surround_stale_cleared=1",
                      x, y, w, h);
  }
  // Use the (x,y,w,h) from the IBus set_cursor_location signal so the
  // candidate window is positioned below the cursor. engine_->cursor_area
  // is not guaranteed to be updated by IBus before this callback.
  engine->SetCursorArea(x, y, w, h);
  const IbusEngineWrapper::Rectangle area = {x, y, w, h};
  if (IsUsableCursorArea(area)) {
    last_usable_cursor_area_ = area;
    has_last_usable_cursor_area_ = true;
  }
  // A palette opened from the panel menu may still be waiting for a real caret
  // rect -- some apps report one without a fresh FocusIn. Re-showing goes
  // through UpdateAll, which repositions the candidate window itself, so only
  // fall back to UpdateCursorRect when there is nothing pending.
  if (MaybeReshowOdorijiPalette(engine)) {
    return;
  }
  if (odoriji_show_pending_) {
    // Still waiting for a caret rect worth drawing at: this callback carried
    // an empty one (the menu's, or a placeholder). Redrawing now would only
    // move the palette to the top-left corner and back again -- the flash the
    // reshow exists to avoid.
    return;
  }
  // Typed odoriji / Ctrl+Shift+2 deferred until the first usable caret.
  if (MaybeFlushDeferredCandidateWindow(engine)) {
    return;
  }
  // This callback can still carry an empty rect (a placeholder some apps send
  // before the real caret). Fall back to the last usable rect rather than
  // redraw an already-open candidate window in the corner.
  EnsureUsableCursorArea(engine);
  GetCandidateWindowHandler(engine)->UpdateCursorRect(engine);
}

void MozcEngine::SetContentType(IbusEngineWrapper* engine, uint purpose,
                                uint hints) {
  MaybeLogIbusDebug("engine.lifecycle",
                    "set_content_type purpose=%u hints=%u", purpose, hints);
  const bool prev_disabled = property_handler_->IsDisabled();
  property_handler_->UpdateContentType(engine);
  if (!prev_disabled && property_handler_->IsDisabled()) {
    // Make sure on-going composition is reverted.
    RevertSession(engine);
    ReleaseTrackedModifiers(engine);
  }
}

void MozcEngine::SendToolbarSessionCommand(
    commands::SessionCommand::CommandType type, int32_t candidate_id) {
  commands::SessionCommand command;
  command.set_type(type);
  if (candidate_id >= 0) {
    command.set_id(candidate_id);
  }
  commands::Output output;
  if (!client_->SendCommand(command, &output)) {
    LOG(ERROR) << "SendToolbarSessionCommand failed";
    return;
  }
  if (current_engine_ != nullptr) {
    IbusEngineWrapper wrapper(current_engine_);
    UpdateAll(&wrapper, output);
  }
}

bool MozcEngine::CommitToolbarText(absl::string_view text) {
  // Require a live FocusIn: after the character composer (or any other
  // window) steals focus, CommitText on the stale engine is dropped by the
  // client. Symbols Palette never takes focus, so it still commits here.
  // When unfocused, keep the text and flush it from FocusIn — LibreOffice
  // often needs longer than the toolbar retry window to hand focus back.
  if (text.empty()) {
    return false;
  }
  if (current_engine_ == nullptr || !engine_focused_) {
    pending_toolbar_commit_ = std::string(text);
    pending_toolbar_commit_time_ = Clock::GetAbslTime();
    MaybeLogIbusDebug("engine.toolbar", "commit_queued_until_focus_in");
    return false;
  }
  pending_toolbar_commit_.clear();
  pending_toolbar_commit_time_ = absl::InfinitePast();
  commands::Output output;
  output.mutable_result()->set_value(std::string(text));
  IbusEngineWrapper wrapper(current_engine_);
  UpdateAll(&wrapper, output);
  return true;
}

void MozcEngine::QueueToolbarTextUntilFocusIn(absl::string_view text) {
  if (text.empty()) {
    return;
  }
  pending_toolbar_commit_ = std::string(text);
  pending_toolbar_commit_time_ = Clock::GetAbslTime();
  MaybeLogIbusDebug("engine.toolbar", "composer_queued_until_focus_in");
}

bool MozcEngine::TryFlushPendingToolbarCommit() {
  if (pending_toolbar_commit_.empty()) {
    return true;
  }
  if (current_engine_ == nullptr || !engine_focused_) {
    return false;
  }
  IbusEngineWrapper wrapper(current_engine_);
  MaybeFlushPendingToolbarCommit(&wrapper);
  return pending_toolbar_commit_.empty();
}

void MozcEngine::MaybeFlushPendingToolbarCommit(IbusEngineWrapper* engine) {
  if (pending_toolbar_commit_.empty() || engine == nullptr) {
    return;
  }
  const absl::Time now = Clock::GetAbslTime();
  if (pending_toolbar_commit_time_ != absl::InfinitePast() &&
      now - pending_toolbar_commit_time_ > kPendingToolbarCommitGrace) {
    MaybeLogIbusDebug("engine.toolbar", "commit_queued_expired");
    pending_toolbar_commit_.clear();
    pending_toolbar_commit_time_ = absl::InfinitePast();
    return;
  }
  const std::string text = std::move(pending_toolbar_commit_);
  pending_toolbar_commit_.clear();
  pending_toolbar_commit_time_ = absl::InfinitePast();
  MaybeLogIbusDebug("engine.toolbar", "commit_flushed_on_focus_in");
  commands::Output output;
  output.mutable_result()->set_value(text);
  UpdateAll(engine, output);
  // The character is in the document. Remove the composer's profile result so
  // the LibreOffice extension, which inserts that file when the input method
  // could not, does not insert it a second time.
  FileUtil::Unlink(composer_ids::DefaultResultFilePath()).IgnoreError();
}

void MozcEngine::SetCompositionModeFromToolbar(
    commands::CompositionMode mode) {
  commands::SessionCommand command;
  commands::Output output;
  // Direct input = turn IME off. Session only supports this via TURN_OFF_IME
  // (SWITCH_COMPOSITION_MODE with DIRECT is unimplemented there).
  if (mode == commands::DIRECT) {
    if (composer_ids::IsComposerFocused()) {
      return;
    }
    command.set_type(commands::SessionCommand::TURN_OFF_IME);
    command.set_composition_mode(
        property_handler_->GetOriginalCompositionMode());
  } else {
    command.set_type(commands::SessionCommand::SWITCH_COMPOSITION_MODE);
    commands::CompositionMode cmd_mode = mode;
    if (cmd_mode == commands::FULL_KATAKANA) {
      cmd_mode = commands::MANYOSHU;
    }
    command.set_composition_mode(cmd_mode);
  }
  if (!client_->SendCommand(command, &output)) {
    LOG(ERROR) << "SetCompositionModeFromToolbar SendCommand failed";
    return;
  }
  // When the user picks from the toolbar menu, focus is often on the toolbar
  // so current_engine_ may be null. Sync property state directly in that case.
  // If the engine is focused, UpdateAll → PropertyHandler::Update does the
  // same work *and* refreshes the IME-panel icon; calling
  // UpdateStateFromOutput first made original_composition_mode_ already match
  // the new status, so Update skipped the icon (Katakana/Manyōshū then only
  // appeared on the next keystroke).
  if (current_engine_ != nullptr) {
    IbusEngineWrapper wrapper(current_engine_);
    UpdateAll(&wrapper, output);
  } else {
    property_handler_->UpdateStateFromOutput(output);
  }
  // When user selected Direct, force mode to DIRECT so next key sees it (server
  // may return comeback mode in output).
  if (mode == commands::DIRECT) {
    property_handler_->SetOriginalCompositionMode(commands::DIRECT);
  }
  if (MozcToolbarAvailable()) {
    MozcToolbarUpdate(output);
  }
}

bool MozcEngine::LaunchToolFromToolbar(const char* mode) {
  if (!mode || !client_) return false;
  return client_->LaunchTool(std::string(mode), "");
}

bool MozcEngine::UpdateAll(IbusEngineWrapper* engine,
                           const commands::Output& output) {
  UpdateDeletionRange(engine, output);
  // Related/components: delete the selection only when committing a pick.
  // Cancel (no result, no candidates) drops the deferred delete so Escape
  // leaves the original character in place.
  if (output.has_result()) {
    ApplyPendingSelectionDeletion(engine);
  } else if ((!output.has_candidate_window() ||
              output.candidate_window().candidate_size() == 0) &&
             !HasNonemptyPreedit(output)) {
    ClearPendingSelectionDeletion();
  }
  UpdateResult(engine, output);
  preedit_handler_->Update(engine, output);

  if (ShouldUpdatePreeditTracking(output)) {
    const bool has_preedit = HasNonemptyPreedit(output);
    if (had_preedit_ && !has_preedit) {
      sync::RecordCompositionEnd();
    }
    had_preedit_ = has_preedit;
  }

  // Before drawing a candidate window (the odoriji / iteration-mark palette
  // included), make sure the renderer is not handed an empty cursor rect --
  // which it places at the top-left of the screen. An app that has not yet
  // sent set_cursor_location leaves the engine's rect all-zero; substitute the
  // last rect an app reported instead. If there is still nothing usable,
  // defer the paint until set_cursor_location / FocusIn (issue #25 part 3)
  // rather than flashing in the corner.
  bool defer_candidate_window = false;
  if (output.has_candidate_window() &&
      output.candidate_window().candidate_size() > 0) {
    if (!EnsureUsableCursorArea(engine)) {
      deferred_candidate_output_ = output;
      defer_candidate_window = true;
      MaybeLogIbusDebug("engine.odoriji", "defer_candidate_draw");
    } else if (!odoriji_show_pending_) {
      // A placed draw supersedes any earlier deferral (e.g. Space after a
      // deferred open). Keep a menu-pending stash until MaybeReshow runs.
      deferred_candidate_output_.reset();
    }
  } else if (!odoriji_show_pending_) {
    deferred_candidate_output_.reset();
  }

  if (defer_candidate_window) {
    commands::Output without_candidates = output;
    without_candidates.clear_candidate_window();
    GetCandidateWindowHandler(engine)->Update(engine, without_candidates);
  } else {
    GetCandidateWindowHandler(engine)->Update(engine, output);
  }
  UpdateCandidateIDMapping(output);

  property_handler_->Update(engine, output);

  if (MozcToolbarAvailable()) {
    MozcToolbarUpdate(output);
  }

  LaunchTool(output);
  ExecuteCallback(engine, output);
  // Left Shift, a shortcut or a keymap command may just have turned the IME off.
  if (output.has_status() && !output.status().activated()) {
    SyncComposerInputMode(engine);
  }
  return true;
}

bool MozcEngine::UpdateDeletionRange(IbusEngineWrapper* engine,
                                     const commands::Output& output) {
  // offset < 0: delete characters before the caret (classic reconvert).
  // offset == 0 with length > 0: delete forward from the caret (Wayland caret
  // fallback when the caret sits at the start of the former selection).
  // offset > 0 is unused and rejected.
  if (!output.has_deletion_range() || output.deletion_range().length() <= 0 ||
      output.deletion_range().offset() > 0 ||
      output.deletion_range().offset() + output.deletion_range().length() < 0) {
    return true;
  }
  // The server is told unconditionally that we can delete preceding text (see
  // CreateAndConfigureClient). Plain Backspace after a commit is EchoBack and
  // never reaches here; this path is Undo (e.g. Ctrl+Backspace). Still refuse
  // when the client has no surrounding-text capability — VTE on X11 — so we
  // do not call delete_surrounding_text into a stub (issue #36).
  if (!engine->CheckCapabilities(IBUS_CAP_SURROUNDING_TEXT)) {
    MaybeLogIbusDebug("engine.deletion",
                      "skip_no_surrounding_cap offset=%d length=%d",
                      output.deletion_range().offset(),
                      output.deletion_range().length());
    return true;
  }
  MaybeLogIbusDebug("engine.deletion", "delete_surrounding offset=%d length=%d",
                    output.deletion_range().offset(),
                    output.deletion_range().length());
  engine->DeleteSurroundingText(output.deletion_range().offset(),
                                output.deletion_range().length());
  return true;
}

bool MozcEngine::UpdateResult(IbusEngineWrapper* engine,
                              const commands::Output& output) {
  if (!output.has_result()) {
    MOZC_VLOG(2) << "output doesn't contain result";
    return true;
  }

  engine->CommitText(output.result().value());
  return true;
}

void MozcEngine::ApplyPendingSelectionDeletion(IbusEngineWrapper* engine) {
  if (!pending_selection_deletion_.active) {
    return;
  }
  if (pending_selection_deletion_.can_delete &&
      pending_selection_deletion_.offset <= 0 &&
      pending_selection_deletion_.length > 0 &&
      pending_selection_deletion_.offset +
              pending_selection_deletion_.length >=
          0 &&
      engine->CheckCapabilities(IBUS_CAP_SURROUNDING_TEXT)) {
    MaybeLogIbusDebug(
        "engine.deletion",
        "deferred_delete_surrounding offset=%d length=%d",
        pending_selection_deletion_.offset,
        pending_selection_deletion_.length);
    engine->DeleteSurroundingText(pending_selection_deletion_.offset,
                                  pending_selection_deletion_.length);
  } else {
    MaybeLogIbusDebug("engine.deletion", "deferred_delete_skipped");
  }
  ClearPendingSelectionDeletion();
}

void MozcEngine::ClearPendingSelectionDeletion() {
  pending_selection_deletion_ = PendingSelectionDeletion();
}

bool MozcEngine::UpdateCandidateIDMapping(const commands::Output& output) {
  if (!output.has_candidate_window() ||
      output.candidate_window().candidate_size() == 0) {
    return true;
  }

  unique_candidate_ids_.clear();
  const commands::CandidateWindow& candidate_window = output.candidate_window();
  for (int i = 0; i < candidate_window.candidate_size(); ++i) {
    if (candidate_window.candidate(i).has_id()) {
      const int32_t id = candidate_window.candidate(i).id();
      unique_candidate_ids_.push_back(id);
    } else {
      // The parent node of the cascading window does not have an id since the
      // node does not contain a candidate word.
      unique_candidate_ids_.push_back(kBadCandidateId);
    }
  }
  return true;
}

void MozcEngine::UpdatePreeditMethod() {
  config::Config config;
  if (!client_->GetConfig(&config)) {
    LOG(ERROR) << "GetConfig failed";
    return;
  }
  preedit_method_ = config.has_preedit_method() ? config.preedit_method()
                                                : config::Config::ROMAN;
}

bool MozcEngine::GetConfig(config::Config* config) {
  if (client_ == nullptr || config == nullptr) return false;
  return client_->GetConfig(config);
}

void MozcEngine::SyncData(bool force) {
  if (client_ == nullptr) {
    return;
  }

  const absl::Time current_time = Clock::GetAbslTime();
  if (force || (current_time >= last_sync_time_ &&
                current_time - last_sync_time_ >= kSyncDataInterval)) {
    MOZC_VLOG(1) << "Syncing data";
    client_->SyncData();
    last_sync_time_ = current_time;
  }
}

bool MozcEngine::LaunchTool(const commands::Output& output) const {
  if (!client_->LaunchToolWithProtoBuf(output)) {
    MOZC_VLOG(2) << output.ShortDebugString() << " Launch Failed";
    return false;
  }

  return true;
}

void MozcEngine::LogLifecycle(const char* event, IbusEngineWrapper* engine) {
  if (!IsIbusDebugLogEnabled()) {
    return;
  }
  // Focus moves are what heal (and what expose) stale key-tracking state, so
  // record enough of the engine's view to tell an app switch from a widget
  // change within one app when reading a log after the fact.
  MaybeLogIbusDebug(
      "engine.lifecycle", "%s name=%s activated=%d disabled=%d mode=%d", event,
      engine == nullptr ? "(null)" : std::string(engine->GetName()).c_str(),
      property_handler_ == nullptr ? -1 : property_handler_->IsActivated(),
      property_handler_ == nullptr ? -1 : property_handler_->IsDisabled(),
      property_handler_ == nullptr
          ? -1
          : property_handler_->GetOriginalCompositionMode());
}

void MozcEngine::LogClientCapabilities(IbusEngineWrapper* engine) {
  if (!IsIbusDebugLogEnabled() || engine == nullptr) {
    return;
  }
  // Surrounding-text support is what decides whether an echo-back Backspace can
  // be done without injecting key events, so record it per focused client: the
  // same engine behaves differently in two applications, and the log otherwise
  // gives no way to tell which one is on screen.
  // The full mask is logged raw so the remaining bits can be decoded after the
  // fact; only surrounding-text is broken out, being the one that changes what
  // the echo-back path does.
  const uint caps = engine->GetCapabilities();
  MaybeLogIbusDebug("engine.lifecycle",
                    "capabilities caps=0x%x surrounding_text=%d", caps,
                    (caps & IBUS_CAP_SURROUNDING_TEXT) != 0);
}

void MozcEngine::ReleaseTrackedModifiers(IbusEngineWrapper* engine) {
  if (engine == nullptr) {
    return;
  }
  MaybeLogIbusDebug("engine.lifecycle", "release_tracked_modifiers");
  key_event_handler_->ForwardTrackedReleases(engine);
  key_event_handler_->Clear();
}

void MozcEngine::RevertSession(IbusEngineWrapper* engine) {
  // TODO(team): We should skip following actions when there is no on-going
  // composition.
  commands::SessionCommand command;
  command.set_type(commands::SessionCommand::REVERT);
  commands::Output output;
  if (!client_->SendCommand(command, &output)) {
    LOG(ERROR) << "RevertSession() failed";
    return;
  }
  UpdateAll(engine, output);
}

// static
bool MozcEngine::IsUsableCursorArea(
    const IbusEngineWrapper::Rectangle& area) {
  // An all-zero rect is what the engine holds before any app has reported a
  // caret, and what some toolkits report while a menu owns the focus.
  // Reject that so we do not paint the candidate window in the top-left
  // corner (issue #25).
  //
  // Caret rectangles often have width 0 (a vertical I-beam) with a positive
  // line height. Requiring width > 0 used to treat those as unusable, so
  // every Mozc candidate draw was deferred forever on GNOME/Wayland apps
  // that report w=0 (e.g. x=504 y=490 w=0 h=44). Height and a non-(0,0)
  // origin are enough to place the window under the caret.
  if (area.height <= 0) {
    return false;
  }
  return area.x != 0 || area.y != 0;
}

bool MozcEngine::EnsureUsableCursorArea(IbusEngineWrapper* engine) {
  if (IsUsableCursorArea(engine->GetCursorArea())) {
    return true;
  }
  if (!has_last_usable_cursor_area_) {
    // Nothing worth drawing at has ever been reported this session (a freshly
    // opened application that has not sent set_cursor_location yet). Caller
    // should defer the candidate window (issue #25) rather than paint the
    // corner.
    return false;
  }
  // The engine's rect is empty -- the app has not reported a caret yet, or the
  // ibus panel menu owns the focus. The last rect an app reported is a better
  // guess than the top-left corner, whatever put the candidate window on
  // screen (typed odoriji, Ctrl+Shift+2, or the IME menu).
  engine->SetCursorArea(last_usable_cursor_area_.x, last_usable_cursor_area_.y,
                        last_usable_cursor_area_.width,
                        last_usable_cursor_area_.height);
  // The substituted rect may come from a different application; do not let its
  // left edge be carried into a later same-line preedit.
  mozc_candidate_window_handler_.ClearCursorPositionCache();
  return true;
}

void MozcEngine::CancelOdorijiDeferredShowTimeout() {
  if (odoriji_deferred_show_timeout_id_ == 0) {
    return;
  }
  g_source_remove(odoriji_deferred_show_timeout_id_);
  odoriji_deferred_show_timeout_id_ = 0;
}

void MozcEngine::ScheduleOdorijiDeferredShowTimeout() {
  CancelOdorijiDeferredShowTimeout();
  odoriji_deferred_show_timeout_id_ = g_timeout_add(
      kOdorijiDeferredShowTimeoutMsec, OdorijiDeferredShowTimeoutCb, this);
}

// static
gboolean MozcEngine::OdorijiDeferredShowTimeoutCb(gpointer user_data) {
  auto* self = static_cast<MozcEngine*>(user_data);
  self->odoriji_deferred_show_timeout_id_ = 0;
  if (self->current_engine_ == nullptr) {
    return G_SOURCE_REMOVE;
  }
  // A FocusOut means the panel likely stole focus; painting here can land on
  // the menu's caret rect and then jump — the flash. Wait for FocusIn.
  if (self->odoriji_menu_saw_focus_out_) {
    MaybeLogIbusDebug("engine.odoriji", "defer_timeout_skip_after_focus_out");
    return G_SOURCE_REMOVE;
  }
  IbusEngineWrapper wrapper(self->current_engine_);
  // No bounce: paint the stashed Output once if a caret rect is usable.
  self->MaybeReshowOdorijiPalette(&wrapper);
  return G_SOURCE_REMOVE;
}

bool MozcEngine::MaybeFlushDeferredCandidateWindow(IbusEngineWrapper* engine) {
  if (!deferred_candidate_output_.has_value()) {
    return false;
  }
  if (!EnsureUsableCursorArea(engine)) {
    return false;
  }
  commands::Output output = std::move(*deferred_candidate_output_);
  deferred_candidate_output_.reset();
  CancelOdorijiDeferredShowTimeout();
  MaybeLogIbusDebug("engine.odoriji", "flush_deferred_candidate_draw");
  UpdateAll(engine, output);
  return true;
}

bool MozcEngine::MaybeReshowOdorijiPalette(IbusEngineWrapper* engine) {
  if (!odoriji_show_pending_) {
    return false;
  }
  if (Clock::GetAbslTime() - odoriji_property_show_time_ >
      kOdorijiPropertyReshowWindow) {
    CancelOdorijiDeferredShowTimeout();
    odoriji_show_pending_ = false;
    odoriji_menu_saw_focus_out_ = false;
    deferred_candidate_output_.reset();
    return false;
  }
  if (!EnsureUsableCursorArea(engine)) {
    // Focus is back but no usable caret rect has arrived yet. Stay pending:
    // painting here would flash the palette in the top-left corner, and the
    // set_cursor_location that follows is the event we actually want.
    return false;
  }
  if (!deferred_candidate_output_.has_value()) {
    // Nothing stashed (should not happen with always-defer menu activate).
    odoriji_show_pending_ = false;
    odoriji_menu_saw_focus_out_ = false;
    CancelOdorijiDeferredShowTimeout();
    return false;
  }
  odoriji_show_pending_ = false;
  odoriji_menu_saw_focus_out_ = false;
  CancelOdorijiDeferredShowTimeout();
  commands::Output output = std::move(*deferred_candidate_output_);
  deferred_candidate_output_.reset();
  MaybeLogIbusDebug("engine.odoriji", "show_deferred_from_menu");
  UpdateAll(engine, output);
  return true;
}

bool MozcEngine::ExecuteCallback(IbusEngineWrapper* engine,
                                 const commands::Output& output) {
  if (!output.has_callback()) {
    return false;
  }

  // TODO(nona): Make IBus interface class and add unittest for ibus APIs.
  if (!output.callback().has_session_command()) {
    LOG(ERROR) << "callback does not have session_command";
    return false;
  }

  const commands::SessionCommand& callback_command =
      output.callback().session_command();

  if (!callback_command.has_type()) {
    LOG(ERROR) << "callback_command has no type";
    return false;
  }

  commands::SessionCommand session_command;
  session_command.set_type(callback_command.type());

  // TODO(nona): Make a function to handle CONVERT_REVERSE.
  // Used by CONVERT_REVERSE and/or UNDO
  // This value represents how many characters are selected as a relative
  // distance of characters. Positive value represents forward text selection
  // and negative value represents backword text selection.
  // Note that you should not allow 0x80000000 for |relative_selected_length|
  // because you cannot safely use |-relative_selected_length| nor
  // |abs(relative_selected_length)| in this case due to integer overflow.
  SurroundingTextInfo surrounding_text_info;
  ResolvedSelection resolved_selection;

  switch (callback_command.type()) {
    case commands::SessionCommand::UNDO:
      // Having |IBUS_CAP_SURROUNDING_TEXT| does not necessarily mean that the
      // client supports |ibus_engine_delete_surrounding_text()|, but there is
      // no other good criteria.
      if (!(engine->CheckCapabilities(IBUS_CAP_SURROUNDING_TEXT))) {
        return false;
      }
      break;
    case commands::SessionCommand::CONVERT_REVERSE:
    case commands::SessionCommand::CONVERT_RELATED:
    case commands::SessionCommand::CONVERT_COMPONENTS: {
      // Surrounding selection is preferred, but on GNOME Wayland cursor and
      // anchor are often equal (ibus#2760). Fall back to primary selection,
      // AT-SPI, then characters beside the caret (primary before caret so a
      // caret at the start of a mouse highlight does not pick the neighbour).
      const bool surrounding_ok =
          GetSurroundingText(engine, &surrounding_text_info);
      resolved_selection = ResolveSelectionForCommand(
          callback_command.type(),
          ToSurroundingSnapshot(surrounding_text_info, surrounding_ok));
      if (resolved_selection.text.empty()) {
        MaybeLogIbusDebug(
            "engine.selection",
            "resolve_failed type=%d surrounding=%d cursor=%u chars=%zu",
            static_cast<int>(callback_command.type()), surrounding_ok ? 1 : 0,
            surrounding_text_info.cursor_pos,
            Util::CharsLen(surrounding_text_info.surrounding_text));
        return false;
      }
      MaybeLogIbusDebug(
          "engine.selection",
          "resolved source=%s chars=%zu can_delete=%d",
          SelectionSourceName(resolved_selection.source),
          Util::CharsLen(resolved_selection.text),
          resolved_selection.can_delete ? 1 : 0);
      session_command.set_text(resolved_selection.text);
      break;
    }
    default:
      return false;
  }

  commands::Output new_output;
  if (!client_->SendCommand(session_command, &new_output)) {
    LOG(ERROR) << "Callback Command Failed";
    return false;
  }

  const bool related_or_components =
      callback_command.type() == commands::SessionCommand::CONVERT_RELATED ||
      callback_command.type() == commands::SessionCommand::CONVERT_COMPONENTS;
  const bool is_convert_reverse =
      callback_command.type() == commands::SessionCommand::CONVERT_REVERSE;
  const bool replace_selection =
      is_convert_reverse ||
      (related_or_components &&
       (new_output.has_preedit() || new_output.has_candidate_window()));
  // Preceding delete (offset < 0) is the well-tested path. Forward delete
  // (offset == 0) is required when Wayland leaves the caret at the *start*
  // of the highlight. Related/components defer the delete until a candidate
  // is committed so Escape leaves the original character visible.
  //
  // CONVERT_REVERSE used to delete immediately (classic reconvert). On GNOME
  // Wayland the IBus panel menu (and sometimes the candidate window) bounces
  // FocusOut within a few ms; FocusOut → RevertSession then canceled the
  // conversion without restoring source_text, so the buffer stayed empty
  // ("reconversion changes the characters, then deletes them"). Defer the
  // delete like related/components and arm the same FocusOut grace below.
  if (replace_selection && resolved_selection.can_delete &&
      resolved_selection.deletion_offset <= 0 &&
      resolved_selection.deletion_length > 0) {
    if (related_or_components || is_convert_reverse) {
      pending_selection_deletion_.active = true;
      pending_selection_deletion_.can_delete = true;
      pending_selection_deletion_.offset = resolved_selection.deletion_offset;
      pending_selection_deletion_.length = resolved_selection.deletion_length;
      MaybeLogIbusDebug(
          "engine.deletion",
          "defer_selection_delete offset=%d length=%d",
          pending_selection_deletion_.offset,
          pending_selection_deletion_.length);
    } else {
      commands::DeletionRange* range = new_output.mutable_deletion_range();
      range->set_offset(resolved_selection.deletion_offset);
      range->set_length(resolved_selection.deletion_length);
    }
  }

  if (related_or_components || is_convert_reverse) {
    related_candidates_show_time_ = Clock::GetAbslTime();
  }

  // Here uses recursion of UpdateAll but it's okay because the converter
  // ensures that the second output never contains callback.
  UpdateAll(engine, new_output);
  return true;
}

CandidateWindowHandlerInterface* MozcEngine::GetCandidateWindowHandler(
    IbusEngineWrapper* engine) {
  if (use_mozc_candidate_window_ &&
      engine->CheckCapabilities(IBUS_CAP_PREEDIT_TEXT)) {
    return &mozc_candidate_window_handler_;
  }
  return &ibus_candidate_window_handler_;
}

bool CanUseMozcCandidateWindow(
    const IbusConfig& ibus_config,
    const absl::flat_hash_map<std::string, std::string>& env) {
  if (!ibus_config.IsMozcRendererEnabled()) {
    return false;
  }

  const std::optional<absl::string_view> env_candidate_window =
      GetMapValue(env, "MOZC_IBUS_CANDIDATE_WINDOW");
  if (env_candidate_window.has_value() &&
      env_candidate_window.value() == "ibus") {
    return false;
  }

  if (!IsWaylandSession(env)) {
    return true;
  }

  const std::vector<std::string> current_desktops = GetCurrentDesktops(env);
  if (current_desktops.empty()) {
    return false;
  }
  for (const std::string& compatible_desktop :
       ibus_config.GetMozcRendererCompatibleWaylandDesktopNames()) {
    if (std::find(current_desktops.begin(), current_desktops.end(),
                  compatible_desktop) != current_desktops.end()) {
      return true;
    }
  }
  return false;
}

}  // namespace ibus
}  // namespace mozc
