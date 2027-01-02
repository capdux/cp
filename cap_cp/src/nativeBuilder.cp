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
    joinPath3,
    ensureDir,
    readFileOwned,
    listDirEntries,
    resolveCpcBin,
} from "./fastfs.cp";
import { hostPlatformKey } from "./binaryRelease.cp";
import { requestZigDaemonBuild } from "./zigDaemon.cp";

pub err BuilderError {
    OutOfMemory,
    IoFailed,
    TranspileFailed,
    CompileFailed,
    ExecutionFailed,
    EntryNotFound,
}

pub enum BuildKind: u8 {
    Exe = 0,
    Lib = 1,
    SharedLib = 2,
    Cap = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Exe => "exe",
            .Lib => "lib",
            .SharedLib => "shared",
            .Cap => "cap",
        };
    }

    pub static fn parse(raw: []const u8): BuildKind {
        if (std.mem.eql(u8, raw, "lib") || std.mem.eql(u8, raw, "static")) return .Lib;
        if (std.mem.eql(u8, raw, "shared") || std.mem.eql(u8, raw, "dylib") || std.mem.eql(u8, raw, "so")) return .SharedLib;
        if (std.mem.eql(u8, raw, "cap") || std.mem.eql(u8, raw, "capdux") || std.mem.eql(u8, raw, "dux")) return .Cap;
        return .Exe;
    }
}

pub struct BuildOptions {
    pub release: bool,
    pub force: bool,
    pub incremental: bool = true,
    pub kind: BuildKind = .Exe,
    pub opt_mode: []const u8 = "",
    pub emit_dir: []const u8,
    pub out_bin: []const u8,
    pub link_libs: []const u8,
    pub workers: []const u8,
    pub profile: []const u8 = "",
    pub extra_ldflags: []const u8 = "",
}

pub fn resolveOptFlag(opts: BuildOptions): []const u8 {
    if (std.mem.eql(u8, opts.opt_mode, "ReleaseSmall")) return "-O ReleaseSmall";
    if (std.mem.eql(u8, opts.opt_mode, "ReleaseSafe")) return "-O ReleaseSafe";
    if (std.mem.eql(u8, opts.opt_mode, "ReleaseFast")) return "-O ReleaseFast";
    if (std.mem.eql(u8, opts.opt_mode, "Debug")) return "-O Debug";
    return if (opts.release) "-O ReleaseFast" else "-O Debug";
}

pub fn defaultBuildOptions(): BuildOptions {
    return BuildOptions{
        release: false,
        force: false,
        incremental: true,
        kind: .Exe,
        emit_dir: ".cap/zig",
        out_bin: "bin/app",
        link_libs: "",
        workers: "",
        profile: "",
        extra_ldflags: "",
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
        "v4\nentry_cp={s}\nrelease={d}\nopt={s}\nkind={s}\nworkers={s}\nlink_libs={s}\nprofile={s}\nextra_ldflags={s}\nentry_zig={s}\nentry_zig_len={d}\nentry_zig_hash={x:0>16}\nruntime_len={d}\nruntime_hash={x:0>16}\ndeps_hash={x:0>16}\n",
        .{
            entry_cp,
            if (opts.release) @as(u8, 1) else @as(u8, 0),
            resolveOptFlag(opts),
            opts.kind.asStr(),
            opts.workers,
            opts.link_libs,
            opts.profile,
            opts.extra_ldflags,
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

fn vecContainsBytes(vec: *const ManagedVec<OwnedBytes>, needle: []const u8): bool {
    let i: usize = 0;
    while (i < vec.items.len) : (i += 1) {
        if (std.mem.eql(u8, vec.items[i].asSlice(), needle)) return true;
    }
    return false;
}

fn vecAppendUnique(alloc: std.mem.Allocator, vec: *ManagedVec<OwnedBytes>, s: []const u8): bool {
    if (s.len == 0 || vecContainsBytes(vec, s)) return false;
    let copy = OwnedBytes.init(alloc);
    copy.appendSlice(s) catch return false;
    vec.push(move copy) catch return false;
    return true;
}

struct PkgRootMatch {
    root: []const u8,
    key: []const u8,
}

fn extractPkgRootAndKey(abs_path: []const u8): PkgRootMatch? {
    const markers: [2][]const u8 = [ "/cap_modules/", "/packages/" ];
    let mi: usize = 0;
    while (mi < markers.len) : (mi += 1) {
        const marker = markers[mi];
        if (idx := std.mem.indexOf(u8, abs_path, marker)) {
            const start = idx + marker.len;
            if (start >= abs_path.len) continue;
            const rest = abs_path[start..];
            let pkg_len: usize = rest.len;
            if (rest[0] == '@') {
                if (s1 := std.mem.indexOfScalar(u8, rest, '/')) {
                    const after1 = rest[s1 + 1 ..];
                    if (s2 := std.mem.indexOfScalar(u8, after1, '/')) {
                        pkg_len = s1 + 1 + s2;
                    }
                }
            } else {
                if (s1 := std.mem.indexOfScalar(u8, rest, '/')) {
                    pkg_len = s1;
                }
            }
            if (pkg_len == 0) continue;
            return PkgRootMatch{
                root: abs_path[0 .. start + pkg_len],
                key: rest[0..pkg_len],
            };
        }
    }
    if (src_idx := std.mem.indexOf(u8, abs_path, "/src/")) {
        if (src_idx > 0) {
            return PkgRootMatch{
                root: abs_path[0..src_idx],
                key: abs_path[0..src_idx],
            };
        }
    }
    return null;
}

fn normalizePkgSpec(raw: []const u8): []const u8 {
    if (raw.len == 0) return "";
    if (raw[0] == '@') {
        if (s1 := std.mem.indexOfScalar(u8, raw, '/')) {
            const after1 = raw[s1 + 1 ..];
            if (s2 := std.mem.indexOfScalar(u8, after1, '/')) {
                return raw[0 .. s1 + 1 + s2];
            }
        }
        return raw;
    }
    if (s1 := std.mem.indexOfScalar(u8, raw, '/')) {
        return raw[0..s1];
    }
    return raw;
}

fn appendPrebuiltFromPkgDir(
    alloc: std.mem.Allocator,
    pkg_dir: []const u8,
    target_key: []const u8,
    seen_pb_dirs: *ManagedVec<OwnedBytes>,
    out_flags: *OwnedBytes,
): bool!BuilderError {
    const pb_dir = joinPath3(alloc, pkg_dir, "prebuilt", target_key) catch return BuilderError.OutOfMemory;
    if (!exists(pb_dir.asSlice())) return false;
    if (!vecAppendUnique(alloc, seen_pb_dirs, pb_dir.asSlice())) return true;

    let entries = listDirEntries(alloc, pb_dir.asSlice()) catch return false;
    defer deinitBytesVec(&entries);

    let static_archives = ManagedVec<OwnedBytes>.init(alloc);
    defer deinitBytesVec(&static_archives);
    let shared_stems = ManagedVec<OwnedBytes>.init(alloc);
    defer deinitBytesVec(&shared_stems);

    let i: usize = 0;
    while (i < entries.items.len) : (i += 1) {
        const nm = entries.items[i].asSlice();
        if (std.mem.startsWith(u8, nm, "lib") && std.mem.endsWith(u8, nm, ".a") && nm.len > 5) {
            const a_path = joinPath2(alloc, pb_dir.asSlice(), nm) catch return BuilderError.OutOfMemory;
            static_archives.push(move a_path) catch return BuilderError.OutOfMemory;
        } else if (std.mem.startsWith(u8, nm, "lib") && std.mem.endsWith(u8, nm, ".so") && nm.len > 6) {
            const stem = nm[3 .. nm.len - 3];
            * = vecAppendUnique(alloc, &shared_stems, stem);
        } else if (std.mem.startsWith(u8, nm, "lib") && std.mem.endsWith(u8, nm, ".dylib") && nm.len > 9) {
            const stem = nm[3 .. nm.len - 6];
            * = vecAppendUnique(alloc, &shared_stems, stem);
        }
    }

    if (static_archives.items.len == 0 && shared_stems.items.len == 0) return false;

    if (shared_stems.items.len > 0) {
        out_flags.appendFmt(" -L'{s}' -rpath '{s}'", .{ pb_dir.asSlice(), pb_dir.asSlice() }) catch return BuilderError.OutOfMemory;
    }

    // Append static archives (.a) before shared libs (-l) so ELF linkers resolve shim -> .so symbols
    let ai: usize = 0;
    while (ai < static_archives.items.len) : (ai += 1) {
        out_flags.appendFmt(" '{s}'", .{static_archives.items[ai].asSlice()}) catch return BuilderError.OutOfMemory;
    }
    let si: usize = 0;
    while (si < shared_stems.items.len) : (si += 1) {
        out_flags.appendFmt(" -l{s}", .{shared_stems.items[si].asSlice()}) catch return BuilderError.OutOfMemory;
    }

    // If package has C++ shim sources in c/, link libstdc++
    if (static_archives.items.len > 0) {
        const c_dir = joinPath2(alloc, pkg_dir, "c") catch return BuilderError.OutOfMemory;
        if (exists(c_dir.asSlice())) {
            let c_entries = listDirEntries(alloc, c_dir.asSlice()) catch ManagedVec<OwnedBytes>.init(alloc);
            defer deinitBytesVec(&c_entries);
            let ci: usize = 0;
            while (ci < c_entries.items.len) : (ci += 1) {
                const cnm = c_entries.items[ci].asSlice();
                if (std.mem.endsWith(u8, cnm, ".cpp") || std.mem.endsWith(u8, cnm, ".cc") || std.mem.endsWith(u8, cnm, ".cxx")) {
                    out_flags.appendSlice(" -lstdc++") catch return BuilderError.OutOfMemory;
                    break;
                }
            }
        }
    }
    return true;
}

fn appendPrebuiltByPkgName(
    alloc: std.mem.Allocator,
    pkg_name: []const u8,
    target_key: []const u8,
    seen_pb_dirs: *ManagedVec<OwnedBytes>,
    out_flags: *OwnedBytes,
): void!BuilderError {
    const roots: [2][]const u8 = [ "cap_modules", "/data/dev/cp/packages" ];
    let ri: usize = 0;
    while (ri < roots.len) : (ri += 1) {
        const pkg_dir = joinPath2(alloc, roots[ri], pkg_name) catch return BuilderError.OutOfMemory;
        if (appendPrebuiltFromPkgDir(alloc, pkg_dir.asSlice(), target_key, seen_pb_dirs, out_flags)?) {
            return;
        }
    }
}

/// Scans `<emit_dir>/.cp_modular_manifest.txt` (capturing all direct + transitive imports)
/// and `entry_cp` fallback for `@cap/*` / package `prebuilt/<os>-<arch>/lib*.{so,dylib,a}` libraries,
/// returning `-L<dir> -rpath <dir> <archives...> -l<stem>...` flags.
fn collectPrebuiltLinkFlags(
    alloc: std.mem.Allocator,
    emit_dir: []const u8,
    entry_cp: []const u8,
): OwnedBytes!BuilderError {
    let out_flags = OwnedBytes.init(alloc);
    const target_key = hostPlatformKey();

    let seen_keys = ManagedVec<OwnedBytes>.init(alloc);
    defer deinitBytesVec(&seen_keys);
    let seen_pb_dirs = ManagedVec<OwnedBytes>.init(alloc);
    defer deinitBytesVec(&seen_pb_dirs);

    // 1. Primary pass: scan `.cp_modular_manifest.txt` for all direct + transitive modules & usedPkg entries
    const manifest_path = joinPath2(alloc, emit_dir, ".cp_modular_manifest.txt") catch return BuilderError.OutOfMemory;
    const manifest = readFileOrEmpty(alloc, manifest_path.asSlice());
    const mslice = manifest.asSlice();
    let pos: usize = 0;
    while (pos < mslice.len) {
        let nl = pos;
        while (nl < mslice.len && mslice[nl] != '\n') : (nl += 1) {}
        const line = std.mem.trim(u8, mslice[pos..nl], " \r\t");
        pos = if (nl < mslice.len) nl + 1 else mslice.len;
        if (std.mem.startsWith(u8, line, "module=")) {
            const body = line["module=".len..];
            const arrow_opt = std.mem.indexOf(u8, body, " -> ");
            const abs_path = if (arrow_opt != null) body[0..arrow_opt.?] else body;
            if (m := extractPkgRootAndKey(abs_path)) {
                if (vecAppendUnique(alloc, &seen_keys, m.key)) {
                    * = appendPrebuiltFromPkgDir(alloc, m.root, target_key, &seen_pb_dirs, &out_flags)?;
                }
            }
        } else if (std.mem.startsWith(u8, line, "usedPkg=")) {
            const raw_pkg = line["usedPkg=".len..];
            if (raw_pkg.len == 0 || std.mem.startsWith(u8, raw_pkg, "cap:")) continue;
            const pkg = normalizePkgSpec(raw_pkg);
            if (vecAppendUnique(alloc, &seen_keys, pkg)) {
                appendPrebuiltByPkgName(alloc, pkg, target_key, &seen_pb_dirs, &out_flags)?;
            }
        }
    }

    // 2. Fallback pass: scan `entry_cp` source for `@cap/<pkg>` references
    const src = readFileOrEmpty(alloc, entry_cp);
    const sslice = src.asSlice();
    let spos: usize = 0;
    const needle: []const u8 = "@cap/";
    while (spos < sslice.len) {
        const idx_opt = std.mem.indexOfPos(u8, sslice, spos, needle);
        if (idx_opt == null) break;
        const start = idx_opt.? + needle.len;
        let end = start;
        while (end < sslice.len && sslice[end] != '"' && sslice[end] != '\'' && sslice[end] != '/' && sslice[end] != ' ' && sslice[end] != '\t' && sslice[end] != '\n' && sslice[end] != '\r') : (end += 1) {}
        spos = if (end < sslice.len) end + 1 else sslice.len;
        if (end <= start) continue;
        let pkg_full = OwnedBytes.init(alloc);
        pkg_full.appendFmt("@cap/{s}", .{sslice[start..end]}) catch return BuilderError.OutOfMemory;
        if (vecAppendUnique(alloc, &seen_keys, pkg_full.asSlice())) {
            appendPrebuiltByPkgName(alloc, pkg_full.asSlice(), target_key, &seen_pb_dirs, &out_flags)?;
        }
    }

    return out_flags;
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
    if (opts.kind != .Exe) cpc_cmd.appendSlice(" --lib") catch return BuilderError.OutOfMemory;
    if (opts.workers.len > 0) {
        cpc_cmd.appendFmt(" --workers '{s}'", .{opts.workers}) catch return BuilderError.OutOfMemory;
    }
    if (opts.profile.len > 0) {
        cpc_cmd.appendFmt(" --profile '{s}'", .{opts.profile}) catch return BuilderError.OutOfMemory;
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

    // 1.5 Collect prebuilt native link flags (`-L`, `-rpath`, `.a`, `-l`) for direct + transitive packages
    const prebuilt_flags = collectPrebuiltLinkFlags(alloc, opts.emit_dir, entry_cp)?;
    let effective_link_libs = OwnedBytes.init(alloc);
    if (opts.link_libs.len > 0) {
        effective_link_libs.appendSlice(opts.link_libs) catch return BuilderError.OutOfMemory;
    }
    if (prebuilt_flags.asSlice().len > 0) {
        effective_link_libs.appendSlice(prebuilt_flags.asSlice()) catch return BuilderError.OutOfMemory;
    }
    let eff_opts = opts;
    eff_opts.link_libs = effective_link_libs.asSlice();

    // 2. Fast-path check: skip redundant `zig build-exe` only when all 5 freshness conditions hold
    let stamp_path = OwnedBytes.init(alloc);
    stamp_path.appendFmt("{s}.stamp", .{eff_opts.out_bin}) catch return BuilderError.OutOfMemory;
    const expected_stamp = computeBuildStamp(alloc, entry_cp, eff_opts, entry_zig.asSlice())?;

    const transpiled_zero = std.mem.indexOf(u8, cpc_out.asSlice(), "transpiled=0 ") != null;
    if (!eff_opts.force && transpiled_zero && exists(eff_opts.out_bin) && exists(entry_zig.asSlice()) && exists(stamp_path.asSlice())) {
        const saved_stamp = readFileOrEmpty(alloc, stamp_path.asSlice());
        if (std.mem.eql(u8, saved_stamp.asSlice(), expected_stamp.asSlice())) {
            let out_cached = OwnedBytes.init(alloc);
            out_cached.appendSlice(eff_opts.out_bin) catch return BuilderError.OutOfMemory;
            return out_cached;
        }
    }

    // 3. For library / shared / Capdux `.cap` targets, emit `__cp_lib_entry.zig` with `refAllDecls`
    // so Zig 0.17 exports all `pub export fn` symbols while keeping `emit_dir` as root module path.
    let compile_zig = OwnedBytes.init(alloc);
    if (eff_opts.kind != .Exe && std.mem.endsWith(u8, entry_zig.asSlice(), "__cp_entry.zig")) {
        const entry_src = readFileOrEmpty(alloc, entry_zig.asSlice());
        const nl_idx = std.mem.indexOfScalar(u8, entry_src.asSlice(), '\n') orelse entry_src.asSlice().len;
        const first_line = entry_src.asSlice()[0..nl_idx];
        const lib_entry_path = joinPath2(alloc, eff_opts.emit_dir, "__cp_lib_entry.zig") catch return BuilderError.OutOfMemory;
        let lib_src = OwnedBytes.init(alloc);
        lib_src.appendSlice(first_line) catch return BuilderError.OutOfMemory;
        lib_src.appendSlice("\ncomptime {\n    @import(\"std\").testing.refAllDecls(__entry);\n}\n") catch return BuilderError.OutOfMemory;
        writeFileSync(lib_entry_path.asSlice(), lib_src.asSlice());
        compile_zig.appendSlice(lib_entry_path.asSlice()) catch return BuilderError.OutOfMemory;
    } else {
        compile_zig.appendSlice(entry_zig.asSlice()) catch return BuilderError.OutOfMemory;
    }

    const opt_flag = resolveOptFlag(eff_opts);
    const is_debug_build = std.mem.eql(u8, opt_flag, "-O Debug");

    // 4. Fast resident incremental path (default for Debug Exe unless `-f`/`--no-inc`/`CAP_NO_INC=1`)
    if (eff_opts.kind == .Exe && is_debug_build && !eff_opts.force && eff_opts.incremental) {
        if (requestZigDaemonBuild(alloc, compile_zig.asSlice(), eff_opts.link_libs, eff_opts.extra_ldflags, eff_opts.out_bin)) {
            writeFileSync(stamp_path.asSlice(), expected_stamp.asSlice());
            let out_inc = OwnedBytes.init(alloc);
            out_inc.appendSlice(eff_opts.out_bin) catch return BuilderError.OutOfMemory;
            return out_inc;
        }
    }

    // 5. Compile modular Zig -> native executable (`exe`), static/shared library (`lib`/`shared`), or Capdux `.cap`
    let zig_cmd = OwnedBytes.init(alloc);
    if (eff_opts.kind == .Exe) {
        zig_cmd.appendFmt(
            "zig build-exe '{s}' {s} -lc {s}",
            .{ compile_zig.asSlice(), opt_flag, eff_opts.link_libs },
        ) catch return BuilderError.OutOfMemory;
    } else if (eff_opts.kind == .Lib) {
        zig_cmd.appendFmt(
            "zig build-lib '{s}' {s} -lc {s}",
            .{ compile_zig.asSlice(), opt_flag, eff_opts.link_libs },
        ) catch return BuilderError.OutOfMemory;
    } else {
        // SharedLib (.so) and Capdux (.cap) compile as dynamic native libraries
        zig_cmd.appendFmt(
            "zig build-lib -dynamic '{s}' {s} -lc {s}",
            .{ compile_zig.asSlice(), opt_flag, eff_opts.link_libs },
        ) catch return BuilderError.OutOfMemory;
    }
    if (eff_opts.extra_ldflags.len > 0) {
        zig_cmd.appendFmt(" {s}", .{eff_opts.extra_ldflags}) catch return BuilderError.OutOfMemory;
    }
    zig_cmd.appendFmt(" -femit-bin='{s}'", .{eff_opts.out_bin}) catch return BuilderError.OutOfMemory;

    const rc_zig = runShellCode(alloc, zig_cmd.asSlice())?;
    if (rc_zig != 0) return BuilderError.CompileFailed;

    writeFileSync(stamp_path.asSlice(), expected_stamp.asSlice());

    let out = OwnedBytes.init(alloc);
    out.appendSlice(opts.out_bin) catch return BuilderError.OutOfMemory;
    return out;
}

struct ResolvedProjectBuild {
    entry_rel: OwnedBytes,
    out_dir_rel: OwnedBytes,
    bin_name: OwnedBytes,
    out_bin_override: OwnedBytes,
    link_flags: OwnedBytes,
    extra_ldflags: OwnedBytes,
    workers: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): ResolvedProjectBuild {
        return ResolvedProjectBuild{
            entry_rel: OwnedBytes.init(alloc),
            out_dir_rel: OwnedBytes.init(alloc),
            bin_name: OwnedBytes.init(alloc),
            out_bin_override: OwnedBytes.init(alloc),
            link_flags: OwnedBytes.init(alloc),
            extra_ldflags: OwnedBytes.init(alloc),
            workers: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.entry_rel.~init();
        _.out_dir_rel.~init();
        _.bin_name.~init();
        _.out_bin_override.~init();
        _.link_flags.~init();
        _.extra_ldflags.~init();
        _.workers.~init();
    }
}

fn sanitizeProfileTag(alloc: std.mem.Allocator, profile_name: []const u8): OwnedBytes!BuilderError {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < profile_name.len) : (i += 1) {
        const c = profile_name[i];
        const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        out.appendByte(if (ok) c else '_') catch return BuilderError.OutOfMemory;
    }
    return out;
}

fn appendLinkLibFlag(dst: *OwnedBytes, lib_nm: []const u8): void!BuilderError {
    if (lib_nm.len == 0) return;
    if (std.mem.startsWith(u8, lib_nm, "-")) {
        dst.appendFmt(" {s}", .{lib_nm}) catch return BuilderError.OutOfMemory;
    } else {
        dst.appendFmt(" -l{s}", .{lib_nm}) catch return BuilderError.OutOfMemory;
    }
}

/// Resolves effective build configuration from `<project_root>/cap.json`, applying `profiles.<profile_name>` overrides.
fn resolveProjectBuildConfig(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    profile_name: []const u8,
): ResolvedProjectBuild!BuilderError {
    let cfg = ResolvedProjectBuild.init(alloc);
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

                const prof_idx_opt: usize? = if (profile_name.len > 0) mf.findProfile(profile_name) else null;

                let has_entry = false;
                if (pidx := prof_idx_opt) {
                    const pe = mf.profiles.items[pidx].entry.asSlice();
                    if (pe.len > 0) {
                        cfg.entry_rel.appendSlice(pe) catch return BuilderError.OutOfMemory;
                        has_entry = true;
                    }
                }
                if (!has_entry) {
                    if (mf.build_entry.asSlice().len > 0) {
                        cfg.entry_rel.appendSlice(mf.build_entry.asSlice()) catch return BuilderError.OutOfMemory;
                    } else if (mf.main_entry.asSlice().len > 0) {
                        cfg.entry_rel.appendSlice(mf.main_entry.asSlice()) catch return BuilderError.OutOfMemory;
                    }
                }

                if (mf.build_out_dir.asSlice().len > 0) {
                    cfg.out_dir_rel.appendSlice(mf.build_out_dir.asSlice()) catch return BuilderError.OutOfMemory;
                }
                if (mf.name.asSlice().len > 0) {
                    cfg.bin_name.appendSlice(mf.name.asSlice()) catch return BuilderError.OutOfMemory;
                }

                let has_workers = false;
                if (pidx := prof_idx_opt) {
                    const pw = mf.profiles.items[pidx].workers.asSlice();
                    if (pw.len > 0) {
                        cfg.workers.appendSlice(pw) catch return BuilderError.OutOfMemory;
                        has_workers = true;
                    }
                }
                if (!has_workers && mf.runtime_workers.asSlice().len > 0) {
                    cfg.workers.appendSlice(mf.runtime_workers.asSlice()) catch return BuilderError.OutOfMemory;
                }

                let i: usize = 0;
                while (i < mf.link_libs.items.len) : (i += 1) {
                    const lib_nm = mf.link_libs.items[i].asSlice();
                    if (lib_nm.len == 0) continue;
                    let excluded = false;
                    if (pidx := prof_idx_opt) {
                        if (mf.profiles.items[pidx].isLibExcluded(lib_nm)) {
                            excluded = true;
                        }
                    }
                    if (!excluded) {
                        appendLinkLibFlag(&cfg.link_flags, lib_nm)?;
                    }
                }

                if (pidx := prof_idx_opt) {
                    const prof = &mf.profiles.items[pidx];
                    let j: usize = 0;
                    while (j < prof.link_libs.items.len) : (j += 1) {
                        const plib = prof.link_libs.items[j].asSlice();
                        if (plib.len == 0) continue;
                        if (prof.isLibExcluded(plib)) continue;
                        appendLinkLibFlag(&cfg.link_flags, plib)?;
                    }
                    if (prof.ldflags.asSlice().len > 0) {
                        cfg.extra_ldflags.appendSlice(prof.ldflags.asSlice()) catch return BuilderError.OutOfMemory;
                    }
                    if (prof.out_bin.asSlice().len > 0) {
                        cfg.out_bin_override.appendSlice(prof.out_bin.asSlice()) catch return BuilderError.OutOfMemory;
                    }
                }
            }
        }
    }
    return cfg;
}

fn resolveRelativeOrAbs(alloc: std.mem.Allocator, base: []const u8, path: []const u8): OwnedBytes!BuilderError {
    if (std.mem.startsWith(u8, path, "/")) {
        let out = OwnedBytes.init(alloc);
        out.appendSlice(path) catch return BuilderError.OutOfMemory;
        return out;
    }
    return joinPath2(alloc, base, path) catch return BuilderError.OutOfMemory;
}

/// Builds a project rooted at `project_root` reading `cap.json` (`build.*`, `runtime.workers`, and optional `profiles.<profile_name>`).
pub fn buildProjectNative(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    release: bool,
    force: bool,
    kind: BuildKind = .Exe,
    profile_name: []const u8 = "",
    out_bin_override: []const u8 = "",
    workers_override: []const u8 = "",
    incremental: bool = true,
    opt_mode_override: []const u8 = "",
): OwnedBytes!BuilderError {
    let cfg = resolveProjectBuildConfig(alloc, project_root, profile_name)?;
    if (cfg.entry_rel.asSlice().len == 0) cfg.entry_rel.appendSlice("src/main.cp") catch return BuilderError.OutOfMemory;
    if (cfg.out_dir_rel.asSlice().len == 0) cfg.out_dir_rel.appendSlice("bin") catch return BuilderError.OutOfMemory;
    if (cfg.bin_name.asSlice().len == 0) cfg.bin_name.appendSlice("app") catch return BuilderError.OutOfMemory;

    const entry_abs = resolveRelativeOrAbs(alloc, project_root, cfg.entry_rel.asSlice())?;

    let emit_rel = OwnedBytes.init(alloc);
    emit_rel.appendSlice(".cap/zig") catch return BuilderError.OutOfMemory;
    if (kind != .Exe) {
        emit_rel.appendFmt("-{s}", .{kind.asStr()}) catch return BuilderError.OutOfMemory;
    }
    if (profile_name.len > 0) {
        const tag = sanitizeProfileTag(alloc, profile_name)?;
        emit_rel.appendFmt("-{s}", .{tag.asSlice()}) catch return BuilderError.OutOfMemory;
    }
    const emit_abs = joinPath2(alloc, project_root, emit_rel.asSlice()) catch return BuilderError.OutOfMemory;

    const bin_dir = resolveRelativeOrAbs(alloc, project_root, cfg.out_dir_rel.asSlice())?;
    let out_abs = OwnedBytes.init(alloc);
    if (out_bin_override.len > 0) {
        const resolved = resolveRelativeOrAbs(alloc, project_root, out_bin_override)?;
        out_abs.appendSlice(resolved.asSlice()) catch return BuilderError.OutOfMemory;
    } else if (kind == .Exe && cfg.out_bin_override.asSlice().len > 0) {
        const po = cfg.out_bin_override.asSlice();
        const has_slash = std.mem.indexOf(u8, po, "/") != null;
        const resolved = if (has_slash)
            resolveRelativeOrAbs(alloc, project_root, po)?
        else
            joinPath2(alloc, bin_dir.asSlice(), po) catch return BuilderError.OutOfMemory;
        out_abs.appendSlice(resolved.asSlice()) catch return BuilderError.OutOfMemory;
    } else {
        let base_name = OwnedBytes.init(alloc);
        if (profile_name.len > 0) {
            const tag = sanitizeProfileTag(alloc, profile_name)?;
            base_name.appendFmt("{s}-{s}", .{ cfg.bin_name.asSlice(), tag.asSlice() }) catch return BuilderError.OutOfMemory;
        } else {
            base_name.appendSlice(cfg.bin_name.asSlice()) catch return BuilderError.OutOfMemory;
        }
        let artifact_name = OwnedBytes.init(alloc);
        if (kind == .Lib) {
            artifact_name.appendFmt("lib{s}.a", .{base_name.asSlice()}) catch return BuilderError.OutOfMemory;
        } else if (kind == .SharedLib) {
            artifact_name.appendFmt("lib{s}.so", .{base_name.asSlice()}) catch return BuilderError.OutOfMemory;
        } else if (kind == .Cap) {
            artifact_name.appendFmt("{s}.cap", .{base_name.asSlice()}) catch return BuilderError.OutOfMemory;
        } else {
            artifact_name.appendSlice(base_name.asSlice()) catch return BuilderError.OutOfMemory;
        }
        const resolved = joinPath2(alloc, bin_dir.asSlice(), artifact_name.asSlice()) catch return BuilderError.OutOfMemory;
        out_abs.appendSlice(resolved.asSlice()) catch return BuilderError.OutOfMemory;
    }

    const effective_workers = if (workers_override.len > 0) workers_override else cfg.workers.asSlice();
    return buildSingleCp(alloc, entry_abs.asSlice(), BuildOptions{
        release: release,
        force: force,
        incremental: incremental,
        kind: kind,
        opt_mode: opt_mode_override,
        emit_dir: emit_abs.asSlice(),
        out_bin: out_abs.asSlice(),
        link_libs: cfg.link_flags.asSlice(),
        workers: effective_workers,
        profile: profile_name,
        extra_ldflags: cfg.extra_ldflags.asSlice(),
    });
}

/// Compiles and executes a single `.cp` file directly using `project_root/cap.json` (with optional `profiles.<profile_name>`).
pub fn runCpFileInProjectNative(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    file_path: []const u8,
    profile_name: []const u8 = "",
    workers_override: []const u8 = "",
): bool!BuilderError {
    let cfg = resolveProjectBuildConfig(alloc, project_root, profile_name)?;
    let target_file = OwnedBytes.init(alloc);
    if (file_path.len > 0) {
        target_file.appendSlice(file_path) catch return BuilderError.OutOfMemory;
    } else {
        if (cfg.entry_rel.asSlice().len == 0) cfg.entry_rel.appendSlice("src/main.cp") catch return BuilderError.OutOfMemory;
        const resolved_entry = resolveRelativeOrAbs(alloc, project_root, cfg.entry_rel.asSlice())?;
        target_file.appendSlice(resolved_entry.asSlice()) catch return BuilderError.OutOfMemory;
    }

    let emit_rel = OwnedBytes.init(alloc);
    emit_rel.appendSlice(".cap/run-mod") catch return BuilderError.OutOfMemory;
    if (profile_name.len > 0) {
        const tag = sanitizeProfileTag(alloc, profile_name)?;
        emit_rel.appendFmt("-{s}", .{tag.asSlice()}) catch return BuilderError.OutOfMemory;
    }
    const emit_dir = joinPath2(alloc, project_root, emit_rel.asSlice()) catch return BuilderError.OutOfMemory;
    const out_bin = isolatedBinPath(alloc, emit_dir.asSlice(), target_file.asSlice())?;
    const effective_workers = if (workers_override.len > 0) workers_override else cfg.workers.asSlice();
    const built = buildSingleCp(alloc, target_file.asSlice(), BuildOptions{
        release: false,
        force: false,
        kind: .Exe,
        emit_dir: emit_dir.asSlice(),
        out_bin: out_bin.asSlice(),
        link_libs: cfg.link_flags.asSlice(),
        workers: effective_workers,
        profile: profile_name,
        extra_ldflags: cfg.extra_ldflags.asSlice(),
    })?;
    let exec_cmd = OwnedBytes.init(alloc);
    exec_cmd.appendFmt("'{s}'", .{built.asSlice()}) catch return BuilderError.OutOfMemory;
    const rc = runShellCode(alloc, exec_cmd.asSlice())?;
    return rc == 0;
}

/// Compiles and executes a single `.cp` file directly (for `cap foo.cp`).
pub fn runCpFileNative(
    alloc: std.mem.Allocator,
    file_path: []const u8,
    profile_name: []const u8 = "",
    workers_override: []const u8 = "",
): bool!BuilderError {
    let last_slash: usize? = null;
    let i: usize = 0;
    while (i < file_path.len) : (i += 1) {
        if (file_path[i] == '/') last_slash = i;
    }
    if (last_slash != null && last_slash.? > 0) {
        const parent = file_path[0..last_slash.?];
        const parent_mf = joinPath2(alloc, parent, "cap.json") catch return runCpFileInProjectNative(alloc, ".", file_path, profile_name, workers_override);
        if (exists(parent_mf.asSlice())) {
            return runCpFileInProjectNative(alloc, parent, file_path, profile_name, workers_override);
        }
        let gp_slash: usize? = null;
        let j: usize = 0;
        while (j < parent.len) : (j += 1) {
            if (parent[j] == '/') gp_slash = j;
        }
        if (gp_slash != null && gp_slash.? > 0) {
            const grand = parent[0..gp_slash.?];
            const grand_mf = joinPath2(alloc, grand, "cap.json") catch return runCpFileInProjectNative(alloc, ".", file_path, profile_name, workers_override);
            if (exists(grand_mf.asSlice())) {
                return runCpFileInProjectNative(alloc, grand, file_path, profile_name, workers_override);
            }
        }
    }
    return runCpFileInProjectNative(alloc, ".", file_path, profile_name, workers_override);
}

/// Compiles and runs a single CP test file natively via `cpc --emit-dir` + `zig build-exe` (zero legacy `cap`!).
pub fn runTestFileNative(
    alloc: std.mem.Allocator,
    test_file: []const u8,
    work_dir: []const u8,
): bool!BuilderError {
    const cfg = resolveProjectBuildConfig(alloc, work_dir, "")?;
    const emit_dir = joinPath2(alloc, work_dir, ".cap/test-native") catch return BuilderError.OutOfMemory;
    const out_bin = isolatedBinPath(alloc, emit_dir.asSlice(), test_file)?;
    const built = buildSingleCp(alloc, test_file, BuildOptions{
        release: false,
        force: false,
        kind: .Exe,
        emit_dir: emit_dir.asSlice(),
        out_bin: out_bin.asSlice(),
        link_libs: cfg.link_flags.asSlice(),
        workers: cfg.workers.asSlice(),
        profile: "",
        extra_ldflags: cfg.extra_ldflags.asSlice(),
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
