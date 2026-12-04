def _dummy_repo_impl(rctx):
    rctx.file("WORKSPACE", "")
    rctx.file("BUILD.bazel", "")

dummy_repo = repository_rule(implementation = _dummy_repo_impl)

def _dummy_ext_impl(ctx):
    dummy_repo(name = "androidndk")

configure_tag = tag_class(
    attrs = {
        "api_level": attr.int(default = 21),
        "ndk_version": attr.string(default = ""),
        "build_tools_version": attr.string(default = ""),
        "path": attr.string(default = ""),
    }
)

android_ndk_repository_extension = module_extension(
    implementation = _dummy_ext_impl,
    tag_classes = {"configure": configure_tag},
)
