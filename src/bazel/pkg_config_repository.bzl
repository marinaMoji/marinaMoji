# Copyright 2010-2021, Google Inc.
# All rights reserved.
#
# Redistribution and use in source and binary forms, with or without
# modification, are permitted provided that the following conditions are
# met:
#
#     * Redistributions of source code must retain the above copyright
# notice, this list of conditions and the following disclaimer.
#     * Redistributions in binary form must reproduce the above
# copyright notice, this list of conditions and the following disclaimer
# in the documentation and/or other materials provided with the
# distribution.
#     * Neither the name of Google Inc. nor the names of its
# contributors may be used to endorse or promote products derived from
# this software without specific prior written permission.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
# "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
# LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
# A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
# OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
# SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
# LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
# DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
# THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
# (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
# OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

"""Repository rule for Linux libraries configured by `pkg-config`.

Note, this rule supports only necessary functionaries of pkg-config for Mozc.
Generated `BUILD.bazel` is available at `bazel-src/external/<repository_name>`.

## Example of usage
```:WORKSPACE.bazel
pkg_config_repository(
  name = "ibus",
  exec_os = ["linux"],  # or "mac", "windows", "freebsd", etc.
  packages = ["glib-2.0", "gobject-2.0", "ibus-1.0"],
)
```

```:BUILD.bazel
cc_library(
    name = "ibus_client",
    deps = [
        "@ibus//:ibus",
        ...
    ],
    ...
)
```
"""

BUILD_TEMPLATE = """
load("@rules_cc//cc:cc_library.bzl", "cc_library")

package(
    default_visibility = ["//visibility:public"],
)

cc_library(
    name = "{name}",
    hdrs = glob([
        {hdrs}
    ], allow_empty = True),
    copts = [
        {copts}
    ],
    includes = [
        {includes}
    ],
    linkopts = [
        {linkopts}
    ],
)
"""

BUILD_EMPTY_TEMPLATE = """
load("@rules_cc//cc:cc_library.bzl", "cc_library")

package(
    default_visibility = ["//visibility:public"],
)

cc_library(
    name = "{name}",
)
"""

EXPORTS_FILES_TEMPLATE = """
exports_files(glob(["libexec/*"], allow_empty=True))
"""

def _exec_pkg_config(repo_ctx, flags):
    binary = repo_ctx.which("pkg-config")
    if not binary:
        fail("pkg-config binary is not found in PATH")

    result = repo_ctx.execute([binary] + flags + repo_ctx.attr.packages)
    if result.return_code != 0:
        fail("pkg-config failed for packages %s:\n%s" % (repo_ctx.attr.packages, result.stderr))

    # Use whitespace splitting so empty output and repeated whitespace do not
    # become empty flags in the generated BUILD file.
    items = [item for item in result.stdout.strip().split(" ") if item]
    uniq_items = sorted({key: None for key in items}.keys())
    return uniq_items

def _get_possible_pc_files(repo_ctx):
    """
    Get all possible .pc file paths for the given packages in pkg-config search
    paths.
    """
    binary = repo_ctx.which("pkg-config")
    if not binary:
        return []

    pc_path_sep = ":"
    dir_sep = "/"
    if repo_ctx.os.name.lower().startswith("win"):
        pc_path_sep = ";"
        dir_sep = "\\"

    pc_file_search_paths = []

    pc_file_search_paths_env = repo_ctx.getenv("PKG_CONFIG_PATH")
    if pc_file_search_paths_env:
        pc_file_search_paths.extend(pc_file_search_paths_env.split(pc_path_sep))

    result = repo_ctx.execute([binary, "--variable=pc_path", "pkg-config"])
    if result.return_code == 0:
        pc_path = result.stdout.strip()
        pc_file_search_paths.extend(pc_path.split(pc_path_sep))

    pc_files = []
    for path in pc_file_search_paths:
        if not path:
            continue
        for package in repo_ctx.attr.packages:
            pc_file = path + dir_sep + package + ".pc"
            pc_files.append(pc_file)
    return pc_files

def _make_strlist(list):
    if not list:
        return ""
    return "\"" + "\",\n        \"".join(list) + "\""

def _symlinks(repo_ctx, paths):
    # Symlink individual header files rather than whole directories.
    # Bazel's glob() does not reliably traverse a directory that is itself a
    # symlink pointing outside the repository, which otherwise makes hdrs
    # resolve to an empty list (and <ibus.h> "disappear") even though the
    # package is installed. Mirroring the real directory structure with
    # per-file symlinks keeps every intermediate directory a genuine
    # directory, so glob() traverses it normally.
    find_binary = repo_ctx.which("find")
    if not find_binary:
        print("find is not found")  # buildifier: disable=print
        return
    for path in paths:
        abs_path = "/" + path
        result = repo_ctx.execute([find_binary, abs_path, "-type", "f"])
        if result.return_code != 0:
            print(
                # buildifier: disable=print
                "find failed for %s (exit %d): %s" %
                (abs_path, result.return_code, result.stderr),
            )
            continue
        for file in [f for f in result.stdout.splitlines() if f]:
            rel_file = file[1:] if file.startswith("/") else file
            if repo_ctx.path(rel_file).exists:
                continue
            repo_ctx.symlink(file, rel_file)

def _pkg_config_repository_impl(repo_ctx):
    # In bzlmod, repo_ctx.attr.name has a prefix like "_main~_repo_rules~ibus".
    # Note also that Bazel 8.0+ uses "+" instead of "~".
    # https://github.com/bazelbuild/bazel/issues/23127
    name = repo_ctx.attr.name.replace("~", "+").split("+")[-1]

    current_os = repo_ctx.os.name.lower()
    is_supported = any([current_os.startswith(os_name.lower()) for os_name in repo_ctx.attr.exec_os])

    # If the current host OS is not supported, generate an empty BUILD file and return early.
    if not is_supported:
        repo_ctx.file("BUILD.bazel", BUILD_EMPTY_TEMPLATE.format(name = name))
        return

    # Register all possible .pc files for watching to trigger repository
    # reevaluation.
    # This includes files that don't exist yet but might be created later
    # (e.g., when a new package is installed).
    pc_files = _get_possible_pc_files(repo_ctx)
    for pc_file in pc_files:
        repo_ctx.watch(pc_file)

    include_flags = _exec_pkg_config(repo_ctx, ["--cflags-only-I"])

    # If the include flags are empty, pkg-config will be re-executed with
    # the --keep-system-cflags option added. Typically, -I/usr/include is
    # returned, enabling bazel to recognize packages as valid even when
    # pkg-config does not output cflags with standard options.
    if not include_flags or include_flags[0] == "":
        include_flags = _exec_pkg_config(
            repo_ctx,
            ["--cflags-only-I", "--keep-system-cflags"],
        )

    includes = [
        item[2:]
        for item in include_flags
        if item.startswith("-I") and len(item) > 2
    ]

    # Some .pc files report paths such as /usr/lib64/pkgconfig/../../include
    # (dbus-1 on Fedora), and glob() rejects ".." segments.
    includes = [str(repo_ctx.path(item).realpath) if ".." in item else item for item in includes]
    includes = [item[1:] if item.startswith("/") else item for item in includes]
    _symlinks(repo_ctx, includes)
    data = {
        "name": name,
        "hdrs": _make_strlist([item + "/**" for item in includes]),
        "copts": _make_strlist(_exec_pkg_config(repo_ctx, ["--cflags-only-other"])),
        "includes": _make_strlist(includes),
        "linkopts": _make_strlist(_exec_pkg_config(repo_ctx, ["--libs-only-l"])),
    }
    build_file_data = BUILD_TEMPLATE.format(**data)

    libexecdir = _exec_pkg_config(repo_ctx, ["--variable=libexecdir"])
    if len(libexecdir) == 1:
        repo_ctx.symlink(libexecdir[0], "libexec")
        build_file_data += EXPORTS_FILES_TEMPLATE

    repo_ctx.file("BUILD.bazel", build_file_data)

pkg_config_repository = repository_rule(
    implementation = _pkg_config_repository_impl,
    configure = True,
    local = True,
    attrs = {
        "exec_os": attr.string_list(default = ["linux"]),
        "packages": attr.string_list(),
    },
)
