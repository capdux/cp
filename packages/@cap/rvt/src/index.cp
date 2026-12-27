// Origin: /data/dev/capbim/oss/workers/rvtWorker.cp & https://github.com/rvt-rs/rvt-rs (Apache-2.0)
// @cap/rvt v0.1.0 — Isolated OS Worker bindings for Apache-2.0 `rvt-rs` CLI binaries
// (`rvt-info`, `rvt-elements`, `rvt-ifc`, `rvt-gltf`).
// 100% Pure Safe CP Strict-RAII (zero unsafe, zero manual heap allocations).

import { OwnedStr } from "cap:col";
import proc from "./_procExec.cp";

pub const WorkerResult = proc.WorkerResult;
pub const runWorkerWithTimeout = proc.runWorkerWithTimeout;

pub const DEFAULT_RVT_TIMEOUT_SEC: u32 = 60;

fn resolveTimeout(timeout_sec: u32): u32 {
    return if (timeout_sec == 0) DEFAULT_RVT_TIMEOUT_SEC else timeout_sec;
}

fn joinToolPath(alloc: std.mem.Allocator, bin_dir: []const u8, tool_name: []const u8): OwnedStr! {
    let out = OwnedStr.init(alloc);
    if (bin_dir.len > 0) {
        out.appendSlice(bin_dir)?;
        if (bin_dir[bin_dir.len - 1] != '/') {
            out.appendByte('/')?;
        }
    }
    out.appendSlice(tool_name)?;
    return out;
}

/// Configurable `rvt-rs` isolated OS worker client with custom `bin_dir` and default timeout.
pub struct RvtClient {
    pub bin_dir: OwnedStr,
    pub default_timeout_sec: u32,

    pub static fn init(alloc: std.mem.Allocator, bin_dir: []const u8, timeout_sec: u32): RvtClient! {
        return RvtClient{
            bin_dir: OwnedStr.fromSlice(alloc, if (bin_dir.len > 0) bin_dir else "bin")?,
            default_timeout_sec: resolveTimeout(timeout_sec),
        };
    }

    pub fn infoJson(alloc: std.mem.Allocator, rvt_path: []const u8): WorkerResult! {
        let exe = joinToolPath(alloc, _.bin_dir.asSlice(), "rvt-info")?;
        defer exe.deinit();
        const argv: [3][]const u8 = [ exe.asSlice(), "--json", rvt_path ];
        return runWorkerWithTimeout(alloc, &argv, _.default_timeout_sec);
    }

    pub fn elementsCounts(alloc: std.mem.Allocator, rvt_path: []const u8): WorkerResult! {
        let exe = joinToolPath(alloc, _.bin_dir.asSlice(), "rvt-elements")?;
        defer exe.deinit();
        const argv: [3][]const u8 = [ exe.asSlice(), "--counts", rvt_path ];
        return runWorkerWithTimeout(alloc, &argv, _.default_timeout_sec);
    }

    pub fn elementsAll(alloc: std.mem.Allocator, rvt_path: []const u8): WorkerResult! {
        let exe = joinToolPath(alloc, _.bin_dir.asSlice(), "rvt-elements")?;
        defer exe.deinit();
        const argv: [2][]const u8 = [ exe.asSlice(), rvt_path ];
        return runWorkerWithTimeout(alloc, &argv, _.default_timeout_sec);
    }

    pub fn exportIfc(alloc: std.mem.Allocator, rvt_path: []const u8, out_ifc: []const u8): WorkerResult! {
        let exe = joinToolPath(alloc, _.bin_dir.asSlice(), "rvt-ifc")?;
        defer exe.deinit();
        const argv: [4][]const u8 = [ exe.asSlice(), rvt_path, "-o", out_ifc ];
        return runWorkerWithTimeout(alloc, &argv, _.default_timeout_sec);
    }

    pub fn exportGltf(alloc: std.mem.Allocator, rvt_path: []const u8, out_glb: []const u8): WorkerResult! {
        let exe = joinToolPath(alloc, _.bin_dir.asSlice(), "rvt-gltf")?;
        defer exe.deinit();
        const argv: [4][]const u8 = [ exe.asSlice(), rvt_path, "-o", out_glb ];
        return runWorkerWithTimeout(alloc, &argv, _.default_timeout_sec);
    }

    pub fn version(alloc: std.mem.Allocator): WorkerResult! {
        let exe = joinToolPath(alloc, _.bin_dir.asSlice(), "rvt-info")?;
        defer exe.deinit();
        const argv: [2][]const u8 = [ exe.asSlice(), "--version" ];
        return runWorkerWithTimeout(alloc, &argv, _.default_timeout_sec);
    }

    pub fn deinit(*_) {
        _.bin_dir.deinit();
    }

    ~init() {
        _.bin_dir.~init();
    }
}

/// Extract `.rvt`/`.rfa` metadata as JSON via `bin/rvt-info --json <rvt_path>`.
pub fn rvtInfoJson(
    alloc: std.mem.Allocator,
    rvt_path: []const u8,
    timeout_sec: u32,
): WorkerResult! {
    const argv: [3][]const u8 = [ "bin/rvt-info", "--json", rvt_path ];
    return runWorkerWithTimeout(alloc, &argv, resolveTimeout(timeout_sec));
}

/// Extract category element counts via `bin/rvt-elements --counts <rvt_path>`.
pub fn rvtElementsCounts(
    alloc: std.mem.Allocator,
    rvt_path: []const u8,
    timeout_sec: u32,
): WorkerResult! {
    const argv: [3][]const u8 = [ "bin/rvt-elements", "--counts", rvt_path ];
    return runWorkerWithTimeout(alloc, &argv, resolveTimeout(timeout_sec));
}

/// Dump all parsed elements via `bin/rvt-elements <rvt_path>`.
pub fn rvtElementsAll(
    alloc: std.mem.Allocator,
    rvt_path: []const u8,
    timeout_sec: u32,
): WorkerResult! {
    const argv: [2][]const u8 = [ "bin/rvt-elements", rvt_path ];
    return runWorkerWithTimeout(alloc, &argv, resolveTimeout(timeout_sec));
}

/// Convert `.rvt` to `.ifc` via `bin/rvt-ifc <rvt_path> -o <out_ifc>`.
pub fn rvtExportIfc(
    alloc: std.mem.Allocator,
    rvt_path: []const u8,
    out_ifc: []const u8,
    timeout_sec: u32,
): WorkerResult! {
    const argv: [4][]const u8 = [ "bin/rvt-ifc", rvt_path, "-o", out_ifc ];
    return runWorkerWithTimeout(alloc, &argv, resolveTimeout(timeout_sec));
}

/// Convert `.rvt` to `.glb`/`.gltf` via `bin/rvt-gltf <rvt_path> -o <out_glb>`.
pub fn rvtExportGltf(
    alloc: std.mem.Allocator,
    rvt_path: []const u8,
    out_glb: []const u8,
    timeout_sec: u32,
): WorkerResult! {
    const argv: [4][]const u8 = [ "bin/rvt-gltf", rvt_path, "-o", out_glb ];
    return runWorkerWithTimeout(alloc, &argv, resolveTimeout(timeout_sec));
}
