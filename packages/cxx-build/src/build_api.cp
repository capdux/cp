// Top-level `cxx_build::bridge` / `cxx_build::bridges` driver and `CcBuildPlan` builder.
// Coordinates parsing, typechecking, C++ `.h`/`.cc` emission, `rust/cxx.h` generation,
// include directory planning, Cargo directives, and C++ compiler invocation flags.
// 1:1 port of dtolnay/cxx gen/build/src/lib.rs.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { CodegenOpt, GeneratedCode, generateFromSource } from "./bridge_write.cp";
import { RuntimeHeaderConfig, generateCxxRuntimeHeaderAlloc } from "./bridge_runtime_hdr.cp";
import { BuildCfg, BuildTarget, DependencyHeaders } from "./build_cfg.cp";
import { CargoDirectives, GeneratedFileArtifact, OutLayout } from "./build_cargo.cp";

pub struct BridgeSourceInput {
    pub rel_path: []const u8;
    pub rust_source: []const u8;
}

pub struct CcBuildPlan {
    pub target: BuildTarget;
    pub include_dirs: std.ArrayList([]u8);
    pub cpp_files: std.ArrayList([]u8);
    pub flags: std.ArrayList([]u8);
    pub artifacts: std.ArrayList(GeneratedFileArtifact);
    pub cargo: CargoDirectives;
    pub total_structs: usize;
    pub total_enums: usize;
    pub total_cxx_fns: usize;
    pub total_rust_fns: usize;

    pub static fn init(alloc: std.mem.Allocator, target_triple: []const u8): !CcBuildPlan {
        return CcBuildPlan{
            .target = try BuildTarget.fromTriple(alloc, target_triple),
            .include_dirs = std.ArrayList([]u8).empty,
            .cpp_files = std.ArrayList([]u8).empty,
            .flags = std.ArrayList([]u8).empty,
            .artifacts = std.ArrayList(GeneratedFileArtifact).empty,
            .cargo = CargoDirectives.init(),
            .total_structs = 0,
            .total_enums = 0,
            .total_cxx_fns = 0,
            .total_rust_fns = 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.target.deinit(alloc);
        for (d of _.include_dirs.items) unsafe { alloc.free(d); }
        _.include_dirs.deinit(alloc);
        for (f of _.cpp_files.items) unsafe { alloc.free(f); }
        _.cpp_files.deinit(alloc);
        for (fl of _.flags.items) unsafe { alloc.free(fl); }
        _.flags.deinit(alloc);
        for (*a of _.artifacts.items) a.deinit(alloc);
        _.artifacts.deinit(alloc);
        _.cargo.deinit(alloc);
    }

    pub fn addIncludeDir(*_, alloc: std.mem.Allocator, dir: []const u8): !void {
        for (existing of _.include_dirs.items) {
            if (std.mem.eql(u8, existing, dir)) return;
        }
        try _.include_dirs.append(alloc, try unsafe { alloc.dupe(u8, dir) });
    }

    pub fn addCppFile(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        try _.cpp_files.append(alloc, try unsafe { alloc.dupe(u8, path) });
    }

    pub fn addFlag(*_, alloc: std.mem.Allocator, flag: []const u8): !void {
        try _.flags.append(alloc, try unsafe { alloc.dupe(u8, flag) });
    }

    pub fn addArtifact(*_, alloc: std.mem.Allocator, path: []const u8, content: []const u8, is_header: bool): !void {
        try _.artifacts.append(alloc, GeneratedFileArtifact{
            .path = try unsafe { alloc.dupe(u8, path) },
            .content = try unsafe { alloc.dupe(u8, content) },
            .is_header = is_header,
        });
    }

    pub fn findArtifact(*_, path_suffix: []const u8): (*const GeneratedFileArtifact)? {
        let i: usize = 0;
        while (i < _.artifacts.items.len) {
            if (std.mem.endsWith(u8, _.artifacts.items[i].path, path_suffix)) {
                return &_.artifacts.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn formatCompilerCommandAlloc(alloc: std.mem.Allocator, compiler: []const u8): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice(compiler);
        for (fl of _.flags.items) {
            try buf.appendByte(' ');
            try buf.appendSlice(fl);
        }
        for (inc of _.include_dirs.items) {
            const flag = try _.target.includeDirFlagAlloc(alloc, inc);
            defer { unsafe { alloc.free(flag); } }
            try buf.appendByte(' ');
            try buf.appendSlice(flag);
        }
        for (src of _.cpp_files.items) {
            try buf.appendByte(' ');
            try buf.appendSlice(src);
        }
        return try buf.toOwnedSlice();
    }
}

pub fn buildBridges(
    alloc: std.mem.Allocator,
    out_dir: []const u8,
    pkg_name: []const u8,
    target_triple: []const u8,
    cfg: BuildCfg,
    deps: DependencyHeaders,
    inputs: []const BridgeSourceInput,
): !CcBuildPlan {
    let plan = try CcBuildPlan.init(alloc, target_triple);
    errdefer plan.deinit(alloc);

    let layout = try OutLayout.fromOutDir(alloc, out_dir, pkg_name);
    defer layout.deinit(alloc);

    const std_flag = try plan.target.cppStdFlagAlloc(alloc, cfg.cxx_std);
    defer { unsafe { alloc.free(std_flag); } }
    try plan.addFlag(alloc, std_flag);

    try plan.addIncludeDir(alloc, layout.include_dir);
    try plan.addIncludeDir(alloc, layout.crate_dir);
    try plan.cargo.exportIncludeDir(alloc, layout.include_dir);

    for (d of cfg.exported_header_dirs.items) {
        try plan.addIncludeDir(alloc, d.path);
    }
    for (dep of deps.items.items) {
        try plan.addIncludeDir(alloc, dep.include_dir);
    }

    // Emit `rust/cxx.h`
    const rt_hdr = try generateCxxRuntimeHeaderAlloc(alloc, RuntimeHeaderConfig.default());
    defer { unsafe { alloc.free(rt_hdr); } }
    try plan.addArtifact(alloc, layout.rust_cxx_h_path, rt_hdr, true);

    const prefix = if (cfg.include_prefix.len > 0) cfg.include_prefix else pkg_name;

    for (inp of inputs) {
        try plan.cargo.rerunIfChanged(alloc, inp.rel_path);

        let opt = CodegenOpt.default();
        defer opt.deinit(alloc);
        opt.doxygen = cfg.doxygen;
        if (ann := cfg.cxx_impl_annotations) {
            try opt.setAnnotations(alloc, ann);
        }

        let gen = try generateFromSource(alloc, inp.rust_source, opt);
        defer gen.deinit(alloc);

        const hdr_path = try layout.headerPathForBridgeAlloc(alloc, prefix, inp.rel_path);
        defer { unsafe { alloc.free(hdr_path); } }
        const src_path = try layout.sourcePathForBridgeAlloc(alloc, prefix, inp.rel_path);
        defer { unsafe { alloc.free(src_path); } }

        try plan.addArtifact(alloc, hdr_path, gen.header, true);
        try plan.addArtifact(alloc, src_path, gen.implementation, false);
        try plan.addCppFile(alloc, src_path);

        plan.total_structs += gen.struct_count;
        plan.total_enums += gen.enum_count;
        plan.total_cxx_fns += gen.cxx_fn_count;
        plan.total_rust_fns += gen.rust_fn_count;
    }

    return plan;
}

pub fn bridge(
    alloc: std.mem.Allocator,
    out_dir: []const u8,
    pkg_name: []const u8,
    rel_path: []const u8,
    rust_source: []const u8,
): !CcBuildPlan {
    let cfg = try BuildCfg.init(alloc);
    defer cfg.deinit(alloc);
    let deps = DependencyHeaders.init();
    defer deps.deinit(alloc);
    const inputs: [1]BridgeSourceInput = [
        BridgeSourceInput{ .rel_path = rel_path, .rust_source = rust_source },
    ];
    return try buildBridges(alloc, out_dir, pkg_name, "x86_64-unknown-linux-gnu", cfg, deps, &inputs);
}
