# Bazel stand-ins for Debian's packaged libraries

`debian/rules` points each Bazel module here with `--override_module`, so the
build uses Debian's `-dev` packages and never downloads anything. These files
do not affect any other build of marinaMoji.

Most are adapted from Debian's `mozc` source package (3.35.6354+ds1-0.1~exp1,
`debian/third_party/`; BSD-3-Clause, see `debian/copyright`). Added here:
`libsodium/`, working `gtest/` and `google_benchmark/` stand-ins, and the extra
Abseil targets and libraries marinaMoji needs.

When a build reports a missing `@module//package:target`, add an alias to the
matching stand-in.
