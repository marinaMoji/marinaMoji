#!/usr/bin/env python3
"""Talks to a running mozc_server, for upgrade_test_deb.sh.

Run as the user who owns the server. Only the few protocol fields used here are
encoded by hand, so no protobuf package is needed. Field numbers are from
src/protocol/commands.proto, config.proto and user_dictionary_storage.proto.

  write-dictionary   create a user dictionary holding one made-up word
  set-config         change a setting from its default
  check              the word converts and the setting is still there
  shutdown           stop the server
"""

import os
import socket
import sys
import time

PROFILE = os.path.expanduser("~/.config/marinamoji")
ROMAJI = "nupenupe"  # reads "ぬぺぬぺ", which no system dictionary has
READING = "ぬぺぬぺ"
WORD = "移行試験語"

CREATE_SESSION, SEND_KEY, GET_CONFIG, SET_CONFIG, SHUTDOWN = 1, 3, 6, 7, 9
KEY_ON, KEY_SPACE = 2, 4
PUNCTUATION_METHOD, COMMA_PERIOD = 45, 1


def varint(value):
    out = bytearray()
    while value > 0x7F:
        out.append(value & 0x7F | 0x80)
        value >>= 7
    out.append(value)
    return bytes(out)


def field(number, value):
    """Encodes an int as a varint field, bytes or str as a length-delimited one."""
    if isinstance(value, int):
        return varint(number << 3) + varint(value)
    if isinstance(value, str):
        value = value.encode()
    return varint(number << 3 | 2) + varint(len(value)) + value


def decode(data):
    """Returns {field number: last value} for one message."""

    def read(pos):
        value = shift = 0
        while True:
            byte = data[pos]
            pos += 1
            value |= (byte & 0x7F) << shift
            shift += 7
            if byte < 0x80:
                return value, pos

    fields, pos = {}, 0
    while pos < len(data):
        tag, pos = read(pos)
        number, wire = tag >> 3, tag & 7
        if wire == 0:
            fields[number], pos = read(pos)
        elif wire == 2:
            size, pos = read(pos)
            fields[number], pos = data[pos : pos + size], pos + size
        elif wire in (1, 5):
            pos += 8 if wire == 1 else 4
        elif wire not in (3, 4):  # group markers: read through their contents
            raise ValueError(f"unknown wire type {wire}")
    return fields


def call(request):
    """Sends one commands.Input and returns the serialized commands.Output."""
    deadline = time.time() + 30
    while True:
        try:
            with open(os.path.join(PROFILE, ".session.ipc"), "rb") as f:
                key = decode(f.read())[1].decode()
            with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as s:
                s.settimeout(30)
                # Abstract socket: the leading "/" is replaced by NUL.
                s.connect(f"\0tmp/.mozc.{key}.session")
                s.sendall(request)
                s.shutdown(socket.SHUT_WR)
                return b"".join(iter(lambda: s.recv(65536), b""))
        except (OSError, KeyError):
            if time.time() > deadline:
                raise
            time.sleep(0.5)


def main(action):
    if action == "write-dictionary":
        entry = field(1, READING) + field(2, WORD) + field(5, 1)  # pos: noun
        dictionary = field(1, 1) + field(3, "upgrade test") + field(4, entry)
        os.makedirs(PROFILE, mode=0o700, exist_ok=True)
        with open(os.path.join(PROFILE, "user_dictionary.db"), "wb") as f:
            f.write(field(2, dictionary))
    elif action == "set-config":
        config = field(PUNCTUATION_METHOD, COMMA_PERIOD)
        call(field(1, SET_CONFIG) + field(5, config))
    elif action == "check":
        config = decode(decode(call(field(1, GET_CONFIG)))[9])
        if config.get(PUNCTUATION_METHOD) != COMMA_PERIOD:
            sys.exit("FAIL: the changed setting is gone")
        session = decode(call(field(1, CREATE_SESSION)))[1]

        def send(key):
            return call(field(1, SEND_KEY) + field(2, session) + field(3, key))

        send(field(3, KEY_ON))
        for char in ROMAJI:
            output = send(field(1, ord(char)))
        if READING.encode() not in output:
            sys.exit("FAIL: typing did not produce the reading")
        output = send(field(3, KEY_SPACE))
        if WORD.encode() not in output:
            sys.exit("FAIL: the user dictionary word was not offered")
        print("OK: the setting is kept and the user dictionary word converts")
    elif action == "shutdown":
        try:
            call(field(1, SHUTDOWN))
        except OSError:
            pass
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) == 2 else "")
