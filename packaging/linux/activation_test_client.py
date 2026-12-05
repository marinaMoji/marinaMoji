#!/usr/bin/env python3
"""Types through a running input method framework, for activation_test_deb.sh.

  activation_test_client.py ibus|fcitx5

Acts as an application: creates an input context, selects marinaMoji, types
"nihongo", converts it and commits, then checks the committed text.
"""

import sys
import time

from gi.repository import Gio, GLib

KEYS = [ord(c) for c in "nihongo"] + [0x20, 0xFF0D]  # space, Return
EXPECTED = "日本語"
committed = []


def pump(seconds=0.3):
    context = GLib.MainContext.default()
    end = time.time() + seconds
    while time.time() < end:
        context.iteration(False)
        time.sleep(0.01)


def wait_for(what, attempt):
    for _ in range(150):
        result = attempt()
        if result:
            return result
        pump(0.2)
    sys.exit(f"FAIL: {what}")


def ibus():
    import gi

    gi.require_version("IBus", "1.0")
    from gi.repository import IBus

    IBus.init()
    bus = wait_for("cannot reach ibus-daemon", lambda: (b := IBus.Bus()).is_connected() and b)
    context = bus.create_input_context("activation-test")
    context.set_capabilities(IBus.Capabilite.FOCUS | IBus.Capabilite.PREEDIT_TEXT)
    context.connect("commit-text", lambda _, text: committed.append(text.get_text()))
    context.focus_in()

    def select():
        # IBus uses one engine for every application by default.
        bus.set_global_engine("marinamoji-jp")
        pump(1)
        engine = bus.get_global_engine()
        return engine and engine.get_name() == "marinamoji-jp"

    wait_for("IBus did not start the marinamoji-jp engine", select)

    def send(key):
        context.process_key_event(key, 0, 0)
        context.process_key_event(key, 0, IBus.ModifierType.RELEASE_MASK)

    return send


def fcitx5():
    bus = Gio.bus_get_sync(Gio.BusType.SESSION)

    def call(path, interface, method, args=None):
        return bus.call_sync(
            "org.fcitx.Fcitx5", path, f"org.fcitx.Fcitx.{interface}", method,
            args, None, Gio.DBusCallFlags.NONE, 10000, None,
        )

    def create():
        try:
            return call(
                "/org/freedesktop/portal/inputmethod", "InputMethod1",
                "CreateInputContext",
                GLib.Variant("(a(ss))", ([("program", "activation-test")],)),
            ).unpack()[0]
        except GLib.Error:
            return None

    path = wait_for("cannot reach fcitx5", create)
    bus.signal_subscribe(
        "org.fcitx.Fcitx5", "org.fcitx.Fcitx.InputContext1", "CommitString",
        path, None, Gio.DBusSignalFlags.NONE,
        lambda *a: committed.append(a[5].unpack()[0]),
    )
    # Preedit and client-side input panel support, as a toolkit would declare.
    call(path, "InputContext1", "SetCapability", GLib.Variant("(t)", (1 << 1,)))
    call(path, "InputContext1", "FocusIn")

    def select():
        call("/controller", "Controller1", "SetCurrentIM", GLib.Variant("(s)", ("marinamoji",)))
        call("/controller", "Controller1", "Activate")
        pump(0.5)
        current = call("/controller", "Controller1", "CurrentInputMethod").unpack()[0]
        return current == "marinamoji"

    wait_for("Fcitx5 did not switch to marinamoji", select)

    def send(key):
        for release in (False, True):
            call(path, "InputContext1", "ProcessKeyEvent",
                 GLib.Variant("(uuubu)", (key, 0, 0, release, 0)))

    return send


def main(framework):
    send = {"ibus": ibus, "fcitx5": fcitx5}[framework]()
    for key in KEYS:
        send(key)
        pump()
    pump(2)
    text = "".join(committed)
    if text != EXPECTED:
        sys.exit(f"FAIL: typed 'nihongo', expected {EXPECTED!r}, committed {text!r}")
    print(f"OK: {framework} typed and committed {text}")


if __name__ == "__main__":
    if len(sys.argv) != 2 or sys.argv[1] not in ("ibus", "fcitx5"):
        sys.exit(__doc__)
    main(sys.argv[1])
