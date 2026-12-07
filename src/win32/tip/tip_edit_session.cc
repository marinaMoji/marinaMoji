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

#include "win32/tip/tip_edit_session.h"

#include <msctf.h>
#include <wil/com.h>
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/log/check.h"
#include "absl/strings/str_cat.h"
#include "base/win32/com.h"
#include "base/win32/wide_char.h"
#include "base/win32/win_util.h"
#include "client/client_interface.h"
#include "composer_ids/composer_result.h"
#include "protocol/candidate_window.pb.h"
#include "protocol/commands.pb.h"
#include "win32/base/conversion_mode_util.h"
#include "win32/base/keyevent_handler.h"
#include "win32/base/deleter.h"
#include "win32/base/input_state.h"
#include "win32/base/toolbar_config.h"
#include "win32/tip/tip_composition_util.h"
#include "win32/tip/tip_dll_module.h"
#include "win32/tip/tip_edit_session_impl.h"
#include "win32/tip/tip_input_mode_manager.h"
#include "win32/tip/tip_private_context.h"
#include "win32/tip/tip_range_util.h"
#include "win32/tip/tip_status.h"
#include "win32/tip/tip_surrounding_text.h"
#include "win32/tip/tip_text_service.h"
#include "win32/tip/tip_thread_context.h"
#include "win32/tip/tip_ui_handler.h"

namespace mozc {
namespace win32 {
namespace tsf {
namespace {

using ::mozc::commands::CandidateWindow;
using ::mozc::commands::DeletionRange;
using ::mozc::commands::Output;
using ::mozc::commands::SessionCommand;
using Candidate = ::mozc::commands::CandidateWindow_Candidate;
using CompositionMode = ::mozc::commands::CompositionMode;
using SpecialKey = ::mozc::commands::KeyEvent_SpecialKey;
using CommandType = ::mozc::commands::SessionCommand::CommandType;

// This class is an implementation class for the ITfEditSession classes, which
// is an observer for exclusively updating the text store of a TSF thread
// manager.
class AsyncLayoutChangeEditSessionImpl final
    : public TipComImplements<ITfEditSession> {
 public:
  AsyncLayoutChangeEditSessionImpl(
      wil::com_ptr_nothrow<TipTextService> text_service,
      wil::com_ptr_nothrow<ITfContext> context)
      : text_service_(std::move(text_service)), context_(std::move(context)) {}

  // The ITfEditSession interface method.
  // This function is called back by the TSF thread manager when an edit
  // request is granted.
  STDMETHODIMP DoEditSession(TfEditCookie read_cookie) override {
    // Ignore the returned code as TipUiHandler::UpdateUI will be called
    // anyway.
    text_service_->GetThreadContext()
        ->GetInputModeManager()
        ->OnMoveFocusedWindow();

    TipEditSessionImpl::UpdateUI(text_service_.get(), context_.get(),
                                 read_cookie);
    return S_OK;
  }

 private:
  wil::com_ptr_nothrow<TipTextService> text_service_;
  wil::com_ptr_nothrow<ITfContext> context_;
};

bool OnLayoutChangedAsyncImpl(TipTextService* text_service,
                              ITfContext* context) {
  if (!text_service || !context) {
    return false;
  }

  auto edit_session =
      MakeComPtr<AsyncLayoutChangeEditSessionImpl>(text_service, context);

  HRESULT edit_session_result = S_OK;
  const HRESULT hr = context->RequestEditSession(
      text_service->GetClientID(), edit_session.get(),
      TF_ES_ASYNCDONTCARE | TF_ES_READ, &edit_session_result);
  return SUCCEEDED(hr) && SUCCEEDED(edit_session_result);
}

// This class is an implementation class for the ITfEditSession classes, which
// is an observer for exclusively updating the text store of a TSF thread
// manager.
class AsyncSetFocusEditSessionImpl final
    : public TipComImplements<ITfEditSession> {
 public:
  AsyncSetFocusEditSessionImpl(
      wil::com_ptr_nothrow<TipTextService> text_service,
      wil::com_ptr_nothrow<ITfContext> context)
      : text_service_(std::move(text_service)), context_(std::move(context)) {}

  // The ITfEditSession interface method.
  // This function is called back by the TSF thread manager when an edit
  // request is granted.
  STDMETHODIMP DoEditSession(TfEditCookie read_cookie) override {
    std::vector<InputScope> input_scopes;
    wil::com_ptr_nothrow<ITfRange> selection_range;
    TfActiveSelEnd active_sel_end = TF_AE_NONE;
    if (SUCCEEDED(TipRangeUtil::GetDefaultSelection(
            context_.get(), read_cookie, &selection_range, &active_sel_end))) {
      TipRangeUtil::GetInputScopes(selection_range.get(), read_cookie,
                                   &input_scopes);
    }
    ITfThreadMgr* thread_manager = text_service_->GetThreadManager();
    TipThreadContext* thread_context = text_service_->GetThreadContext();
    DWORD system_input_mode = 0;
    if (!TipStatus::GetInputModeConversion(
            thread_manager, text_service_->GetClientID(), &system_input_mode)) {
      return E_FAIL;
    }
    const auto action = thread_context->GetInputModeManager()->OnSetFocus(
        TipStatus::IsOpen(thread_manager), system_input_mode, input_scopes);
    if (action == TipInputModeManager::kUpdateUI) {
      TipEditSessionImpl::UpdateUI(text_service_.get(), context_.get(),
                                   read_cookie);
    }
    return S_OK;
  }

 private:
  wil::com_ptr_nothrow<TipTextService> text_service_;
  wil::com_ptr_nothrow<ITfContext> context_;
};

bool OnUpdateOnOffModeAsync(TipTextService* text_service, ITfContext* context,
                            bool open) {
  // marinaMoji: no Direct input inside the character composer. Whatever closed
  // the IME (Hankaku/Zenkaku, the language bar, ...), open it again.
  if (!open && composer_ids::IsComposerProcess()) {
    return TipStatus::SetIMEOpen(text_service->GetThreadManager(),
                                 text_service->GetClientID(), true);
  }
  // marinaMoji: ignore transient IME-off while the Symbols Palette (character
  // composer) is open. Palette UI can briefly report open/close=false without
  // the user choosing Direct; honouring it snaps the toolbar to Direct.
  if (!open) {
    TipPrivateContext* private_context =
        text_service->GetPrivateContext(context);
    if (private_context != nullptr &&
        private_context->symbols_palette_visible()) {
      return true;
    }
  }
  const auto action = text_service->GetThreadContext()
                          ->GetInputModeManager()
                          ->OnChangeOpenClose(open);
  if (action == TipInputModeManager::kUpdateUI) {
    return OnLayoutChangedAsyncImpl(text_service, context);
  }
  return true;
}

// This class is an implementation class for the ITfEditSession classes, which
// is an observer for exclusively updating the text store of a TSF thread
// manager.
class AsyncSwitchInputModeEditSessionImpl final
    : public TipComImplements<ITfEditSession> {
 public:
  AsyncSwitchInputModeEditSessionImpl(
      wil::com_ptr_nothrow<TipTextService> text_service,
      wil::com_ptr_nothrow<ITfContext> context, bool open, uint32_t native_mode)
      : text_service_(std::move(text_service)),
        context_(std::move(context)),
        open_(open),
        native_mode_(native_mode) {}

  // The ITfEditSession interface method.
  // This function is called back by the TSF thread manager when an edit
  // request is granted.
  STDMETHODIMP DoEditSession(TfEditCookie write_cookie) override {
    TipPrivateContext* private_context =
        text_service_->GetPrivateContext(context_.get());
    if (!private_context) {
      // This is an unmanaged context. It's OK. Nothing to do.
      return S_OK;
    }

    const TipInputModeManager* input_mode_manager =
        text_service_->GetThreadContext()->GetInputModeManager();

    CompositionMode mozc_mode = commands::HIRAGANA;
    if (!ConversionModeUtil::ToMozcMode(native_mode_, &mozc_mode)) {
      return E_FAIL;
    }
    Output output;
    if (!open_) {
      // The next on/off mode is OFF. Send TURN_OFF_IME to update the converter
      // state.
      SessionCommand command;
      command.set_type(commands::SessionCommand::TURN_OFF_IME);
      command.set_composition_mode(mozc_mode);
      if (!private_context->GetClient()->SendCommand(command, &output)) {
        return E_FAIL;
      }
    } else if (!input_mode_manager->GetEffectiveOpenClose()) {
      // The next on/off mode is ON but the state of input mode manager is
      // OFF. Send TURN_ON_IME to update the converter state.
      SessionCommand command;
      command.set_type(commands::SessionCommand::TURN_ON_IME);
      command.set_composition_mode(mozc_mode);
      if (!private_context->GetClient()->SendCommand(command, &output)) {
        return E_FAIL;
      }
    } else {
      // The next on/off mode and the state of input mode manager is
      // consistent. Send SWITCH_COMPOSITION_MODE to update the converter state.
      SessionCommand command;
      command.set_type(SessionCommand::SWITCH_COMPOSITION_MODE);
      command.set_composition_mode(mozc_mode);
      if (!private_context->GetClient()->SendCommand(command, &output)) {
        return E_FAIL;
      }
    }
    return TipEditSessionImpl::UpdateContext(
        text_service_.get(), context_.get(), write_cookie, output);
  }

 private:
  wil::com_ptr_nothrow<TipTextService> text_service_;
  wil::com_ptr_nothrow<ITfContext> context_;
  bool open_;
  uint32_t native_mode_;
};

bool OnSwitchInputModeAsync(TipTextService* text_service, ITfContext* context,
                            bool open, uint32_t native_mode) {
  if (!open && composer_ids::IsComposerProcess()) {
    return true;
  }
  auto edit_session = MakeComPtr<AsyncSwitchInputModeEditSessionImpl>(
      text_service, context, open, native_mode);

  HRESULT edit_session_result = S_OK;
  const HRESULT hr = context->RequestEditSession(
      text_service->GetClientID(), edit_session.get(),
      TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &edit_session_result);
  return SUCCEEDED(hr) && SUCCEEDED(edit_session_result);
}

// This class is an implementation class for the ITfEditSession classes, which
// is an observer for exclusively updating the text store of a TSF thread
// manager.
class AsyncSessionCommandEditSessionImpl final
    : public TipComImplements<ITfEditSession> {
 public:
  AsyncSessionCommandEditSessionImpl(
      wil::com_ptr_nothrow<TipTextService> text_service,
      wil::com_ptr_nothrow<ITfContext> context,
      const SessionCommand& session_command)
      : text_service_(std::move(text_service)),
        context_(std::move(context)),
        session_command_(session_command) {}

  // The ITfEditSession interface method.
  // This function is called back by the TSF thread manager when an edit
  // request is granted.
  STDMETHODIMP DoEditSession(TfEditCookie write_cookie) override {
    Output output;
    TipPrivateContext* private_context =
        text_service_->GetPrivateContext(context_.get());
    if (private_context == nullptr) {
      return E_FAIL;
    }
    if (!private_context->GetClient()->SendCommand(session_command_, &output)) {
      return E_FAIL;
    }
    // marinaMoji: mirrors the KeyEvent path (KeyEventHandler::MaybeSpawnTool
    // is otherwise only invoked after SendKey), so SessionCommands that set
    // Output::launch_tool_mode (e.g. LAUNCH_WORD_REGISTER_DIALOG, which also
    // carries the dialog's prefill, or the toolbar's LAUNCH_CONFIG_DIALOG)
    // actually spawn the tool too.
    KeyEventHandler::MaybeSpawnTool(private_context->GetClient(), &output);
    return TipEditSessionImpl::UpdateContext(
        text_service_.get(), context_.get(), write_cookie, output);
  }

 private:
  wil::com_ptr_nothrow<TipTextService> text_service_;
  wil::com_ptr_nothrow<ITfContext> context_;
  SessionCommand session_command_;
};

bool OnSessionCommandAsync(TipTextService* text_service, ITfContext* context,
                           const SessionCommand& session_command) {
  auto edit_session = MakeComPtr<AsyncSessionCommandEditSessionImpl>(
      text_service, context, session_command);

  HRESULT edit_session_result = S_OK;
  const HRESULT hr = context->RequestEditSession(
      text_service->GetClientID(), edit_session.get(),
      TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &edit_session_result);
  return SUCCEEDED(hr) && SUCCEEDED(edit_session_result);
}

// marinaMoji: same as OnSessionCommandAsync but TF_ES_SYNC so the caller
// (SendMessageTimeout from the renderer) does not return until the session
// has applied the Output. Needed for Symbols Palette odoriji insert
// (INSERT_ODORIJI_DEFAULT with |id|) and for candidate-window SUBMIT.

bool OnSessionCommandSync(TipTextService* text_service, ITfContext* context,
                          const SessionCommand& session_command) {
  auto edit_session = MakeComPtr<AsyncSessionCommandEditSessionImpl>(
      text_service, context, session_command);

  HRESULT edit_session_result = S_OK;
  const HRESULT hr = context->RequestEditSession(
      text_service->GetClientID(), edit_session.get(),
      TF_ES_SYNC | TF_ES_READWRITE, &edit_session_result);
  return SUCCEEDED(hr) && SUCCEEDED(edit_session_result);
}

bool TurnOnImeAndTryToReconvertFromIme(
    TipTextService* text_service, ITfContext* context,
    SessionCommand::CommandType command_type =
        SessionCommand::CONVERT_REVERSE) {
  if (context == nullptr) {
    return false;
  }
  if (command_type != SessionCommand::CONVERT_REVERSE &&
      command_type != SessionCommand::CONVERT_RELATED &&
      command_type != SessionCommand::CONVERT_COMPONENTS) {
    return false;
  }

  TipSurroundingTextInfo info;
  bool need_async_edit_session = false;
  if (!TipSurroundingText::PrepareForReconversionFromIme(
          text_service, context, &info, &need_async_edit_session)) {
    return false;
  }

  // Currently this is not supported.
  if (info.in_composition) {
    return false;
  }

  std::string text_utf8 = WideToUtf8(info.selected_text);
  if (text_utf8.empty()) {
    const bool open = text_service->GetThreadContext()
                          ->GetInputModeManager()
                          ->GetEffectiveOpenClose();
    if (open) {
      return true;
    }
    // Currently Mozc server will not turn on IME when |text_utf8| is empty but
    // people expect IME will be turned on even when the reconversion does
    // nothing.  b/4225148.
    return OnUpdateOnOffModeAsync(text_service, context, true);
  }

  TipPrivateContext* private_context = text_service->GetPrivateContext(context);
  if (!private_context) {
    // This is an unmanaged context. It's OK. Nothing to do.
    return true;
  }

  Output output;
  {
    SessionCommand command;
    command.set_type(command_type);
    command.set_text(text_utf8);
    if (!private_context->GetClient()->SendCommand(command, &output)) {
      return false;
    }
  }

  if (output.has_callback() && output.callback().has_session_command() &&
      output.callback().session_command().has_type()) {
    // do not allow recursive call.
    return false;
  }

  if (need_async_edit_session) {
    return TipEditSession::OnOutputReceivedAsync(text_service, context,
                                                 std::move(output));
  } else {
    return TipEditSession::OnOutputReceivedSync(text_service, context,
                                                std::move(output));
  }
}

bool UndoCommint(TipTextService* text_service, ITfContext* context) {
  if (context == nullptr) {
    return false;
  }

  TipPrivateContext* private_context = text_service->GetPrivateContext(context);
  if (!private_context) {
    // This is an unmanaged context. It's OK. Nothing to do.
    return true;
  }

  Output output;
  {
    SessionCommand command;
    command.set_type(SessionCommand::UNDO);
    if (!private_context->GetClient()->SendCommand(command, &output)) {
      return false;
    }
  }

  if (!output.has_deletion_range()) {
    return false;
  }

  const DeletionRange& deletion_range = output.deletion_range();
  if (deletion_range.offset() > 0 ||
      -deletion_range.offset() != deletion_range.length()) {
    return false;
  }
  const size_t num_characters_to_be_deleted_codepoint =
      -deletion_range.offset();
  if (!TipSurroundingText::DeletePrecedingText(
          text_service, context, num_characters_to_be_deleted_codepoint)) {
    // If TSF-based delete-preceding-text fails, use backspace forwarding as
    // a fall back.

    // Make sure the pending output does not have |deletion_range|.
    // Otherwise, an infinite loop will be created.
    Output pending_output = output;
    pending_output.clear_deletion_range();

    // actually |next_state| will be ignored in TSF Mozc.
    // So it is OK to pass the default value.
    InputState next_state;
    private_context->GetDeleter()->BeginDeletion(deletion_range.length(),
                                                 pending_output, next_state);
    return true;
  }

  if (output.has_callback() && output.callback().has_session_command() &&
      output.callback().session_command().has_type()) {
    // do not allow recursive call.
    return false;
  }

  // Undo commit should be called from and only from the key event handler.
  return TipEditSession::OnOutputReceivedSync(text_service, context,
                                              std::move(output));
}

bool IsCandidateFocused(const Output& output, uint32_t candidate_id) {
  if (!output.has_candidate_window()) {
    return false;
  }
  const CandidateWindow& candidate_window = output.candidate_window();

  if (!candidate_window.has_focused_index()) {
    return false;
  }
  const uint32_t focused_index = candidate_window.focused_index();
  for (size_t i = 0; i < candidate_window.candidate_size(); ++i) {
    const Candidate& candidate = candidate_window.candidate(i);
    if (candidate.index() != focused_index) {
      continue;
    }
    if (candidate.id() == candidate_id) {
      return true;
    }
  }
  return false;
}

// This class is an implementation class for the ITfEditSession classes, which
// is an observer for exclusively updating the text store of a TSF thread
// manager.
class SyncEditSessionImpl final : public TipComImplements<ITfEditSession> {
 public:
  SyncEditSessionImpl(wil::com_ptr_nothrow<TipTextService> text_service,
                      wil::com_ptr_nothrow<ITfContext> context, Output output)
      : text_service_(std::move(text_service)),
        context_(std::move(context)),
        output_(std::move(output)) {}

  // The ITfEditSession interface method.
  // This function is called back by the TSF thread manager when an edit
  // request is granted.
  STDMETHODIMP DoEditSession(TfEditCookie write_cookie) override {
    return TipEditSessionImpl::UpdateContext(
        text_service_.get(), context_.get(), write_cookie, output_);
  }

 private:
  wil::com_ptr_nothrow<TipTextService> text_service_;
  wil::com_ptr_nothrow<ITfContext> context_;
  Output output_;
};

enum EditSessionMode {
  kDontCare = 0,
  kAsync,
  kSync,
};

bool OnOutputReceivedImpl(TipTextService* text_service, ITfContext* context,
                          Output new_output, EditSessionMode mode) {
  if (new_output.has_callback() &&
      new_output.callback().has_session_command() &&
      new_output.callback().session_command().has_type()) {
    // Callback exists.
    const SessionCommand::CommandType& type =
        new_output.callback().session_command().type();
    switch (type) {
      case SessionCommand::CONVERT_REVERSE:
      case SessionCommand::CONVERT_RELATED:
      case SessionCommand::CONVERT_COMPONENTS:
        return TurnOnImeAndTryToReconvertFromIme(text_service, context, type);
      case SessionCommand::UNDO:
        return UndoCommint(text_service, context);
      default:
        break;
    }
  }

  auto edit_session = MakeComPtr<SyncEditSessionImpl>(text_service, context,
                                                      std::move(new_output));

  TipThreadContext* thread_context = text_service->GetThreadContext();

  if (mode == kSync && thread_context->use_async_lock_in_key_handler()) {
    // A workaround for MS Word's failure mode.
    // See https://github.com/google/mozc/issues/819 for details.
    // TODO(https://github.com/google/mozc/issues/821): Remove this workaround.
    mode = kAsync;
  }

  DWORD edit_session_flag = TF_ES_READWRITE;
  switch (mode) {
    case kAsync:
      edit_session_flag |= TF_ES_ASYNC;
      break;
    case kSync:
      edit_session_flag |= TF_ES_SYNC;
      break;
    case kDontCare:
      edit_session_flag |= TF_ES_ASYNCDONTCARE;
      break;
    default:
      DCHECK(false) << "unknown mode: " << mode;
      break;
  }

  HRESULT edit_session_result = S_OK;
  const HRESULT hr = context->RequestEditSession(
      text_service->GetClientID(), edit_session.get(), edit_session_flag,
      &edit_session_result);

  if (mode == kSync && edit_session_result == TF_E_SYNCHRONOUS) {
    // A workaround for MS Word's failure mode.
    // See https://github.com/google/mozc/issues/819 for details.
    // TODO(https://github.com/google/mozc/issues/821): Remove this workaround.
    thread_context->set_use_async_lock_in_key_handler(true);
  }

  return SUCCEEDED(hr) && SUCCEEDED(edit_session_result);
}

// This class is an implementation class for the ITfEditSession classes, which
// is an observer for exclusively updating the text store of a TSF thread
// manager.
class SyncGetTextEditSessionImpl final
    : public TipComImplements<ITfEditSession> {
 public:
  SyncGetTextEditSessionImpl(wil::com_ptr_nothrow<TipTextService> text_service,
                             wil::com_ptr_nothrow<ITfRange> range,
                             bool check_composition)
      : text_service_(std::move(text_service)),
        range_(std::move(range)),
        check_composition_(check_composition) {}

  // The ITfEditSession interface method.
  // This function is called back by the TSF thread manager when an edit
  // request is granted.
  STDMETHODIMP DoEditSession(TfEditCookie read_cookie) override {
    HRESULT result = TipRangeUtil::GetText(range_.get(), read_cookie, &text_);
    if (FAILED(result)) {
      return result;
    }
    if (check_composition_) {
      wil::com_ptr_nothrow<ITfCompositionView> composition_view =
          TipCompositionUtil::GetCompositionViewFromRange(range_.get(),
                                                          read_cookie);
      is_composing_ = !!composition_view;
    }
    return S_OK;
  }

  const std::wstring& text() const { return text_; }
  bool is_composing() const { return is_composing_; }

 private:
  wil::com_ptr_nothrow<TipTextService> text_service_;
  wil::com_ptr_nothrow<ITfRange> range_;
  bool check_composition_ = false;
  std::wstring text_;
  bool is_composing_ = false;
};

// This class is an implementation class for the ITfEditSession classes, which
// is an observer for exclusively updating the text store of a TSF thread
// manager.
class AsyncSetTextEditSessionImpl final
    : public TipComImplements<ITfEditSession> {
 public:
  AsyncSetTextEditSessionImpl(wil::com_ptr_nothrow<TipTextService> text_service,
                              const std::wstring_view text,
                              wil::com_ptr_nothrow<ITfRange> range)
      : text_service_(std::move(text_service)),
        text_(text),
        range_(std::move(range)) {}

  // The ITfEditSession interface method.
  // This function is called back by the TSF thread manager when an edit
  // request is granted.
  STDMETHODIMP DoEditSession(TfEditCookie write_cookie) override {
    range_->SetText(write_cookie, 0, text_.data(), text_.size());
    return S_OK;
  }

 private:
  wil::com_ptr_nothrow<TipTextService> text_service_;
  const std::wstring text_;
  wil::com_ptr_nothrow<ITfRange> range_;
};

}  // namespace

bool TipEditSession::OnOutputReceivedSync(TipTextService* text_service,
                                          ITfContext* context,
                                          Output new_output) {
  return OnOutputReceivedImpl(text_service, context, std::move(new_output),
                              kSync);
}

bool TipEditSession::OnOutputReceivedAsync(TipTextService* text_service,
                                           ITfContext* context,
                                           Output new_output) {
  return OnOutputReceivedImpl(text_service, context, std::move(new_output),
                              kAsync);
}

bool TipEditSession::OnLayoutChangedAsync(TipTextService* text_service,
                                          ITfContext* context) {
  return OnLayoutChangedAsyncImpl(text_service, context);
}

bool TipEditSession::OnSetFocusAsync(TipTextService* text_service,
                                     ITfDocumentMgr* document_manager) {
  if (document_manager == nullptr) {
    TipUiHandler::OnFocusChange(text_service, nullptr);
    return true;
  }

  wil::com_ptr_nothrow<ITfContext> context;
  if (FAILED(document_manager->GetBase(&context))) {
    return false;
  }

  // When RequestEditSession fails, it does not maintain the reference count.
  // So we need to ensure that AddRef/Release should be called at least once
  // per object.
  auto edit_session =
      MakeComPtr<AsyncSetFocusEditSessionImpl>(text_service, context);

  HRESULT edit_session_result = S_OK;
  const HRESULT hr = context->RequestEditSession(
      text_service->GetClientID(), edit_session.get(),
      TF_ES_ASYNCDONTCARE | TF_ES_READ, &edit_session_result);
  return SUCCEEDED(hr) && SUCCEEDED(edit_session_result);
}

bool TipEditSession::OnModeChangedAsync(TipTextService* text_service) {
  ITfThreadMgr* thread_mgr = text_service->GetThreadManager();
  if (thread_mgr == nullptr) {
    return false;
  }

  wil::com_ptr_nothrow<ITfDocumentMgr> document_manager;
  if (FAILED(thread_mgr->GetFocus(&document_manager))) {
    return false;
  }
  if (document_manager == nullptr) {
    // This is an unmanaged context. It's OK. Nothing to do.
    return true;
  }

  wil::com_ptr_nothrow<ITfContext> context;
  if (FAILED(document_manager->GetBase(&context))) {
    return false;
  }
  DWORD native_mode = false;
  if (!TipStatus::GetInputModeConversion(text_service->GetThreadManager(),
                                         text_service->GetClientID(),
                                         &native_mode)) {
    return false;
  }
  const auto action = text_service->GetThreadContext()
                          ->GetInputModeManager()
                          ->OnChangeConversionMode(native_mode);
  if (action == TipInputModeManager::kUpdateUI) {
    return OnLayoutChangedAsyncImpl(text_service, context.get());
  }
  return true;
}

bool TipEditSession::OnOpenCloseChangedAsync(TipTextService* text_service) {
  wil::com_ptr_nothrow<ITfDocumentMgr> document_manager;
  if (FAILED(text_service->GetThreadManager()->GetFocus(&document_manager))) {
    return false;
  }
  if (document_manager == nullptr) {
    // This is an unmanaged context. It's OK. Nothing to do.
    return true;
  }

  wil::com_ptr_nothrow<ITfContext> context;
  if (FAILED(document_manager->GetBase(&context))) {
    return false;
  }
  return OnUpdateOnOffModeAsync(
      text_service, context.get(),
      TipStatus::IsOpen(text_service->GetThreadManager()));
}

bool TipEditSession::OnRendererCallbackAsync(TipTextService* text_service,
                                             ITfContext* context, WPARAM wparam,
                                             LPARAM lparam) {
  const CommandType type = static_cast<CommandType>(wparam);
  switch (type) {
    case SessionCommand::HIGHLIGHT_CANDIDATE:
    case SessionCommand::SELECT_CANDIDATE: {
      const int32_t candidate_id = static_cast<int32_t>(lparam);
      TipPrivateContext* private_context =
          text_service->GetPrivateContext(context);
      if (private_context == nullptr) {
        return false;
      }
      if ((type == SessionCommand::HIGHLIGHT_CANDIDATE) &&
          IsCandidateFocused(private_context->last_output(), candidate_id)) {
        // Already focused. Nothing to do.
        return true;
      }

      SessionCommand command;
      command.set_type(type);
      command.set_id(candidate_id);
      return OnSessionCommandAsync(text_service, context, command);
    }
    case SessionCommand::SUBMIT_CANDIDATE: {
      // marinaMoji: sync — see OnSessionCommandSync. Still used by the
      // candidate-window odoriji list (click / Enter).
      SessionCommand command;
      command.set_type(type);
      command.set_id(static_cast<int32_t>(lparam));
      return OnSessionCommandSync(text_service, context, command);
    }
    case SessionCommand::INSERT_ODORIJI_DEFAULT: {
      // marinaMoji: Symbols Palette Odoriji tab. |lparam| is the clicked
      // index (0..7); the session inserts that character and makes it the
      // Ctrl+Shift+1 default. Sync so the glyph is in the document before
      // the click returns. Works in Direct input (unlike SHOW+SUBMIT).
      SessionCommand command;
      command.set_type(type);
      command.set_id(static_cast<int32_t>(lparam));
      return OnSessionCommandSync(text_service, context, command);
    }
    case SessionCommand::SHOW_ODORIJI_PALETTE: {
      // marinaMoji: toolbar / IME-menu odoriji candidate list. Sync so the
      // context's last Output is replaced before the next UI refresh.
      SessionCommand command;
      command.set_type(type);
      return OnSessionCommandSync(text_service, context, command);
    }
    case SessionCommand::SWITCH_COMPOSITION_MODE: {
      // marinaMoji: floating toolbar mode-select click. The PostMessage-based
      // channel only carries (type, id), so the toolbar packs the target
      // CompositionMode into |lparam| in place of a candidate id.
      SessionCommand command;
      command.set_type(type);
      command.set_composition_mode(static_cast<CompositionMode>(lparam));
      return OnSessionCommandAsync(text_service, context, command);
    }
    case SessionCommand::TURN_OFF_IME:
      if (composer_ids::IsComposerProcess()) {
        return true;
      }
      [[fallthrough]];
    case SessionCommand::TOGGLE_TRADITIONAL_KANJI:
    case SessionCommand::TOGGLE_LIVE_CONVERSION:
    case SessionCommand::LAUNCH_WORD_REGISTER_DIALOG: {
      // marinaMoji: floating toolbar direct-mode / shin-kyu toggle / add word
      // clicks. None of these need extra fields. Settings and the dictionary
      // tool are spawned from TipTextServiceImpl::OnRendererCallback before
      // this switch (same as language-bar Properties / SpawnTool), so they
      // no longer pass through the session.
      SessionCommand command;
      command.set_type(type);
      return OnSessionCommandAsync(text_service, context, command);
    }
    case SessionCommand::CONVERT_REVERSE: {
      // marinaMoji: "Reconversion" from the toolbar's context menu. Same
      // callback path as ReconvertFromMenu(), which reads the selection.
      Output output;
      output.mutable_callback()->mutable_session_command()->set_type(
          SessionCommand::CONVERT_REVERSE);
      return OnOutputReceivedAsync(text_service, context, std::move(output));
    }
    case SessionCommand::OPEN_CHARACTER_COMPOSER: {
      // marinaMoji: toolbar "Character composer" click. The renderer runs in a
      // locked-down job and cannot start a process, so the TIP (which runs in
      // the application's own process) starts the composer and, when it
      // closes, inserts the character it chose. Not forwarded to the session.
      text_service->LaunchCharacterComposer();
      return true;
    }
    case SessionCommand::SHOW_SHORTCUTS_WINDOW:
    case SessionCommand::HIDE_SHORTCUTS_WINDOW: {
      // marinaMoji: Keyboard Shortcuts window open/close, handled exactly
      // like the Symbols Palette signals below -- a local UI flag, never
      // forwarded to the session/converter, with an immediate
      // RendererCommand refresh so ShortcutsInfo is re-evaluated at once.
      TipPrivateContext* private_context =
          text_service->GetPrivateContext(context);
      if (private_context == nullptr) {
        return false;
      }
      private_context->set_shortcuts_window_visible(
          type == SessionCommand::SHOW_SHORTCUTS_WINDOW);
      return OnLayoutChangedAsyncImpl(text_service, context);
    }
    case SessionCommand::HIDE_TOOLBAR: {
      // marinaMoji: "Hide toolbar" from the toolbar's own context menu. The
      // preference lives on the TIP side (win32/base/toolbar_config.cc) and
      // gates the ShowToolbar bit, so the renderer can only ask for it.
      mozc::win32::SaveToolbarVisiblePreference(false);
      return OnLayoutChangedAsyncImpl(text_service, context);
    }
    case SessionCommand::SHOW_SYMBOLS_PALETTE:
    case SessionCommand::HIDE_SYMBOLS_PALETTE: {
      // marinaMoji: Symbols Palette open/close. Purely a local UI-visibility
      // flag (mirrors mac's g_symbols_palette_visible) -- intercepted here,
      // never forwarded to the session/converter. Forces an immediate
      // RendererCommand refresh so tip_ui_handler_conventional.cc's
      // UpdateCommand() re-evaluates SymbolsPaletteInfo right away, rather
      // than waiting for the next unrelated key/focus event.
      TipPrivateContext* private_context =
          text_service->GetPrivateContext(context);
      if (private_context == nullptr) {
        return false;
      }
      // marinaMoji TEMPORARY (2026-08-08): "odoriji palette opens then
      // disappears". |ctx| here is the context the toolbar click landed on;
      // compare it with the |ctx=| in tip_ui_handler_conventional.cc's
      // UpdateCommand line on the following updates. Two different addresses
      // mean the flag was written where nobody reads it.
      {
        const std::string line = absl::StrCat(
            "[marinaMoji/tip-ui] ",
            type == SessionCommand::SHOW_SYMBOLS_PALETTE ? "SHOW" : "HIDE",
            "_SYMBOLS_PALETTE received: ctx=",
            reinterpret_cast<uintptr_t>(context),
            " private_ctx=", reinterpret_cast<uintptr_t>(private_context),
            "\n");
        ::OutputDebugStringA(line.c_str());
      }
      private_context->set_symbols_palette_visible(
          type == SessionCommand::SHOW_SYMBOLS_PALETTE);
      return OnLayoutChangedAsyncImpl(text_service, context);
    }
    default:
      return false;
  }
}

bool TipEditSession::OnRendererSymbolTextCallbackAsync(
    TipTextService* text_service, ITfContext* context,
    const std::string& text) {
  if (text.empty()) {
    return false;
  }
  SessionCommand command;
  command.set_type(SessionCommand::INSERT_SYMBOL_TEXT);
  command.set_text(text);
  return OnSessionCommandAsync(text_service, context, command);
}

bool TipEditSession::SubmitAsync(TipTextService* text_service,
                                 ITfContext* context) {
  TipPrivateContext* private_context = text_service->GetPrivateContext(context);
  if (!private_context) {
    // This is an unmanaged context.
    return false;
  }

  SessionCommand session_command;
  session_command.set_type(SessionCommand::SUBMIT);
  return OnSessionCommandAsync(text_service, context, session_command);
}

bool TipEditSession::CancelCompositionAsync(TipTextService* text_service,
                                            ITfContext* context) {
  SessionCommand command;
  command.set_type(SessionCommand::REVERT);
  return OnSessionCommandAsync(text_service, context, command);
}

bool TipEditSession::HilightCandidateAsync(TipTextService* text_service,
                                           ITfContext* context,
                                           int candidate_id) {
  TipPrivateContext* private_context = text_service->GetPrivateContext(context);
  if (!private_context) {
    // This is an unmanaged context.
    return false;
  }

  SessionCommand session_command;
  session_command.set_type(SessionCommand::HIGHLIGHT_CANDIDATE);
  session_command.set_id(candidate_id);
  return OnSessionCommandAsync(text_service, context, session_command);
}

bool TipEditSession::SelectCandidateAsync(TipTextService* text_service,
                                          ITfContext* context,
                                          int candidate_id) {
  TipPrivateContext* private_context = text_service->GetPrivateContext(context);
  if (!private_context) {
    // This is an unmanaged context.
    return false;
  }

  SessionCommand session_command;
  session_command.set_type(SessionCommand::SELECT_CANDIDATE);
  session_command.set_id(candidate_id);
  return OnSessionCommandAsync(text_service, context, session_command);
}

bool TipEditSession::ReconvertFromApplicationSync(TipTextService* text_service,
                                                  ITfRange* range) {
  if (range == nullptr) {
    return false;
  }
  wil::com_ptr_nothrow<ITfContext> context;
  if (FAILED(range->GetContext(&context))) {
    return false;
  }
  TipPrivateContext* private_context =
      text_service->GetPrivateContext(context.get());
  if (!private_context) {
    // This is an unmanaged context.
    return false;
  }

  std::wstring selected_text;
  bool is_composing = false;
  if (!GetTextSync(text_service, range, &selected_text, &is_composing)) {
    return false;
  }

  if (selected_text.empty()) {
    // Selected text is empty. Nothing to do.
    return false;
  }

  if (is_composing) {
    // on-going composition is found.
    return false;
  }

  // Stop reconversion when any embedded object is found because we cannot
  // easily restore it. See b/3406434
  if (selected_text.find(static_cast<wchar_t>(TS_CHAR_EMBEDDED)) !=
      std::wstring::npos) {
    // embedded object is found.
    return false;
  }

  SessionCommand command;
  command.set_type(SessionCommand::CONVERT_REVERSE);
  command.set_text(WideToUtf8(selected_text));
  Output output;
  if (!private_context->GetClient()->SendCommand(command, &output)) {
    return false;
  }
  return OnOutputReceivedSync(text_service, context.get(), std::move(output));
}

bool TipEditSession::SwitchInputModeAsync(TipTextService* text_service,
                                          uint32_t mozc_mode) {
  commands::CompositionMode mode =
      static_cast<commands::CompositionMode>(mozc_mode);

  if (text_service == nullptr) {
    return false;
  }
  ITfThreadMgr* thread_mgr = text_service->GetThreadManager();
  if (thread_mgr == nullptr) {
    return false;
  }

  wil::com_ptr_nothrow<ITfDocumentMgr> document;
  if (FAILED(thread_mgr->GetFocus(&document))) {
    return false;
  }
  if (document == nullptr) {
    // This is an unmanaged context. It's OK. Nothing to do.
    return true;
  }

  wil::com_ptr_nothrow<ITfContext> context;
  if (FAILED(document->GetBase(&context))) {
    return false;
  }

  Output output;
  if (mode == commands::DIRECT) {
    DWORD native_mode = 0;
    if (!TipStatus::GetInputModeConversion(text_service->GetThreadManager(),
                                           text_service->GetClientID(),
                                           &native_mode)) {
      return false;
    }
    return OnSwitchInputModeAsync(text_service, context.get(), false,
                                  native_mode);
  }
  TipPrivateContext* private_context =
      text_service->GetPrivateContext(context.get());
  if (!private_context) {
    // This is an unmanaged context.
    return false;
  }

  uint32_t native_mode = 0;
  if (!ConversionModeUtil::ToNativeMode(
          mode, private_context->input_behavior().prefer_kana_input,
          &native_mode)) {
    return false;
  }

  return OnSwitchInputModeAsync(text_service, context.get(), true, native_mode);
}

// static
bool TipEditSession::ShowOdorijiPaletteAsync(TipTextService* text_service) {
  // marinaMoji: the palette is a candidate window anchored to the composition,
  // so it can only be shown against the focused document's context. The
  // langbar menu item used to SendCommand directly and then post a UI update;
  // the server turned the palette on, but the context's last Output was never
  // replaced, so the renderer had nothing to draw until the next key event
  // refreshed it -- "the palette only appears once you start typing again".
  // Going through an async edit session updates the context the moment the
  // application grants it, i.e. as soon as the menu is out of the way.
  ITfThreadMgr* thread_mgr = text_service->GetThreadManager();
  if (thread_mgr == nullptr) {
    return false;
  }
  wil::com_ptr_nothrow<ITfDocumentMgr> document;
  if (FAILED(thread_mgr->GetFocus(&document))) {
    return false;
  }
  if (document == nullptr) {
    // No focused text surface to anchor the palette to.
    return false;
  }
  wil::com_ptr_nothrow<ITfContext> context;
  if (FAILED(document->GetBase(&context))) {
    return false;
  }
  if (context == nullptr) {
    return false;
  }
  SessionCommand command;
  command.set_type(SessionCommand::SHOW_ODORIJI_PALETTE);
  return OnSessionCommandAsync(text_service, context.get(), command);
}

bool TipEditSession::ReconvertFromMenu(TipTextService* text_service) {
  ITfThreadMgr* thread_mgr = text_service->GetThreadManager();
  if (thread_mgr == nullptr) {
    return false;
  }
  wil::com_ptr_nothrow<ITfDocumentMgr> document;
  if (FAILED(thread_mgr->GetFocus(&document)) || document == nullptr) {
    return false;
  }
  wil::com_ptr_nothrow<ITfContext> context;
  if (FAILED(document->GetBase(&context)) || context == nullptr) {
    return false;
  }
  Output output;
  output.mutable_callback()->mutable_session_command()->set_type(
      SessionCommand::CONVERT_REVERSE);
  return OnOutputReceivedAsync(text_service, context.get(), std::move(output));
}

bool TipEditSession::ToggleShortcutsWindowAsync(TipTextService* text_service) {
  ITfThreadMgr* thread_mgr = text_service->GetThreadManager();
  if (thread_mgr == nullptr) {
    return false;
  }
  wil::com_ptr_nothrow<ITfDocumentMgr> document;
  if (FAILED(thread_mgr->GetFocus(&document)) || document == nullptr) {
    return false;
  }
  // The renderer's click path (SHOW/HIDE_SHORTCUTS_WINDOW in
  // OnRendererCallbackAsync) writes the flag on the base context; do the same
  // so the two entry points agree on which context holds it.
  wil::com_ptr_nothrow<ITfContext> context;
  if (FAILED(document->GetBase(&context)) || context == nullptr) {
    return false;
  }
  TipPrivateContext* private_context =
      text_service->GetPrivateContext(context.get());
  if (private_context == nullptr) {
    return false;
  }
  private_context->set_shortcuts_window_visible(
      !private_context->shortcuts_window_visible());
  return OnLayoutChangedAsyncImpl(text_service, context.get());
}

bool TipEditSession::GetTextSync(TipTextService* text_service, ITfRange* range,
                                 std::wstring* text, bool* is_composing) {
  wil::com_ptr_nothrow<ITfContext> context;
  if (FAILED(range->GetContext(&context))) {
    return false;
  }
  const bool check_composition = (is_composing != nullptr);
  auto get_text = MakeComPtr<SyncGetTextEditSessionImpl>(text_service, range,
                                                         check_composition);

  HRESULT hr = S_OK;
  HRESULT hr_session = S_OK;
  hr = context->RequestEditSession(text_service->GetClientID(), get_text.get(),
                                   TF_ES_SYNC | TF_ES_READ, &hr_session);
  if (FAILED(hr)) {
    return false;
  }
  *text = get_text->text();
  if (check_composition) {
    *is_composing = get_text->is_composing();
  }
  return true;
}

// static
bool TipEditSession::SetTextAsync(TipTextService* text_service,
                                  const std::wstring_view text,
                                  ITfRange* range) {
  wil::com_ptr_nothrow<ITfContext> context;
  if (FAILED(range->GetContext(&context))) {
    return false;
  }
  auto set_text =
      MakeComPtr<AsyncSetTextEditSessionImpl>(text_service, text, range);

  HRESULT hr = S_OK;
  HRESULT hr_session = S_OK;
  hr = context->RequestEditSession(text_service->GetClientID(), set_text.get(),
                                   TF_ES_ASYNCDONTCARE | TF_ES_READWRITE,
                                   &hr_session);
  return SUCCEEDED(hr);
}

}  // namespace tsf
}  // namespace win32
}  // namespace mozc
