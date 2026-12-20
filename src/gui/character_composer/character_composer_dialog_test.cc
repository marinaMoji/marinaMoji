// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: BSD-3-Clause
//
// Drives the dialog the way a user would, on Qt's offscreen platform, with the
// small fixture tables (not the GPL data).

#include "gui/character_composer/character_composer_dialog.h"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QColor>
#include <QFont>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QToolButton>
#include <QTranslator>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "base/file_util.h"
#include "base/specimen_kind.h"
#include "composer_ids/char_info.h"
#include "composer_ids/ids_table.h"
#include "gui/character_composer/glyph_coverage.h"
#include "testing/gunit.h"
#include "testing/mozctest.h"

// The composer's .qm catalogs live in its qrc; outside any namespace, as
// Q_INIT_RESOURCE requires.
static void InitComposerResources() { Q_INIT_RESOURCE(qrc_character_composer); }

namespace mozc {
namespace gui {
namespace {

class CharacterComposerDialogTest : public ::testing::Test {
 protected:
  static void SetUpTestSuite() {
    static int argc = 1;
    static char name[] = "character_composer_dialog_test";
    static char *argv[] = {name, nullptr};
    app_ = new QApplication(argc, argv);
  }

  std::unique_ptr<CharacterComposerDialog> MakeDialog() {
    const std::string dir = FileUtil::Dirname(testing::GetSourceFileOrDie(
        {"composer_ids", "testdata", "ids_table.tsv"}));
    auto table = composer_ids::IdsTable::LoadFromDirectory(dir);
    EXPECT_TRUE(table.ok());
    auto dialog = std::make_unique<CharacterComposerDialog>(
        std::make_unique<composer_ids::IdsTable>(*std::move(table)),
        QString::fromStdString(dir));
    dialog->show();
    return dialog;
  }

  static std::vector<SlotEdit *> Edits(QWidget *w) {
    // A rebuilt layout leaves the old widgets queued for deletion.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    std::vector<SlotEdit *> edits;
    for (SlotEdit *e : w->findChildren<SlotEdit *>()) edits.push_back(e);
    return edits;
  }

  // Types |text| into the edit at |path| the way a keystroke does.
  static void Type(SlotEdit *edit, const QString &text) {
    edit->setFocus();
    edit->setText(text);
    emit edit->textEdited(text);
  }

  static QToolButton *PaletteButton(QWidget *w, const QString &op) {
    for (QToolButton *b : w->findChildren<QToolButton *>()) {
      if (b->toolTip().startsWith(op)) return b;
    }
    return nullptr;
  }

  static QPushButton *Button(QWidget *w, const QString &text) {
    for (QPushButton *b : w->findChildren<QPushButton *>()) {
      if (b->text() == text) return b;
    }
    return nullptr;
  }

  // The characters in the results list, without the stroke-count headings.
  static QStringList Characters(QListWidget *list) {
    QStringList out;
    for (int i = 0; i < list->count(); ++i) {
      if (list->item(i)->flags() & Qt::ItemIsEnabled) out << list->item(i)->text();
    }
    return out;
  }

  // A dialog on the fixture table with stroke counts and leading strokes.
  static std::unique_ptr<CharacterComposerDialog> MakeDialogWithStrokes() {
    const std::string dir = FileUtil::Dirname(testing::GetSourceFileOrDie(
        {"composer_ids", "testdata", "ids_table.tsv"}));
    auto loaded = composer_ids::IdsTable::LoadFromDirectory(dir);
    EXPECT_TRUE(loaded.ok());
    loaded->LoadStrokeCounts("某\t9\n相\t9\n謀\t16\n");
    loaded->LoadLeadingStrokes("相\t1\n某\t2\n");
    auto dialog = std::make_unique<CharacterComposerDialog>(
        std::make_unique<composer_ids::IdsTable>(*std::move(loaded)),
        QString::fromStdString(dir));
    dialog->show();
    return dialog;
  }

  static QApplication *app_;
};

QApplication *CharacterComposerDialogTest::app_ = nullptr;

// Installs the composer's shipped catalog for |language| from the qrc, the
// way GuiUtil::InstallTranslator does, for as long as it lives.
class ScopedComposerTranslator {
 public:
  explicit ScopedComposerTranslator(const QString &language) {
    static const bool resources = [] {
      InitComposerResources();
      return true;
    }();
    (void)resources;
    loaded_ = translator_.load(QLocale(language),
                               QStringLiteral("character_composer"),
                               QStringLiteral("_"), QStringLiteral(":/"),
                               QStringLiteral(".qm"));
    if (loaded_) QCoreApplication::installTranslator(&translator_);
  }
  ~ScopedComposerTranslator() {
    if (loaded_) QCoreApplication::removeTranslator(&translator_);
  }
  bool loaded() const { return loaded_; }

 private:
  QTranslator translator_;
  bool loaded_ = false;
};

TEST_F(CharacterComposerDialogTest, StartsWithTwoEmptyBoxesAndInsertDisabled) {
  auto dialog = MakeDialog();
  EXPECT_EQ(Edits(dialog.get()).size(), 2);
  EXPECT_FALSE(Button(dialog.get(), "Insert")->isEnabled());
}

TEST_F(CharacterComposerDialogTest, IdsBoxStartsBlankAndTabGoesRoundTheTextFields) {
  auto dialog = MakeDialog();
  auto *ids = dialog->findChild<QLineEdit *>(QStringLiteral("ids_edit"));
  auto *decompose = dialog->findChild<QLineEdit *>(QStringLiteral("break_apart_edit"));
  auto *find = dialog->findChild<QLineEdit *>(QStringLiteral("containing_edit"));
  EXPECT_TRUE(ids->text().isEmpty());
  EXPECT_EQ(dialog->focusWidget(), ids);

  const auto press = [&dialog](Qt::Key key) {
    QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
    QApplication::sendEvent(dialog->focusWidget(), &event);
  };
  press(Qt::Key_Tab);
  EXPECT_EQ(dialog->focusWidget(), decompose);
  press(Qt::Key_Tab);
  EXPECT_EQ(dialog->focusWidget(), find);
  press(Qt::Key_Tab);
  EXPECT_EQ(dialog->focusWidget(), ids);
  press(Qt::Key_Backtab);
  EXPECT_EQ(dialog->focusWidget(), find);
}

TEST_F(CharacterComposerDialogTest, FillingBothBoxesFindsTheEncodedCharacter) {
  auto dialog = MakeDialog();
  auto edits = Edits(dialog.get());
  Type(edits[0], QStringLiteral("言"));
  Type(edits[1], QStringLiteral("某"));
  EXPECT_TRUE(Button(dialog.get(), "Insert")->isEnabled());
  Button(dialog.get(), "Insert")->click();
  EXPECT_EQ(dialog->result(), "謀");
}

TEST_F(CharacterComposerDialogTest, EnterInABoxInsertsWhenReady) {
  auto dialog = MakeDialog();
  auto edits = Edits(dialog.get());
  Type(edits[0], QStringLiteral("言"));
  Type(edits[1], QStringLiteral("某"));
  EXPECT_TRUE(Button(dialog.get(), "Insert")->isEnabled());
  edits[1]->setFocus();
  QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
  QCoreApplication::sendEvent(edits[1], &enter);
  EXPECT_EQ(dialog->result(), "謀");
}

TEST_F(CharacterComposerDialogTest, UnrecordedStructureInsertsSvg) {
  auto dialog = MakeDialog();
  auto edits = Edits(dialog.get());
  Type(edits[0], QStringLiteral("牙"));
  Type(edits[1], QStringLiteral("齒"));
  EXPECT_TRUE(Button(dialog.get(), "Insert")->isEnabled());
  Button(dialog.get(), "Insert")->click();
  EXPECT_TRUE(dialog->result().empty());
  EXPECT_NE(dialog->result_svg().find("<svg"), std::string::npos);
  EXPECT_NE(dialog->result_svg().find("牙"), std::string::npos);
  EXPECT_NE(dialog->result_svg().find("齒"), std::string::npos);
}

TEST_F(CharacterComposerDialogTest, PaletteChangesOuterLayoutAndKeepsText) {
  auto dialog = MakeDialog();
  Type(Edits(dialog.get())[0], QStringLiteral("艹"));
  Type(Edits(dialog.get())[1], QStringLiteral("干"));
  // ⿰艹干 is unrecorded, but Insert is still offered (SVG drawing).
  EXPECT_TRUE(Button(dialog.get(), "Insert")->isEnabled());
  // Palette: the outer square is selected after the layout was rebuilt? Select
  // it explicitly, as a click on the padding does.
  dialog->findChild<LayoutEditor *>()->Select({});
  PaletteButton(dialog.get(), QStringLiteral("⿱"))->click();
  EXPECT_EQ(Edits(dialog.get()).size(), 2);
  EXPECT_TRUE(Button(dialog.get(), "Insert")->isEnabled());  // ⿱艹干 -> ⺸
  Button(dialog.get(), "Insert")->click();
  EXPECT_EQ(dialog->result(), "⺸");
  EXPECT_TRUE(dialog->result_svg().empty());
}

TEST_F(CharacterComposerDialogTest, ThreePartOperatorAddsAThirdBox) {
  auto dialog = MakeDialog();
  PaletteButton(dialog.get(), QStringLiteral("⿲"))->click();
  EXPECT_EQ(Edits(dialog.get()).size(), 3);
}

TEST_F(CharacterComposerDialogTest, SelectedBoxBecomesANestedLayout) {
  auto dialog = MakeDialog();
  auto *editor = dialog->findChild<LayoutEditor *>();
  Type(Edits(dialog.get())[0], QStringLiteral("言"));
  editor->Select({1});
  PaletteButton(dialog.get(), QStringLiteral("⿱"))->click();
  // Two top-level boxes became one box plus a layout of two.
  EXPECT_EQ(Edits(dialog.get()).size(), 3);
  EXPECT_EQ(editor->op(), "⿰");
  ASSERT_EQ(editor->parts().size(), 2);
  EXPECT_EQ(editor->parts()[1].kind, composer_ids::ComposerSlot::Kind::kNested);
  EXPECT_EQ(editor->parts()[1].op, "⿱");
}

TEST_F(CharacterComposerDialogTest, RemovingAFilledNestedLayoutIsRefused) {
  auto dialog = MakeDialog();
  auto *editor = dialog->findChild<LayoutEditor *>();
  editor->Select({1});
  PaletteButton(dialog.get(), QStringLiteral("⿱"))->click();
  Type(Edits(dialog.get())[1], QStringLiteral("日"));
  Type(Edits(dialog.get())[2], QStringLiteral("月"));
  EXPECT_FALSE(editor->Flatten({1}));
  EXPECT_EQ(editor->parts()[1].kind, composer_ids::ComposerSlot::Kind::kNested);
}

TEST_F(CharacterComposerDialogTest, BreakApartLoadsTheDecomposition) {
  auto dialog = MakeDialog();
  auto *break_apart = dialog->findChild<QLineEdit *>(QStringLiteral("break_apart_edit"));
  ASSERT_NE(break_apart, nullptr);
  break_apart->setText(QStringLiteral("謀"));
  Button(dialog.get(), "Break apart")->click();
  auto *editor = dialog->findChild<LayoutEditor *>();
  EXPECT_EQ(editor->op(), "⿰");
  EXPECT_EQ(editor->parts()[0].input, "言");
  EXPECT_EQ(editor->parts()[1].input, "某");
  EXPECT_TRUE(Button(dialog.get(), "Insert")->isEnabled());
}

TEST_F(CharacterComposerDialogTest, FindContainingListsOnlyCharactersWithEveryComponent) {
  auto dialog = MakeDialog();
  auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("containing_edit"));
  auto *list = dialog->findChild<QListWidget *>();
  ASSERT_NE(edit, nullptr);
  ASSERT_NE(list, nullptr);
  edit->setText(QStringLiteral("言木"));  // 木 is inside 某, inside 謀
  Button(dialog.get(), "Find")->click();
  ASSERT_EQ(list->count(), 1);
  EXPECT_EQ(list->item(0)->text(), QStringLiteral("謀"));

  edit->setText(QStringLiteral("木"));
  Button(dialog.get(), "Find")->click();
  EXPECT_EQ(list->count(), 3);

  // Picking a result is browse-only: it shows that character in the specimen
  // but leaves the composition in the editor alone.
  auto *editor = dialog->findChild<LayoutEditor *>();
  auto *back = dialog->findChild<QPushButton *>(QStringLiteral("returnLink"));
  auto *glyph = dialog->findChild<QLabel *>(QStringLiteral("specimenGlyph"));
  ASSERT_NE(back, nullptr);
  ASSERT_NE(glyph, nullptr);
  const std::string op_before = editor->op();
  EXPECT_FALSE(back->isEnabled());
  emit list->itemClicked(list->item(0));
  EXPECT_EQ(editor->op(), op_before);
  EXPECT_TRUE(back->isEnabled());
  EXPECT_EQ(glyph->text(), list->item(0)->text());
  back->click();
  EXPECT_FALSE(back->isEnabled());

  edit->setText(QStringLiteral("目言"));
  Button(dialog.get(), "Find")->click();
  EXPECT_EQ(list->count(), 0);
}

TEST_F(CharacterComposerDialogTest, FindContainingAcceptsAStrokeFilter) {
  auto dialog = MakeDialogWithStrokes();
  auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("containing_edit"));
  auto *list = dialog->findChild<QListWidget *>();
  edit->setText(QStringLiteral("木>9"));
  Button(dialog.get(), "Find")->click();
  EXPECT_EQ(Characters(list), QStringList({QStringLiteral("謀")}));
  edit->setText(QStringLiteral("木9"));
  Button(dialog.get(), "Find")->click();
  EXPECT_EQ(Characters(list).size(), 2);
  edit->setText(QStringLiteral("木20"));
  Button(dialog.get(), "Find")->click();
  EXPECT_EQ(list->count(), 0);
}

TEST_F(CharacterComposerDialogTest, StrokeFieldNarrowsTheSearch) {
  auto dialog = MakeDialogWithStrokes();
  auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("containing_edit"));
  auto *list = dialog->findChild<QListWidget *>();
  auto *strokes = dialog->findChild<QLineEdit *>(QStringLiteral("stroke_filter"));
  ASSERT_NE(strokes, nullptr);
  edit->setText(QStringLiteral("木"));
  const auto set_strokes = [strokes](const QString &text) {
    strokes->setText(text);
    emit strokes->returnPressed();  // searches at once (typing waits a moment)
  };
  set_strokes(QStringLiteral(">9"));  // a minimum
  EXPECT_EQ(Characters(list), QStringList({QStringLiteral("謀")}));
  set_strokes(QStringLiteral("9"));  // exactly
  EXPECT_EQ(Characters(list),
            QStringList({QStringLiteral("相"), QStringLiteral("某")}));
  set_strokes(QStringLiteral("<12"));  // a maximum
  EXPECT_EQ(Characters(list).size(), 2);
  // A reversed range is read the right way round: 12-9 is 9 to 12.
  set_strokes(QStringLiteral("12-9"));
  EXPECT_EQ(Characters(list).size(), 2);
  // A count typed in the search field must hold as well.
  edit->setText(QStringLiteral("木>9"));
  Button(dialog.get(), "Find")->click();
  EXPECT_TRUE(Characters(list).isEmpty());
  // Field emptied: no stroke filter left.
  edit->setText(QStringLiteral("木"));
  set_strokes(QString());
  EXPECT_EQ(Characters(list).size(), 3);
}

TEST_F(CharacterComposerDialogTest, EnterInTheStrokeFieldSearchesInsteadOfInserting) {
  auto dialog = MakeDialogWithStrokes();
  auto edits = Edits(dialog.get());
  Type(edits[0], QStringLiteral("言"));
  Type(edits[1], QStringLiteral("某"));
  ASSERT_TRUE(Button(dialog.get(), "Insert")->isEnabled());
  auto *strokes = dialog->findChild<QLineEdit *>(QStringLiteral("stroke_filter"));
  auto *search = dialog->findChild<QLineEdit *>(QStringLiteral("containing_edit"));
  auto *list = dialog->findChild<QListWidget *>();
  ASSERT_NE(strokes, nullptr);
  search->setText(QStringLiteral("木"));
  strokes->setFocus();
  QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
  QCoreApplication::sendEvent(strokes, &enter);
  EXPECT_TRUE(dialog->result().empty()) << "Enter must not insert";
  EXPECT_EQ(Characters(list).size(), 3) << "Enter runs the search";
}

TEST_F(CharacterComposerDialogTest, ResultsAreSortedByStrokesThenLeadingStroke) {
  auto dialog = MakeDialogWithStrokes();
  auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("containing_edit"));
  auto *list = dialog->findChild<QListWidget *>();
  edit->setText(QStringLiteral("木"));
  Button(dialog.get(), "Find")->click();
  // 相 (一) before 某 (丨) in the 9-stroke group, then 16 strokes.
  ASSERT_EQ(list->count(), 5);
  EXPECT_EQ(list->item(0)->text(), QStringLiteral("9"));
  EXPECT_EQ(list->item(1)->text(), QStringLiteral("相"));
  EXPECT_EQ(list->item(2)->text(), QStringLiteral("某"));
  EXPECT_EQ(list->item(3)->text(), QStringLiteral("16"));
  EXPECT_EQ(list->item(4)->text(), QStringLiteral("謀"));
  // A heading is not a character: picking it leaves the layout alone.
  auto *editor = dialog->findChild<LayoutEditor *>();
  const std::string before = editor->op();
  emit list->itemClicked(list->item(3));
  EXPECT_EQ(editor->op(), before);
  EXPECT_TRUE(editor->parts().empty() || editor->parts()[0].input.empty());
}

TEST_F(CharacterComposerDialogTest, ComponentsTabTogglesComponentsInTheSearch) {
  auto dialog = MakeDialogWithStrokes();
  auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("containing_edit"));
  auto *list = dialog->findChild<QListWidget *>();
  auto *popup = dialog->findChild<ComponentsPanel *>();
  ASSERT_NE(popup, nullptr);
  EXPECT_FALSE(popup->isVisible());
  Button(dialog.get(), "Components")->click();
  EXPECT_TRUE(popup->isVisible());
  // The results stay in view beside the components.
  EXPECT_TRUE(list->isVisible());

  popup->catalogue()->Activate(QStringLiteral("木"));
  EXPECT_EQ(edit->text(), QStringLiteral("木"));
  EXPECT_EQ(Characters(list).size(), 3);
  EXPECT_TRUE(popup->catalogue()->IsSelected(QStringLiteral("木")));

  popup->catalogue()->Activate(QStringLiteral("目"));
  EXPECT_EQ(edit->text(), QStringLiteral("木 目"));
  EXPECT_EQ(Characters(list), QStringList({QStringLiteral("相")}));
  // Nothing holds 木, 目 and 言 together, so 言 is greyed out.
  EXPECT_TRUE(popup->catalogue()->IsDimmed(QStringLiteral("言")));
  EXPECT_FALSE(popup->catalogue()->IsDimmed(QStringLiteral("目")));

  popup->catalogue()->Activate(QStringLiteral("木"));  // off again
  EXPECT_EQ(edit->text(), QStringLiteral("目"));
  EXPECT_FALSE(popup->catalogue()->IsSelected(QStringLiteral("木")));

  // Picking a result shows it on the Character tab.
  ASSERT_EQ(Characters(list).size(), 1);
  for (int i = 0; i < list->count(); ++i) {
    if (list->item(i)->flags() & Qt::ItemIsEnabled) emit list->itemClicked(list->item(i));
  }
  EXPECT_FALSE(popup->isVisible());
  EXPECT_EQ(dialog->findChild<QLabel *>(QStringLiteral("activeState"))->text(),
            QStringLiteral("SEARCH RESULT"));

  Button(dialog.get(), "Components")->click();
  EXPECT_TRUE(popup->isVisible());
  edit->clear();
  Button(dialog.get(), "Find")->click();
  EXPECT_EQ(list->count(), 0);

  Button(dialog.get(), "Character")->click();
  EXPECT_FALSE(popup->isVisible());
}

TEST_F(CharacterComposerDialogTest, ComponentsPanelCanHideRadicalVariants) {
  auto dialog = MakeDialog();
  auto *popup = dialog->findChild<ComponentsPanel *>();
  ASSERT_NE(popup, nullptr);
  EXPECT_TRUE(popup->catalogue()->Contains(QStringLiteral("氵")));
  for (QAction *action : popup->findChildren<QAction *>()) {
    if (action->text() == QStringLiteral("Radical variants")) action->setChecked(false);
  }
  QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  EXPECT_FALSE(popup->catalogue()->Contains(QStringLiteral("氵")));
  EXPECT_TRUE(popup->catalogue()->Contains(QStringLiteral("水")));
}

TEST_F(CharacterComposerDialogTest, ComponentsPanelShowsDifficultComponentsOnRequest) {
  auto dialog = MakeDialog();
  auto *popup = dialog->findChild<ComponentsPanel *>();
  ASSERT_NE(popup, nullptr);
  const QString hard = QStringLiteral("丅");  // from zi.tools' table, not a common one
  EXPECT_FALSE(popup->catalogue()->Contains(hard));
  // Kangxi radicals moved out of zi.tools' table are shown without the option.
  for (const QString &radical : {QStringLiteral("尢"), QStringLiteral("屮"), QStringLiteral("巛"),
                                 QStringLiteral("彐"), QStringLiteral("爻"), QStringLiteral("爿"),
                                 QStringLiteral("禸"), QStringLiteral("癶"), QStringLiteral("豸"),
                                 QStringLiteral("鬯")}) {
    EXPECT_TRUE(popup->catalogue()->Contains(radical)) << radical.toStdString();
  }
  for (QAction *action : popup->findChildren<QAction *>()) {
    if (action->text() == QStringLiteral("Difficult components")) action->setChecked(true);
  }
  EXPECT_TRUE(popup->catalogue()->Contains(hard));
  EXPECT_TRUE(popup->catalogue()->Contains(QStringLiteral("木")));
}

TEST_F(CharacterComposerDialogTest, ComponentsPanelFiltersByFirstStroke) {
  auto dialog = MakeDialog();
  auto *popup = dialog->findChild<ComponentsPanel *>();
  ASSERT_NE(popup, nullptr);
  for (QAction *action : popup->findChildren<QAction *>()) {
    if (action->text() == QStringLiteral("Difficult components")) action->setChecked(true);
  }
  // 丅 starts with a horizontal stroke and ⺊ with a vertical one (zi.tools).
  EXPECT_TRUE(popup->catalogue()->Contains(QStringLiteral("丅")));
  EXPECT_TRUE(popup->catalogue()->Contains(QStringLiteral("⺊")));
  for (QToolButton *b : popup->findChildren<QToolButton *>(QStringLiteral("firstStrokeTile"))) {
    if (b->text() == QStringLiteral("丨")) b->setChecked(true);
  }
  EXPECT_FALSE(popup->catalogue()->Contains(QStringLiteral("丅")));
  EXPECT_TRUE(popup->catalogue()->Contains(QStringLiteral("⺊")));
}

TEST_F(CharacterComposerDialogTest, InfoButtonsOpenTheirExplanations) {
  auto dialog = MakeDialog();
  auto *popover = dialog->findChild<ComposerInfoPopover *>();
  ASSERT_NE(popover, nullptr);
  EXPECT_FALSE(popover->isVisible());
  QStringList titles;
  for (ComposerInfoButton *button : dialog->findChildren<ComposerInfoButton *>()) {
    button->click();
    EXPECT_TRUE(popover->isVisible());
    titles << popover->title();
    popover->hide();
  }
  titles.sort();
  EXPECT_EQ(titles, QStringList({QStringLiteral("Decompose a character"),
                                 QStringLiteral("Find by components"),
                                 QStringLiteral("IDS box")}));
}

TEST_F(CharacterComposerDialogTest, StructureButtonsShowASampleCharacter) {
  auto dialog = MakeDialog();
  ASSERT_NE(PaletteButton(dialog.get(), QStringLiteral("⿰")), nullptr);
  EXPECT_EQ(PaletteButton(dialog.get(), QStringLiteral("⿰"))->text(), QStringLiteral("明"));
  EXPECT_EQ(PaletteButton(dialog.get(), QStringLiteral("⿺"))->text(), QStringLiteral("道"));
}

TEST_F(CharacterComposerDialogTest, StrokeFilterWithoutStrokeDataSaysSo) {
  auto dialog = MakeDialog();  // the fixture directory has no stroke_counts.tsv
  auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("containing_edit"));
  edit->setText(QStringLiteral("木9"));
  Button(dialog.get(), "Find")->click();
  EXPECT_EQ(dialog->findChild<QListWidget *>()->count(), 0);
}

TEST_F(CharacterComposerDialogTest, WorksWithoutDataFiles) {
  CharacterComposerDialog dialog(nullptr, QStringLiteral("/nowhere"));
  dialog.show();
  auto edits = Edits(&dialog);
  Type(edits[0], QStringLiteral("言"));
  Type(edits[1], QStringLiteral("某"));
  // No data files: nothing is encoded, so Insert offers the SVG drawing.
  EXPECT_TRUE(Button(&dialog, "Insert")->isEnabled());
}

TEST_F(CharacterComposerDialogTest, IdsEditAcceptsAbbreviationsAndFillsTheBoxes) {
  auto dialog = MakeDialog();
  auto *ids = dialog->findChild<QLineEdit *>(QStringLiteral("ids_edit"));
  ASSERT_NE(ids, nullptr);
  ids->setFocus();
  ids->setText(QStringLiteral("LR言某"));
  emit ids->textEdited(ids->text());
  EXPECT_EQ(ids->text(), QStringLiteral("⿰言某"));
  auto *editor = dialog->findChild<LayoutEditor *>();
  EXPECT_EQ(editor->op(), "⿰");
  EXPECT_EQ(editor->parts()[0].input, "言");
  EXPECT_EQ(editor->parts()[1].input, "某");
  EXPECT_TRUE(Button(dialog.get(), "Insert")->isEnabled());
}

TEST_F(CharacterComposerDialogTest, RadicalFormsAppearInsideTheBoxAndCanBePicked) {
  auto dialog = MakeDialog();
  auto edits = Edits(dialog.get());
  // Fixture: 言 on the left of ⿰ becomes 訁; family is 言 / 訁.
  Type(edits[0], QStringLiteral("言"));
  EXPECT_EQ(edits[0]->text(), QStringLiteral("訁"));

  std::vector<QToolButton *> form_buttons;
  for (QToolButton *b : dialog->findChildren<QToolButton *>()) {
    if (b->objectName() == QStringLiteral("radical_form")) form_buttons.push_back(b);
  }
  ASSERT_EQ(form_buttons.size(), 2u);
  QToolButton *base = nullptr;
  for (QToolButton *b : form_buttons) {
    if (b->text() == QStringLiteral("言")) base = b;
  }
  ASSERT_NE(base, nullptr);
  base->click();
  EXPECT_EQ(Edits(dialog.get())[0]->text(), QStringLiteral("言"));
  EXPECT_EQ(dialog->findChild<LayoutEditor *>()->parts()[0].input, "言");
}


// U+2FFFD is unassigned, so no font has a glyph for it.
const QString kUndrawable = QString::fromUcs4(U"\U0002FFFD", 1);

TEST_F(CharacterComposerDialogTest, GlyphCoverageTellsMissingGlyphsApart) {
  GlyphCoverage coverage(QApplication::font());
  if (!coverage.usable()) GTEST_SKIP() << "no installed font draws 木";
  EXPECT_TRUE(coverage.Drawable(QStringLiteral("木")));
  EXPECT_TRUE(coverage.Drawable(QStringLiteral("木︀")))
      << "a variation selector has no glyph of its own";
  EXPECT_FALSE(coverage.Drawable(kUndrawable));
  EXPECT_FALSE(coverage.Drawable(kUndrawable)) << "cached answer";
  EXPECT_FALSE(GlyphCoverage::QtDraws(QApplication::font(), kUndrawable));
}

TEST_F(CharacterComposerDialogTest, ResultsKeepUndrawableWithMissingFont) {
  if (!GlyphCoverage(QApplication::font()).usable()) {
    GTEST_SKIP() << "no installed font draws 木";
  }
  auto table = composer_ids::IdsTable::FromTsv(
      "⿱廿木\t某\n⿰木目\t相\n⿰木龠\t" + kUndrawable.toStdString() + "\n", "");
  ASSERT_TRUE(table.ok());
  auto dialog = std::make_unique<CharacterComposerDialog>(
      std::make_unique<composer_ids::IdsTable>(*std::move(table)), QString());
  dialog->show();
  auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("containing_edit"));
  auto *list = dialog->findChild<QListWidget *>();
  auto *status = dialog->findChild<QLabel *>(QStringLiteral("resultsStatus"));
  ASSERT_NE(status, nullptr);
  edit->setText(QStringLiteral("木"));
  Button(dialog.get(), "Find")->click();
  QStringList found = Characters(list);
  found.sort();
  QStringList expected = {QStringLiteral("某"), QStringLiteral("相"),
                          kUndrawable};
  expected.sort();
  EXPECT_EQ(found, expected);
  EXPECT_TRUE(status->text().startsWith(QStringLiteral("3 characters found")))
      << status->text().toStdString();
  EXPECT_TRUE(status->text().contains(
      QStringLiteral("1 has no installed font (amber).")))
      << status->text().toStdString();
  QListWidgetItem *undrawable_item = nullptr;
  for (int i = 0; i < list->count(); ++i) {
    if (list->item(i)->text() == kUndrawable) {
      undrawable_item = list->item(i);
      break;
    }
  }
  ASSERT_NE(undrawable_item, nullptr);
  EXPECT_EQ(undrawable_item->data(Qt::UserRole + 2).toString(),
            QStringLiteral("missingFont"));

  // Only the undrawable character contains 龠; it is still listed (amber).
  edit->setText(QStringLiteral("龠"));
  Button(dialog.get(), "Find")->click();
  EXPECT_EQ(Characters(list), QStringList({kUndrawable}));
  EXPECT_TRUE(status->text().contains(QStringLiteral("1 characters found")))
      << status->text().toStdString();
  EXPECT_TRUE(status->text().contains(
      QStringLiteral("1 has no installed font (amber).")))
      << status->text().toStdString();
}

// The colour painted a few pixels inside |item|'s tile.
QColor TileColor(QListWidget *list, QListWidgetItem *item) {
  list->scrollToItem(item);
  const QImage image = list->viewport()->grab().toImage();
  const QRect rect = list->visualItemRect(item);
  return image.pixelColor(
      static_cast<int>((rect.left() + 4) * image.devicePixelRatio()),
      static_cast<int>((rect.top() + 4) * image.devicePixelRatio()));
}

bool IsMissingFontPlate(const QColor &c) {
  for (const bool dark : {false, true}) {
    uint8_t r = 0, g = 0, b = 0;
    specimen_kind::PlateRgb(specimen_kind::Kind::kMissingFont, dark, &r, &g, &b);
    if (std::abs(c.red() - r) <= 2 && std::abs(c.green() - g) <= 2 &&
        std::abs(c.blue() - b) <= 2) {
      return true;
    }
  }
  return false;
}

TEST_F(CharacterComposerDialogTest, UndrawableResultsShowAnAmberTileNotAGap) {
  if (!GlyphCoverage(QApplication::font()).usable()) {
    GTEST_SKIP() << "no installed font draws 木";
  }
  auto table = composer_ids::IdsTable::FromTsv(
      "⿰木目\t相\n⿰木龠\t" + kUndrawable.toStdString() + "\n", "");
  ASSERT_TRUE(table.ok());
  auto dialog = std::make_unique<CharacterComposerDialog>(
      std::make_unique<composer_ids::IdsTable>(*std::move(table)), QString());
  dialog->show();
  auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("containing_edit"));
  auto *list = dialog->findChild<QListWidget *>(QStringLiteral("resultsList"));
  ASSERT_NE(list, nullptr);
  edit->setText(QStringLiteral("木"));
  Button(dialog.get(), "Find")->click();
  QListWidgetItem *undrawable = nullptr;
  QListWidgetItem *drawable = nullptr;
  for (int i = 0; i < list->count(); ++i) {
    if (list->item(i)->text() == kUndrawable) undrawable = list->item(i);
    if (list->item(i)->text() == QStringLiteral("相")) drawable = list->item(i);
  }
  ASSERT_NE(undrawable, nullptr);
  ASSERT_NE(drawable, nullptr);
  // The stylesheet's ::item rule used to hide the plate, leaving a blank cell.
  const QColor plate = TileColor(list, undrawable);
  EXPECT_TRUE(IsMissingFontPlate(plate)) << plate.name().toStdString();
  const QColor plain = TileColor(list, drawable);
  EXPECT_FALSE(IsMissingFontPlate(plain)) << plain.name().toStdString();
  // Picking the tile still examines the character.
  EXPECT_EQ(undrawable->text(), kUndrawable);
}

TEST_F(CharacterComposerDialogTest, StrokeHeadingsAreNotCharacters) {
  auto dialog = MakeDialogWithStrokes();
  auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("containing_edit"));
  auto *list = dialog->findChild<QListWidget *>(QStringLiteral("resultsList"));
  edit->setText(QStringLiteral("木"));
  Button(dialog.get(), "Find")->click();
  int headings = 0;
  for (int i = 0; i < list->count(); ++i) {
    QListWidgetItem *item = list->item(i);
    if (!item->data(Qt::UserRole + 1).toBool()) continue;
    ++headings;
    EXPECT_FALSE(item->flags() & Qt::ItemIsEnabled);
    EXPECT_FALSE(IsMissingFontPlate(TileColor(list, item)));
  }
  EXPECT_GT(headings, 0);
}

// "Adjust layout…" (bottom row, next to Clear) and the dialog it opens were
// left out of the catalogs, so a French system showed them in English.
TEST_F(CharacterComposerDialogTest, AdjustLayoutIsTranslated) {
  struct Case {
    const char *language;
    const char *button;
    const char *title;
  };
  for (const Case &c :
       {Case{"fr", "Ajuster la disposition…", "Ajuster la disposition"},
        Case{"ja", "配置を調整…", "配置の調整"}}) {
    SCOPED_TRACE(c.language);
    ScopedComposerTranslator translator(QString::fromLatin1(c.language));
    ASSERT_TRUE(translator.loaded());
    auto dialog = MakeDialog();
    QStringList texts;
    for (QPushButton *b : dialog->findChildren<QPushButton *>()) {
      texts << b->text();
    }
    EXPECT_TRUE(texts.contains(QString::fromUtf8(c.button)))
        << texts.join(QStringLiteral(" | ")).toStdString();
    EXPECT_FALSE(texts.contains(QString::fromUtf8("Adjust layout…")));
    EXPECT_EQ(QCoreApplication::translate("mozc::gui::LayoutAdjustDialog",
                                          "Adjust layout"),
              QString::fromUtf8(c.title));
  }
}

TEST_F(CharacterComposerDialogTest, WindowCanBeMinimisedAndMaximised) {
  auto dialog = MakeDialog();
  const Qt::WindowFlags flags = dialog->windowFlags();
  // Without these, X11 window managers are told the window cannot be
  // minimised, and GNOME's minimise button does nothing.
  EXPECT_TRUE(flags & Qt::WindowMinimizeButtonHint);
  EXPECT_TRUE(flags & Qt::WindowMaximizeButtonHint);
  EXPECT_TRUE(flags & Qt::WindowCloseButtonHint);
  EXPECT_TRUE(flags & Qt::WindowStaysOnTopHint);
  EXPECT_EQ(dialog->windowType(), Qt::Window);
  dialog->showMinimized();
  EXPECT_TRUE(dialog->isMinimized());
  dialog->showNormal();
  EXPECT_FALSE(dialog->isMinimized());
}

TEST_F(CharacterComposerDialogTest, VariantsChipsIncludeUndrawable) {
  if (!GlyphCoverage(QApplication::font()).usable()) {
    GTEST_SKIP() << "no installed font draws 木";
  }
  auto table = composer_ids::IdsTable::FromTsv("⿱廿木\t某\n", "");
  ASSERT_TRUE(table.ok());
  // char cp strokes pinyin ja_on ja_kun rs definition variants
  auto info = composer_ids::CharInfoTable::FromTsv(
      "某\tU+67D0\t9\t\t\t\t\t\t" + (QStringLiteral("相 ") + kUndrawable).toStdString() + "\n" +
      "相\tU+76F8\t9\t\t\t\t\t\t\t\t\t\t\t\thk kn jo jn cn\n");
  ASSERT_TRUE(info.ok());
  auto dialog = std::make_unique<CharacterComposerDialog>(
      std::make_unique<composer_ids::IdsTable>(*std::move(table)), QString(),
      nullptr,
      std::make_unique<composer_ids::CharInfoTable>(*std::move(info)));
  dialog->show();
  auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("containing_edit"));
  auto *list = dialog->findChild<QListWidget *>();
  edit->setText(QStringLiteral("木"));
  Button(dialog.get(), "Find")->click();
  ASSERT_EQ(Characters(list), QStringList({QStringLiteral("某")}));
  emit list->itemClicked(list->item(0));
  QLabel *plain = nullptr;
  QLabel *missing = nullptr;
  for (QLabel *chip : dialog->findChildren<QLabel *>(QStringLiteral("variantChip"))) {
    if (chip->text() == QStringLiteral("相")) plain = chip;
    if (chip->text() == kUndrawable) missing = chip;
  }
  ASSERT_NE(plain, nullptr);
  ASSERT_NE(missing, nullptr);
  EXPECT_EQ(plain->property("specimenKind").toString(), QStringLiteral("plain"));
  // Fixed order, one letter per region; nothing for a character with no record.
  EXPECT_EQ(plain->property("listLetters").toString(), QStringLiteral("CJKH"));
  EXPECT_EQ(missing->property("listLetters").toString(), QString());
  EXPECT_EQ(missing->property("specimenKind").toString(),
            QStringLiteral("missingFont"));
}


TEST_F(CharacterComposerDialogTest, ComponentsPanelLeavesOutComponentsNoFontDraws) {
  GlyphCoverage coverage(QApplication::font());
  if (!coverage.usable()) GTEST_SKIP() << "no installed font draws 木";
  auto dialog = MakeDialog();
  auto *panel = dialog->findChild<ComponentsPanel *>();
  ASSERT_NE(panel, nullptr);
  // The difficult components include rare ones; none may be a box.
  panel->SetFilters(/*difficult=*/true, /*first_stroke_mask=*/0);
  const std::vector<std::string> shown = panel->ShownComponents();
  ASSERT_FALSE(shown.empty());
  for (const std::string &ch : shown) {
    const QString text = QString::fromStdString(ch);
    EXPECT_TRUE(coverage.Drawable(text)) << ch;
    EXPECT_TRUE(panel->catalogue()->Contains(text)) << ch;
  }
}

TEST_F(CharacterComposerDialogTest, ComponentsPanelShowsBothMoundRadicals) {
  GlyphCoverage coverage(QApplication::font());
  if (!coverage.Drawable(QStringLiteral("⻖")) ||
      !coverage.Drawable(QStringLiteral("⻏"))) {
    GTEST_SKIP() << "no installed font draws ⻖ and ⻏";
  }
  auto dialog = MakeDialog();
  auto *panel = dialog->findChild<ComponentsPanel *>();
  ASSERT_NE(panel, nullptr);
  // こざとへん (阜, left) and おおざと (邑, right) instead of one 阝.
  EXPECT_TRUE(panel->catalogue()->Contains(QStringLiteral("⻖")));
  EXPECT_TRUE(panel->catalogue()->Contains(QStringLiteral("⻏")));
  EXPECT_FALSE(panel->catalogue()->Contains(QStringLiteral("阝")));
}

TEST_F(CharacterComposerDialogTest, SpecimenShowsPlainUnicodeWhenDrawable) {
  if (!GlyphCoverage(QApplication::font()).usable()) {
    GTEST_SKIP() << "no installed font draws 木";
  }
  auto dialog = MakeDialog();
  auto edits = Edits(dialog.get());
  Type(edits[0], QStringLiteral("言"));
  Type(edits[1], QStringLiteral("某"));
  auto *specimen = dialog->findChild<QLabel *>(QStringLiteral("specimenGlyph"));
  auto *heading = dialog->findChild<QLabel *>(QStringLiteral("statusHeading"));
  ASSERT_NE(specimen, nullptr);
  ASSERT_NE(heading, nullptr);
  EXPECT_EQ(specimen->property("specimenKind").toString(), QStringLiteral("plain"));
  EXPECT_EQ(specimen->text(), QStringLiteral("謀"));
  EXPECT_TRUE(heading->text().startsWith(QStringLiteral("U+")));
  EXPECT_TRUE(Button(dialog.get(), "Insert")->isEnabled());
}

TEST_F(CharacterComposerDialogTest, SpecimenMarksSvgOnlyCompositions) {
  auto dialog = MakeDialog();
  auto edits = Edits(dialog.get());
  Type(edits[0], QStringLiteral("牙"));
  Type(edits[1], QStringLiteral("齒"));
  auto *specimen = dialog->findChild<QLabel *>(QStringLiteral("specimenGlyph"));
  auto *heading = dialog->findChild<QLabel *>(QStringLiteral("statusHeading"));
  ASSERT_NE(specimen, nullptr);
  ASSERT_NE(heading, nullptr);
  EXPECT_EQ(specimen->property("specimenKind").toString(), QStringLiteral("svg"));
  EXPECT_TRUE(specimen->text().isEmpty());
  EXPECT_EQ(heading->text(), QStringLiteral("Not encoded in Unicode"));
  EXPECT_TRUE(Button(dialog.get(), "Insert")->isEnabled());
}

TEST_F(CharacterComposerDialogTest, SpecimenWarnsWhenUnicodeLacksAFont) {
  if (!GlyphCoverage(QApplication::font()).usable()) {
    GTEST_SKIP() << "no installed font draws 木";
  }
  auto table = composer_ids::IdsTable::FromTsv(
      "⿰木龠\t" + kUndrawable.toStdString() + "\n", "");
  ASSERT_TRUE(table.ok());
  auto dialog = std::make_unique<CharacterComposerDialog>(
      std::make_unique<composer_ids::IdsTable>(*std::move(table)), QString());
  dialog->show();
  auto edits = Edits(dialog.get());
  Type(edits[0], QStringLiteral("木"));
  Type(edits[1], QStringLiteral("龠"));
  auto *specimen = dialog->findChild<QLabel *>(QStringLiteral("specimenGlyph"));
  auto *heading = dialog->findChild<QLabel *>(QStringLiteral("statusHeading"));
  auto *detail = dialog->findChild<QLabel *>(QStringLiteral("statusDetail"));
  ASSERT_NE(specimen, nullptr);
  ASSERT_NE(heading, nullptr);
  ASSERT_NE(detail, nullptr);
  EXPECT_EQ(specimen->property("specimenKind").toString(),
            QStringLiteral("missingFont"));
  EXPECT_TRUE(heading->text().startsWith(QStringLiteral("U+")));
  EXPECT_TRUE(detail->text().contains(QStringLiteral("Suggested fonts")))
      << detail->text().toStdString();
  EXPECT_TRUE(detail->text().contains(
      QStringLiteral("https://marinamoji.crcao.fr/guide#section_fonts")))
      << detail->text().toStdString();
  EXPECT_TRUE(Button(dialog.get(), "Insert")->isEnabled());
}

}  // namespace
}  // namespace gui
}  // namespace mozc
