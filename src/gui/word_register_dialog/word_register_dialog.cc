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

#include "gui/word_register_dialog/word_register_dialog.h"

#include <QAbstractButton>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGuiApplication>
#include <QLabel>
#include <QLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QSizePolicy>
#include <QStyle>
#include <QStyleHints>
#include <QtGui>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include "absl/log/check.h"
#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/time/time.h"
#include "base/const.h"
#include "base/file_util.h"
#include "base/port.h"
#include "base/system_util.h"
#include "client/client.h"
#include "client/user_dictionary/user_dictionary_storage.h"
#include "data_manager/pos_list_provider.h"
#include "dictionary/user_dictionary_util.h"
#include "dictionary/user_pos.h"
#include "gui/base/util.h"
#include "gui/config_dialog/config_dialog_theme.h"
#include "protocol/commands.pb.h"
#include "protocol/user_dictionary_storage.pb.h"

#if defined(__ANDROID__) || defined(__wasm__)
#error "This platform is not supported."
#endif  // __ANDROID__ || __wasm__

#ifdef _WIN32
// clang-format off
#include <windows.h>
#include <imm.h>
// clang-format on

#include <memory>

#include "base/win32/wide_char.h"
#endif  // _WIN32

namespace mozc {
namespace gui {

using mozc::UserDictionaryStorage;
using mozc::user_dictionary::UserDictionary;

namespace {
constexpr absl::Duration kSessionTimeout = absl::Milliseconds(100000);
constexpr int kMaxEditLength = 100;
constexpr int kMaxReverseConversionLength = 30;

QString GetEnv(const char* envname) {
#if defined(_WIN32)
  const std::wstring wenvname = mozc::win32::Utf8ToWide(envname);
  const DWORD buffer_size =
      ::GetEnvironmentVariable(wenvname.c_str(), nullptr, 0);
  if (buffer_size == 0) {
    return QLatin1String("");
  }
  auto buffer = std::make_unique<wchar_t[]>(buffer_size);
  const DWORD num_copied =
      ::GetEnvironmentVariable(wenvname.c_str(), buffer.get(), buffer_size);
  if (num_copied > 0) {
    // The size of wchar_t can be 2 or 4.
    if (sizeof(wchar_t) == sizeof(ushort)) {
      // On Windows the size of wchar_t is 2.
      return QString::fromUtf16(reinterpret_cast<const ushort*>(buffer.get()));
    } else {
      // This is a fallback just in case.
      return QString::fromUcs4(reinterpret_cast<const uint*>(buffer.get()));
    }
  }
  return QLatin1String("");
#endif  // _WIN32
#if defined(__APPLE__) || defined(__linux__)
  const char *value = ::getenv(envname);
  if (value == nullptr) {
    return QLatin1String("");
  }
  return QString::fromUtf8(value);
#endif  // __APPLE__ or __linux__
  // TODO(team): Support other platforms.
  return QLatin1String("");
}

namespace theme = config_dialog_theme;

// Preferences colours/focus only — denser than the Settings page rhythm.
QString CompactWordRegisterStylesheet(bool dark) {
  QString qss = theme::Stylesheet(dark);
  qss.replace(QStringLiteral("QDialog#ConfigDialog"),
              QStringLiteral("QDialog#WordRegisterDialog"));
  // Do not override QDialogButtonBox button-layout — keep native Cancel/OK order.
  // Extra surface fill so dark mode never leaves an unpainted (black) hole.
  qss += QStringLiteral(
      "QDialog#WordRegisterDialog {"
      "  background-color: @@WINDOW@@; }"
      "QDialog#WordRegisterDialog QLabel {"
      "  padding: 0; margin: 0; color: @@TEXT@@; }"
      "QDialog#WordRegisterDialog QLineEdit {"
      "  padding: 1px 5px; min-height: 20px; max-height: 24px; }"
      "QDialog#WordRegisterDialog QComboBox {"
      "  padding: 1px 20px 1px 5px; min-height: 20px; max-height: 24px; }"
      "QDialog#WordRegisterDialog QPushButton {"
      "  min-height: 0; max-height: 24px; padding: 2px 8px; }"
      "QDialog#WordRegisterDialog QPushButton[role=\"primary\"] {"
      "  padding: 2px 10px; }"
      "QDialog#WordRegisterDialog QPushButton[role=\"secondary\"] {"
      "  padding: 2px 8px; }"
      "QDialog#WordRegisterDialog QPushButton[role=\"disclosure\"] {"
      "  padding: 1px 0; max-height: none; }");
  return theme::ApplyPaletteTokens(qss, theme::Colors(dark));
}

}  // namespace

WordRegisterDialog::WordRegisterDialog()
    : is_available_(true),
      storage_(std::make_unique<UserDictionaryStorage>()),
      client_(client::ClientFactory::NewClient()),
      window_title_(GuiUtil::ProductName()) {
  setupUi(this);
  setWindowFlags(Qt::WindowSystemMenuHint | Qt::WindowCloseButtonHint |
                 Qt::WindowStaysOnTopHint);
  setWindowModality(Qt::NonModal);

  ReadinglineEdit->setEditable(true);
  if (ReadinglineEdit->lineEdit()) {
    ReadinglineEdit->lineEdit()->setMaxLength(kMaxEditLength);
  }
  WordlineEdit->setMaxLength(kMaxEditLength);

#if defined(__APPLE__) || defined(_WIN32)
  // The environment variables are still consulted as a fallback: a mozc_tool
  // launched by hand, or by an older client that has not been restarted since
  // the update, can still carry a prefill that way.
  if (!SetDefaultEntryFromBootstrapFile() &&
      !SetDefaultEntryFromEnvironmentVariable()) {
#else
  if (!SetDefaultEntryFromEnvironmentVariable()) {
#endif  // __APPLE__ || _WIN32
#ifdef _WIN32
    // On Windows, try to use clipboard as a fallback.
    SetDefaultEntryFromClipboard();
#endif  // _WIN32
  }

  client_->set_timeout(kSessionTimeout);

  if (!storage_->Load().ok()) {
    LOG(WARNING) << "UserDictionaryStorage::Load() failed";
  }

  if (!storage_->Lock()) {
    QMessageBox::information(
        this, window_title_,
        tr("Close dictionary tool before using word register dialog."));
    is_available_ = false;
    return;
  }

  // Initialize ComboBox
  const std::vector<std::string> pos_set = pos_list_provider_.GetPosList();
  CHECK(!pos_set.empty());

  for (const std::string& pos : pos_set) {
    CHECK(!pos.empty());
    PartOfSpeechcomboBox->addItem(QString::fromUtf8(pos.c_str()));
  }
  // Set the default POS to "名詞" indexed with 1.
  PartOfSpeechcomboBox->setCurrentIndex(
      pos_list_provider_.GetPosListDefaultIndex());
  DCHECK(PartOfSpeechcomboBox->currentText() == "名詞")
      << "The default POS is not 名詞";

  // Create new dictionary if empty
  if (!storage_->Exists().ok() || storage_->dictionaries_size() == 0) {
    const QString name = tr("User Dictionary 1");
    if (!storage_->CreateDictionary(name.toStdString()).ok()) {
      LOG(ERROR) << "Failed to create a new dictionary.";
      is_available_ = false;
      return;
    }
  }

  // Load Dictionary List
  {
    CHECK_GT(storage_->dictionaries_size(), 0);
    for (const auto& dictionary : storage_->GetProto().dictionaries()) {
      DictionarycomboBox->addItem(QString::fromUtf8(dictionary.name().c_str()));
    }
  }

  connect(WordlineEdit, SIGNAL(textChanged(const QString&)), this,
          SLOT(LineEditChanged(const QString&)));
  connect(ReadinglineEdit, SIGNAL(currentTextChanged(const QString&)), this,
          SLOT(LineEditChanged(const QString&)));
  connect(WordlineEdit, SIGNAL(editingFinished()), this,
          SLOT(CompleteReading()));
  connect(WordRegisterDialogbuttonBox, SIGNAL(clicked(QAbstractButton*)), this,
          SLOT(Clicked(QAbstractButton*)));
  connect(LaunchDictionaryToolpushButton, SIGNAL(clicked()), this,
          SLOT(LaunchDictionaryTool()));

  if (!WordlineEdit->text().isEmpty()) {
    ReadinglineEdit->setFocus(Qt::OtherFocusReason);
    if (!ReadinglineEdit->currentText().isEmpty()) {
      if (ReadinglineEdit->lineEdit()) {
        ReadinglineEdit->lineEdit()->selectAll();
      }
    }
  }

  UpdateUIStatus();
  GuiUtil::ReplaceWidgetLabels(this);

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
  connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this,
          [this](Qt::ColorScheme) { ApplyWordRegisterChrome(); });
#endif  // Qt >= 6.5
  ApplyWordRegisterChrome();

  // Turn on IME
  EnableIME();
}

void WordRegisterDialog::changeEvent(QEvent* event) {
  if (event != nullptr && (event->type() == QEvent::ThemeChange ||
                           event->type() == QEvent::PaletteChange ||
                           event->type() == QEvent::ApplicationPaletteChange)) {
    ApplyWordRegisterChrome();
  }
  QDialog::changeEvent(event);
}

void WordRegisterDialog::ApplyWordRegisterChrome() {
  const bool dark = theme::IsDark();
  const theme::Palette palette = theme::Colors(dark);
  setAttribute(Qt::WA_StyledBackground, true);
  setStyleSheet(CompactWordRegisterStylesheet(dark));
  theme::ApplySurfacePalette(this, palette);

  // Compact utility type (Preferences family, not page-label size).
  const QFont label_font =
      theme::UiFont(theme::Type::secondary, QFont::Normal);
  int label_column_width = 0;
  for (QLabel* label :
       {Wordlabel, ReadingLabel, PartOfSpeechlabel, Dictionarylabel}) {
    if (label == nullptr) {
      continue;
    }
    label->setFont(label_font);
    label->setWordWrap(false);
    label->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    label_column_width =
        std::max(label_column_width, label->sizeHint().width());
  }
  // Keep labels in one narrow aligned column.
  label_column_width = std::min(std::max(label_column_width + 2, 72), 120);
  for (QLabel* label :
       {Wordlabel, ReadingLabel, PartOfSpeechlabel, Dictionarylabel}) {
    if (label != nullptr) {
      label->setFixedWidth(label_column_width);
    }
  }

  if (LaunchDictionaryToolpushButton != nullptr) {
    LaunchDictionaryToolpushButton->setProperty(
        "role", QStringLiteral("disclosure"));
    LaunchDictionaryToolpushButton->setCursor(Qt::PointingHandCursor);
    LaunchDictionaryToolpushButton->setSizePolicy(QSizePolicy::Maximum,
                                                  QSizePolicy::Fixed);
    LaunchDictionaryToolpushButton->setFont(label_font);
    // Keep long FR/JA captions from forcing the window wider.
    LaunchDictionaryToolpushButton->setMaximumWidth(200);
  }

  if (WordRegisterDialogbuttonBox != nullptr) {
    WordRegisterDialogbuttonBox->setSizePolicy(QSizePolicy::Maximum,
                                               QSizePolicy::Fixed);
    // Native platform order (macOS: Cancel … Add word on the far right).
    WordRegisterDialogbuttonBox->setCenterButtons(false);
    if (auto* ok = qobject_cast<QPushButton*>(
            WordRegisterDialogbuttonBox->button(QDialogButtonBox::Ok))) {
      ok->setText(tr("Add word"));
      ok->setProperty("role", QStringLiteral("primary"));
      ok->setDefault(true);
      ok->setAutoDefault(true);
      ok->style()->unpolish(ok);
      ok->style()->polish(ok);
    }
    if (auto* cancel = qobject_cast<QPushButton*>(
            WordRegisterDialogbuttonBox->button(QDialogButtonBox::Cancel))) {
      // Explicit caption so Cancel follows app locale (qt_*.qm is not always
      // present for every preferred language on macOS).
      cancel->setText(tr("Cancel"));
      cancel->setProperty("role", QStringLiteral("secondary"));
      cancel->setDefault(false);
      cancel->setAutoDefault(false);
      cancel->style()->unpolish(cancel);
      cancel->style()->polish(cancel);
    }
  }

  if (auto* fields =
          findChild<QGridLayout*>(QStringLiteral("fieldsLayout"))) {
    fields->setColumnStretch(0, 0);
    fields->setColumnStretch(1, 0);
    fields->setColumnMinimumWidth(0, label_column_width);
  }

  // ~15–20% narrower than the previous 420×250 utility band.
  if (QLayout* root = layout()) {
    root->setSizeConstraint(QLayout::SetMinAndMaxSize);
  }
  setMinimumSize(340, 210);
  setMaximumSize(380, 250);
  adjustSize();
  QSize hint = sizeHint();
  int width = hint.width();
  int height = hint.height();
  if (width < 340) {
    width = 340;
  } else if (width > 380) {
    width = 380;
  }
  if (height < 210) {
    height = 210;
  } else if (height > 250) {
    height = 250;
  }
  resize(width, height);
  setFixedSize(size());
}

WordRegisterDialog::~WordRegisterDialog() = default;

bool WordRegisterDialog::IsAvailable() const { return is_available_; }

void WordRegisterDialog::LineEditChanged(const QString& str) {
  UpdateUIStatus();
}

void WordRegisterDialog::CompleteReading() {
  if (ReadinglineEdit->currentText().isEmpty()) {
    ReadinglineEdit->setCurrentText(GetReading(WordlineEdit->text()));
    if (ReadinglineEdit->lineEdit()) {
      ReadinglineEdit->lineEdit()->selectAll();
    }
  }
  UpdateUIStatus();
}

void WordRegisterDialog::UpdateUIStatus() {
  const bool enabled =
      !ReadinglineEdit->currentText().isEmpty() &&
      !WordlineEdit->text().isEmpty();

  QAbstractButton* button =
      WordRegisterDialogbuttonBox->button(QDialogButtonBox::Ok);
  if (button != nullptr) {
    button->setEnabled(enabled);
  }
}

void WordRegisterDialog::Clicked(QAbstractButton* button) {
  switch (WordRegisterDialogbuttonBox->buttonRole(button)) {
    case QDialogButtonBox::AcceptRole:
      switch (SaveEntry()) {
        case EMPTY_KEY:
        case EMPTY_VALUE:
          LOG(FATAL) << "key/value is empty. This case will never occur.";
          return;
        case INVALID_KEY:
          QMessageBox::warning(this, window_title_,
                               tr("Reading part contains invalid characters."));
          return;
        case INVALID_VALUE:
          QMessageBox::warning(this, window_title_,
                               tr("Word part contains invalid characters."));
          return;
        case FATAL_ERROR:
          QMessageBox::warning(this, window_title_,
                               tr("Unexpected error occurs."));
          break;
        case SAVE_FAILURE:
          QMessageBox::warning(this, window_title_,
                               tr("Failed to update user dictionary."));
          break;
        case SAVE_SUCCESS:
          break;
        default:
          return;
      }
      QDialog::accept();
      break;
    default:
      QDialog::reject();
      break;
  }
}

WordRegisterDialog::ErrorCode WordRegisterDialog::SaveEntry() {
  const std::string key = ReadinglineEdit->currentText().toStdString();
  const std::string value = WordlineEdit->text().toStdString();
  UserDictionary::PosType pos = dictionary::UserPos::ToPosType(
      PartOfSpeechcomboBox->currentText().toStdString());

  if (key.empty()) {
    return EMPTY_KEY;
  }

  if (value.empty()) {
    return EMPTY_VALUE;
  }

  if (!user_dictionary::IsValidReading(key)) {
    return INVALID_KEY;
  }

  if (!UserDictionary::PosType_IsValid(pos)) {
    LOG(ERROR) << "POS is invalid";
    return FATAL_ERROR;
  }

  const int index = DictionarycomboBox->currentIndex();
  if (index < 0 || index >= storage_->dictionaries_size()) {
    LOG(ERROR) << "index is out of range";
    return FATAL_ERROR;
  }

  UserDictionary* dic = storage_->GetProto().mutable_dictionaries(index);
  CHECK(dic);

  if (dic->name() != DictionarycomboBox->currentText().toStdString().c_str()) {
    LOG(ERROR) << "Inconsistent dictionary name";
    return FATAL_ERROR;
  }

  UserDictionary::Entry* entry = dic->add_entries();
  CHECK(entry);
  entry->set_key(key);
  entry->set_value(value);
  entry->set_pos(pos);

  if (absl::Status s = storage_->Save(); !s.ok()) {
    LOG(ERROR) << "Cannot save dictionary: " << s;
    return SAVE_FAILURE;
  }

  if (!client_->PingServer()) {
    LOG(WARNING) << "Server is not running. Do nothing";
    return SAVE_SUCCESS;
  }

  if constexpr (!port::IsAppleBase()) {
    // Update server version if need be.
    if (!client_->CheckVersionOrRestartServer()) {
      LOG(ERROR) << "CheckVersionOrRestartServer failed";
      return SAVE_SUCCESS;
    }
  }

  if (!client_->Reload()) {
    LOG(ERROR) << "Reload command failed";
    return SAVE_SUCCESS;
  }

  return SAVE_SUCCESS;
}

void WordRegisterDialog::LaunchDictionaryTool() {
  storage_->UnLock();
  client_->LaunchTool("dictionary_tool", "");
  QWidget::close();
}

QString WordRegisterDialog::GetReading(const QString& str) {
  if (str.isEmpty()) {
    LOG(ERROR) << "given string is empty";
    return QLatin1String("");
  }

  if (str.size() >= kMaxReverseConversionLength) {
    LOG(ERROR) << "too long input";
    return QLatin1String("");
  }

  commands::Output output;
  {
    commands::KeyEvent key;
    key.set_special_key(commands::KeyEvent::ON);
    if (!client_->SendKey(key, &output)) {
      LOG(ERROR) << "SendKey failed";
      return QLatin1String("");
    }

    commands::SessionCommand command;
    command.set_type(commands::SessionCommand::CONVERT_REVERSE);
    command.set_text(str.toStdString());

    if (!client_->SendCommand(command, &output)) {
      LOG(ERROR) << "SendCommand failed";
      return QLatin1String("");
    }

    commands::Output dummy_output;
    command.set_type(commands::SessionCommand::REVERT);
    client_->SendCommand(command, &dummy_output);
  }

  if (!output.has_preedit()) {
    LOG(ERROR) << "No preedit";
    return QLatin1String("");
  }

  std::string key;
  for (const commands::Preedit::Segment& segment : output.preedit().segment()) {
    if (!segment.has_key()) {
      LOG(ERROR) << "No segment";
      return QLatin1String("");
    }
    key.append(segment.key());
  }

  if (key.empty() || !user_dictionary::IsValidReading(key)) {
    LOG(WARNING) << "containing invalid characters";
    return QLatin1String("");
  }

  return QString::fromUtf8(key.c_str());
}

// Get default value from Clipboard
void WordRegisterDialog::SetDefaultEntryFromClipboard() {
  if (QApplication::clipboard() == nullptr) {
    return;
  }
  CopyCurrentSelectionToClipboard();
  const QString value = TrimValue(QApplication::clipboard()->text());
  WordlineEdit->setText(value);
  ReadinglineEdit->setCurrentText(GetReading(value));
}

void WordRegisterDialog::CopyCurrentSelectionToClipboard() {
#ifdef _WIN32
  const HWND foreground_window = ::GetForegroundWindow();
  if (foreground_window == nullptr) {
    LOG(ERROR) << "GetForegroundWindow() failed: " << ::GetLastError();
    return;
  }

  const DWORD thread_id =
      ::GetWindowThreadProcessId(foreground_window, nullptr);

  if (!::AttachThreadInput(::GetCurrentThreadId(), thread_id, TRUE)) {
    LOG(ERROR) << "AttachThreadInput failed: " << ::GetLastError();
    return;
  }

  const HWND focus_window = ::GetFocus();

  ::AttachThreadInput(::GetCurrentThreadId(), thread_id, FALSE);

  if (focus_window == nullptr || !::IsWindow(focus_window)) {
    LOG(WARNING) << "No focus window";
    return;
  }

  // marinaMoji: this runs before the dialog is shown, so keep the wait short.
  // Upstream waits 10 seconds, which a window that never answers uses in full.
  constexpr DWORD kSendMessageTimeout = 500;  // milliseconds
  const LRESULT send_result = ::SendMessageTimeout(
      focus_window, WM_COPY, 0, 0, SMTO_NORMAL | SMTO_ABORTIFHUNG,
      kSendMessageTimeout, nullptr);
  if (send_result == 0) {
    LOG(ERROR) << "SendMessageTimeout() failed: " << ::GetLastError();
  }
#endif  // _WIN32
}

namespace {

void ApplyWordRegisterReadingCandidates(
    const QString& candidates_str, const QString& primary_reading,
    const QString& entry, QComboBox* reading_line_edit,
    const std::function<QString(const QString&)>& get_reading) {
  if (!candidates_str.isEmpty()) {
    reading_line_edit->clear();
    const QStringList parts = candidates_str.split('\n', Qt::SkipEmptyParts);
    for (const QString& part : parts) {
      const QString trimmed = part.trimmed();
      if (!trimmed.isEmpty()) {
        reading_line_edit->addItem(trimmed);
      }
    }
    if (reading_line_edit->count() > 0) {
      reading_line_edit->setCurrentIndex(0);
    }
  }
  if (reading_line_edit->currentText().isEmpty()) {
    QString reading_string = primary_reading;
    if (reading_string.isEmpty()) {
      reading_string = get_reading(entry);
    }
    if (!reading_string.isEmpty()) {
      reading_line_edit->setCurrentText(reading_string);
    }
  }
}

}  // namespace

bool WordRegisterDialog::SetDefaultEntryFromEnvironmentVariable() {
  const QString entry = TrimValue(GetEnv(mozc::kWordRegisterEnvironmentName));
  if (entry.isEmpty()) {
    return false;
  }
  WordlineEdit->setText(entry);

  const QString candidates_str =
      GetEnv(mozc::kWordRegisterEnvironmentReadingCandidatesName).trimmed();
  const QString primary_reading =
      TrimValue(GetEnv(mozc::kWordRegisterEnvironmentReadingName));
  ApplyWordRegisterReadingCandidates(
      candidates_str, primary_reading, entry, ReadinglineEdit,
      [this](const QString& value) { return GetReading(value); });

  return true;
}

#if defined(__APPLE__) || defined(_WIN32)
bool WordRegisterDialog::SetDefaultEntryFromBootstrapFile() {
  const std::string path = FileUtil::JoinPath(
      SystemUtil::GetUserProfileDirectory(), kWordRegisterBootstrapFileName);
  const absl::StatusOr<std::string> content = FileUtil::GetContents(path);
  static_cast<void>(FileUtil::UnlinkIfExists(path));
  if (!content.ok() || content->empty()) {
    return false;
  }

  commands::Output output;
  if (!output.ParseFromString(*content)) {
    return false;
  }
  if (!output.has_word_register_expression() ||
      output.word_register_expression().empty()) {
    return false;
  }

  const QString entry =
      QString::fromUtf8(output.word_register_expression().c_str());
  WordlineEdit->setText(entry);

  QString candidates_str;
  for (int i = 0; i < output.word_register_reading_candidates_size(); ++i) {
    if (i > 0) {
      candidates_str += QLatin1Char('\n');
    }
    candidates_str += QString::fromUtf8(
        output.word_register_reading_candidates(i).c_str());
  }
  QString primary_reading;
  if (output.word_register_reading_candidates_size() > 0) {
    primary_reading = QString::fromUtf8(
        output.word_register_reading_candidates(0).c_str());
  }
  ApplyWordRegisterReadingCandidates(candidates_str.trimmed(),
                                     primary_reading.trimmed(), entry,
                                     ReadinglineEdit,
                                     [](const QString&) { return QString(); });

  return true;
}
#endif  // __APPLE__ || _WIN32

QString WordRegisterDialog::TrimValue(const QString& str) const {
  return str.trimmed()
      .replace(QLatin1Char('\r'), QLatin1String(""))
      .replace(QLatin1Char('\n'), QLatin1String(""));
}

void WordRegisterDialog::EnableIME() {
#ifdef _WIN32
  // TODO(taku): implement it for other platform.
  HIMC himc = ::ImmGetContext(reinterpret_cast<HWND>(winId()));
  if (himc != nullptr) {
    ::ImmSetOpenStatus(himc, TRUE);
  }
#endif  // _WIN32
}
}  // namespace gui
}  // namespace mozc

// density
// denser-pass
// sizeband
// final-compact
