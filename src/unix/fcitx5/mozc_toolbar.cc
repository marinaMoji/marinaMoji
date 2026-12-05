// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: Apache-2.0

#include "unix/fcitx5/mozc_toolbar.h"

#include <fcitx-utils/event.h>
#include <fcitx-utils/log.h>
#include <fcitx/inputcontext.h>
#include <fcitx/instance.h>
#include <signal.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <optional>
#include <string>

#include "base/file_util.h"
#include "base/system_util.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "unix/fcitx5/mozc_engine.h"
#include "unix/fcitx5/mozc_state.h"
#include "unix/fcitx5/toolbar_protocol.h"

namespace fcitx {
namespace {

using ::marinamoji::toolbar::Command;
using ::marinamoji::toolbar::Message;

constexpr uint64_t kFlushIntervalUsec = 200 * 1000;
constexpr int kFlushAttempts = 15;  // About 3 s.

}  // namespace

bool MozcToolbar::Start() {
  if (fd_ >= 0) {
    return true;
  }
  if (!limiter_.Allow(now(CLOCK_MONOTONIC) / 1000)) {
    return false;
  }
  const std::string path = mozc::FileUtil::JoinPath(
      mozc::SystemUtil::GetServerDirectory(),
      marinamoji::toolbar::kHelperName);

  // A socket pair rather than pipes: writing to a dead helper then returns an
  // error instead of raising SIGPIPE in fcitx5.
  int fds[2];
  if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds) != 0) {
    FCITX_ERROR() << "marinamoji toolbar: socketpair failed";
    return false;
  }
  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_adddup2(&actions, fds[1], STDIN_FILENO);
  posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);

  // Do not pass on the signals fcitx5 blocks or ignores.
  posix_spawnattr_t attributes;
  posix_spawnattr_init(&attributes);
  sigset_t none;
  sigemptyset(&none);
  sigset_t defaults;
  sigemptyset(&defaults);
  for (const int signal : {SIGCHLD, SIGINT, SIGPIPE, SIGTERM}) {
    sigaddset(&defaults, signal);
  }
  posix_spawnattr_setsigmask(&attributes, &none);
  posix_spawnattr_setsigdefault(&attributes, &defaults);
  posix_spawnattr_setflags(&attributes,
                           POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);

  char *argv[] = {const_cast<char *>(path.c_str()), nullptr};
  pid_t pid = -1;
  const int error = posix_spawn(&pid, path.c_str(), &actions, &attributes,
                                argv, environ);
  posix_spawn_file_actions_destroy(&actions);
  posix_spawnattr_destroy(&attributes);
  close(fds[1]);
  if (error != 0) {
    FCITX_ERROR() << "marinamoji toolbar: cannot start " << path << ": "
                  << strerror(error);
    close(fds[0]);
    return false;
  }

  pid_ = pid;
  fd_ = fds[0];
  lines_ = {};
  io_ = engine_->instance()->eventLoop().addIOEvent(
      fd_, IOEventFlag::In, [this](EventSourceIO *, int, IOEventFlags) {
        OnReadable();
        return true;
      });
  FCITX_INFO() << "marinamoji toolbar: helper started";
  return true;
}

// Safe to call from OnReadable(): the event source is only disabled here, and
// replaced by the next Start().
void MozcToolbar::Stop() {
  if (fd_ < 0) {
    return;
  }
  if (io_) {
    io_->setEnabled(false);
  }
  close(fd_);
  fd_ = -1;
  // The helper holds nothing that needs saving.
  kill(pid_, SIGKILL);
  while (waitpid(pid_, nullptr, 0) < 0 && errno == EINTR) {
  }
  pid_ = -1;
}

void MozcToolbar::Send(const Message &message) {
  if (fd_ < 0) {
    return;
  }
  const std::string line = marinamoji::toolbar::Serialize(message);
  // Never blocks. A helper that has stopped reading is replaced.
  if (send(fd_, line.data(), line.size(), MSG_NOSIGNAL | MSG_DONTWAIT) !=
      static_cast<ssize_t>(line.size())) {
    FCITX_ERROR() << "marinamoji toolbar: helper is not responding";
    Stop();
  }
}

void MozcToolbar::Send(Command command) {
  Message message;
  message.command = command;
  Send(message);
}

void MozcToolbar::SendState(InputContext *ic) {
  if (fd_ < 0 || ic == nullptr) {
    return;
  }
  MozcState *state = engine_->mozcState(ic);
  if (state == nullptr) {
    return;
  }
  Message message;
  message.command = Command::kState;
  message.number = static_cast<int>(state->GetCompositionMode());
  message.locked = state->LeftShiftDirectLock();
  mozc::config::Config config;
  if (state->GetClient()->GetConfig(&config)) {
    message.traditional = config.use_traditional_kanji();
    message.live = config.use_live_conversion();
  }
  Send(message);
}

void MozcToolbar::Show(InputContext *ic) {
  if (ic == nullptr) {
    return;
  }
  active_ = ic->watch();
  insert_target_ = ic->watch();
  if (!Start()) {
    return;
  }
  SendState(ic);
  Send(Command::kShow);
}

void MozcToolbar::Hide(InputContext *ic) {
  if (ic != nullptr && active_.get() != nullptr && ic != active_.get()) {
    return;
  }
  active_.unwatch();
  Send(Command::kHide);
}

void MozcToolbar::Update(InputContext *ic) {
  if (ic == nullptr) {
    return;
  }
  active_ = ic->watch();
  SendState(ic);
}

void MozcToolbar::OnReadable() {
  char buffer[512];
  const ssize_t size = recv(fd_, buffer, sizeof(buffer), MSG_DONTWAIT);
  if (size < 0 && (errno == EAGAIN || errno == EINTR)) {
    return;
  }
  if (size <= 0) {
    FCITX_WARN() << "marinamoji toolbar: helper exited";
    Stop();
    return;
  }
  const pid_t pid = pid_;
  for (const std::string &line :
       lines_.Append({buffer, static_cast<size_t>(size)})) {
    const std::optional<Message> message = marinamoji::toolbar::Parse(line);
    if (message) {
      Handle(*message);
    }
    if (pid_ != pid) {  // Stopped while handling.
      break;
    }
  }
}

void MozcToolbar::Handle(const Message &message) {
  switch (message.command) {
    case Command::kMode: {
      InputContext *ic = active_.get();
      if (ic == nullptr ||
          !mozc::commands::CompositionMode_IsValid(message.number)) {
        return;
      }
      MozcState *state = engine_->mozcState(ic);
      const auto mode =
          static_cast<mozc::commands::CompositionMode>(message.number);
      // Katakana → MANYOSHU; Direct → TURN_OFF_IME (status-area parity).
      state->SendCompositionMode(mode);
      if (mode == mozc::commands::DIRECT) {
        // Server status can report a comeback mode; force the toolbar icon.
        state->SetCompositionMode(mozc::commands::DIRECT);
      }
      state->DrawAll();
      break;
    }
    case Command::kToggleTraditional:
    case Command::kToggleLive: {
      InputContext *ic = active_.get();
      if (ic == nullptr) {
        return;
      }
      MozcState *state = engine_->mozcState(ic);
      mozc::commands::SessionCommand command;
      command.set_type(
          message.command == Command::kToggleLive
              ? mozc::commands::SessionCommand::TOGGLE_LIVE_CONVERSION
              : mozc::commands::SessionCommand::TOGGLE_TRADITIONAL_KANJI);
      mozc::commands::Output output;
      if (state->SendCommand(command, &output)) {
        state->ParseResponse(output);
      }
      break;
    }
    case Command::kInsert:
      Insert(message.text);
      break;
    case Command::kOdoriji: {
      InputContext *ic = insert_target_.get();
      if (ic == nullptr) {
        return;
      }
      mozc::commands::SessionCommand command;
      command.set_type(mozc::commands::SessionCommand::INSERT_ODORIJI_DEFAULT);
      command.set_id(message.number);
      mozc::commands::Output output;
      // Update the session default on the server, but do not ParseResponse:
      // that would commit into an unfocused IC. Deliver as toolbar text.
      if (engine_->mozcState(ic)->SendCommand(command, &output) &&
          output.has_result()) {
        Insert(output.result().value());
      }
      break;
    }
    case Command::kComposerOpen:
      // Taken now: the composer window takes focus and clears the current one.
      composer_target_ = active_;
      break;
    case Command::kComposerResult:
      if (InputContext *target = composer_target_.get()) {
        engine_->QueueToolbarTextUntilFocusIn(target, message.text);
        composer_target_.unwatch();
        StartFlush(target, /*reshow_when_done=*/true);
      } else {  // Closed meanwhile: drop the result.
        FinishComposer();
      }
      break;
    case Command::kComposerCancel:
      composer_target_.unwatch();
      FinishComposer();
      break;
    default:  // Messages that only go to the helper.
      break;
  }
}

void MozcToolbar::Insert(const std::string &text) {
  InputContext *ic = insert_target_.get();
  if (ic == nullptr || text.empty()) {
    return;
  }
  // Queued until FocusIn if need be; also retry briefly in case KDE is slow to
  // hand focus back after a palette click.
  if (!engine_->CommitToolbarText(ic, text)) {
    StartFlush(ic, /*reshow_when_done=*/false);
  }
}

void MozcToolbar::StartFlush(InputContext *target, bool reshow_when_done) {
  flush_target_ = target->watch();
  flush_attempts_left_ = kFlushAttempts;
  flush_reshows_ = flush_reshows_ || reshow_when_done;
  if (Flush()) {
    return;
  }
  if (flush_timer_) {
    flush_timer_->setNextInterval(kFlushIntervalUsec);
    flush_timer_->setOneShot();
    return;
  }
  flush_timer_ = engine_->instance()->eventLoop().addTimeEvent(
      CLOCK_MONOTONIC, now(CLOCK_MONOTONIC) + kFlushIntervalUsec, 0,
      [this](EventSourceTime *source, uint64_t) {
        if (!Flush()) {
          source->setNextInterval(kFlushIntervalUsec);
          source->setOneShot();
        }
        return true;
      });
}

bool MozcToolbar::Flush() {
  InputContext *target = flush_target_.get();
  if (target != nullptr && !engine_->TryFlushPendingToolbarCommit(target) &&
      --flush_attempts_left_ > 0) {
    return false;
  }
  flush_target_.unwatch();
  if (flush_reshows_) {
    flush_reshows_ = false;
    FinishComposer();
  }
  return true;
}

// Brings the toolbar back after the composer. Does not start a helper: this
// may run inside OnReadable(), and the next activation will.
void MozcToolbar::FinishComposer() {
  if (fd_ >= 0 && active_.get() != nullptr) {
    Show(active_.get());
  }
}

}  // namespace fcitx
