// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: Apache-2.0
//
// Parts of the toolbar helper process. It draws the floating toolbar and the
// Symbols Palette and reports clicks to the Fcitx5 addon; it never sees an
// input context.

#ifndef MOZC_UNIX_FCITX5_TOOLBAR_HELPER_H_
#define MOZC_UNIX_FCITX5_TOOLBAR_HELPER_H_

#include "unix/fcitx5/toolbar_protocol.h"

namespace marinamoji {
namespace toolbar {

// Sends one message to the addon.
void SendToAddon(const Message &message);
void SendToAddon(Command command);

// Floating toolbar.
void ToolbarShow();
void ToolbarHide();  // After a short delay, so a quick show cancels it.
void ToolbarSetState(const Message &state);

// Symbols Palette. force=true also closes a pinned palette.
void SymbolsPaletteShow(bool dark);
void SymbolsPaletteHide(bool force);

}  // namespace toolbar
}  // namespace marinamoji

#endif  // MOZC_UNIX_FCITX5_TOOLBAR_HELPER_H_
