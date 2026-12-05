// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: Apache-2.0
//
// Fcitx5 Symbols Palette — adapted from unix/ibus/mozc_toolbar.cc.

#include "unix/fcitx5/mozc_symbols_palette.h"

#include <fcitx-utils/log.h>
#include <fcitx-utils/trackableobject.h>
#include <fcitx/inputcontext.h>

#include <fstream>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "base/file_util.h"
#include "composer/kaeriten_table_util.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "unix/fcitx5/mozc_engine.h"
#include "unix/fcitx5/mozc_state.h"
#include "unix/ibus/marina_localized_string.h"
#include "unix/ibus/path_util.h"

#ifdef MOZC_HAVE_GTK_TOOLBAR
#include <gdk/gdk.h>
#include <gtk/gtk.h>
#if defined(GDK_WINDOWING_WAYLAND)
#include <gdk/gdkwayland.h>
#endif
#endif

namespace fcitx {

#ifdef MOZC_HAVE_GTK_TOOLBAR
namespace {

using mozc::ibus::MarinaLocalizedString;

MozcEngine* g_engine = nullptr;
// Null once the window it belongs to has been destroyed.
TrackableObjectReference<InputContext> g_ic;
bool g_dark = false;

GtkWidget* g_symbols_window = nullptr;
GtkWidget* g_symbols_notebook = nullptr;
GtkWidget* g_symbols_pin_check = nullptr;
GtkCssProvider* g_symbols_css_provider = nullptr;
bool g_symbols_palette_visible = false;
bool g_symbols_drag_active = false;
int g_symbols_drag_offset_x = 0;
int g_symbols_drag_offset_y = 0;

constexpr int kSymbolsTabOdoriji = 0;
constexpr int kSymbolsTabUser = 3;
constexpr int kSymbolsGridColumns = 9;
constexpr int kSymbolsCellSize = 46;
constexpr int kSymbolsCellGap = 7;
constexpr int kSymbolsPaletteDefaultWidth = 560;
constexpr int kSymbolsPaletteDefaultHeight = 260;

gchar* GetToolbarConfigPath() {
  gchar* config_dir =
      g_build_filename(g_get_user_config_dir(), "ibus", "marinamoji", nullptr);
  gchar* path = g_build_filename(config_dir, "toolbar.conf", nullptr);
  g_free(config_dir);
  return path;
}

void SaveSymbolsPalettePref(const char* key, int value) {
  gchar* path = GetToolbarConfigPath();
  GKeyFile* keyfile = g_key_file_new();
  GError* error = nullptr;
  g_key_file_load_from_file(keyfile, path, G_KEY_FILE_NONE, &error);
  if (error) g_error_free(error);
  g_key_file_set_integer(keyfile, "ui", key, value);
  gchar* dir = g_path_get_dirname(path);
  if (g_mkdir_with_parents(dir, 0755) == 0) {
    error = nullptr;
    if (!g_key_file_save_to_file(keyfile, path, &error) && error) {
      g_error_free(error);
    }
  }
  g_free(dir);
  g_free(path);
  g_key_file_free(keyfile);
}

int LoadSymbolsPalettePref(const char* key, int default_value) {
  gchar* path = GetToolbarConfigPath();
  GKeyFile* keyfile = g_key_file_new();
  GError* error = nullptr;
  gboolean loaded =
      g_key_file_load_from_file(keyfile, path, G_KEY_FILE_NONE, &error);
  g_free(path);
  if (!loaded) {
    if (error) g_error_free(error);
    g_key_file_free(keyfile);
    return default_value;
  }
  error = nullptr;
  int value = g_key_file_get_integer(keyfile, "ui", key, &error);
  if (error) {
    g_error_free(error);
    value = default_value;
  }
  g_key_file_free(keyfile);
  return value;
}

std::vector<std::string> BuildDefaultOdorijiSymbols() {
  return {"々", "ゝ", "ゞ", "ヽ", "ヾ", "〻", "〱", "〲", "〳", "〴", "〵"};
}

std::vector<std::string> BuildDefaultKaeritenSymbols() {
  mozc::config::Config config;
  const mozc::config::Config* config_ptr = nullptr;
  if (g_engine && g_engine->GetConfig(&config)) {
    config_ptr = &config;
  }
  mozc::config::Config effective;
  if (config_ptr != nullptr) {
    effective = *config_ptr;
  }
  std::vector<std::pair<std::string, std::string>> pairs;
  mozc::composer::LoadKaeritenShortcutEntries(effective, &pairs);
  std::vector<std::string> symbols;
  std::set<std::string> seen;
  for (const auto& entry : pairs) {
    if (!entry.second.empty() && seen.insert(entry.second).second) {
      symbols.push_back(entry.second);
    }
  }
  return symbols;
}

std::vector<std::string> BuildDefaultGeneralSymbols() {
  return {"〔", "〕", "［", "］", "【", "】", "〈", "〉", "《", "》", "（", "）",
          "｛", "｝", "□", "■", "○", "△", "×", "※", "〓", "◆", "◇", "◎",
          "▲", "▽", "…", "—", "ヶ"};
}

std::string UserSymbolsFilePath() {
  return mozc::FileUtil::JoinPath(mozc::ibus::GetUserDataDirectory(),
                                  "user_symbols.txt");
}

std::vector<std::string> LoadUserSymbolsFromFile() {
  std::vector<std::string> result;
  std::ifstream ifs(UserSymbolsFilePath());
  if (!ifs) return result;
  std::string line;
  while (std::getline(ifs, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (!line.empty()) {
      result.push_back(line);
    }
  }
  return result;
}

struct SymbolButtonData {
  bool is_odoriji = false;
  int odoriji_index = 0;
  std::string text;
};

void FreeSymbolButtonData(gpointer data) {
  delete static_cast<SymbolButtonData*>(data);
}

void EnsureSymbolsPaletteCSS() {
  if (g_symbols_css_provider) {
    gtk_style_context_remove_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(g_symbols_css_provider));
    g_object_unref(g_symbols_css_provider);
    g_symbols_css_provider = nullptr;
  }
  g_symbols_css_provider = gtk_css_provider_new();
  const bool dark = g_dark;
  const char* css =
      dark ?
      "#marinamoji-symbols-palette,"
      "#marinamoji-symbols-palette:backdrop {"
      "  background-color: #18263B;"
      "  color: #F4F7FB;"
      "}"
      "#marinamoji-symbols-palette headerbar,"
      "#marinamoji-symbols-palette headerbar:backdrop {"
      "  background-color: #18263B;"
      "  color: #F4F7FB;"
      "  box-shadow: none;"
      "}"
      "#marinamoji-symbols-palette decoration,"
      "#marinamoji-symbols-palette decoration:backdrop {"
      "  background-color: #18263B;"
      "  box-shadow: none;"
      "}"
      "#marinamoji-symbols-palette notebook {"
      "  background-color: #18263B;"
      "  border: none;"
      "  padding: 0;"
      "}"
      "#marinamoji-symbols-palette notebook > header {"
      "  background-color: #18263B;"
      "  border: none;"
      "  box-shadow: none;"
      "  padding: 0 0 2px 0;"
      "}"
      "#marinamoji-symbols-palette notebook > header > tabs > tab {"
      "  background: transparent;"
      "  border: none;"
      "  box-shadow: none;"
      "  padding: 4px 10px 6px 10px;"
      "  margin: 0 4px;"
      "  min-width: 0;"
      "  min-height: 0;"
      "  color: #A9B9CE;"
      "  font-weight: normal;"
      "}"
      "#marinamoji-symbols-palette notebook > header > tabs > tab:hover {"
      "  color: #C5D7EE;"
      "  background: transparent;"
      "}"
      "#marinamoji-symbols-palette notebook > header > tabs > tab:checked {"
      "  color: #94B8E5;"
      "  font-weight: 600;"
      "  background: transparent;"
      "  box-shadow: inset 0 -2px 0 #94B8E5;"
      "}"
      "#marinamoji-symbols-palette .marina-symbols-hint {"
      "  color: #A9B9CE;"
      "  font-size: 11px;"
      "  font-weight: normal;"
      "  padding: 0 0 4px 2px;"
      "}"
      "#marinamoji-symbols-palette button.marina-symbol-cell {"
      "  background-color: #223550;"
      "  color: #F4F7FB;"
      "  border: 1px solid #4A607C;"
      "  border-radius: 4.5px;"
      "  box-shadow: none;"
      "  padding: 0;"
      "  min-width: 46px;"
      "  min-height: 46px;"
      "  font-size: 22px;"
      "}"
      "#marinamoji-symbols-palette button.marina-symbol-cell:hover {"
      "  background-color: #304B6C;"
      "  border-color: #94B8E5;"
      "}"
      "#marinamoji-symbols-palette button.marina-symbol-cell:active {"
      "  background-color: #1A2C44;"
      "}"
      "#marinamoji-symbols-palette checkbutton {"
      "  color: #A9B9CE;"
      "  font-size: 12px;"
      "}"
      "#marinamoji-symbols-palette checkbutton check {"
      "  background-color: #223550;"
      "  border: 1px solid #5A708C;"
      "  border-radius: 3px;"
      "  box-shadow: none;"
      "  color: #94B8E5;"
      "}"
      "#marinamoji-symbols-palette checkbutton check:checked {"
      "  background-color: #1A2C44;"
      "  border-color: #94B8E5;"
      "  color: #94B8E5;"
      "}"
      :
      "#marinamoji-symbols-palette,"
      "#marinamoji-symbols-palette:backdrop {"
      "  background-color: #FFFFFF;"
      "  color: #253D55;"
      "}"
      "#marinamoji-symbols-palette headerbar,"
      "#marinamoji-symbols-palette headerbar:backdrop {"
      "  background-color: #FFFFFF;"
      "  color: #173B61;"
      "  box-shadow: none;"
      "}"
      "#marinamoji-symbols-palette decoration,"
      "#marinamoji-symbols-palette decoration:backdrop {"
      "  background-color: #FFFFFF;"
      "  box-shadow: none;"
      "}"
      "#marinamoji-symbols-palette notebook {"
      "  background-color: #FFFFFF;"
      "  border: none;"
      "  padding: 0;"
      "}"
      "#marinamoji-symbols-palette notebook > header {"
      "  background-color: #FFFFFF;"
      "  border: none;"
      "  box-shadow: none;"
      "  padding: 0 0 2px 0;"
      "}"
      "#marinamoji-symbols-palette notebook > header > tabs > tab {"
      "  background: transparent;"
      "  border: none;"
      "  box-shadow: none;"
      "  outline: none;"
      "  padding: 4px 10px 6px 10px;"
      "  margin: 0 4px;"
      "  min-width: 0;"
      "  min-height: 0;"
      "  color: #61778E;"
      "  font-weight: normal;"
      "}"
      "#marinamoji-symbols-palette notebook > header > tabs > tab:hover {"
      "  color: #406B96;"
      "  background: transparent;"
      "}"
      "#marinamoji-symbols-palette notebook > header > tabs > tab:checked {"
      "  color: #173B61;"
      "  font-weight: 600;"
      "  background: transparent;"
      "  box-shadow: inset 0 -2px 0 #173B61;"
      "}"
      "#marinamoji-symbols-palette notebook > header > tabs > tab:focus {"
      "  outline: 1.5px solid #173B61;"
      "  outline-offset: 1px;"
      "}"
      "#marinamoji-symbols-palette .marina-symbols-hint {"
      "  color: #61778E;"
      "  font-size: 11px;"
      "  font-weight: normal;"
      "  padding: 0 0 2px 2px;"
      "}"
      "#marinamoji-symbols-palette button.marina-symbol-cell {"
      "  background-color: #FAFCFE;"
      "  color: #253D55;"
      "  border: 1px solid #CEDAE6;"
      "  border-radius: 4.5px;"
      "  box-shadow: none;"
      "  outline: none;"
      "  padding: 0;"
      "  min-width: 46px;"
      "  min-height: 46px;"
      "  font-size: 20px;"
      "}"
      "#marinamoji-symbols-palette button.marina-symbol-cell:hover {"
      "  background-color: #EAF2F9;"
      "  border-color: #406B96;"
      "}"
      "#marinamoji-symbols-palette button.marina-symbol-cell:active {"
      "  background-color: #DCE9F5;"
      "}"
      "#marinamoji-symbols-palette button.marina-symbol-cell:focus {"
      "  border-color: #173B61;"
      "  border-width: 1.5px;"
      "}"
      "#marinamoji-symbols-palette checkbutton {"
      "  color: #61778E;"
      "  font-size: 11px;"
      "}"
      "#marinamoji-symbols-palette checkbutton check {"
      "  min-width: 14px;"
      "  min-height: 14px;"
      "  background-color: #FAFCFE;"
      "  border: 1px solid #CEDAE6;"
      "  border-radius: 3px;"
      "  box-shadow: none;"
      "  color: #173B61;"
      "}"
      "#marinamoji-symbols-palette checkbutton check:checked {"
      "  background-color: #EAF2F9;"
      "  border-color: #173B61;"
      "  color: #173B61;"
      "}";
  gtk_css_provider_load_from_data(g_symbols_css_provider, css, -1, nullptr);
  gtk_style_context_add_provider_for_screen(
      gdk_screen_get_default(), GTK_STYLE_PROVIDER(g_symbols_css_provider),
      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
}

void OnSymbolsPaletteRealize(GtkWidget* w, gpointer /*data*/) {
  GdkWindow* gw = gtk_widget_get_window(w);
  if (!gw) return;
  // Same as the floating toolbar: unmanaged on X11/XWayland so clicking a
  // symbol does not bounce focus away from Kate/KWrite on KDE.
  gdk_window_set_override_redirect(gw, TRUE);
#if defined(GDK_WINDOWING_WAYLAND)
  if (GDK_IS_WAYLAND_DISPLAY(gdk_window_get_display(gw))) {
    gdk_wayland_window_set_application_id(gw, "io.marinamoji.toolbar");
  }
#endif
}

void ApplySymbolsPaletteWindowHints(GtkWidget* window) {
  gtk_window_set_wmclass(GTK_WINDOW(window), "marinamoji-toolbar",
                         "marinamoji-toolbar");
  gtk_window_set_skip_taskbar_hint(GTK_WINDOW(window), TRUE);
  gtk_window_set_skip_pager_hint(GTK_WINDOW(window), TRUE);
  gtk_window_set_type_hint(GTK_WINDOW(window), GDK_WINDOW_TYPE_HINT_UTILITY);
  gtk_window_set_keep_above(GTK_WINDOW(window), TRUE);
  gtk_window_set_accept_focus(GTK_WINDOW(window), FALSE);
  gtk_window_set_focus_on_map(GTK_WINDOW(window), FALSE);
  gtk_widget_set_can_focus(window, FALSE);
  gtk_window_set_decorated(GTK_WINDOW(window), TRUE);
  gtk_widget_set_name(window, "marinamoji-symbols-palette");
  EnsureSymbolsPaletteCSS();
  g_signal_connect(window, "realize", G_CALLBACK(OnSymbolsPaletteRealize),
                   nullptr);
}

void GetSymbolsWindowOrigin(int* x, int* y) {
  *x = 0;
  *y = 0;
  if (!g_symbols_window) return;
  GdkWindow* gw = gtk_widget_get_window(g_symbols_window);
  if (gw) {
    gdk_window_get_origin(gw, x, y);
    return;
  }
  gtk_window_get_position(GTK_WINDOW(g_symbols_window), x, y);
}

bool SymbolsEventTargetIsButton(GtkWidget* target) {
  if (!target) return false;
  if (GTK_IS_BUTTON(target)) return true;
  return gtk_widget_get_ancestor(target, GTK_TYPE_BUTTON) != nullptr;
}

gboolean OnSymbolsHeaderButtonPress(GtkWidget* /*widget*/, GdkEventButton* event,
                                    gpointer /*data*/) {
  if (!g_symbols_window || event->type != GDK_BUTTON_PRESS ||
      event->button != 1) {
    return FALSE;
  }
  GtkWidget* target =
      gtk_get_event_widget(reinterpret_cast<GdkEvent*>(event));
  if (SymbolsEventTargetIsButton(target)) return FALSE;

  int origin_x = 0;
  int origin_y = 0;
  GetSymbolsWindowOrigin(&origin_x, &origin_y);
  g_symbols_drag_offset_x = static_cast<int>(event->x_root) - origin_x;
  g_symbols_drag_offset_y = static_cast<int>(event->y_root) - origin_y;
  g_symbols_drag_active = true;
  gtk_grab_add(g_symbols_window);
  return TRUE;
}

gboolean OnSymbolsWindowButtonRelease(GtkWidget* /*widget*/,
                                      GdkEventButton* event,
                                      gpointer /*data*/) {
  if (event->button == 1 && g_symbols_drag_active) {
    g_symbols_drag_active = false;
    gtk_grab_remove(g_symbols_window);
    g_symbols_drag_offset_x = 0;
    g_symbols_drag_offset_y = 0;
    return TRUE;
  }
  return FALSE;
}

gboolean OnSymbolsWindowMotion(GtkWidget* /*widget*/, GdkEventMotion* event,
                               gpointer /*data*/) {
  if (!g_symbols_window || !g_symbols_drag_active) return FALSE;
  const gint new_x =
      static_cast<gint>(event->x_root) - g_symbols_drag_offset_x;
  const gint new_y =
      static_cast<gint>(event->y_root) - g_symbols_drag_offset_y;
  gtk_window_move(GTK_WINDOW(g_symbols_window), new_x, new_y);
  return TRUE;
}

struct PendingToolbarFlush {
  int attempts_left = 0;
  TrackableObjectReference<InputContext> target;
};

gboolean OnPendingToolbarFlush(gpointer data) {
  auto* pending = static_cast<PendingToolbarFlush*>(data);
  InputContext* target = pending->target.get();
  if (target == nullptr || g_engine == nullptr) {
    delete pending;
    return G_SOURCE_REMOVE;
  }
  if (g_engine->TryFlushPendingToolbarCommit(target)) {
    delete pending;
    return G_SOURCE_REMOVE;
  }
  if (--pending->attempts_left <= 0) {
    delete pending;
    return G_SOURCE_REMOVE;
  }
  return G_SOURCE_CONTINUE;
}

void OnSymbolButtonClicked(GtkButton* /*button*/, gpointer user_data) {
  SymbolButtonData* data = static_cast<SymbolButtonData*>(user_data);
  InputContext* ic = g_ic.get();
  if (!data || !g_engine || ic == nullptr) return;
  std::string to_insert;
  if (data->is_odoriji) {
    MozcState* state = g_engine->mozcState(ic);
    if (state == nullptr) return;
    mozc::commands::SessionCommand command;
    command.set_type(mozc::commands::SessionCommand::INSERT_ODORIJI_DEFAULT);
    command.set_id(data->odoriji_index);
    mozc::commands::Output output;
    // Update the session default on the server, but do not ParseResponse:
    // that would commit into an unfocused IC. Deliver via CommitToolbarText.
    if (!state->SendCommand(command, &output)) {
      return;
    }
    if (output.has_result()) {
      to_insert = output.result().value();
    }
  } else {
    to_insert = data->text;
  }
  if (!to_insert.empty()) {
    if (!g_engine->CommitToolbarText(ic, to_insert)) {
      // Queued until FocusIn; also retry briefly in case KDE is slow to
      // hand focus back after a palette click.
      auto* pending = new PendingToolbarFlush;
      pending->target = ic->watch();
      pending->attempts_left = 15;
      if (OnPendingToolbarFlush(pending) == G_SOURCE_CONTINUE) {
        g_timeout_add(200, OnPendingToolbarFlush, pending);
      }
    }
  }
  if (g_symbols_pin_check &&
      !gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(g_symbols_pin_check))) {
    gtk_widget_hide(g_symbols_window);
    g_symbols_palette_visible = false;
  }
}

GtkWidget* CreateSymbolsTabPage(const std::vector<std::string>& symbols,
                                const char* hint, bool is_odoriji) {
  GtkWidget* outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
  gtk_container_set_border_width(GTK_CONTAINER(outer), 4);
  if (hint && hint[0] != '\0') {
    GtkWidget* hint_label = gtk_label_new(hint);
    gtk_widget_set_name(hint_label, "marina-symbols-hint");
    gtk_style_context_add_class(gtk_widget_get_style_context(hint_label),
                                "marina-symbols-hint");
    gtk_label_set_line_wrap(GTK_LABEL(hint_label), FALSE);
    gtk_label_set_ellipsize(GTK_LABEL(hint_label), PANGO_ELLIPSIZE_END);
    gtk_label_set_xalign(GTK_LABEL(hint_label), 0.0f);
    gtk_label_set_yalign(GTK_LABEL(hint_label), 0.5f);
    gtk_widget_set_halign(hint_label, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(outer), hint_label, FALSE, FALSE, 0);
  }
  GtkWidget* scroll = gtk_scrolled_window_new(nullptr, nullptr);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER,
                                 GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll), 160);
  gtk_widget_set_vexpand(scroll, TRUE);
  GtkWidget* grid = gtk_grid_new();
  gtk_grid_set_row_spacing(GTK_GRID(grid), kSymbolsCellGap);
  gtk_grid_set_column_spacing(GTK_GRID(grid), kSymbolsCellGap);
  gtk_widget_set_halign(grid, GTK_ALIGN_START);
  gtk_widget_set_valign(grid, GTK_ALIGN_START);
  int col = 0;
  int row = 0;
  int odoriji_index = 0;
  for (const std::string& symbol : symbols) {
    if (symbol.empty()) continue;
    GtkWidget* btn = gtk_button_new_with_label(symbol.c_str());
    gtk_style_context_add_class(gtk_widget_get_style_context(btn),
                                "marina-symbol-cell");
    gtk_widget_set_size_request(btn, kSymbolsCellSize, kSymbolsCellSize);
    gtk_widget_set_focus_on_click(btn, FALSE);
    gtk_widget_set_can_focus(btn, FALSE);
    auto* data = new SymbolButtonData();
    data->is_odoriji = is_odoriji;
    data->odoriji_index = odoriji_index;
    data->text = symbol;
    g_object_set_data_full(G_OBJECT(btn), "symbol-button-data", data,
                           FreeSymbolButtonData);
    g_signal_connect(btn, "clicked", G_CALLBACK(OnSymbolButtonClicked), data);
    gtk_grid_attach(GTK_GRID(grid), btn, col, row, 1, 1);
    col++;
    if (col >= kSymbolsGridColumns) {
      col = 0;
      row++;
    }
    if (is_odoriji) {
      odoriji_index++;
    }
  }
  gtk_container_add(GTK_CONTAINER(scroll), grid);
  gtk_box_pack_start(GTK_BOX(outer), scroll, TRUE, TRUE, 0);
  return outer;
}

void OnSymbolsPinToggled(GtkToggleButton* /*button*/, gpointer /*data*/) {
  if (!g_symbols_pin_check) return;
  SaveSymbolsPalettePref(
      "symbols_palette_pinned",
      gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(g_symbols_pin_check)) ? 1
                                                                          : 0);
}

void OnSymbolsNotebookSwitch(GtkNotebook* /*notebook*/, GtkWidget* /*page*/,
                             guint page_num, gpointer /*data*/) {
  SaveSymbolsPalettePref("symbols_palette_last_tab",
                         static_cast<int>(page_num));
}

void OnSymbolsWindowDestroy(GtkWidget* /*widget*/, gpointer /*data*/) {
  if (g_symbols_drag_active && g_symbols_window) {
    gtk_grab_remove(g_symbols_window);
  }
  g_symbols_drag_active = false;
  g_symbols_window = nullptr;
  g_symbols_notebook = nullptr;
  g_symbols_pin_check = nullptr;
  g_symbols_palette_visible = false;
}

void RaiseSymbolsPaletteWithoutFocus() {
  if (!g_symbols_window) return;
  gtk_widget_show_all(g_symbols_window);
  GdkWindow* gw = gtk_widget_get_window(g_symbols_window);
  if (gw) gdk_window_raise(gw);
}

void RefreshUserSymbolsTab() {
  if (!g_symbols_notebook) return;
  GtkWidget* new_page = CreateSymbolsTabPage(
      LoadUserSymbolsFromFile(), MarinaLocalizedString("MM.UserSymbolsHint"),
      false);
  gtk_notebook_remove_page(GTK_NOTEBOOK(g_symbols_notebook), kSymbolsTabUser);
  gtk_notebook_insert_page(GTK_NOTEBOOK(g_symbols_notebook), new_page,
                           gtk_label_new(MarinaLocalizedString("MM.User")),
                           kSymbolsTabUser);
  gtk_widget_show_all(new_page);
}

void ShowSymbolsPaletteInternal() {
  if (g_symbols_window) {
    RefreshUserSymbolsTab();
    RaiseSymbolsPaletteWithoutFocus();
    g_symbols_palette_visible = true;
    return;
  }

  g_symbols_window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(g_symbols_window),
                       MarinaLocalizedString("MM.SymbolsPalette"));
  gtk_window_set_resizable(GTK_WINDOW(g_symbols_window), TRUE);
  gtk_window_set_default_size(GTK_WINDOW(g_symbols_window),
                              kSymbolsPaletteDefaultWidth,
                              kSymbolsPaletteDefaultHeight);
  gtk_widget_set_size_request(g_symbols_window, 420, 240);
  gtk_window_set_position(GTK_WINDOW(g_symbols_window), GTK_WIN_POS_CENTER);
  ApplySymbolsPaletteWindowHints(g_symbols_window);

  GtkWidget* header = gtk_header_bar_new();
  gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(header), TRUE);
  gtk_header_bar_set_title(GTK_HEADER_BAR(header),
                           MarinaLocalizedString("MM.SymbolsPalette"));
  gtk_widget_add_events(header, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK |
                                    GDK_BUTTON1_MOTION_MASK |
                                    GDK_POINTER_MOTION_MASK);
  g_signal_connect(header, "button-press-event",
                   G_CALLBACK(OnSymbolsHeaderButtonPress), nullptr);
  gtk_window_set_titlebar(GTK_WINDOW(g_symbols_window), header);

  gtk_widget_add_events(g_symbols_window,
                        GDK_BUTTON_RELEASE_MASK | GDK_BUTTON1_MOTION_MASK |
                            GDK_POINTER_MOTION_MASK);
  g_signal_connect(g_symbols_window, "button-release-event",
                   G_CALLBACK(OnSymbolsWindowButtonRelease), nullptr);
  g_signal_connect(g_symbols_window, "motion-notify-event",
                   G_CALLBACK(OnSymbolsWindowMotion), nullptr);

  GtkWidget* content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
  gtk_container_set_border_width(GTK_CONTAINER(content), 10);
  gtk_container_add(GTK_CONTAINER(g_symbols_window), content);

  g_symbols_notebook = gtk_notebook_new();
  gtk_notebook_set_show_border(GTK_NOTEBOOK(g_symbols_notebook), FALSE);
  gtk_box_pack_start(GTK_BOX(content), g_symbols_notebook, TRUE, TRUE, 0);

  GtkWidget* odoriji_page = CreateSymbolsTabPage(
      BuildDefaultOdorijiSymbols(), MarinaLocalizedString("MM.OdorijiHint"),
      true);
  gtk_notebook_append_page(GTK_NOTEBOOK(g_symbols_notebook), odoriji_page,
                           gtk_label_new(MarinaLocalizedString("MM.OdorijiTab")));

  GtkWidget* kaeriten_page = CreateSymbolsTabPage(
      BuildDefaultKaeritenSymbols(), MarinaLocalizedString("MM.KaeritenHint"),
      false);
  gtk_notebook_append_page(GTK_NOTEBOOK(g_symbols_notebook), kaeriten_page,
                           gtk_label_new(MarinaLocalizedString("MM.Kaeriten")));

  GtkWidget* symbols_page = CreateSymbolsTabPage(
      BuildDefaultGeneralSymbols(), MarinaLocalizedString("MM.SymbolsHint"),
      false);
  gtk_notebook_append_page(GTK_NOTEBOOK(g_symbols_notebook), symbols_page,
                           gtk_label_new(MarinaLocalizedString("MM.Symbols")));

  GtkWidget* user_page = CreateSymbolsTabPage(
      LoadUserSymbolsFromFile(), MarinaLocalizedString("MM.UserSymbolsHint"),
      false);
  gtk_notebook_append_page(GTK_NOTEBOOK(g_symbols_notebook), user_page,
                           gtk_label_new(MarinaLocalizedString("MM.User")));

  int last_tab =
      LoadSymbolsPalettePref("symbols_palette_last_tab", kSymbolsTabOdoriji);
  if (last_tab < 0 || last_tab >= 4) {
    last_tab = kSymbolsTabOdoriji;
  }
  gtk_notebook_set_current_page(GTK_NOTEBOOK(g_symbols_notebook), last_tab);

  g_symbols_pin_check = gtk_check_button_new_with_label(
      MarinaLocalizedString("MM.PinPalette"));
  gtk_widget_set_focus_on_click(g_symbols_pin_check, FALSE);
  gtk_widget_set_can_focus(g_symbols_pin_check, FALSE);
  gtk_toggle_button_set_active(
      GTK_TOGGLE_BUTTON(g_symbols_pin_check),
      LoadSymbolsPalettePref("symbols_palette_pinned", 0) != 0);
  g_signal_connect(g_symbols_pin_check, "toggled",
                   G_CALLBACK(OnSymbolsPinToggled), nullptr);
  gtk_box_pack_start(GTK_BOX(content), g_symbols_pin_check, FALSE, FALSE, 0);

  g_signal_connect(g_symbols_notebook, "switch-page",
                   G_CALLBACK(OnSymbolsNotebookSwitch), nullptr);
  g_signal_connect(g_symbols_window, "destroy",
                   G_CALLBACK(OnSymbolsWindowDestroy), nullptr);

  RaiseSymbolsPaletteWithoutFocus();
  g_symbols_palette_visible = true;
}

}  // namespace

void MozcSymbolsPaletteShow(MozcEngine* engine, InputContext* ic, bool dark) {
  g_engine = engine;
  MozcSymbolsPaletteSetInputContext(ic);
  g_dark = dark;
  ShowSymbolsPaletteInternal();
}

void MozcSymbolsPaletteSetInputContext(InputContext* ic) {
  if (ic != nullptr) {
    g_ic = ic->watch();
  } else {
    g_ic.unwatch();
  }
}

void MozcSymbolsPaletteHide(bool force) {
  if (!g_symbols_window) {
    g_symbols_palette_visible = false;
    return;
  }
  if (!force && g_symbols_pin_check &&
      gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(g_symbols_pin_check))) {
    return;
  }
  gtk_widget_hide(g_symbols_window);
  g_symbols_palette_visible = false;
}

bool MozcSymbolsPaletteVisible() { return g_symbols_palette_visible; }

#else

void MozcSymbolsPaletteShow(MozcEngine*, InputContext*, bool) {}
void MozcSymbolsPaletteSetInputContext(InputContext*) {}
void MozcSymbolsPaletteHide(bool) {}
bool MozcSymbolsPaletteVisible() { return false; }

#endif  // MOZC_HAVE_GTK_TOOLBAR

}  // namespace fcitx
