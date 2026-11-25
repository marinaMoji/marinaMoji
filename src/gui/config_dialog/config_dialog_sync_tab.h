#ifndef MOZC_GUI_CONFIG_DIALOG_CONFIG_DIALOG_SYNC_TAB_H_
#define MOZC_GUI_CONFIG_DIALOG_CONFIG_DIALOG_SYNC_TAB_H_

#include <optional>
#include <string>

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QWidget>

#include "client/client_impl.h"
#include "protocol/commands.pb.h"

namespace mozc {
namespace gui {

class ConfigDialogSyncTab {
 public:
  explicit ConfigDialogSyncTab(client::ClientImpl* client, QWidget* parent);

  void AddToTabWidget(QTabWidget* tab_widget);
  QWidget* page() const { return tab_; }
  void LoadFromServer();
  bool SaveToServer();
  // Calls |slot| on |receiver| whenever a control in this tab changes, so the
  // Preferences autosave notices edits made here.
  void ConnectChanged(const QObject* receiver, const char* slot);

 private:
  void UpdateUiState();
  bool ShouldOfferShowSyncKey() const;
  void OnBrowseFile();
  void OnGenerateKey();
  void OnEnterOrShowKey();
  void OnShowKey();
  void OnEnterKey();
  void OnSyncNow();

  client::ClientImpl* client_;
  QWidget* tab_;
  QCheckBox* enabled_;
  QLineEdit* file_path_;
  QPushButton* browse_;
  QPushButton* generate_key_;
  QPushButton* enter_key_;
  QPushButton* sync_now_;
  QCheckBox* sync_dictionary_;
  QCheckBox* sync_history_;
  QComboBox* direction_;
  QComboBox* auto_sync_;
  QSpinBox* interval_;
  QSpinBox* cooldown_;
  QLabel* status_;

  commands::UserSyncConfig config_;
  // Serialized config last written by SaveToServer(); lets the Preferences
  // autosave skip rewriting sync.conf when nothing in this tab changed.
  std::optional<std::string> last_saved_;
};

}  // namespace gui
}  // namespace mozc

#endif  // MOZC_GUI_CONFIG_DIALOG_CONFIG_DIALOG_SYNC_TAB_H_
