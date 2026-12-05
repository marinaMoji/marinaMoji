// Copyright 2026 marinaMoji contributors.
// SPDX-License-Identifier: Apache-2.0
//
// The addon's side of the floating toolbar. The toolbar itself is a child
// process (toolbar_protocol.h), so that it can die without taking Fcitx5 with
// it. This class starts it, tracks the input contexts and applies its clicks.

#ifndef MOZC_UNIX_FCITX5_MOZC_TOOLBAR_H_
#define MOZC_UNIX_FCITX5_MOZC_TOOLBAR_H_

#include <fcitx-utils/event.h>
#include <fcitx-utils/trackableobject.h>
#include <fcitx/inputcontext.h>
#include <sys/types.h>

#include <memory>
#include <string>

#include "unix/fcitx5/toolbar_protocol.h"

namespace fcitx {

class MozcEngine;

class MozcToolbar {
 public:
  explicit MozcToolbar(MozcEngine *engine) : engine_(engine) {}
  MozcToolbar(const MozcToolbar &) = delete;
  MozcToolbar &operator=(const MozcToolbar &) = delete;
  ~MozcToolbar() { Stop(); }

  // Shows the toolbar and binds it to |ic|, starting the helper if needed.
  void Show(InputContext *ic);
  void Hide(InputContext *ic);
  // Refreshes button states from the IME and configuration.
  void Update(InputContext *ic);

 private:
  bool Start();
  void Stop();
  void Send(const marinamoji::toolbar::Message &message);
  void Send(marinamoji::toolbar::Command command);
  void SendState(InputContext *ic);
  void OnReadable();
  void Handle(const marinamoji::toolbar::Message &message);
  void Insert(const std::string &text);
  // Keeps trying to deliver text queued in the engine to |target|.
  void StartFlush(InputContext *target, bool reshow_when_done);
  bool Flush();  // Returns whether there is nothing left to try.
  void FinishComposer();

  MozcEngine *engine_;
  pid_t pid_ = -1;
  int fd_ = -1;
  std::unique_ptr<EventSourceIO> io_;
  std::unique_ptr<EventSourceTime> flush_timer_;
  marinamoji::toolbar::LineBuffer lines_;
  marinamoji::toolbar::StartLimiter limiter_;

  // The window with the toolbar; cleared when it loses focus.
  TrackableObjectReference<InputContext> active_;
  // Where picked symbols go: the last window that had the toolbar.
  TrackableObjectReference<InputContext> insert_target_;
  // The window the Character Composer was opened from.
  TrackableObjectReference<InputContext> composer_target_;
  TrackableObjectReference<InputContext> flush_target_;
  int flush_attempts_left_ = 0;
  bool flush_reshows_ = false;
};

}  // namespace fcitx

#endif  // MOZC_UNIX_FCITX5_MOZC_TOOLBAR_H_
