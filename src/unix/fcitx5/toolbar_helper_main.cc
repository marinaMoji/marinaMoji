// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: Apache-2.0
//
// The Fcitx5 floating toolbar, in its own process so that losing the X server
// or crashing here does not take typing with it. Started by the addon; see
// toolbar_protocol.h. Exits when its stdin closes.

#include <fcntl.h>
#include <glib-unix.h>
#include <gtk/gtk.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdio>
#include <optional>
#include <string>

#include "base/init_mozc.h"
#include "unix/fcitx5/toolbar_helper.h"
#include "unix/fcitx5/toolbar_protocol.h"

namespace marinamoji {
namespace toolbar {
namespace {

int g_input_fd = -1;
int g_output_fd = -1;

gboolean OnInput(gint fd, GIOCondition /*condition*/, gpointer data) {
  auto *lines = static_cast<LineBuffer *>(data);
  char buffer[512];
  const ssize_t size = read(fd, buffer, sizeof(buffer));
  if (size <= 0) {  // The addon is gone.
    gtk_main_quit();
    return G_SOURCE_REMOVE;
  }
  for (const std::string &line : lines->Append({buffer, size_t(size)})) {
    const std::optional<Message> message = Parse(line);
    if (!message) {
      continue;
    }
    switch (message->command) {
      case Command::kShow:
        ToolbarShow();
        break;
      case Command::kHide:
        ToolbarHide();
        break;
      case Command::kState:
        ToolbarSetState(*message);
        break;
      default:
        break;
    }
  }
  return G_SOURCE_CONTINUE;
}

// Moves the pipe to the addon off stdin and stdout, so that the tools started
// from here neither write into it nor hold it open.
bool TakeOverStandardStreams() {
  g_input_fd = fcntl(STDIN_FILENO, F_DUPFD_CLOEXEC, 3);
  g_output_fd = fcntl(STDOUT_FILENO, F_DUPFD_CLOEXEC, 3);
  const int null_fd = open("/dev/null", O_RDONLY);
  if (g_input_fd < 0 || g_output_fd < 0 || null_fd < 0) {
    return false;
  }
  dup2(null_fd, STDIN_FILENO);
  dup2(STDERR_FILENO, STDOUT_FILENO);
  if (null_fd > STDERR_FILENO) {
    close(null_fd);
  }
  return true;
}

// The toolbar positions itself, which needs X11 (XWayland under Wayland).
// GDK_BACKEND is set only while GTK opens its display: left in place it would
// apply to everything started from here.
bool InitGtkOnX11(int *argc, char ***argv) {
  const char *display = g_getenv("DISPLAY");
  const bool force_x11 = display != nullptr && display[0] != '\0';
  const char *current = g_getenv("GDK_BACKEND");
  const std::optional<std::string> saved =
      current ? std::optional<std::string>(current) : std::nullopt;
  if (force_x11) {
    g_setenv("GDK_BACKEND", "x11", TRUE);
  }
  const bool ok = gtk_init_check(argc, argv);
  if (force_x11) {
    if (saved) {
      g_setenv("GDK_BACKEND", saved->c_str(), TRUE);
    } else {
      g_unsetenv("GDK_BACKEND");
    }
  }
  return ok;
}

}  // namespace

void SendToAddon(const Message &message) {
  const std::string line = Serialize(message);
  // The addon drops what it cannot parse, so an overlong symbol is harmless.
  if (send(g_output_fd, line.data(), line.size(), MSG_NOSIGNAL) !=
      static_cast<ssize_t>(line.size())) {
    gtk_main_quit();
  }
}

void SendToAddon(Command command) {
  Message message;
  message.command = command;
  SendToAddon(message);
}

int Run(int argc, char **argv) {
  if (!TakeOverStandardStreams()) {
    return 1;
  }
  if (!InitGtkOnX11(&argc, &argv)) {
    fputs("marinamoji_toolbar: cannot open the display\n", stderr);
    return 1;
  }
  // Nothing here takes text, so do not connect back to the input method.
  g_object_set(gtk_settings_get_default(), "gtk-im-module",
               "gtk-im-context-simple", nullptr);
  LineBuffer lines;
  g_unix_fd_add(g_input_fd,
                static_cast<GIOCondition>(G_IO_IN | G_IO_HUP | G_IO_ERR),
                OnInput, &lines);
  gtk_main();
  return 0;
}

}  // namespace toolbar
}  // namespace marinamoji

int main(int argc, char **argv) {
  mozc::InitMozc(argv[0], &argc, &argv);
  return marinamoji::toolbar::Run(argc, argv);
}
