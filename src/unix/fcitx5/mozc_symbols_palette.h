// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: Apache-2.0
//
// Floating Symbols Palette for the Fcitx5 toolbar (IBus parity).

#ifndef MOZC_UNIX_FCITX5_MOZC_SYMBOLS_PALETTE_H_
#define MOZC_UNIX_FCITX5_MOZC_SYMBOLS_PALETTE_H_

namespace fcitx {

class MozcEngine;
class InputContext;

// Shows (or raises) the multi-tab symbols palette. Odoriji lives here as a tab.
void MozcSymbolsPaletteShow(MozcEngine* engine, InputContext* ic, bool dark);

// Sets where picked symbols go; nullptr means nowhere.
void MozcSymbolsPaletteSetInputContext(InputContext* ic);

// Hides the palette. force=true also closes a pinned palette.
void MozcSymbolsPaletteHide(bool force = false);

bool MozcSymbolsPaletteVisible();

}  // namespace fcitx

#endif  // MOZC_UNIX_FCITX5_MOZC_SYMBOLS_PALETTE_H_
