// cap_cp/src/nativeBuilder.cp
// Stage 6 Standalone Native CP Builder, Runner, Test Runner, Bench & Fuzz Engine.
// 100% independent of legacy Zig `cap` — directly orchestrates `cpc --emit-dir` + `zig build-exe`.
// Strict-RAII compliant (zero raw manual heap allocations).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists, writeFileSync, remove, statSize } from "cap:fs";
import { parseManifest, deinitBytesVec } from "./manifest.cp";
import {
    joinPath2,
    ensureDir,
    readFileOwned,
    listDirEntries,
    resolveCpcBin,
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
    pub workers: []const u8,
}

pub fn defaultBuildOptions(): BuildOptions {
    return BuildOptions{
        release: false,
        force: false,
        nest: false,
        emit_dir: ".cap/zig",
        out_bin: "bin/app",
        link_libs: "",
        workers: "",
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

fn fnv1a32(data: []const u8): u32 {
    let h: u32 = 2166136261;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= @as(u32, data[i]);
        h = h *% 16777619;
    }
    return h;
}

fn fnv1a64Feed(state: u64, data: []const u8): u64 {
    let h: u64 = state;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= @as(u64, data[i]);
        h = h *% 1099511628211;
    }
    return h;
}

fn fnv1a64(data: []const u8): u64 {
    return fnv1a64Feed(14695981039346656037, data);
}

fn extractStem(path: []const u8): []const u8 {
    let base_start: usize = 0;
    let i: usize = 0;
    while (i < path.len) : (i += 1) {
        if (path[i] == '/') base_start = i + 1;
    }
    const base = path[base_start..];
    if (std.mem.endsWith(u8, base, ".cp")) return base[0 .. base.len - 3];
    return base;
}

fn isolatedBinPath(
    alloc: std.mem.Allocator,
    base_dir: []const u8,
    target_file: []const u8,
): OwnedBytes!BuilderError {
    const stem = extractStem(target_file);
    const h32 = fnv1a32(target_file);
    let name = OwnedBytes.init(alloc);
    name.appendFmt("{s}_{x:0>8}", .{ stem, h32 }) catch return BuilderError.OutOfMemory;
    const bins_dir = joinPath2(alloc, base_dir, "bins") catch return BuilderError.OutOfMemory;
    return joinPath2(alloc, bins_dir.asSlice(), name.asSlice()) catch return BuilderError.OutOfMemory;
}

fn readFileOrEmpty(alloc: std.mem.Allocator, path: []const u8): OwnedBytes {
    if (!exists(path)) return OwnedBytes.init(alloc);
    return readFileOwned(alloc, path) catch OwnedBytes.init(alloc);
}

fn parseEntryFromCpcOut(cpc_out: []const u8): ([]const u8)? {
    const marker: []const u8 = "entry=";
    const start_opt = std.mem.indexOf(u8, cpc_out, marker);
    if (start_opt == null) return null;
    const after = cpc_out[start_opt.? + marker.len ..];
    let end: usize = after.len;
    if (sp := std.mem.indexOf(u8, after, " (")) {
        end = sp;
    }
    let i: usize = 0;
    while (i < end) : (i += 1) {
        if (after[i] == '\n' || after[i] == '\r') {
            end = i;
            break;
        }
    }
    if (end == 0) return null;
    return after[0..end];
}

fn foldIncCacheModuleHash(
    alloc: std.mem.Allocator,
    state: u64,
    inc_cache: []const u8,
    abs_path: []const u8,
): u64 {
    let h = state;
    if (inc_cache.len == 0) return fnv1a64Feed(h, "|nocache");
    let key_pat = OwnedBytes.init(alloc);
    key_pat.appendFmt("\"{s}\":{{", .{abs_path}) catch return fnv1a64Feed(h, "|oom");
    const pos_opt = std.mem.indexOf(u8, inc_cache, key_pat.asSlice());
    if (pos_opt == null) return fnv1a64Feed(h, "|miss");
    const after_start = pos_opt.? + key_pat.asSlice().len;
    const win_end = if (after_start + 128 < inc_cache.len) after_start + 128 else inc_cache.len;
    const win = inc_cache[after_start..win_end];
    const ch_marker: []const u8 = "\"content_hash\":";
    const ch_opt = std.mem.indexOf(u8, win, ch_marker);
    if (ch_opt == null) return fnv1a64Feed(h, "|noch");
    let d_start = ch_opt.? + ch_marker.len;
    while (d_start < win.len && win[d_start] == ' ') : (d_start += 1) {}
    let d_end = d_start;
    while (d_end < win.len && win[d_end] >= '0' && win[d_end] <= '9') : (d_end += 1) {}
    h = fnv1a64Feed(h, "|ch=");
    h = fnv1a64Feed(h, win[d_start..d_end]);
    return h;
}

fn computeDepsHash(alloc: std.mem.Allocator, emit_dir: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    const manifest_path = joinPath2(alloc, emit_dir, ".cp_modular_manifest.txt") catch return h;
    const manifest = readFileOrEmpty(alloc, manifest_path.asSlice());
    const inc_path = joinPath2(alloc, emit_dir, ".cp_inc_cache.json") catch return h;
    const inc_cache = readFileOrEmpty(alloc, inc_path.asSlice());

    const mslice = manifest.asSlice();
    h = fnv1a64Feed(h, mslice);
    let pos: usize = 0;
    while (pos < mslice.len) {
        let nl = pos;
        while (nl < mslice.len && mslice[nl] != '\n') : (nl += 1) {}
        const line = std.mem.trim(u8, mslice[pos..nl], " \r\t");
        pos = if (nl < mslice.len) nl + 1 else mslice.len;
        if (!std.mem.startsWith(u8, line, "module=")) continue;
        const body = line["module=".len..];
        const arrow_opt = std.mem.indexOf(u8, body, " -> ");
        if (arrow_opt == null) continue;
        const abs_path = body[0..arrow_opt.?];
        const rel_zig = body[arrow_opt.? + 4 ..];
        h = foldIncCacheModuleHash(alloc, h, inc_cache.asSlice(), abs_path);
        const zig_full = joinPath2(alloc, emit_dir, rel_zig) catch continue;
        const sz = statSize(zig_full.asSlice());
        let sz_buf: [32]u8 = [0; 32];
        const sz_str = std.fmt.bufPrint(&sz_buf, "|sz={d}\n", .{sz}) catch "|sz=?\n";
        h = fnv1a64Feed(h, sz_str);
    }
    return h;
}

fn computeBuildStamp(
    alloc: std.mem.Allocator,
    entry_cp: []const u8,
    opts: BuildOptions,
    entry_zig_path: []const u8,
): OwnedBytes!BuilderError {
    const entry_bytes = readFileOrEmpty(alloc, entry_zig_path);
    const entry_hash = fnv1a64(entry_bytes.asSlice());

    const rt_path = joinPath2(alloc, opts.emit_dir, "__cp_runtime.zig") catch return BuilderError.OutOfMemory;
    const rt_bytes = readFileOrEmpty(alloc, rt_path.asSlice());
    const rt_hash = fnv1a64(rt_bytes.asSlice());

    const deps_hash = computeDepsHash(alloc, opts.emit_dir);

    let stamp = OwnedBytes.init(alloc);
    stamp.appendFmt(
        "v1\nentry_cp={s}\nrelease={d}\nnest={d}\nworkers={s}\nlink_libs={s}\nentry_zig={s}\nentry_zig_len={d}\nentry_zig_hash={x:0>16}\nruntime_len={d}\nruntime_hash={x:0>16}\ndeps_hash={x:0>16}\n",
        .{
            entry_cp,
            if (opts.release) @as(u8, 1) else @as(u8, 0),
            if (opts.nest) @as(u8, 1) else @as(u8, 0),
            opts.workers,
            opts.link_libs,
            entry_zig_path,
            entry_bytes.asSlice().len,
            entry_hash,
            rt_bytes.asSlice().len,
            rt_hash,
            deps_hash,
        },
    ) catch return BuilderError.OutOfMemory;
    return stamp;
}

/// Transpiles `entry_cp` via `cpc --emit-dir` and compiles native binary via `zig build-exe`.
/// Skips redundant `zig build-exe` when `!opts.force`, `cpc` reports `transpiled=0`, output binary
/// and entry Zig exist, and content-addressed `<out_bin>.stamp` matches completely.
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

    // 1. Transpile CP -> modular Zig via `cpc --emit-dir`, capturing stdout to `<out_bin>.cpc_out`
    let cpc_out_path = OwnedBytes.init(alloc);
    cpc_out_path.appendFmt("{s}.cpc_out", .{opts.out_bin}) catch return BuilderError.OutOfMemory;

    const cpc_bin = resolveCpcBin(alloc);
    let cpc_cmd = OwnedBytes.init(alloc);
    cpc_cmd.appendFmt("'{s}' --emit-dir '{s}'", .{ cpc_bin.asSlice(), opts.emit_dir }) catch return BuilderError.OutOfMemory;
    if (opts.force) cpc_cmd.appendSlice(" --force") catch return BuilderError.OutOfMemory;
    if (opts.nest) cpc_cmd.appendSlice(" --nest") catch return BuilderError.OutOfMemory;
    if (opts.workers.len > 0) {
        cpc_cmd.appendFmt(" --workers '{s}'", .{opts.workers}) catch return BuilderError.OutOfMemory;
    }
    cpc_cmd.appendFmt(" '{s}' > '{s}'", .{ entry_cp, cpc_out_path.asSlice() }) catch return BuilderError.OutOfMemory;

    const rc_cpc = runShellCode(alloc, cpc_cmd.asSlice())?;

    const cpc_out = readFileOrEmpty(alloc, cpc_out_path.asSlice());
    if (exists(cpc_out_path.asSlice())) {
        remove(cpc_out_path.asSlice());
    }
    if (cpc_out.asSlice().len > 0) {
        std.debug.print("{s}", .{cpc_out.asSlice()});
    }
    if (rc_cpc != 0) return BuilderError.TranspileFailed;

    let entry_zig = OwnedBytes.init(alloc);
    if (parsed_entry := parseEntryFromCpcOut(cpc_out.asSlice())) {
        if (exists(parsed_entry)) {
            entry_zig.appendSlice(parsed_entry) catch return BuilderError.OutOfMemory;
        }
    }
    if (entry_zig.asSlice().len == 0) {
        const wrapper_zig = joinPath2(alloc, opts.emit_dir, "__cp_entry.zig") catch return BuilderError.OutOfMemory;
        if (exists(wrapper_zig.asSlice())) {
            entry_zig.appendSlice(wrapper_zig.asSlice()) catch return BuilderError.OutOfMemory;
        } else {
            const stem = extractStem(entry_cp);
            let zig_name = OwnedBytes.init(alloc);
            zig_name.appendFmt("{s}.zig", .{stem}) catch return BuilderError.OutOfMemory;
            const single_zig = joinPath2(alloc, opts.emit_dir, zig_name.asSlice()) catch return BuilderError.OutOfMemory;
            if (!exists(single_zig.asSlice())) return BuilderError.TranspileFailed;
            entry_zig.appendSlice(single_zig.asSlice()) catch return BuilderError.OutOfMemory;
        }
    }

    // 2. Fast-path check: skip redundant `zig build-exe` only when all 5 freshness conditions hold
    let stamp_path = OwnedBytes.init(alloc);
    stamp_path.appendFmt("{s}.stamp", .{opts.out_bin}) catch return BuilderError.OutOfMemory;
    const expected_stamp = computeBuildStamp(alloc, entry_cp, opts, entry_zig.asSlice())?;

    const transpiled_zero = std.mem.indexOf(u8, cpc_out.asSlice(), "transpiled=0 ") != null;
    if (!opts.force && transpiled_zero && exists(opts.out_bin) && exists(entry_zig.asSlice()) && exists(stamp_path.asSlice())) {
        const saved_stamp = readFileOrEmpty(alloc, stamp_path.asSlice());
        if (std.mem.eql(u8, saved_stamp.asSlice(), expected_stamp.asSlice())) {
            let out_cached = OwnedBytes.init(alloc);
            out_cached.appendSlice(opts.out_bin) catch return BuilderError.OutOfMemory;
            return out_cached;
        }
    }

    // 3. Compile modular Zig -> native executable via `zig build-exe`
    const opt_flag: []const u8 = if (opts.release) "-O ReleaseFast" else "-O Debug";
    let zig_cmd = OwnedBytes.init(alloc);
    zig_cmd.appendFmt(
        "zig build-exe '{s}' {s} -lc {s} -femit-bin='{s}'",
        .{ entry_zig.asSlice(), opt_flag, opts.link_libs, opts.out_bin },
    ) catch return BuilderError.OutOfMemory;

    const rc_zig = runShellCode(alloc, zig_cmd.asSlice())?;
    if (rc_zig != 0) return BuilderError.CompileFailed;

    writeFileSync(stamp_path.asSlice(), expected_stamp.asSlice());

    let out = OwnedBytes.init(alloc);
    out.appendSlice(opts.out_bin) catch return BuilderError.OutOfMemory;
    return out;
}

/// Builds `-l<lib>` flags string from `<project_root>/cap.json` `build.link_libs`.
fn readProjectLinkFlags(alloc: std.mem.Allocator, project_root: []const u8): OwnedBytes {
    let flags = OwnedBytes.init(alloc);
    const mf_path = joinPath2(alloc, project_root, "cap.json") catch return flags;
    if (!exists(mf_path.asSlice())) return flags;
    const raw = readFileOwned(alloc, mf_path.asSlice()) catch return flags;
    const mf = parseManifest(alloc, raw.asSlice()) catch return flags;
    let i: usize = 0;
    while (i < mf.link_libs.items.len) : (i += 1) {
        flags.appendFmt(" -l{s}", .{mf.link_libs.items[i].asSlice()}) catch {};
    }
    return flags;
}

/// Reads `runtime.workers` (or top-level `workers`) from `<project_root>/cap.json`.
fn readProjectRuntimeWorkers(alloc: std.mem.Allocator, project_root: []const u8): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    const mf_path = joinPath2(alloc, project_root, "cap.json") catch return out;
    if (!exists(mf_path.asSlice())) return out;
    const raw = readFileOwned(alloc, mf_path.asSlice()) catch return out;
    const mf = parseManifest(alloc, raw.asSlice()) catch return out;
    if (mf.runtime_workers.asSlice().len > 0) {
        out.appendSlice(mf.runtime_workers.asSlice()) catch {};
    }
    return out;
}

/// Builds a project rooted at `project_root` reading `cap.json` (`build.entry`/`main`, `build.out_dir`, `build.link_libs`, `runtime.workers`).
pub fn buildProjectNative(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    release: bool,
    force: bool,
    nest: bool,
): OwnedBytes!BuilderError {
    const link_flags = readProjectLinkFlags(alloc, project_root);
    let entry_rel = OwnedBytes.init(alloc);
    let out_dir_rel = OwnedBytes.init(alloc);
    let bin_name = OwnedBytes.init(alloc);
    let runtime_workers = OwnedBytes.init(alloc);

    const mf_path = joinPath2(alloc, project_root, "cap.json") catch return BuilderError.OutOfMemory;
    if (exists(mf_path.asSlice())) {
        const raw_opt = readFileOwned(alloc, mf_path.asSlice()) catch null;
        if (raw_opt != null) {
            let raw = raw_opt.?;
            defer raw.~init();
            const mf_opt = parseManifest(alloc, raw.asSlice()) catch null;
            if (mf_opt != null) {
                let mf = mf_opt.?;
                defer mf.~init();
                if (mf.build_entry.asSlice().len > 0) {
                    entry_rel.appendSlice(mf.build_entry.asSlice()) catch return BuilderError.OutOfMemory;
                } else if (mf.main_entry.asSlice().len > 0) {
                    entry_rel.appendSlice(mf.main_entry.asSlice()) catch return BuilderError.OutOfMemory;
                }
                if (mf.build_out_dir.asSlice().len > 0) {
                    out_dir_rel.appendSlice(mf.build_out_dir.asSlice()) catch return BuilderError.OutOfMemory;
                }
                if (mf.name.asSlice().len > 0) {
                    bin_name.appendSlice(mf.name.asSlice()) catch return BuilderError.OutOfMemory;
                }
                if (mf.runtime_workers.asSlice().len > 0) {
                    runtime_workers.appendSlice(mf.runtime_workers.asSlice()) catch return BuilderError.OutOfMemory;
                }
            }
        }
    }

    if (entry_rel.asSlice().len == 0) entry_rel.appendSlice("src/main.cp") catch return BuilderError.OutOfMemory;
    if (out_dir_rel.asSlice().len == 0) out_dir_rel.appendSlice("bin") catch return BuilderError.OutOfMemory;
    if (bin_name.asSlice().len == 0) bin_name.appendSlice("app") catch return BuilderError.OutOfMemory;

    const entry_abs = joinPath2(alloc, project_root, entry_rel.asSlice()) catch return BuilderError.OutOfMemory;
    const emit_abs = joinPath2(alloc, project_root, ".cap/zig") catch return BuilderError.OutOfMemory;
    const bin_dir = joinPath2(alloc, project_root, out_dir_rel.asSlice()) catch return BuilderError.OutOfMemory;
    const out_abs = joinPath2(alloc, bin_dir.asSlice(), bin_name.asSlice()) catch return BuilderError.OutOfMemory;
    return buildSingleCp(alloc, entry_abs.asSlice(), BuildOptions{
        release: release,
        force: force,
        nest: nest,
        emit_dir: emit_abs.asSlice(),
        out_bin: out_abs.asSlice(),
        link_libs: link_flags.asSlice(),
        workers: runtime_workers.asSlice(),
    });
}

/// Compiles and executes a single `.cp` file directly using `project_root/cap.json`.
pub fn runCpFileInProjectNative(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    file_path: []const u8,
): bool!BuilderError {
    const link_flags = readProjectLinkFlags(alloc, project_root);
    const workers = readProjectRuntimeWorkers(alloc, project_root);
    const emit_dir = joinPath2(alloc, project_root, ".cap/run-mod") catch return BuilderError.OutOfMemory;
    const out_bin = isolatedBinPath(alloc, emit_dir.asSlice(), file_path)?;
    const built = buildSingleCp(alloc, file_path, BuildOptions{
        release: false,
        force: false,
        nest: false,
        emit_dir: emit_dir.asSlice(),
        out_bin: out_bin.asSlice(),
        link_libs: link_flags.asSlice(),
        workers: workers.asSlice(),
    })?;
    let exec_cmd = OwnedBytes.init(alloc);
    exec_cmd.appendFmt("'{s}'", .{built.asSlice()}) catch return BuilderError.OutOfMemory;
    const rc = runShellCode(alloc, exec_cmd.asSlice())?;
    return rc == 0;
}

/// Compiles and executes a single `.cp` file directly (for `cap foo.cp`).
pub fn runCpFileNative(alloc: std.mem.Allocator, file_path: []const u8): bool!BuilderError {
    let last_slash: usize? = null;
    let i: usize = 0;
    while (i < file_path.len) : (i += 1) {
        if (file_path[i] == '/') last_slash = i;
    }
    if (last_slash != null && last_slash.? > 0) {
        const parent = file_path[0..last_slash.?];
        const parent_mf = joinPath2(alloc, parent, "cap.json") catch return runCpFileInProjectNative(alloc, ".", file_path);
        if (exists(parent_mf.asSlice())) {
            return runCpFileInProjectNative(alloc, parent, file_path);
        }
    }
    return runCpFileInProjectNative(alloc, ".", file_path);
}

/// Compiles and runs a single CP test file natively via `cpc --emit-dir` + `zig build-exe` (zero legacy `cap`!).
pub fn runTestFileNative(
    alloc: std.mem.Allocator,
    test_file: []const u8,
    work_dir: []const u8,
): bool!BuilderError {
    const link_flags = readProjectLinkFlags(alloc, work_dir);
    const workers = readProjectRuntimeWorkers(alloc, work_dir);
    const emit_dir = joinPath2(alloc, work_dir, ".cap/test-native") catch return BuilderError.OutOfMemory;
    const out_bin = isolatedBinPath(alloc, emit_dir.asSlice(), test_file)?;
    const built = buildSingleCp(alloc, test_file, BuildOptions{
        release: false,
        force: false,
        nest: false,
        emit_dir: emit_dir.asSlice(),
        out_bin: out_bin.asSlice(),
        link_libs: link_flags.asSlice(),
        workers: workers.asSlice(),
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
