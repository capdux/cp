// cap_cp/src/nativeBuilder.cp
// Stage 6 Standalone Native CP Builder, Runner, Test Runner, Bench & Fuzz Engine.
// 100% independent of legacy Zig `cap` — directly orchestrates `/root/.cap/bin/cpc --emit-dir` + `zig build-exe`.
// Strict-RAII compliant (zero raw manual heap allocations).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists } from "cap:fs";
import { parseManifest, deinitBytesVec } from "./manifest.cp";
import {
    joinPath2,
    ensureDir,
    readFileOwned,
    listDirEntries,
} from "./fastfs.cp";

pub err BuilderError {
    OutOfMemory,
    IoFailed,
    TranspileFailed,
    CompileFailed,
    ExecutionFailed,
    EntryNotFound,
}

pub struct BuildOptions {
    pub release: bool,
    pub force: bool,
    pub nest: bool,
    pub emit_dir: []const u8,
    pub out_bin: []const u8,
    pub link_libs: []const u8,
}

pub fn defaultBuildOptions(): BuildOptions {
    return BuildOptions{
        release: false,
        force: false,
        nest: false,
        emit_dir: ".cap/zig",
        out_bin: "bin/app",
        link_libs: "",
    };
}

@c {
    fn system(command: [*c]const u8): c_int;
}

fn runShellCode(alloc: std.mem.Allocator, cmd: []const u8): i32!BuilderError {
    let buf = OwnedBytes.init(alloc);
    buf.appendSlice(cmd) catch return BuilderError.OutOfMemory;
    buf.appendByte(0) catch return BuilderError.OutOfMemory;
    return unsafe { system(@ptrCast(buf.asSlice().ptr)) };
}

/// Transpiles `entry_cp` via `/root/.cap/bin/cpc --emit-dir` and compiles native binary via `zig build-exe`.
pub fn buildSingleCp(
    alloc: std.mem.Allocator,
    entry_cp: []const u8,
    opts: BuildOptions,
): OwnedBytes!BuilderError {
    if (!exists(entry_cp)) return BuilderError.EntryNotFound;

    ensureDir(alloc, opts.emit_dir) catch return BuilderError.IoFailed;

    // Ensure parent dir of out_bin exists
    let last_slash: usize? = null;
    let i: usize = 0;
    while (i < opts.out_bin.len) : (i += 1) {
        if (opts.out_bin[i] == '/') last_slash = i;
    }
    if (last_slash != null && last_slash.? > 0) {
        ensureDir(alloc, opts.out_bin[0..last_slash.?]) catch return BuilderError.IoFailed;
    }

    // 1. Transpile CP -> modular Zig via `cpc --emit-dir`
    let cpc_cmd = OwnedBytes.init(alloc);
    cpc_cmd.appendFmt("/root/.cap/bin/cpc --emit-dir '{s}'", .{opts.emit_dir}) catch return BuilderError.OutOfMemory;
    if (opts.force) cpc_cmd.appendSlice(" --force") catch return BuilderError.OutOfMemory;
    if (opts.nest) cpc_cmd.appendSlice(" --nest") catch return BuilderError.OutOfMemory;
    cpc_cmd.appendFmt(" '{s}'", .{entry_cp}) catch return BuilderError.OutOfMemory;

    const rc_cpc = runShellCode(alloc, cpc_cmd.asSlice())?;
    if (rc_cpc != 0) return BuilderError.TranspileFailed;

    const entry_zig = joinPath2(alloc, opts.emit_dir, "__cp_entry.zig") catch return BuilderError.OutOfMemory;
    if (!exists(entry_zig.asSlice())) return BuilderError.TranspileFailed;

    // 2. Compile modular Zig -> native executable via `zig build-exe`
    const opt_flag: []const u8 = if (opts.release) "-O ReleaseFast" else "-O Debug";
    let zig_cmd = OwnedBytes.init(alloc);
    zig_cmd.appendFmt(
        "zig build-exe '{s}' {s} -lc {s} -femit-bin='{s}'",
        .{ entry_zig.asSlice(), opt_flag, opts.link_libs, opts.out_bin },
    ) catch return BuilderError.OutOfMemory;

    const rc_zig = runShellCode(alloc, zig_cmd.asSlice())?;
    if (rc_zig != 0) return BuilderError.CompileFailed;

    let out = OwnedBytes.init(alloc);
    out.appendSlice(opts.out_bin) catch return BuilderError.OutOfMemory;
    return out;
}

/// Builds a project rooted at `project_root` reading `cap.json` (`main` / `build.entry`, `build.out_dir`).
pub fn buildProjectNative(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    release: bool,
    force: bool,
    nest: bool,
): OwnedBytes!BuilderError {
    let entry_rel: []const u8 = "src/main.cp";
    let bin_name: []const u8 = "app";

    const mf_path = joinPath2(alloc, project_root, "cap.json") catch return BuilderError.OutOfMemory;
    let raw_opt: OwnedBytes? = null;
    if (exists(mf_path.asSlice())) {
        raw_opt = readFileOwned(alloc, mf_path.asSlice()) catch null;
    }
    defer {
        if (raw_opt != null) {
            let tmp = raw_opt.?;
            tmp.~init();
        }
    }
    if (raw_opt != null) {
        const mf_opt = parseManifest(alloc, raw_opt.?.asSlice()) catch null;
        if (mf_opt != null) {
            let mf = mf_opt.?;
            defer mf.~init();
            if (mf.name.asSlice().len > 0) {
                // Copy name to local buffer for bin path
                let bn = OwnedBytes.init(alloc);
                bn.appendSlice(mf.name.asSlice()) catch return BuilderError.OutOfMemory;
                const entry_abs = joinPath2(alloc, project_root, entry_rel) catch return BuilderError.OutOfMemory;
                const emit_abs = joinPath2(alloc, project_root, ".cap/zig") catch return BuilderError.OutOfMemory;
                const bin_dir = joinPath2(alloc, project_root, "bin") catch return BuilderError.OutOfMemory;
                const out_abs = joinPath2(alloc, bin_dir.asSlice(), bn.asSlice()) catch return BuilderError.OutOfMemory;
                return buildSingleCp(alloc, entry_abs.asSlice(), BuildOptions{
                    release: release,
                    force: force,
                    nest: nest,
                    emit_dir: emit_abs.asSlice(),
                    out_bin: out_abs.asSlice(),
                    link_libs: "",
                });
            }
        }
    }

    const entry_abs = joinPath2(alloc, project_root, entry_rel) catch return BuilderError.OutOfMemory;
    const emit_abs = joinPath2(alloc, project_root, ".cap/zig") catch return BuilderError.OutOfMemory;
    const bin_dir = joinPath2(alloc, project_root, "bin") catch return BuilderError.OutOfMemory;
    const out_abs = joinPath2(alloc, bin_dir.asSlice(), bin_name) catch return BuilderError.OutOfMemory;
    return buildSingleCp(alloc, entry_abs.asSlice(), BuildOptions{
        release: release,
        force: force,
        nest: nest,
        emit_dir: emit_abs.asSlice(),
        out_bin: out_abs.asSlice(),
        link_libs: "",
    });
}

/// Compiles and executes a single `.cp` file directly (for `cap foo.cp`).
pub fn runCpFileNative(alloc: std.mem.Allocator, file_path: []const u8): bool!BuilderError {
    const out_bin = "/tmp/cap_cp_run_tmp_bin";
    const built = buildSingleCp(alloc, file_path, BuildOptions{
        release: false,
        force: false,
        nest: false,
        emit_dir: "/tmp/cap_cp_run_emit",
        out_bin: out_bin,
        link_libs: "",
    })?;
    let exec_cmd = OwnedBytes.init(alloc);
    exec_cmd.appendFmt("'{s}'", .{built.asSlice()}) catch return BuilderError.OutOfMemory;
    const rc = runShellCode(alloc, exec_cmd.asSlice())?;
    return rc == 0;
}

/// Compiles and runs a single CP test file natively via `cpc --emit-dir` + `zig build-exe` (zero legacy `cap`!).
pub fn runTestFileNative(
    alloc: std.mem.Allocator,
    test_file: []const u8,
    work_dir: []const u8,
): bool!BuilderError {
    const emit_dir = joinPath2(alloc, work_dir, ".cap/test-native") catch return BuilderError.OutOfMemory;
    const out_bin = joinPath2(alloc, work_dir, ".cap/test-native/test_bin") catch return BuilderError.OutOfMemory;
    const built = buildSingleCp(alloc, test_file, BuildOptions{
        release: false,
        force: false,
        nest: false,
        emit_dir: emit_dir.asSlice(),
        out_bin: out_bin.asSlice(),
        link_libs: "",
    })?;
    let exec_cmd = OwnedBytes.init(alloc);
    exec_cmd.appendFmt("'{s}'", .{built.asSlice()}) catch return BuilderError.OutOfMemory;
    const rc = runShellCode(alloc, exec_cmd.asSlice())?;
    return rc == 0;
}

/// Discovers and executes all `test*.cp` files in `test_dir` (or runs `target` directly if it ends with `.cp`).
pub fn runTestSuiteNative(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    target: []const u8,
): struct { passed: usize, failed: usize }!BuilderError {
    if (target.len > 0 && std.mem.endsWith(u8, target, ".cp")) {
        const ok = runTestFileNative(alloc, target, project_root) catch false;
        return .{ passed: if (ok) 1 else 0, failed: if (ok) 0 else 1 };
    }

    const search_dir = if (target.len > 0)
        joinPath2(alloc, project_root, target) catch return BuilderError.OutOfMemory
    else
        joinPath2(alloc, project_root, "test") catch return BuilderError.OutOfMemory;

    let entries = listDirEntries(alloc, search_dir.asSlice()) catch return .{ passed: 0, failed: 0 };
    defer deinitBytesVec(&entries);

    let passed: usize = 0;
    let failed: usize = 0;
    let i: usize = 0;
    while (i < entries.items.len) : (i += 1) {
        const nm = entries.items[i].asSlice();
        if (!std.mem.startsWith(u8, nm, "test") || !std.mem.endsWith(u8, nm, ".cp")) continue;
        const full = joinPath2(alloc, search_dir.asSlice(), nm) catch continue;
        const ok = runTestFileNative(alloc, full.asSlice(), project_root) catch false;
        if (ok) {
            passed += 1;
        } else {
            failed += 1;
        }
    }
    return .{ passed: passed, failed: failed };
}

/// Runs a `.cap` bundle via `capdux run` (matching legacy `capdux_proxy.zig`).
pub fn proxyCapduxRun(alloc: std.mem.Allocator, cap_file: []const u8): bool!BuilderError {
    let cmd = OwnedBytes.init(alloc);
    cmd.appendFmt("capdux run '{s}'", .{cap_file}) catch return BuilderError.OutOfMemory;
    const rc = runShellCode(alloc, cmd.asSlice())?;
    return rc == 0;
}
