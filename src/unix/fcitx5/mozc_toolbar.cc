// Copyright 2010-2021, Google Inc.
// All rights reserved.
//
// Optional GTK floating toolbar for Fcitx5 marinaMoji.
// Visual style mirrors unix/ibus/mozc_toolbar.cc (borderless, logo, SVG icons).
// Fcitx runs sd-event, so GTK events are pumped from a Fcitx timer.

#include "unix/fcitx5/mozc_toolbar.h"

#include <fcitx-utils/event.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/trackableobject.h>
#include <fcitx/inputcontext.h>
#include <fcitx/instance.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>

#include "base/file_util.h"
#include "base/process.h"
#include "base/system_util.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "unix/fcitx5/mozc_engine.h"
#include "unix/fcitx5/mozc_state.h"
#include "unix/fcitx5/mozc_symbols_palette.h"
#include "unix/ibus/marina_localized_string.h"

#ifdef MOZC_HAVE_GTK_TOOLBAR
#include <cairo/cairo.h>
#include <gio/gio.h>
#include <gdk/gdk.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gtk/gtk.h>
#include <librsvg/rsvg.h>
#endif

namespace fcitx {

#ifdef MOZC_HAVE_GTK_TOOLBAR
namespace {

constexpr int kToolbarHeight = 28;
constexpr int kIconSize = 22;
constexpr int kToolbarLogoWidth = 110;
constexpr int kCellSize = 26;
// Icons ship with the main marinamoji package (Depends).
constexpr char kIconDir[] = "/usr/share/ibus-marinamoji";

GtkWidget* g_window = nullptr;
GtkWidget* g_frame = nullptr;
GtkWidget* g_box = nullptr;
GtkWidget* g_logo_cell = nullptr;
GtkWidget* g_mode_cell = nullptr;
GtkWidget* g_mode_image = nullptr;
GtkWidget* g_trad_btn = nullptr;
GtkWidget* g_live_btn = nullptr;
GtkWidget* g_symbols_btn = nullptr;
GtkWidget* g_composer_btn = nullptr;
GtkWidget* g_dict_cell = nullptr;

MozcEngine* g_engine = nullptr;
// Null once the window it belongs to has been destroyed.
TrackableObjectReference<InputContext> g_ic;
std::unique_ptr<EventSourceTime> g_gtk_pump;
guint g_pending_hide_id = 0;
// Composer child processes and result deliveries still outstanding.
int g_composer_jobs = 0;
constexpr uint64_t kGtkPumpIntervalUsec = 20 * 1000;
constexpr guint kHideDelayMs = 250;

bool g_dark = false;
bool g_drag_active = false;
int g_drag_offset_x = 0;
int g_drag_offset_y = 0;
mozc::commands::CompositionMode g_last_mode = mozc::commands::HIRAGANA;
GtkCssProvider* g_css = nullptr;

void SetCurrentInputContext(InputContext* ic) {
  if (ic != nullptr) {
    g_ic = ic->watch();
  } else {
    g_ic.unwatch();
  }
}

MozcState* CurrentState() {
  InputContext* ic = g_ic.get();
  if (g_engine == nullptr || ic == nullptr) {
    return nullptr;
  }
  return g_engine->mozcState(ic);
}

void PumpGtkEvents() {
  while (gtk_events_pending()) {
    gtk_main_iteration_do(/*blocking=*/FALSE);
  }
}

// Whether anything still depends on the GTK main loop being run.
bool GtkPumpNeeded() {
  return (g_window != nullptr && gtk_widget_get_visible(g_window)) ||
         MozcSymbolsPaletteVisible() || g_pending_hide_id != 0 ||
         g_composer_jobs > 0;
}

// Starts the timer, or restarts it after it stopped itself.
void EnsureGtkPump(Instance* instance) {
  if (g_gtk_pump) {
    if (!g_gtk_pump->isEnabled()) {
      g_gtk_pump->setNextInterval(kGtkPumpIntervalUsec);
      g_gtk_pump->setEnabled(true);
    }
    return;
  }
  if (instance == nullptr) {
    return;
  }
  g_gtk_pump = instance->eventLoop().addTimeEvent(
      CLOCK_MONOTONIC, now(CLOCK_MONOTONIC) + kGtkPumpIntervalUsec, 0,
      [](EventSourceTime* source, uint64_t) {
        PumpGtkEvents();
        if (GtkPumpNeeded()) {
          source->setNextInterval(kGtkPumpIntervalUsec);
        } else {
          source->setEnabled(false);
        }
        return true;
      });
  if (g_gtk_pump) {
    g_gtk_pump->setEnabled(true);
  }
}

std::string IconPath(const char* filename) {
  return std::string(kIconDir) + "/" + filename;
}

GdkPixbuf* LoadSvgIcon(const char* filename, int w, int h) {
  const std::string path = IconPath(filename);
  GError* err = nullptr;
  RsvgHandle* handle = rsvg_handle_new_from_file(path.c_str(), &err);
  if (!handle) {
    if (err) {
      FCITX_ERROR() << "marinamoji toolbar: failed to load " << path << ": "
                    << err->message;
      g_error_free(err);
    }
    return nullptr;
  }
  cairo_surface_t* surface =
      cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
  cairo_t* cr = cairo_create(surface);
  RsvgRectangle viewport = {0.0, 0.0, static_cast<double>(w),
                            static_cast<double>(h)};
  if (!rsvg_handle_render_document(handle, cr, &viewport, &err)) {
    if (err) {
      g_error_free(err);
    }
    g_object_unref(handle);
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    return nullptr;
  }
  GdkPixbuf* pixbuf = gdk_pixbuf_get_from_surface(surface, 0, 0, w, h);
  g_object_unref(handle);
  cairo_destroy(cr);
  cairo_surface_destroy(surface);
  return pixbuf;
}

void SetButtonIcon(GtkButton* btn, const char* svg_name) {
  GdkPixbuf* pixbuf = LoadSvgIcon(svg_name, kIconSize, kIconSize);
  if (!pixbuf) {
    return;
  }
  GtkWidget* img = gtk_image_new_from_pixbuf(pixbuf);
  g_object_unref(pixbuf);
  gtk_button_set_image(btn, img);
  gtk_button_set_always_show_image(btn, TRUE);
  gtk_button_set_label(btn, "");
}

bool IsSystemThemeDark() {
  // g_settings_new() and g_settings_get_*() abort the process, here fcitx5, if
  // the schema or key is not installed, so look before asking.
  GSettingsSchemaSource* source = g_settings_schema_source_get_default();
  GSettingsSchema* schema =
      source ? g_settings_schema_source_lookup(
                   source, "org.gnome.desktop.interface", TRUE)
             : nullptr;
  if (!schema) {
    return false;
  }
  const bool has_color_scheme =
      g_settings_schema_has_key(schema, "color-scheme");
  const bool has_gtk_theme = g_settings_schema_has_key(schema, "gtk-theme");
  g_settings_schema_unref(schema);
  GSettings* settings = g_settings_new("org.gnome.desktop.interface");
  if (!settings) {
    return false;
  }
  bool dark = false;
  gchar* color_scheme =
      has_color_scheme ? g_settings_get_string(settings, "color-scheme")
                       : nullptr;
  if (color_scheme) {
    if (g_str_equal(color_scheme, "prefer-dark")) {
      dark = true;
    }
    g_free(color_scheme);
  }
  if (!dark && has_gtk_theme) {
    gchar* gtk_theme = g_settings_get_string(settings, "gtk-theme");
    if (gtk_theme) {
      for (char* p = gtk_theme; *p; ++p) {
        *p = g_ascii_tolower(*p);
      }
      if (strstr(gtk_theme, "dark")) {
        dark = true;
      }
      g_free(gtk_theme);
    }
  }
  g_object_unref(settings);
  return dark;
}

const char* ModeIconName(mozc::commands::CompositionMode mode, bool light,
                         bool locked) {
  switch (mode) {
    case mozc::commands::DIRECT:
      if (locked) {
        return light ? "toolbar_roman_light_lock.svg"
                     : "toolbar_roman_dark_lock.svg";
      }
      return light ? "toolbar_roman_light.svg" : "toolbar_roman_dark.svg";
    case mozc::commands::HIRAGANA:
      if (locked) {
        return light ? "toolbar_hira_light_lock.svg"
                     : "toolbar_hira_dark_lock.svg";
      }
      return light ? "toolbar_hira_light.svg" : "toolbar_hira_dark.svg";
    case mozc::commands::FULL_KATAKANA:
    case mozc::commands::MANYOSHU:
      if (locked) {
        return light ? "toolbar_kata_light_lock.svg"
                     : "toolbar_kata_dark_lock.svg";
      }
      return light ? "toolbar_kata_light.svg" : "toolbar_kata_dark.svg";
    case mozc::commands::HALF_ASCII:
      return light ? "toolbar_roma_half_light.svg" : "toolbar_roma_half_dark.svg";
    case mozc::commands::FULL_ASCII:
      return light ? "toolbar_roma_full_light.svg" : "toolbar_roma_full_dark.svg";
    case mozc::commands::HALF_KATAKANA:
      return light ? "toolbar_kata_half_light.svg"
                   : "toolbar_kata_half_dark.svg";
    default:
      return light ? "toolbar_hira_light.svg" : "toolbar_hira_dark.svg";
  }
}

void UpdateModeIcon(mozc::commands::CompositionMode mode, bool locked) {
  if (!g_mode_image) {
    return;
  }
  g_last_mode = mode;
  GdkPixbuf* pixbuf =
      LoadSvgIcon(ModeIconName(mode, !g_dark, locked), kIconSize, kIconSize);
  if (pixbuf) {
    gtk_image_set_from_pixbuf(GTK_IMAGE(g_mode_image), pixbuf);
    g_object_unref(pixbuf);
  }
}

GtkWidget* CreateLogoImage() {
  const char* filename = g_dark ? "logo_long_dark.svg" : "logo_long_light.svg";
  GdkPixbuf* pixbuf = LoadSvgIcon(filename, kToolbarLogoWidth, kIconSize);
  if (!pixbuf) {
    return gtk_image_new();
  }
  GtkWidget* img = gtk_image_new_from_pixbuf(pixbuf);
  g_object_unref(pixbuf);
  return img;
}

void EnsureToolbarCSS() {
  const char* bg =
      g_dark ? "rgba(32, 35, 40, 0.97)" : "rgba(255, 255, 255, 0.97)";
  const char* fg = g_dark ? "#e0e0e0" : "#203758";
  const char* border =
      g_dark ? "rgba(255, 255, 255, 0.12)" : "rgba(0, 0, 0, 0.08)";
  const char* shadow =
      g_dark ? "rgba(0, 0, 0, 0.55)" : "rgba(0, 0, 0, 0.30)";
  if (!g_css) {
    g_css = gtk_css_provider_new();
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(g_css),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  }
  const std::string css =
      std::string("#marinamoji-toolbar-window { background-color: transparent; }")
      + "#marinamoji-toolbar {"
        "  background-color: " + bg + ";"
        "  color: " + fg + ";"
        "  border-radius: 6px;"
        "  border: 1px solid " + border + ";"
        "  padding: 1px 4px;"
        "  box-shadow: 0 1px 4px " + shadow + ";"
        "}"
        "#marinamoji-mode-indicator,"
        "#marinamoji-trad-btn, #marinamoji-trad-btn:hover,"
        "#marinamoji-trad-btn:active,"
        "#marinamoji-live-btn, #marinamoji-live-btn:hover,"
        "#marinamoji-live-btn:active,"
        "#marinamoji-symbols-btn, #marinamoji-symbols-btn:hover,"
        "#marinamoji-symbols-btn:active,"
        "#marinamoji-composer-btn, #marinamoji-composer-btn:hover,"
        "#marinamoji-composer-btn:active,"
        "#marinamoji-dict-btn, #marinamoji-dict-btn:hover,"
        "#marinamoji-dict-btn:active {"
        "  background-color: transparent; border: none; box-shadow: none;"
        "  padding: 0; margin: 0; outline: none;"
        "  min-width: 0; min-height: 0;"
        "}";
  gtk_css_provider_load_from_data(g_css, css.c_str(),
                                  static_cast<gssize>(css.size()), nullptr);
}

void SendCommand(const mozc::commands::SessionCommand& command) {
  MozcState* state = CurrentState();
  if (state == nullptr) {
    return;
  }
  mozc::commands::Output output;
  if (state->SendCommand(command, &output)) {
    state->ParseResponse(output);
  }
}

// Same order as the IBus toolbar / IME panel mode list.
struct ModeMenuEntry {
  mozc::commands::CompositionMode mode;
  const char* label_key;
};
constexpr ModeMenuEntry kModeMenuEntries[] = {
    {mozc::commands::DIRECT, "MM.DirectInput"},
    {mozc::commands::HIRAGANA, "MM.Hiragana"},
    {mozc::commands::FULL_KATAKANA, "MM.Katakana"},
    {mozc::commands::HALF_ASCII, "MM.Latin"},
    {mozc::commands::FULL_ASCII, "MM.WideLatin"},
    {mozc::commands::HALF_KATAKANA, "MM.HalfWidthKatakana"},
};

void OnModeMenuActivate(GtkMenuItem* item, gpointer /*user_data*/) {
  MozcState* state = CurrentState();
  if (state == nullptr) {
    return;
  }
  gpointer p = g_object_get_data(G_OBJECT(item), "composition-mode");
  if (p == nullptr) {
    return;
  }
  // Stored as (mode + 1) so DIRECT (0) is not NULL.
  const int mode_val = GPOINTER_TO_INT(p) - 1;
  const auto mode =
      static_cast<mozc::commands::CompositionMode>(mode_val);
  // Katakana → MANYOSHU; Direct → TURN_OFF_IME (status-area parity).
  state->SendCompositionMode(mode);
  if (mode == mozc::commands::DIRECT) {
    // Server status can report a comeback mode; force the toolbar icon.
    state->SetCompositionMode(mozc::commands::DIRECT);
  }
  state->DrawAll();
}

gboolean ModeMenuDestroyIdle(gpointer user_data) {
  GtkWidget* menu = static_cast<GtkWidget*>(user_data);
  if (menu && GTK_IS_WIDGET(menu)) {
    gtk_widget_destroy(menu);
  }
  return G_SOURCE_REMOVE;
}

void OnModeMenuDeactivate(GtkWidget* menu, gpointer /*user_data*/) {
  // Short delay so the clicked item's "activate" runs before destroy.
  if (menu) {
    g_timeout_add(150, ModeMenuDestroyIdle, menu);
  }
}

gboolean OnModeMenuKeyPress(GtkWidget* menu, GdkEventKey* event,
                            gpointer /*user_data*/) {
  if (event->keyval == GDK_KEY_Escape) {
    gtk_menu_popdown(GTK_MENU(menu));
    return TRUE;
  }
  return FALSE;
}

void ShowModeIndicatorMenu(GdkEventButton* event) {
  if (g_mode_cell == nullptr || g_engine == nullptr) {
    return;
  }
  GtkWidget* menu = gtk_menu_new();
  for (const ModeMenuEntry& entry : kModeMenuEntries) {
    GtkWidget* item = gtk_menu_item_new_with_label(
        mozc::ibus::MarinaLocalizedString(entry.label_key));
    g_object_set_data(G_OBJECT(item), "composition-mode",
                      GINT_TO_POINTER(static_cast<int>(entry.mode) + 1));
    g_signal_connect(item, "activate", G_CALLBACK(OnModeMenuActivate),
                     nullptr);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
  }
  gtk_widget_show_all(menu);
  g_signal_connect(menu, "key-press-event", G_CALLBACK(OnModeMenuKeyPress),
                   nullptr);
  g_signal_connect(menu, "deactivate", G_CALLBACK(OnModeMenuDeactivate),
                   nullptr);
  GdkEvent* ev = event ? reinterpret_cast<GdkEvent*>(event) : nullptr;
  gtk_menu_popup_at_pointer(GTK_MENU(menu), ev);
}

gboolean OnModeClicked(GtkWidget*, GdkEventButton* event, gpointer) {
  if (event->type != GDK_BUTTON_PRESS || event->button != 1) {
    return FALSE;
  }
  ShowModeIndicatorMenu(event);
  return TRUE;
}

void CancelPendingHide();

void OnTraditionalClicked(GtkWidget*, gpointer) {
  mozc::commands::SessionCommand command;
  command.set_type(mozc::commands::SessionCommand::TOGGLE_TRADITIONAL_KANJI);
  SendCommand(command);
}

void OnLiveClicked(GtkWidget*, gpointer) {
  mozc::commands::SessionCommand command;
  command.set_type(mozc::commands::SessionCommand::TOGGLE_LIVE_CONVERSION);
  SendCommand(command);
}

void OnSymbolsClicked(GtkWidget*, gpointer) {
  MozcSymbolsPaletteShow(g_engine, g_ic.get(), g_dark);
}

// Left click = Add Word; right click = Dictionary Tool (IBus parity).
gboolean OnDictButtonPress(GtkWidget*, GdkEventButton* event, gpointer) {
  if (event->type != GDK_BUTTON_PRESS) {
    return FALSE;
  }
  if (event->button == 1) {
    mozc::Process::SpawnMozcProcess("mozc_tool",
                                    "--mode=word_register_dialog");
    return TRUE;
  }
  if (event->button == 3) {
    mozc::Process::SpawnMozcProcess("mozc_tool", "--mode=dictionary_tool");
    return TRUE;
  }
  return FALSE;
}

// Character composer: mozc_tool prints the chosen character on stdout.
struct ComposerChild {
  std::string output;
  // The window the composer was opened from; the result goes nowhere else.
  TrackableObjectReference<InputContext> target;
};

constexpr size_t kMaxComposerResultBytes = 32;

struct PendingComposerFlush {
  int attempts_left = 0;
  TrackableObjectReference<InputContext> target;
};

void ReshowToolbarAfterComposer() {
  InputContext* ic = g_ic.get();
  if (g_engine == nullptr || ic == nullptr) {
    return;
  }
  MozcToolbarShow(g_engine, ic);
}

void FinishComposerDelivery(PendingComposerFlush* pending) {
  --g_composer_jobs;
  ReshowToolbarAfterComposer();
  delete pending;
}

gboolean OnPendingComposerFlush(gpointer data) {
  auto* pending = static_cast<PendingComposerFlush*>(data);
  InputContext* target = pending->target.get();
  if (target == nullptr) {  // Closed meanwhile: drop the result.
    FinishComposerDelivery(pending);
    return G_SOURCE_REMOVE;
  }
  if (g_engine != nullptr &&
      g_engine->TryFlushPendingToolbarCommit(target)) {
    FinishComposerDelivery(pending);
    return G_SOURCE_REMOVE;
  }
  if (--pending->attempts_left <= 0) {
    FinishComposerDelivery(pending);
    return G_SOURCE_REMOVE;
  }
  return G_SOURCE_CONTINUE;
}

void FinishComposerRead(ComposerChild* child, GIOChannel* source) {
  std::string text = child->output;
  while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
    text.pop_back();
  }
  if (!text.empty() && text.size() <= kMaxComposerResultBytes &&
      g_utf8_validate(text.data(), static_cast<gssize>(text.size()), nullptr) &&
      g_engine != nullptr && child->target.isValid()) {
    g_engine->QueueToolbarTextUntilFocusIn(child->target.get(), text);
    auto* pending = new PendingComposerFlush;
    pending->target = child->target;
    pending->attempts_left = 15;  // 15 × 200 ms ≈ 3 s
    if (OnPendingComposerFlush(pending) == G_SOURCE_CONTINUE) {
      g_timeout_add(200, OnPendingComposerFlush, pending);
    }
  } else {
    --g_composer_jobs;
    ReshowToolbarAfterComposer();
  }
  g_io_channel_shutdown(source, FALSE, nullptr);
  delete child;
}

gboolean OnComposerOutput(GIOChannel* source, GIOCondition condition,
                          gpointer data) {
  ComposerChild* child = static_cast<ComposerChild*>(data);
  if (condition & G_IO_IN) {
    gchar buffer[64];
    gsize read = 0;
    const GIOStatus status =
        g_io_channel_read_chars(source, buffer, sizeof(buffer), &read, nullptr);
    if (read > 0 && child->output.size() <= kMaxComposerResultBytes) {
      child->output.append(buffer, read);
    }
    if (status == G_IO_STATUS_NORMAL || status == G_IO_STATUS_AGAIN) {
      if (!(condition & G_IO_HUP)) return TRUE;
    }
  }
  FinishComposerRead(child, source);
  return FALSE;
}

void OnComposerChildExited(GPid pid, gint /*status*/, gpointer /*data*/) {
  g_spawn_close_pid(pid);
  --g_composer_jobs;
}

void OnComposerClicked(GtkWidget*, gpointer) {
  const std::string tool = mozc::SystemUtil::GetToolPath();
  if (tool.empty() || !mozc::FileUtil::FileExists(tool).ok()) {
    FCITX_ERROR() << "mozc_tool not found; opening zi.tools instead";
    g_app_info_launch_default_for_uri("https://zi.tools/", nullptr, nullptr);
    return;
  }
  // Taken now: the composer window takes focus and clears the current one.
  const TrackableObjectReference<InputContext> target = g_ic;
  MozcSymbolsPaletteHide(/*force=*/true);
  // Do not hide the toolbar here. FocusOut will hide it for the document;
  // when the composer gets focus, activate shows it again so Japanese input
  // and mode controls stay available in the tool.
  const std::string mode_arg = "--mode=character_composer";
  gchar* argv[] = {const_cast<gchar*>(tool.c_str()),
                   const_cast<gchar*>(mode_arg.c_str()), nullptr};
  // KDE Wayland often leaves XMODIFIERS empty (correct for native Wayland
  // apps). mozc_tool may still start as XWayland; without @im=fcitx it gets
  // no input method, so the toolbar vanishes and Japanese typing fails.
  gchar** envp = g_get_environ();
  envp = g_environ_setenv(envp, "XMODIFIERS", "@im=fcitx", TRUE);
  // Prefer Wayland so Qt can use text-input without QT_IM_MODULE.
  if (g_getenv("WAYLAND_DISPLAY") != nullptr &&
      g_getenv("WAYLAND_DISPLAY")[0] != '\0') {
    envp = g_environ_setenv(envp, "QT_QPA_PLATFORM", "wayland", FALSE);
  }
  GPid pid = 0;
  gint out_fd = -1;
  GError* error = nullptr;
  if (!g_spawn_async_with_pipes(
          nullptr, argv, envp, G_SPAWN_DO_NOT_REAP_CHILD, nullptr, nullptr,
          &pid, nullptr, &out_fd, nullptr, &error)) {
    FCITX_ERROR() << "cannot start the character composer: "
                  << (error ? error->message : "unknown error");
    if (error) g_error_free(error);
    g_strfreev(envp);
    ReshowToolbarAfterComposer();
    return;
  }
  g_strfreev(envp);
  g_composer_jobs += 2;  // The child itself, and delivery of its output.
  g_child_watch_add(pid, OnComposerChildExited, nullptr);
  GIOChannel* channel = g_io_channel_unix_new(out_fd);
  g_io_channel_set_encoding(channel, nullptr, nullptr);
  g_io_channel_set_flags(channel, G_IO_FLAG_NONBLOCK, nullptr);
  g_io_channel_set_close_on_unref(channel, TRUE);
  g_io_add_watch_full(channel, G_PRIORITY_DEFAULT,
                      static_cast<GIOCondition>(G_IO_IN | G_IO_HUP | G_IO_ERR),
                      OnComposerOutput, new ComposerChild{{}, target},
                      nullptr);
  g_io_channel_unref(channel);
}

gboolean OnButtonPress(GtkWidget* /*widget*/, GdkEventButton* event,
                       gpointer /*data*/) {
  if (event->button != 1 || !g_window) {
    return FALSE;
  }
  // Don't start a drag when clicking action buttons.
  GtkWidget* target = gtk_get_event_widget(reinterpret_cast<GdkEvent*>(event));
  if (target == g_trad_btn || target == g_live_btn || target == g_symbols_btn ||
      target == g_composer_btn || target == g_dict_cell ||
      (g_trad_btn && gtk_widget_is_ancestor(target, g_trad_btn)) ||
      (g_live_btn && gtk_widget_is_ancestor(target, g_live_btn)) ||
      (g_symbols_btn && gtk_widget_is_ancestor(target, g_symbols_btn)) ||
      (g_composer_btn && gtk_widget_is_ancestor(target, g_composer_btn)) ||
      (g_dict_cell && gtk_widget_is_ancestor(target, g_dict_cell)) ||
      (g_mode_cell && (target == g_mode_cell ||
                       gtk_widget_is_ancestor(target, g_mode_cell)))) {
    return FALSE;
  }
  gint wx = 0;
  gint wy = 0;
  gtk_window_get_position(GTK_WINDOW(g_window), &wx, &wy);
  g_drag_active = true;
  g_drag_offset_x = static_cast<int>(event->x_root) - wx;
  g_drag_offset_y = static_cast<int>(event->y_root) - wy;
  return TRUE;
}

gboolean OnButtonRelease(GtkWidget*, GdkEventButton*, gpointer) {
  g_drag_active = false;
  return FALSE;
}

gboolean OnMotion(GtkWidget*, GdkEventMotion* event, gpointer) {
  if (!g_drag_active || !g_window) {
    return FALSE;
  }
  gtk_window_move(GTK_WINDOW(g_window),
                  static_cast<int>(event->x_root) - g_drag_offset_x,
                  static_cast<int>(event->y_root) - g_drag_offset_y);
  return TRUE;
}

GtkWidget* MakeIconButton(const char* name, const char* icon,
                          GCallback clicked) {
  GtkWidget* btn = gtk_button_new();
  gtk_button_set_relief(GTK_BUTTON(btn), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click(btn, FALSE);
  gtk_widget_set_can_focus(btn, FALSE);
  gtk_widget_set_size_request(btn, kCellSize, kCellSize);
  gtk_widget_set_name(btn, name);
  gtk_button_set_label(GTK_BUTTON(btn), "");
  SetButtonIcon(GTK_BUTTON(btn), icon);
  g_signal_connect(btn, "clicked", clicked, nullptr);
  return btn;
}

// The toolbar positions itself, which needs X11 (XWayland under Wayland).
// GDK_BACKEND is set only while GTK opens its display: left in place it would
// apply to all of fcitx5 and everything fcitx5 starts.
bool InitGtkOnX11() {
  const char* display = g_getenv("DISPLAY");
  const bool force_x11 = display != nullptr && display[0] != '\0';
  const char* current = g_getenv("GDK_BACKEND");
  const std::optional<std::string> saved =
      current ? std::optional<std::string>(current) : std::nullopt;
  if (force_x11) {
    g_setenv("GDK_BACKEND", "x11", TRUE);
  }
  int argc = 0;
  char** argv = nullptr;
  const bool ok = gtk_init_check(&argc, &argv);
  if (force_x11) {
    if (saved) {
      g_setenv("GDK_BACKEND", saved->c_str(), TRUE);
    } else {
      g_unsetenv("GDK_BACKEND");
    }
  }
  return ok;
}

// The toolbar always opens GDK on X11 (XWayland under Wayland). Mark it
// override-redirect so the compositor does not treat mapping it as a focus
// change. Without this, KDE Wayland apps such as Kate bounce focus on every
// show and the IME becomes unusable. Same approach as the IBus toolbar.
void OnToolbarRealize(GtkWidget* w, gpointer /*data*/) {
  GdkWindow* gw = gtk_widget_get_window(w);
  if (gw != nullptr) {
    gdk_window_set_override_redirect(gw, TRUE);
  }
}

void RaiseToolbarWindow() {
  if (g_window == nullptr) {
    return;
  }
  GdkWindow* gw = gtk_widget_get_window(g_window);
  if (gw != nullptr) {
    gdk_window_raise(gw);
  }
}

void EnsureToolbarWindow() {
  if (g_window != nullptr) {
    return;
  }
  if (!InitGtkOnX11()) {
    FCITX_ERROR() << "marinamoji toolbar: gtk_init_check failed";
    return;
  }

  g_dark = IsSystemThemeDark();
  EnsureToolbarCSS();

  g_window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(g_window), "marinaMoji");
  gtk_window_set_decorated(GTK_WINDOW(g_window), FALSE);
  gtk_window_set_resizable(GTK_WINDOW(g_window), FALSE);
  gtk_window_set_keep_above(GTK_WINDOW(g_window), TRUE);
  gtk_window_set_skip_taskbar_hint(GTK_WINDOW(g_window), TRUE);
  gtk_window_set_skip_pager_hint(GTK_WINDOW(g_window), TRUE);
  gtk_window_set_type_hint(GTK_WINDOW(g_window), GDK_WINDOW_TYPE_HINT_DOCK);
  gtk_window_set_accept_focus(GTK_WINDOW(g_window), FALSE);
  gtk_window_set_focus_on_map(GTK_WINDOW(g_window), FALSE);
  gtk_widget_set_can_focus(g_window, FALSE);
  gtk_widget_set_app_paintable(g_window, TRUE);
  gtk_widget_set_name(g_window, "marinamoji-toolbar-window");
  gtk_container_set_border_width(GTK_CONTAINER(g_window), 0);
  // Small extra height so the soft shadow is not clipped.
  gtk_widget_set_size_request(g_window, -1, kToolbarHeight + 6);
  g_signal_connect(g_window, "realize", G_CALLBACK(OnToolbarRealize), nullptr);

  GdkScreen* screen = gtk_widget_get_screen(g_window);
  if (GdkVisual* visual = gdk_screen_get_rgba_visual(screen)) {
    gtk_widget_set_visual(g_window, visual);
  }

  gtk_widget_add_events(g_window, GDK_BUTTON_PRESS_MASK |
                                      GDK_BUTTON_RELEASE_MASK |
                                      GDK_POINTER_MOTION_MASK);
  g_signal_connect(g_window, "button-press-event", G_CALLBACK(OnButtonPress),
                   nullptr);
  g_signal_connect(g_window, "button-release-event",
                   G_CALLBACK(OnButtonRelease), nullptr);
  g_signal_connect(g_window, "motion-notify-event", G_CALLBACK(OnMotion),
                   nullptr);

  g_frame = gtk_event_box_new();
  gtk_event_box_set_visible_window(GTK_EVENT_BOX(g_frame), TRUE);
  gtk_widget_set_can_focus(g_frame, FALSE);
  gtk_widget_set_name(g_frame, "marinamoji-toolbar");
  gtk_container_add(GTK_CONTAINER(g_window), g_frame);

  g_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
  gtk_widget_set_can_focus(g_box, FALSE);
  gtk_container_add(GTK_CONTAINER(g_frame), g_box);

  GtkWidget* lead = gtk_event_box_new();
  gtk_widget_set_size_request(lead, 4, kToolbarHeight);
  gtk_widget_set_can_focus(lead, FALSE);
  gtk_box_pack_start(GTK_BOX(g_box), lead, FALSE, FALSE, 0);

  GtkWidget* logo_img = CreateLogoImage();
  gtk_widget_set_halign(logo_img, GTK_ALIGN_CENTER);
  gtk_widget_set_valign(logo_img, GTK_ALIGN_CENTER);
  g_logo_cell = gtk_event_box_new();
  gtk_widget_set_size_request(g_logo_cell, kToolbarLogoWidth, kCellSize);
  gtk_widget_set_can_focus(g_logo_cell, FALSE);
  gtk_container_add(GTK_CONTAINER(g_logo_cell), logo_img);
  gtk_box_pack_start(GTK_BOX(g_box), g_logo_cell, FALSE, FALSE, 0);

  GdkPixbuf* mode_pixbuf =
      LoadSvgIcon(ModeIconName(mozc::commands::HIRAGANA, !g_dark, false),
                  kIconSize, kIconSize);
  g_mode_image = gtk_image_new_from_pixbuf(mode_pixbuf);
  if (mode_pixbuf) {
    g_object_unref(mode_pixbuf);
  }
  gtk_widget_set_halign(g_mode_image, GTK_ALIGN_CENTER);
  gtk_widget_set_valign(g_mode_image, GTK_ALIGN_CENTER);
  g_mode_cell = gtk_event_box_new();
  gtk_widget_set_name(g_mode_cell, "marinamoji-mode-indicator");
  gtk_widget_set_size_request(g_mode_cell, kCellSize, kCellSize);
  gtk_widget_set_can_focus(g_mode_cell, FALSE);
  gtk_widget_add_events(g_mode_cell, GDK_BUTTON_PRESS_MASK);
  g_signal_connect(g_mode_cell, "button-press-event",
                   G_CALLBACK(OnModeClicked), nullptr);
  gtk_container_add(GTK_CONTAINER(g_mode_cell), g_mode_image);
  gtk_box_pack_start(GTK_BOX(g_box), g_mode_cell, FALSE, FALSE, 0);

  g_trad_btn = MakeIconButton(
      "marinamoji-trad-btn",
      g_dark ? "toolbar_shin_dark.svg" : "toolbar_shin_light.svg",
      G_CALLBACK(OnTraditionalClicked));
  gtk_widget_set_tooltip_text(
      g_trad_btn, mozc::ibus::MarinaLocalizedString("MM.TraditionalKanji"));
  gtk_box_pack_start(GTK_BOX(g_box), g_trad_btn, FALSE, FALSE, 0);

  g_live_btn = MakeIconButton(
      "marinamoji-live-btn",
      g_dark ? "toolbar_live_off_dark.svg" : "toolbar_live_off_light.svg",
      G_CALLBACK(OnLiveClicked));
  gtk_widget_set_tooltip_text(
      g_live_btn, mozc::ibus::MarinaLocalizedString("MM.LiveConversion"));
  gtk_box_pack_start(GTK_BOX(g_box), g_live_btn, FALSE, FALSE, 0);

  g_symbols_btn = MakeIconButton(
      "marinamoji-symbols-btn",
      g_dark ? "toolbar_symbols_dark.svg" : "toolbar_symbols_light.svg",
      G_CALLBACK(OnSymbolsClicked));
  gtk_widget_set_tooltip_text(g_symbols_btn,
                              mozc::ibus::MarinaLocalizedString(
                                  "MM.SymbolsPalette"));
  gtk_box_pack_start(GTK_BOX(g_box), g_symbols_btn, FALSE, FALSE, 0);

  {
    const char* dict_icon =
        g_dark ? "toolbar_dict_dark.svg" : "toolbar_dict_light.svg";
    GdkPixbuf* dict_pixbuf = LoadSvgIcon(dict_icon, kIconSize, kIconSize);
    GtkWidget* dict_img = gtk_image_new_from_pixbuf(dict_pixbuf);
    if (dict_pixbuf) {
      g_object_unref(dict_pixbuf);
    }
    gtk_widget_set_halign(dict_img, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(dict_img, GTK_ALIGN_CENTER);
    g_dict_cell = gtk_event_box_new();
    gtk_widget_set_name(g_dict_cell, "marinamoji-dict-btn");
    gtk_widget_set_size_request(g_dict_cell, kCellSize, kCellSize);
    gtk_widget_set_can_focus(g_dict_cell, FALSE);
    gtk_widget_set_tooltip_text(
        g_dict_cell, mozc::ibus::MarinaLocalizedString("MM.DictTooltip"));
    gtk_widget_add_events(g_dict_cell, GDK_BUTTON_PRESS_MASK);
    g_signal_connect(g_dict_cell, "button-press-event",
                     G_CALLBACK(OnDictButtonPress), nullptr);
    gtk_container_add(GTK_CONTAINER(g_dict_cell), dict_img);
    gtk_box_pack_start(GTK_BOX(g_box), g_dict_cell, FALSE, FALSE, 0);
  }

  g_composer_btn = MakeIconButton(
      "marinamoji-composer-btn",
      g_dark ? "toolbar_composer_dark.svg" : "toolbar_composer_light.svg",
      G_CALLBACK(OnComposerClicked));
  gtk_widget_set_tooltip_text(
      g_composer_btn,
      mozc::ibus::MarinaLocalizedString("MM.CharacterComposer"));
  gtk_box_pack_start(GTK_BOX(g_box), g_composer_btn, FALSE, FALSE, 0);

  GtkWidget* trail = gtk_event_box_new();
  gtk_widget_set_size_request(trail, 4, kToolbarHeight);
  gtk_widget_set_can_focus(trail, FALSE);
  gtk_box_pack_start(GTK_BOX(g_box), trail, FALSE, FALSE, 0);

  gtk_window_move(GTK_WINDOW(g_window), 120, 120);
  FCITX_INFO() << "marinamoji toolbar: GTK window created (styled)";
}

void CancelPendingHide() {
  if (g_pending_hide_id == 0) {
    return;
  }
  g_source_remove(g_pending_hide_id);
  g_pending_hide_id = 0;
}

gboolean HideTimeoutCb(gpointer) {
  g_pending_hide_id = 0;
  if (g_window != nullptr) {
    gtk_widget_hide(g_window);
    PumpGtkEvents();
    FCITX_INFO() << "marinamoji toolbar: hidden";
  }
  return G_SOURCE_REMOVE;
}

void RefreshIconsFromState() {
  MozcState* state = CurrentState();
  if (!state || !g_window) {
    return;
  }
  UpdateModeIcon(state->GetCompositionMode(), state->LeftShiftDirectLock());
  mozc::config::Config config;
  if (!state->GetClient()->GetConfig(&config)) {
    return;
  }
  const bool use_trad = config.use_traditional_kanji();
  SetButtonIcon(GTK_BUTTON(g_trad_btn),
                use_trad ? (g_dark ? "toolbar_kyu_dark.svg"
                                   : "toolbar_kyu_light.svg")
                         : (g_dark ? "toolbar_shin_dark.svg"
                                   : "toolbar_shin_light.svg"));
  const bool use_live = config.use_live_conversion();
  SetButtonIcon(GTK_BUTTON(g_live_btn),
                use_live ? (g_dark ? "toolbar_live_on_dark.svg"
                                   : "toolbar_live_on_light.svg")
                         : (g_dark ? "toolbar_live_off_dark.svg"
                                   : "toolbar_live_off_light.svg"));
  if (g_symbols_btn) {
    SetButtonIcon(GTK_BUTTON(g_symbols_btn),
                  g_dark ? "toolbar_symbols_dark.svg"
                         : "toolbar_symbols_light.svg");
  }
  if (g_composer_btn) {
    SetButtonIcon(GTK_BUTTON(g_composer_btn),
                  g_dark ? "toolbar_composer_dark.svg"
                         : "toolbar_composer_light.svg");
  }
}

}  // namespace

void MozcToolbarShow(MozcEngine* engine, InputContext* ic) {
  CancelPendingHide();
  g_engine = engine;
  SetCurrentInputContext(ic);
  // An open palette follows the window the user is typing in.
  MozcSymbolsPaletteSetInputContext(ic);
  if (engine != nullptr) {
    EnsureGtkPump(engine->instance());
  }
  EnsureToolbarWindow();
  if (g_window == nullptr) {
    FCITX_ERROR() << "marinamoji toolbar: show skipped (window not available)";
    return;
  }
  RefreshIconsFromState();
  // Do not call gtk_window_present: under XWayland that asks the compositor
  // to activate the toolbar and steals focus from Kate/KWrite on KDE.
  // override-redirect + raise keeps it visible without a focus change.
  const bool already_visible = gtk_widget_get_visible(g_window);
  if (!already_visible) {
    gtk_widget_show_all(g_window);
  }
  RaiseToolbarWindow();
  PumpGtkEvents();
  FCITX_INFO() << "marinamoji toolbar: shown";
}

void MozcToolbarHide(InputContext* ic) {
  if (ic != nullptr && g_ic.get() != nullptr && ic != g_ic.get()) {
    return;
  }
  g_ic.unwatch();
  if (g_window != nullptr && g_pending_hide_id == 0) {
    g_pending_hide_id = g_timeout_add(kHideDelayMs, HideTimeoutCb, nullptr);
  }
}

void MozcToolbarUpdate(MozcEngine* engine, InputContext* ic) {
  g_engine = engine;
  SetCurrentInputContext(ic);
  RefreshIconsFromState();
  PumpGtkEvents();
}

#else

void MozcToolbarShow(MozcEngine*, InputContext*) {}
void MozcToolbarHide(InputContext*) {}
void MozcToolbarUpdate(MozcEngine*, InputContext*) {}

#endif  // MOZC_HAVE_GTK_TOOLBAR

}  // namespace fcitx
