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
#ifndef _FCITX_UNIX_FCITX5_MOZC_ENGINE_H_
#define _FCITX_UNIX_FCITX5_MOZC_ENGINE_H_

#include <fcitx-config/configuration.h>
#include <fcitx-config/enum.h>
#include <fcitx-config/option.h>
#include <fcitx-config/rawconfig.h>
#include <fcitx-utils/handlertable.h>
#include <fcitx-utils/key.h>
#include <fcitx-utils/stringutils.h>
#include <fcitx-utils/trackableobject.h>
#include <fcitx/action.h>
#include <fcitx/addonfactory.h>
#include <fcitx/addoninstance.h>
#include <fcitx/addonmanager.h>
#include <fcitx/event.h>
#include <fcitx/inputcontextmanager.h>
#include <fcitx/inputcontextproperty.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/instance.h>
#include <fcitx/menu.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "absl/time/time.h"
#include "base/file_util.h"
#include "base/system_util.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "unix/fcitx5/i18nwrapper.h"
#include "unix/fcitx5/mozc_client_interface.h"
#include "unix/fcitx5/mozc_client_pool.h"
#include "unix/fcitx5/mozc_state.h"

namespace fcitx {

class MozcResponseParser;
class MozcEngine;
class MozcToolbar;

enum class ExpandMode { Always, OnFocus, Hotkey };

enum class SharedStatePolicy { FollowGlobalConfig, All, Program, No };

FCITX_CONFIG_ENUM_NAME_WITH_I18N(SharedStatePolicy,
                                 N_("Follow Global Configuration"), N_("All"),
                                 N_("Program"), N_("No"));

FCITX_CONFIG_ENUM_NAME_WITH_I18N(ExpandMode, N_("Always"), N_("On Focus"),
                                 N_("Hotkey"));

// Choices for the initial mode.  Classic full-width katakana is retired, so
// "Katakana" means MANYOSHU.
enum class InitialMode {
  Direct,
  Hiragana,
  Katakana,
  HalfASCII,
  FullASCII,
  HalfKatakana,
};

FCITX_CONFIG_ENUM_NAME_WITH_I18N(InitialMode, N_("Direct"), N_("Hiragana"),
                                 N_("Katakana"), N_("Half ASCII"),
                                 N_("Full ASCII"), N_("Half Katakana"));

// Also reads the two names that earlier versions saved for katakana.
// unmarshall() is virtual in some Fcitx 5 releases and not in others (5.1.23),
// so it is declared without "override".
struct InitialModeMarshaller : public DefaultMarshaller<InitialMode> {
  bool unmarshall(InitialMode& value, const RawConfig& config,
                  bool partial) const {
    if (config.value() == "Full Katakana" || config.value() == "Manyoshu") {
      value = InitialMode::Katakana;
      return true;
    }
    return DefaultMarshaller<InitialMode>::unmarshall(value, config, partial);
  }
};

inline mozc::commands::CompositionMode ToCompositionMode(InitialMode mode) {
  switch (mode) {
    case InitialMode::Direct:
      return mozc::commands::DIRECT;
    case InitialMode::Hiragana:
      return mozc::commands::HIRAGANA;
    case InitialMode::Katakana:
      return mozc::commands::MANYOSHU;
    case InitialMode::HalfASCII:
      return mozc::commands::HALF_ASCII;
    case InitialMode::FullASCII:
      return mozc::commands::FULL_ASCII;
    case InitialMode::HalfKatakana:
      return mozc::commands::HALF_KATAKANA;
  }
  return mozc::commands::HIRAGANA;
}

FCITX_CONFIGURATION(
    MozcEngineConfig, const std::string toolPath_ = mozc::FileUtil::JoinPath(
                          mozc::SystemUtil::GetServerDirectory(), "mozc_tool");
    std::string toolCommand(const char* arg) {
      return stringutils::concat(toolPath_, " ", arg);
    }

    Option<InitialMode, NoConstrain<InitialMode>, InitialModeMarshaller,
           InitialModeI18NAnnotation>
        initialMode{this, "InitialMode", _("Initial Mode"),
                    InitialMode::Hiragana};
    OptionWithAnnotation<SharedStatePolicy, SharedStatePolicyI18NAnnotation>
        sharedStatePolicy{this, "InputState", _("Shared Input State"),
                          SharedStatePolicy::FollowGlobalConfig};
    Option<bool> verticalList{this, "Vertical", _("Vertical candidate list"),
                              true};
    OptionWithAnnotation<ExpandMode, ExpandModeI18NAnnotation> expandMode{
        this, "ExpandMode",
        _("Expand Usage (Requires vertical candidate list)"),
        ExpandMode::OnFocus};
    Option<bool> preeditCursorPositionAtBeginning{
        this, "PreeditCursorPositionAtBeginning",
        _("Fix embedded preedit cursor at the beginning of the preedit"),
        false};
    Option<Key> expand{this, "ExpandKey", _("Hotkey to expand usage"),
                       Key("Control+Alt+H")};

    ExternalOption configTool{this, "ConfigTool", _("Configuration Tool"),
                              toolCommand("--mode=config_dialog")};
    ExternalOption dictTool{this, "Dictionary Tool", _("Dictionary Tool"),
                            toolCommand("--mode=dictionary_tool")};
    ExternalOption addTool{this, "Add Word", _("Add Word"),
                           toolCommand("--mode=word_register_dialog")};
    ExternalOption aboutTool{this, "About marinaMoji",
                             _("About marinaMoji"),
                             toolCommand("--mode=about_dialog")};);

class MozcModeSubAction : public SimpleAction {
 public:
  MozcModeSubAction(MozcEngine* engine, mozc::commands::CompositionMode mode);
  bool isChecked(fcitx::InputContext* ic) const override;
  void activate(fcitx::InputContext* ic) override;

 private:
  MozcEngine* engine_;
  mozc::commands::CompositionMode mode_;
};

// Top-level kimpanel/tray mode button; label and icon track the current mode.
class MozcModeAction : public Action {
 public:
  explicit MozcModeAction(MozcEngine* engine);
  std::string shortText(InputContext* ic) const override;
  std::string longText(InputContext* ic) const override;
  std::string icon(InputContext* ic) const override;

 private:
  MozcEngine* engine_;
};

// Checkable SessionCommand toggle (traditional kanji, live conversion, privacy).
class MozcToggleSubAction : public SimpleAction {
 public:
  using ConfigGetter = bool (*)(const mozc::config::Config&);
  MozcToggleSubAction(MozcEngine* engine,
                      mozc::commands::SessionCommand::CommandType type,
                      ConfigGetter getter, const char* label);
  bool isChecked(fcitx::InputContext* ic) const override;
  void activate(fcitx::InputContext* ic) override;

 private:
  MozcEngine* engine_;
  mozc::commands::SessionCommand::CommandType type_;
  ConfigGetter getter_;
};

class MozcEngine final : public InputMethodEngineV2 {
 public:
  MozcEngine(Instance* instance);
  ~MozcEngine();
  Instance* instance() { return instance_; }
  void activate(const InputMethodEntry& entry,
                InputContextEvent& event) override;
  void deactivate(const fcitx::InputMethodEntry& entry,
                  fcitx::InputContextEvent& event) override;
  void keyEvent(const InputMethodEntry& entry, KeyEvent& keyEvent) override;
  void reloadConfig() override;
  void reset(const InputMethodEntry& entry, InputContextEvent& event) override;
  void save() override;
  std::string subMode(const fcitx::InputMethodEntry& /*entry*/,
                      fcitx::InputContext& ic) override;
  std::string subModeIconImpl(const InputMethodEntry& entry,
                              InputContext& ic) override;

  const Configuration* getConfig() const override { return &config_; }
  void setConfig(const RawConfig& config) override;

  auto& config() const { return config_; }
  auto factory() const { return &factory_; }

  MozcState* mozcState(InputContext* ic);
  AddonInstance* clipboardAddon();

  void compositionModeUpdated(InputContext* ic);
  // Refreshes the check marks after the configuration changed.
  void togglesUpdated(InputContext* ic);

  void SyncData(bool force);

  bool deactivating() const { return deactivating_; }
  auto* parser() const { return parser_.get(); }
  // The session the character composer turned on, while it was in Direct.
  // Only compared, never dereferenced.
  const MozcClientInterface* composer_client() const { return composer_client_; }
  void set_composer_client(const MozcClientInterface* client) {
    composer_client_ = client;
  }
  auto* pool() const { return pool_.get(); }

  // Toolbar / Symbols Palette / Character Composer helpers.
  bool CommitToolbarText(InputContext* ic, std::string_view text);
  void QueueToolbarTextUntilFocusIn(InputContext* ic, std::string_view text);
  bool TryFlushPendingToolbarCommit(InputContext* ic);
  bool GetConfig(mozc::config::Config* config);

 private:
  const MozcClientInterface* composer_client_ = nullptr;
  void ResetClientPool();
  PropertyPropagatePolicy GetSharedStatePolicy();
  void MaybeFlushPendingToolbarCommit(InputContext* ic);

  Instance* instance_;
  const std::unique_ptr<MozcResponseParser> parser_;
  std::unique_ptr<MozcClientInterface> client_;
  std::unique_ptr<MozcClientPool> pool_;
  FactoryFor<MozcState> factory_;
  std::unique_ptr<MozcModeAction> modeAction_;
  std::vector<std::unique_ptr<MozcModeSubAction>> modeActions_;
  std::unique_ptr<HandlerTableEntry<EventHandler>> globalConfigReloadHandle_;

  // Flat status actions (macOS IME menu order; no Tools submenu).
  SimpleAction odorijiPaletteAction_;
  SimpleAction reconversionAction_;
  SimpleAction configToolAction_, addWordAction_, dictionaryToolAction_,
      aboutAction_;
  std::unique_ptr<MozcToggleSubAction> traditionalKanjiAction_;
  std::unique_ptr<MozcToggleSubAction> liveConversionAction_;
  std::unique_ptr<MozcToggleSubAction> privacyModeAction_;
  Menu modeMenu_;
  MozcEngineConfig config_;
  bool deactivating_ = false;

  // Character composer / symbols insert while the focused app is briefly away.
  std::string pending_toolbar_commit_;
  absl::Time pending_toolbar_commit_time_ = absl::InfinitePast();
  TrackableObjectReference<InputContext> pending_toolbar_ic_;

  // Last, so that the helper is stopped before anything it uses goes away.
  std::unique_ptr<MozcToolbar> toolbar_;

  FCITX_ADDON_DEPENDENCY_LOADER(clipboard, instance_->addonManager());
};

}  // namespace fcitx

#endif  // _FCITX_UNIX_FCITX5_MOZC_ENGINE_H_
