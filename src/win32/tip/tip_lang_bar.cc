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

#include "win32/tip/tip_lang_bar.h"

#include <ctfutb.h>
#include <guiddef.h>
#include <wil/com.h>
#include <windows.h>

#include <cstdint>
#include <iterator>
#include <utility>

#include "absl/log/log.h"
#include "base/win32/com.h"
#include "protocol/commands.pb.h"
#include "win32/base/toolbar_config.h"
#include "win32/tip/tip_dll_module.h"
#include "win32/tip/tip_lang_bar_callback.h"
#include "win32/tip/tip_lang_bar_menu.h"
#include "win32/tip/tip_resource.h"

namespace mozc {
namespace win32 {
namespace tsf {
namespace {

constexpr bool kShowInTaskbar = true;

TipLangBarCallback::ItemId GetItemId(DWORD composition_mode) {
  switch (composition_mode) {
    case commands::DIRECT:
      return TipLangBarCallback::kDirect;
    case commands::HIRAGANA:
      return TipLangBarCallback::kHiragana;
    case commands::FULL_KATAKANA:
    case commands::MANYOSHU:
      return TipLangBarCallback::kFullKatakana;
    case commands::HALF_ASCII:
      return TipLangBarCallback::kHalfAlphanumeric;
    case commands::FULL_ASCII:
      return TipLangBarCallback::kFullAlphanumeric;
    case commands::HALF_KATAKANA:
      return TipLangBarCallback::kHalfKatakana;
    default:
      LOG(ERROR) << "Unknown composition mode: " << composition_mode;
      return TipLangBarCallback::kDirect;
  }
}

}  // namespace

// Initializes the input mode button, which is shown in the taskbar.
HRESULT TipLangBar::InitLangBar(TipLangBarCallback* text_service) {
  HRESULT result = S_OK;

  // TODO(yukawa): Optimize this method. We do not need to obtain an instance of
  // ITfLangBarItemMgr unless there remains something to be initialized for
  // LangBar.

  // A workaround to satisfy both b/6106437 and b/6641460.
  // Keep the instance in |lang_bar_item_mgr_|.
  if (!lang_bar_item_mgr_) {
    result = TF_CreateLangBarItemMgr(lang_bar_item_mgr_.put());
    if (FAILED(result)) {
      return result;
    }
    if (!lang_bar_item_mgr_) {
      return E_FAIL;
    }
  }

  const TipLangBarMenuItem kInputMenuDisabled = {kTipLangBarItemTypeDefault, 0,
                                                 IDS_DISABLED, IDI_DISABLED};

  // marinaMoji: settle the mode icon's visibility BEFORE AddItem(), not after.
  // TSF advises the item's sink and queries GetInfo()/GetStatus() during
  // AddItem(), and the taskbar appears to create its input-mode button from
  // that first query -- after which nothing this class does takes it away
  // (see SyncModeIconVisibility). Hiding a few lines later, as this used to,
  // leaves a window in which the item reports itself visible, which is enough
  // for the button to be created and then stay for good.
  //
  // SetHidden()'s OnUpdate() necessarily fails here, since the sink is not
  // advised until AddItem(); that does not matter. The bit lives in status_,
  // which is what GetStatus() reports when TSF does ask.
  const bool mode_icon_shown_at_registration =
      !mozc::win32::LoadToolbarVisiblePreference();

  if (!input_mode_button_for_win8_) {
    // Add the "Input Mode" button.
    constexpr TipLangBarMenuItem kInputMenu[] = {
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kHiragana,
         IDS_HIRAGANA, IDI_HIRAGANA},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kFullKatakana,
         IDS_FULL_KATAKANA, IDI_FULL_KATAKANA},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kFullAlphanumeric,
         IDS_FULL_ALPHANUMERIC, IDI_FULL_ALPHANUMERIC},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kHalfKatakana,
         IDS_HALF_KATAKANA, IDI_HALF_KATAKANA},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kHalfAlphanumeric,
         IDS_HALF_ALPHANUMERIC, IDI_HALF_ALPHANUMERIC},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kDirect, IDS_DIRECT,
         IDI_DIRECT},
        {kTipLangBarItemTypeSeparator, 0, 0, 0},
         {kTipLangBarItemTypeDefault, TipLangBarCallback::kReconversion,
          IDS_RECONVERSION, 0},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kTraditionalKanji,
         IDS_TRADITIONAL_KANJI, 0},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kOdoriji,
         IDS_ODORIJI, 0},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kToolbarVisibility,
         IDS_HIDE_TOOLBAR, 0},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kKeyboardShortcuts,
         IDS_KEYBOARD_SHORTCUTS, 0},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kPrivacyMode,
         IDS_PRIVACY_MODE, 0},
        {kTipLangBarItemTypeSeparator, 0, 0, 0},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kDictionary,
         IDS_DICTIONARY, 0},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kWordRegister,
         IDS_WORD_REGISTER, 0},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kProperty,
         IDS_PROPERTY, 0},
        {kTipLangBarItemTypeSeparator, 0, 0, 0},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kAbout, IDS_ABOUT, 0},
        {kTipLangBarItemTypeDefault, TipLangBarCallback::kHelp, IDS_HELP, 0},
    };

    constexpr bool kNonMenuButton = false;
    auto input_mode_menu = MakeComPtr<TipLangBarToggleButton>(
        text_service, GUID_LBI_INPUTMODE, kNonMenuButton, kShowInTaskbar);
    if (input_mode_menu == nullptr) {
      return E_OUTOFMEMORY;
    }

    result = input_mode_menu->Init(TipDllModule::module_handle(),
                                   IDS_WIN8_TRAY_ITEM, kInputMenu,
                                   std::size(kInputMenu), kInputMenuDisabled);
    if (FAILED(result)) {
      return result;
    }
    input_mode_menu->SetHidden(!mode_icon_shown_at_registration);
    result = lang_bar_item_mgr_->AddItem(input_mode_menu.get());
    mode_icon_shown_ = mode_icon_shown_at_registration;
    input_mode_button_for_win8_ = std::move(input_mode_menu);
  }

  // A no-op when the block above ran, since it already applied the
  // preference. Kept for the case where the item already existed.
  SyncModeIconVisibility();

  return result;
}

// IMPORTANT: See b/6106437 and b/6641460 before you change this method.
HRESULT TipLangBar::UninitLangBar() {
  HRESULT result = S_OK;

  // A workaround to satisfy both b/6106437 and b/6641460.
  // Retrieve the instance from |lang_bar_item_mgr_|.
  wil::com_ptr_nothrow<ITfLangBarItemMgr> item = std::move(lang_bar_item_mgr_);
  if (!item) {
    return E_FAIL;
  }

  if (input_mode_button_for_win8_) {
    item->RemoveItem(input_mode_button_for_win8_.get());
    input_mode_button_for_win8_.reset();
  }
  mode_icon_shown_ = true;
  return result;
}

HRESULT TipLangBar::UpdateMenu(bool enabled, uint32_t composition_mode) {
  const UINT menu_id = GetItemId(composition_mode);
  input_mode_button_for_win8_->SelectMenuItem(menu_id);
  input_mode_button_for_win8_->SetEnabled(enabled);

  SyncModeIconVisibility();
  return S_OK;
}

// The custom toolbar already surfaces the input mode, so the langbar mode
// icon would just duplicate it in the taskbar. Hide the mode icon there while
// the toolbar is visible. See GitHub issue #22.
//
// The item's own TF_LBI_STATUS_HIDDEN bit (SetHidden) only takes effect at
// registration time: it is right at startup and on the first hide of the
// toolbar, but once the taskbar has drawn the button, changing the bit does
// not remove it. RemoveItem() left the same button on screen and additionally
// dead. TF_LBI_STYLE_SHOWNINTRAY never hid it at all. See issue #30.
//
// There is no manager-level per-item show/hide -- ITfLangBarItemMgr has no
// ShowItem() -- so the only levers are the item's own TF_LBI_STATUS_HIDDEN
// bit (SetHidden) and, once that fails to withdraw an already-drawn taskbar
// button, SetRenderBlank(): the item stays registered and live but paints
// nothing and carries no label, an empty slot rather than a stale mode
// indicator. SetRenderBlank() is a no-op whenever the button really is
// hidden, so there is no cost to applying it on every hide. See issue #30.
void TipLangBar::SyncModeIconVisibility() {
  if (!input_mode_button_for_win8_) {
    return;
  }
  const bool shown_in_tray = !mozc::win32::LoadToolbarVisiblePreference();
  if (shown_in_tray == mode_icon_shown_) {
    return;
  }
  input_mode_button_for_win8_->SetHidden(!shown_in_tray);
  input_mode_button_for_win8_->SetRenderBlank(!shown_in_tray);
  mode_icon_shown_ = shown_in_tray;
}

bool TipLangBar::IsInitialized() const {
  return input_mode_button_for_win8_ != nullptr;
}

}  // namespace tsf
}  // namespace win32
}  // namespace mozc
