// Copyright 2010-2021, Google Inc.
// All rights reserved.
//
// Optional GTK floating toolbar for Fcitx5 marinaMoji.

#ifndef MOZC_UNIX_FCITX5_MOZC_TOOLBAR_H_
#define MOZC_UNIX_FCITX5_MOZC_TOOLBAR_H_

namespace fcitx {

class InputContext;
class MozcEngine;

// Shows the floating toolbar and binds it to the active input context.
void MozcToolbarShow(MozcEngine* engine, InputContext* ic);

// Hides the floating toolbar.
void MozcToolbarHide(InputContext* ic);

// Refreshes button labels/check states from the current IME/config state.
void MozcToolbarUpdate(MozcEngine* engine, InputContext* ic);

}  // namespace fcitx

#endif  // MOZC_UNIX_FCITX5_MOZC_TOOLBAR_H_
