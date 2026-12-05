/*
 * Copyright (C) 2017~2017 by CSSlayer
 * wengxt@gmail.com
 *
 * This library is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; see the file COPYING. If not,
 * see <http://www.gnu.org/licenses/>.
 */

#include "unix/fcitx5/mozc_engine.h"

#include <fcitx-config/iniparser.h>
#include <fcitx-config/rawconfig.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/macros.h>
#include <fcitx-utils/stringutils.h>
#include <fcitx/action.h>
#include <fcitx/addoninstance.h>
#include <fcitx/event.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputcontextmanager.h>
#include <fcitx/inputmethodmanager.h>
#include <fcitx/instance.h>
#include <fcitx/statusarea.h>
#include <fcitx/userinterface.h>
#include <fcitx/userinterfacemanager.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>

#include "absl/time/time.h"
#include "base/clock.h"
#include "base/init_mozc.h"
#include "base/process.h"
#include "protocol/commands.pb.h"
#include "unix/fcitx5/i18nwrapper.h"
#include "unix/fcitx5/mozc_client_interface.h"
#include "unix/fcitx5/mozc_client_pool.h"
#include "unix/fcitx5/mozc_response_parser.h"
#include "unix/fcitx5/mozc_state.h"
#include "unix/fcitx5/mozc_toolbar.h"
#include "unix/fcitx5/surrounding_text_util.h"

namespace fcitx {

const struct CompositionModeInfo {
  const char* name;
  const char* icon;
  const char* label;
  const char* description;
  mozc::commands::CompositionMode mode;
} kPropCompositionModes[] = {
    {
        "marinamoji-mode-direct",
        "fcitx_marinamoji_direct",
        "A",
        N_("Direct"),
        mozc::commands::DIRECT,
    },
    {
        "marinamoji-mode-hiragana",
        "fcitx_marinamoji_hiragana",
        "\xe3\x81\x82",  // Hiragana letter A in UTF-8.
        N_("Hiragana"),
        mozc::commands::HIRAGANA,
    },
    {
        // Menu / display slot for Katakana (activate remaps to MANYOSHU).
        "marinamoji-mode-katakana_full",
        "fcitx_marinamoji_katakana_full",
        "\xe3\x82\xa2",  // Katakana letter A.
        N_("Katakana"),
        mozc::commands::FULL_KATAKANA,
    },
    {

        "marinamoji-mode-alpha_half",
        "fcitx_marinamoji_alpha_half",
        "A",
        N_("Half ASCII"),
        mozc::commands::HALF_ASCII,
    },
    {

        "marinamoji-mode-alpha_full",
        "fcitx_marinamoji_alpha_full",
        "\xef\xbc\xa1",  // Full width ASCII letter A.
        N_("Full ASCII"),
        mozc::commands::FULL_ASCII,
    },
    {
        "marinamoji-mode-katakana_half",
        "fcitx_marinamoji_katakana_half",
        "\xef\xbd\xb1",  // Half width Katakana letter A.
        N_("Half Katakana"),
        mozc::commands::HALF_KATAKANA,
    },
    {
        // Internal MANYOSHU mode — shown as Katakana (replaces full katakana).
        "marinamoji-mode-manyoshu",
        "fcitx_marinamoji_katakana_full",
        "\xe3\x82\xa2",  // Katakana letter A (not 万).
        N_("Katakana"),
        mozc::commands::MANYOSHU,
    },
};
const size_t kNumCompositionModes = FCITX_ARRAY_SIZE(kPropCompositionModes);

MozcModeSubAction::MozcModeSubAction(MozcEngine* engine,
                                     mozc::commands::CompositionMode mode)
    : engine_(engine), mode_(mode) {
  setShortText(_(kPropCompositionModes[mode].description));
  setLongText(_(kPropCompositionModes[mode].description));
  setIcon(kPropCompositionModes[mode].icon);
  setCheckable(true);
}

bool MozcModeSubAction::isChecked(InputContext* ic) const {
  auto* mozc_state = engine_->mozcState(ic);
  const auto current = mozc_state->GetCompositionMode();
  // Katakana menu entry (FULL_KATAKANA) is checked whenever the session is
  // in MANYOSHU — that is the real katakana mode.
  if (mode_ == mozc::commands::FULL_KATAKANA ||
      mode_ == mozc::commands::MANYOSHU) {
    return current == mozc::commands::FULL_KATAKANA ||
           current == mozc::commands::MANYOSHU;
  }
  return current == mode_;
}

void MozcModeSubAction::activate(InputContext* ic) {
  auto* mozc_state = engine_->mozcState(ic);
  // Katakana → MANYOSHU (SendCompositionMode remaps FULL_KATAKANA).
  mozc_state->SendCompositionMode(mode_);
}

MozcModeAction::MozcModeAction(MozcEngine* engine) : engine_(engine) {}

namespace {
mozc::commands::CompositionMode ModeForDisplay(
    mozc::commands::CompositionMode mode) {
  // Session reports MANYOSHU; show it as the Katakana menu entry.
  return mode == mozc::commands::MANYOSHU ? mozc::commands::FULL_KATAKANA
                                          : mode;
}
}  // namespace

std::string MozcModeAction::shortText(InputContext* ic) const {
  const auto mode =
      ModeForDisplay(engine_->mozcState(ic)->GetCompositionMode());
  const auto& info = kPropCompositionModes[mode];
  return stringutils::concat(info.label, " - ", _(info.description));
}

std::string MozcModeAction::longText(InputContext* ic) const {
  const auto mode =
      ModeForDisplay(engine_->mozcState(ic)->GetCompositionMode());
  return _(kPropCompositionModes[mode].description);
}

std::string MozcModeAction::icon(InputContext* ic) const {
  const auto mode =
      ModeForDisplay(engine_->mozcState(ic)->GetCompositionMode());
  return kPropCompositionModes[mode].icon;
}

MozcToggleSubAction::MozcToggleSubAction(
    MozcEngine* engine, mozc::commands::SessionCommand::CommandType type,
    ConfigGetter getter, const char* label)
    : engine_(engine), type_(type), getter_(getter) {
  setShortText(_(label));
  setLongText(_(label));
  setCheckable(true);
}

bool MozcToggleSubAction::isChecked(InputContext* ic) const {
  mozc::config::Config config;
  if (!engine_->mozcState(ic)->GetClient()->GetConfig(&config)) {
    return false;
  }
  return getter_(config);
}

void MozcToggleSubAction::activate(InputContext* ic) {
  auto* mozc_state = engine_->mozcState(ic);
  mozc::commands::SessionCommand command;
  command.set_type(type_);
  mozc::commands::Output output;
  if (mozc_state->SendCommand(command, &output)) {
    mozc_state->ParseResponse(output);
  }
}

// This array must correspond with the CompositionMode enum in the
// mozc/session/command.proto file.
static_assert(mozc::commands::NUM_OF_COMPOSITIONS == kNumCompositionModes,
              "number of modes must match");

Instance* Init(Instance* instance) {
  int argc = 1;
  char argv0[] = "fcitx_marinamoji";
  char* _argv[] = {argv0};
  char** argv = _argv;
  mozc::InitMozc(argv[0], &argc, &argv);
  return instance;
}

MozcEngine::MozcEngine(Instance* instance)
    : instance_(Init(instance)),
      parser_(std::make_unique<MozcResponseParser>(this)),
      client_(createClient()),
      factory_([this](InputContext& ic) { return new MozcState(&ic, this); }) {
  pool_ = std::make_unique<MozcClientPool>(GetSharedStatePolicy());
  // Katakana menu entry uses FULL_KATAKANA and remaps to MANYOSHU on activate.
  for (auto command :
       {mozc::commands::DIRECT, mozc::commands::HIRAGANA,
        mozc::commands::FULL_KATAKANA, mozc::commands::HALF_ASCII,
        mozc::commands::FULL_ASCII, mozc::commands::HALF_KATAKANA}) {
    modeActions_.push_back(std::make_unique<MozcModeSubAction>(this, command));
  }

  instance_->inputContextManager().registerProperty("marinamojiState",
                                                    &factory_);

  // Kimpanel / tray: live mode button with checkable submenu (Anthy/SKK style).
  modeAction_ = std::make_unique<MozcModeAction>(this);
  instance_->userInterfaceManager().registerAction("marinamoji-mode",
                                                   modeAction_.get());
  {
    const mozc::commands::CompositionMode modes[] = {
        mozc::commands::DIRECT,     mozc::commands::HIRAGANA,
        mozc::commands::FULL_KATAKANA, mozc::commands::HALF_ASCII,
        mozc::commands::FULL_ASCII, mozc::commands::HALF_KATAKANA};
    for (size_t i = 0; i < modeActions_.size() && i < FCITX_ARRAY_SIZE(modes);
         ++i) {
      instance_->userInterfaceManager().registerAction(
          kPropCompositionModes[modes[i]].name, modeActions_[i].get());
      modeMenu_.addAction(modeActions_[i].get());
    }
  }
  modeAction_->setMenu(&modeMenu_);

  // Flat status actions in macOS IME menu order (no Tools submenu).
  // Mode stays top-level for Fcitx/kimpanel; macOS temporarily hides its mode
  // submenu for an IMK bug, but the intended order still starts with Input Mode.
  traditionalKanjiAction_ = std::make_unique<MozcToggleSubAction>(
      this, mozc::commands::SessionCommand::TOGGLE_TRADITIONAL_KANJI,
      [](const mozc::config::Config& c) { return c.use_traditional_kanji(); },
      N_("Traditional kanji (Kyūjitai)"));
  liveConversionAction_ = std::make_unique<MozcToggleSubAction>(
      this, mozc::commands::SessionCommand::TOGGLE_LIVE_CONVERSION,
      [](const mozc::config::Config& c) { return c.use_live_conversion(); },
      N_("Live conversion"));
  privacyModeAction_ = std::make_unique<MozcToggleSubAction>(
      this, mozc::commands::SessionCommand::TOGGLE_PRIVACY_MODE,
      [](const mozc::config::Config& c) { return c.incognito_mode(); },
      N_("Privacy mode"));

  instance_->userInterfaceManager().registerAction(
      "marinamoji-traditional-kanji", traditionalKanjiAction_.get());
  instance_->userInterfaceManager().registerAction(
      "marinamoji-live-conversion", liveConversionAction_.get());
  instance_->userInterfaceManager().registerAction("marinamoji-privacy-mode",
                                                   privacyModeAction_.get());

  instance_->userInterfaceManager().registerAction("marinamoji-odoriji-palette",
                                                   &odorijiPaletteAction_);
  odorijiPaletteAction_.setShortText(_("Odoriji (iteration marks)"));
  odorijiPaletteAction_.connect<SimpleAction::Activated>(
      [this](InputContext* ic) {
        auto* mozc_state = mozcState(ic);
        // Match shortcut behavior: if IME is effectively off (Direct),
        // turn it on first so SHOW_ODORIJI_PALETTE can produce candidates.
        if (mozc_state->GetCompositionMode() == mozc::commands::DIRECT) {
          mozc::commands::SessionCommand on_command;
          on_command.set_type(mozc::commands::SessionCommand::TURN_ON_IME);
          on_command.set_composition_mode(mozc::commands::HIRAGANA);
          mozc::commands::Output on_output;
          if (mozc_state->SendCommand(on_command, &on_output)) {
            mozc_state->ParseResponse(on_output);
          }
        }
        mozc::commands::SessionCommand command;
        command.set_type(mozc::commands::SessionCommand::SHOW_ODORIJI_PALETTE);
        mozc::commands::Output output;
        if (mozc_state->SendCommand(command, &output)) {
          mozc_state->ParseResponse(output);
        }
      });

  instance_->userInterfaceManager().registerAction("marinamoji-reconversion",
                                                   &reconversionAction_);
  reconversionAction_.setShortText(_("Reconversion"));
  reconversionAction_.connect<SimpleAction::Activated>([this](InputContext* ic) {
    SurroundingTextInfo surrounding_text_info;
    if (!GetSurroundingText(ic, &surrounding_text_info, clipboardAddon())) {
      return;
    }
    auto* mozc_state = mozcState(ic);
    mozc::commands::SessionCommand command;
    command.set_type(mozc::commands::SessionCommand::CONVERT_REVERSE);
    command.set_text(surrounding_text_info.selection_text);
    mozc::commands::Output output;
    if (!mozc_state->SendCommand(command, &output)) {
      return;
    }
    mozc::commands::DeletionRange* range = output.mutable_deletion_range();
    const int32_t offset =
        surrounding_text_info.relative_selected_length > 0
            ? -surrounding_text_info.relative_selected_length
            : 0;
    range->set_offset(offset);
    range->set_length(abs(surrounding_text_info.relative_selected_length));
    mozc_state->ParseResponse(output);
  });

  instance_->userInterfaceManager().registerAction("marinamoji-tool-config",
                                                   &configToolAction_);
  configToolAction_.setShortText(_("Preferences..."));
  configToolAction_.setIcon("fcitx_marinamoji_properties");
  configToolAction_.connect<SimpleAction::Activated>([](InputContext*) {
    mozc::Process::SpawnMozcProcess("mozc_tool", "--mode=config_dialog");
  });

  instance_->userInterfaceManager().registerAction("marinamoji-tool-add",
                                                   &addWordAction_);
  addWordAction_.setShortText(_("Add a word..."));
  addWordAction_.connect<SimpleAction::Activated>([](InputContext*) {
    mozc::Process::SpawnMozcProcess("mozc_tool", "--mode=word_register_dialog");
  });

  instance_->userInterfaceManager().registerAction("marinamoji-tool-dict",
                                                   &dictionaryToolAction_);
  dictionaryToolAction_.setShortText(_("Dictionary Tool..."));
  dictionaryToolAction_.setIcon("fcitx_marinamoji_dictionary");
  dictionaryToolAction_.connect<SimpleAction::Activated>([](InputContext*) {
    mozc::Process::SpawnMozcProcess("mozc_tool", "--mode=dictionary_tool");
  });

  instance_->userInterfaceManager().registerAction("marinamoji-tool-about",
                                                   &aboutAction_);
  aboutAction_.setShortText(_("About marinaMoji"));
  aboutAction_.connect<SimpleAction::Activated>([](InputContext*) {
    mozc::Process::SpawnMozcProcess("mozc_tool", "--mode=about_dialog");
  });

  globalConfigReloadHandle_ =
      instance_->watchEvent(EventType::GlobalConfigReloaded,
                            EventWatcherPhase::Default, [this](Event&) {
                              ResetClientPool();
                              return true;
                            });

  toolbar_ = std::make_unique<MozcToolbar>(this);

  reloadConfig();
}

MozcEngine::~MozcEngine() {}

void MozcEngine::setConfig(const RawConfig& config) {
  config_.load(config, true);
  safeSaveAsIni(config_, "conf/marinamoji.conf");
  ResetClientPool();
}

void MozcEngine::reloadConfig() {
  readAsIni(config_, "conf/marinamoji.conf");
  ResetClientPool();
}
void MozcEngine::activate(const fcitx::InputMethodEntry& /*entry*/,
                          fcitx::InputContextEvent& event) {
  if (client_) {
    client_->EnsureConnection();
  }
  auto* ic = event.inputContext();
  auto* mozc_state = mozcState(ic);
  mozc_state->FocusIn();
  MaybeFlushPendingToolbarCommit(ic);
  // Flat StatusArea in macOS IME menu order. Kimpanel shows each as a panel
  // control; tray UIs list them in the same order (no nested Tools menu).
  auto& status = ic->statusArea();
  status.addAction(StatusGroup::InputMethod, modeAction_.get());
  status.addAction(StatusGroup::InputMethod, traditionalKanjiAction_.get());
  status.addAction(StatusGroup::InputMethod, &odorijiPaletteAction_);
  status.addAction(StatusGroup::InputMethod, liveConversionAction_.get());
  status.addAction(StatusGroup::InputMethod, privacyModeAction_.get());
  status.addAction(StatusGroup::InputMethod, &reconversionAction_);
  status.addAction(StatusGroup::InputMethod, &configToolAction_);
  status.addAction(StatusGroup::InputMethod, &addWordAction_);
  status.addAction(StatusGroup::InputMethod, &dictionaryToolAction_);
  toolbar_->Show(ic);
}
void MozcEngine::deactivate(const fcitx::InputMethodEntry& /*entry*/,
                            fcitx::InputContextEvent& event) {
  auto* ic = event.inputContext();
  deactivating_ = true;
  auto* mozc_state = mozcState(ic);
  mozc_state->FocusOut(event);
  deactivating_ = false;
  toolbar_->Hide(ic);
}
void MozcEngine::keyEvent(const InputMethodEntry& entry, KeyEvent& event) {
  auto* mozc_state = mozcState(event.inputContext());

  const auto& group = instance_->inputMethodManager().currentGroup();
  std::string layout = group.layoutFor(entry.uniqueName());
  if (layout.empty()) {
    layout = group.defaultLayout();
  }

  const bool isJP = (layout == "jp" || layout.starts_with("jp-"));

  if (mozc_state->ProcessKeyEvent(event.rawKey().sym(), event.rawKey().code(),
                                  event.rawKey().states(), isJP,
                                  event.isRelease())) {
    event.filterAndAccept();
  }
}

void MozcEngine::reset(const InputMethodEntry& /*entry*/,
                       InputContextEvent& event) {
  auto* mozc_state = mozcState(event.inputContext());
  mozc_state->Reset();
}

void MozcEngine::save() {
  if (client_ == nullptr) {
    return;
  }
  client_->SyncData();
}

std::string MozcEngine::subMode(const fcitx::InputMethodEntry& /*entry*/,
                                fcitx::InputContext& ic) {
  auto* mozc_state = mozcState(&ic);
  const auto mode = ModeForDisplay(mozc_state->GetCompositionMode());
  return _(kPropCompositionModes[mode].description);
}

std::string MozcEngine::subModeIconImpl(
    const fcitx::InputMethodEntry& /*unused*/, fcitx::InputContext& ic) {
  auto* mozc_state = mozcState(&ic);
  // Icon ids must not go through gettext.
  const auto mode = ModeForDisplay(mozc_state->GetCompositionMode());
  return kPropCompositionModes[mode].icon;
}

MozcState* MozcEngine::mozcState(InputContext* ic) {
  return ic->propertyFor(&factory_);
}

void MozcEngine::compositionModeUpdated(InputContext* ic) {
  for (const auto& modeAction : modeActions_) {
    modeAction->update(ic);
  }
  if (modeAction_) {
    modeAction_->update(ic);
  }
  ic->updateUserInterface(UserInterfaceComponent::StatusArea);
  toolbar_->Update(ic);
}

void MozcEngine::togglesUpdated(InputContext* ic) {
  for (auto* action :
       {traditionalKanjiAction_.get(), liveConversionAction_.get(),
        privacyModeAction_.get()}) {
    action->update(ic);
  }
  ic->updateUserInterface(UserInterfaceComponent::StatusArea);
  toolbar_->Update(ic);
}

AddonInstance* MozcEngine::clipboardAddon() { return clipboard(); }

namespace {
// How long a CommitToolbarText queued during FocusOut is kept for the next
// FocusIn (character composer / brief focus bounce).
constexpr absl::Duration kPendingToolbarCommitGrace = absl::Seconds(60);
}  // namespace

bool MozcEngine::GetConfig(mozc::config::Config* config) {
  if (client_ == nullptr || config == nullptr) {
    return false;
  }
  return client_->GetConfig(config);
}

bool MozcEngine::CommitToolbarText(InputContext* ic, std::string_view text) {
  if (text.empty()) {
    return false;
  }
  if (ic == nullptr) {
    return false;
  }
  if (!ic->hasFocus()) {
    QueueToolbarTextUntilFocusIn(ic, text);
    return false;
  }
  pending_toolbar_commit_.clear();
  pending_toolbar_ic_.unwatch();
  pending_toolbar_commit_time_ = absl::InfinitePast();
  mozcState(ic)->SetResultString(std::string(text));
  return true;
}

void MozcEngine::QueueToolbarTextUntilFocusIn(InputContext* ic,
                                              std::string_view text) {
  if (text.empty() || ic == nullptr) {
    return;
  }
  pending_toolbar_commit_ = std::string(text);
  pending_toolbar_ic_ = ic->watch();
  pending_toolbar_commit_time_ = mozc::Clock::GetAbslTime();
}

bool MozcEngine::TryFlushPendingToolbarCommit(InputContext* ic) {
  if (pending_toolbar_commit_.empty()) {
    return true;
  }
  if (ic == nullptr || !ic->hasFocus()) {
    return false;
  }
  MaybeFlushPendingToolbarCommit(ic);
  return pending_toolbar_commit_.empty();
}

void MozcEngine::MaybeFlushPendingToolbarCommit(InputContext* ic) {
  if (pending_toolbar_commit_.empty() || ic == nullptr) {
    return;
  }
  // Only the window it was meant for; if that is gone, it expires unused.
  if (pending_toolbar_ic_.get() != ic) {
    return;
  }
  const absl::Time now = mozc::Clock::GetAbslTime();
  if (pending_toolbar_commit_time_ != absl::InfinitePast() &&
      now - pending_toolbar_commit_time_ > kPendingToolbarCommitGrace) {
    pending_toolbar_commit_.clear();
    pending_toolbar_ic_.unwatch();
    pending_toolbar_commit_time_ = absl::InfinitePast();
    return;
  }
  const std::string text = std::move(pending_toolbar_commit_);
  pending_toolbar_commit_.clear();
  pending_toolbar_ic_.unwatch();
  pending_toolbar_commit_time_ = absl::InfinitePast();
  mozcState(ic)->SetResultString(text);
}

void MozcEngine::ResetClientPool() {
  if (pool_->policy() != GetSharedStatePolicy()) {
    instance_->inputContextManager().foreach ([this](InputContext* ic) {
      if (auto* state = this->mozcState(ic)) {
        state->ReleaseClient();
      }
      return true;
    });
    pool_->setPolicy(GetSharedStatePolicy());
  }
}

PropertyPropagatePolicy MozcEngine::GetSharedStatePolicy() {
  switch (*config_.sharedStatePolicy) {
    case SharedStatePolicy::All:
      return PropertyPropagatePolicy::All;
    case SharedStatePolicy::Program:
      return PropertyPropagatePolicy::Program;
    case SharedStatePolicy::No:
      return PropertyPropagatePolicy::No;
    case SharedStatePolicy::FollowGlobalConfig:
    default:
      return instance_->globalConfig().shareInputState();
  }
}

}  // namespace fcitx
