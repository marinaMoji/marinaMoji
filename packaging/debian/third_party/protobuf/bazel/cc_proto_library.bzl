def cc_proto_library(name, deps = [], **kwargs):
    pkg = native.package_name()
    all_protos = native.glob(["*.proto"])

    all_codegen_target = "_{}_all_codegen".format(pkg.replace("/", "_"))
    all_lib_target = "_{}_all_libs".format(pkg.replace("/", "_"))

    # Define one rule to apply protoc
    if not native.existing_rule(all_codegen_target):
        outs = []
        for p in all_protos:
            base = p.replace(".proto", "")
            outs.append(base + ".pb.cc")
            outs.append(base + ".pb.h")

        native.genrule(
            name = all_codegen_target,
            srcs = all_protos,
            outs = outs,
            cmd = "/usr/bin/protoc -I. --cpp_out=$(GENDIR) " + " ".join(["{}/{}".format(pkg, p) for p in all_protos]),
        )

    # Compile as all-in-one cc_library
    if not native.existing_rule(all_lib_target):
        srcs = []
        hdrs = []
        for p in all_protos:
            base = p.replace(".proto", "")
            srcs.append(base + ".pb.cc")
            hdrs.append(base + ".pb.h")

        native.cc_library(
            name = all_lib_target,
            srcs = srcs,
            hdrs = hdrs,
            copts = ["-I$(GENDIR)"],
            visibility = ["//visibility:public"],
            deps = ["@@protobuf~//:protobuf"],
        )

    if name != all_lib_target:
        native.alias(
            name = name,
            actual = ":" + all_lib_target,
            visibility = ["//visibility:public"],
        )
