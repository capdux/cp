// `cc::Build`-compatible C++ compiler driver abstraction, Cargo environment parser,
// incremental build fingerprint calculator, and multi-compiler flag translator.
// 1:1 port of dtolnay/cxx `gen/build/src/{cargo,lib,out,target}.rs` builder workflows.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { BuildTarget, TargetFamily } from "./build_cfg.cp";
import { CppCompilerKind, detectCompilerFromName } from "./bridge_fs_and_diagnostics.cp";

pub struct DefineMacro {
    pub name: []u8;
    pub value: ([]u8)?;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        if (v := _.value) unsafe { alloc.free(v); }
    }
}

pub struct CcArgs {
    pub vec: ManagedVec<[]u8>;
    pub items: [][]u8;

    pub static fn init(alloc: std.mem.Allocator): CcArgs {
        return CcArgs{
            .vec = ManagedVec<[]u8>.init(alloc),
            .items = &.{},
        };
    }

    pub fn push(*_, item: []u8): !void {
        try _.vec.push(item);
        _.items = _.vec.items;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.vec.deinit();
        _.items = &.{};
    }
}

pub struct CcBuilder {
    pub target: BuildTarget;
    pub compiler_kind: CppCompilerKind;
    pub files: ManagedVec<[]u8>;
    pub includes: ManagedVec<[]u8>;
    pub defines: ManagedVec<DefineMacro>;
    pub flags: ManagedVec<[]u8>;
    pub cpp_mode: bool;
    pub cxx_std: []u8;
    pub opt_level: u8;
    pub debug_info: bool;
    pub pic: bool;
    pub warnings: bool;
    pub extra_warnings: bool;
    pub warnings_into_errors: bool;
    pub static_crt: bool;

    pub static fn init(alloc: std.mem.Allocator, triple: []const u8, compiler_tool: []const u8): !CcBuilder {
        return CcBuilder{
            .target = try BuildTarget.fromTriple(alloc, triple),
            .compiler_kind = detectCompilerFromName(compiler_tool),
            .files = ManagedVec<[]u8>.init(alloc),
            .includes = ManagedVec<[]u8>.init(alloc),
            .defines = ManagedVec<DefineMacro>.init(alloc),
            .flags = ManagedVec<[]u8>.init(alloc),
            .cpp_mode = true,
            .cxx_std = try unsafe { alloc.dupe(u8, "c++17") },
            .opt_level = 0,
            .debug_info = true,
            .pic = true,
            .warnings = true,
            .extra_warnings = true,
            .warnings_into_errors = false,
            .static_crt = false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.target.deinit(alloc);
        for (f of _.files.items) unsafe { alloc.free(f); }
        _.files.deinit();
        for (i of _.includes.items) unsafe { alloc.free(i); }
        _.includes.deinit();
        for (*d of _.defines.items) d.deinit(alloc);
        _.defines.deinit();
        for (fl of _.flags.items) unsafe { alloc.free(fl); }
        _.flags.deinit();
        unsafe { alloc.free(_.cxx_std); }
    }

    pub fn file(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        try _.files.push(try unsafe { alloc.dupe(u8, path) });
    }

    pub fn include(*_, alloc: std.mem.Allocator, dir: []const u8): !void {
        for (existing of _.includes.items) {
            if (std.mem.eql(u8, existing, dir)) return;
        }
        try _.includes.push(try unsafe { alloc.dupe(u8, dir) });
    }

    pub fn define(*_, alloc: std.mem.Allocator, name: []const u8, val: ([]const u8)?): !void {
        try _.defines.push(DefineMacro{
            .name = try unsafe { alloc.dupe(u8, name) },
            .value = if (val != null) try unsafe { alloc.dupe(u8, val.?) } else null,
        });
    }

    pub fn flag(*_, alloc: std.mem.Allocator, fl: []const u8): !void {
        try _.flags.push(try unsafe { alloc.dupe(u8, fl) });
    }

    pub fn setStd(*_, alloc: std.mem.Allocator, std_ver: []const u8): !void {
        unsafe { alloc.free(_.cxx_std); }
        _.cxx_std = try unsafe { alloc.dupe(u8, std_ver) };
    }

    pub fn setOptLevel(*_, level: u8) {
        _.opt_level = level;
    }

    pub fn setDebug(*_, enabled: bool) {
        _.debug_info = enabled;
    }

    pub fn setWarningsIntoErrors(*_, enabled: bool) {
        _.warnings_into_errors = enabled;
    }

    pub fn buildArgsAlloc(alloc: std.mem.Allocator, output_lib_name: []const u8): !CcArgs {
        let args = CcArgs.init(alloc);
        errdefer {
            for (a of args.items) unsafe { alloc.free(a); }
            args.deinit(alloc);
        }

        const is_msvc = _.target.family == TargetFamily.WindowsMsvc || _.compiler_kind == CppCompilerKind.Msvc;

        if (_.cpp_mode) {
            const std_fl = try _.target.cppStdFlagAlloc(alloc, _.cxx_std);
            try args.push(std_fl);
        }

        if (is_msvc) {
            if (_.opt_level >= 2) {
                try args.push(try unsafe { alloc.dupe(u8, "/O2") });
            } else if (_.opt_level == 1) {
                try args.push(try unsafe { alloc.dupe(u8, "/O1") });
            } else {
                try args.push(try unsafe { alloc.dupe(u8, "/Od") });
            }
            if (_.debug_info) try args.push(try unsafe { alloc.dupe(u8, "/Z7") });
            if (_.warnings) try args.push(try unsafe { alloc.dupe(u8, "/W4") });
            if (_.warnings_into_errors) try args.push(try unsafe { alloc.dupe(u8, "/WX") });
            if (_.static_crt) {
                try args.push(try unsafe { alloc.dupe(u8, "/MT") });
            } else {
                try args.push(try unsafe { alloc.dupe(u8, "/MD") });
            }
            try args.push(try unsafe { alloc.dupe(u8, "/EHsc") });
        } else {
            const opt_s = try std.fmt.allocPrint(alloc, "-O{d}", .{_.opt_level});
            try args.push(opt_s);
            if (_.debug_info) try args.push(try unsafe { alloc.dupe(u8, "-g") });
            if (_.pic) try args.push(try unsafe { alloc.dupe(u8, "-fPIC") });
            if (_.warnings) try args.push(try unsafe { alloc.dupe(u8, "-Wall") });
            if (_.extra_warnings) try args.push(try unsafe { alloc.dupe(u8, "-Wextra") });
            if (_.warnings_into_errors) try args.push(try unsafe { alloc.dupe(u8, "-Werror") });
        }

        for (inc of _.includes.items) {
            const fl = try _.target.includeDirFlagAlloc(alloc, inc);
            try args.push(fl);
        }

        for (def of _.defines.items) {
            const prefix: []const u8 = if (is_msvc) "/D" else "-D";
            if (v := def.value) {
                const s = try std.fmt.allocPrint(alloc, "{s}{s}={s}", .{ prefix, def.name, v });
                try args.push(s);
            } else {
                const s = try std.fmt.allocPrint(alloc, "{s}{s}", .{ prefix, def.name });
                try args.push(s);
            }
        }

        for (fl of _.flags.items) {
            try args.push(try unsafe { alloc.dupe(u8, fl) });
        }

        for (f of _.files.items) {
            try args.push(try unsafe { alloc.dupe(u8, f) });
        }

        const out_flag = if (is_msvc)
            try std.fmt.allocPrint(alloc, "/Fe:{s}.lib", .{output_lib_name})
        else
            try std.fmt.allocPrint(alloc, "-o lib{s}.a", .{output_lib_name});
        try args.push(out_flag);

        return args;
    }
}

pub struct CargoBuildEnv {
    pub out_dir: []u8;
    pub target: []u8;
    pub host: []u8;
    pub pkg_name: []u8;
    pub manifest_dir: []u8;
    pub opt_level: u8;
    pub debug: bool;

    pub static fn synthetic(
        alloc: std.mem.Allocator,
        out_dir: []const u8,
        pkg_name: []const u8,
        target: []const u8,
    ): !CargoBuildEnv {
        return CargoBuildEnv{
            .out_dir = try unsafe { alloc.dupe(u8, out_dir) },
            .target = try unsafe { alloc.dupe(u8, target) },
            .host = try unsafe { alloc.dupe(u8, target) },
            .pkg_name = try unsafe { alloc.dupe(u8, pkg_name) },
            .manifest_dir = try unsafe { alloc.dupe(u8, ".") },
            .opt_level = 0,
            .debug = true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.out_dir); }
        unsafe { alloc.free(_.target); }
        unsafe { alloc.free(_.host); }
        unsafe { alloc.free(_.pkg_name); }
        unsafe { alloc.free(_.manifest_dir); }
    }

    pub fn isCrossCompiling(): bool {
        return !std.mem.eql(u8, _.target, _.host);
    }
}

/// Computes a deterministic 64-bit FNV-1a fingerprint over generated C++ source contents
/// for incremental build cache validation.
pub fn computeBuildFingerprint(parts: []const []const u8): u64 {
    let h: u64 = 14695981039346656037;
    for (p of parts) {
        for (b of p) {
            h ^= @as(u64, b);
            h *%= 1099511628211;
        }
        h ^= 0xFF;
        h *%= 1099511628211;
    }
    return h;
}
