// Origin: /data/dev/capbim/oss/workers/bimcraftWorker.cp & BIMCraft (MIT OR Apache-2.0)
// @cap/bimcraft v0.1.0 — Isolated OS Worker bindings for MIT/Apache-2.0 `BIMCraft` CLI (`bimcraft-cli`).
// 100% Pure Safe CP Strict-RAII (zero unsafe, zero manual heap allocations).

import { OwnedStr } from "cap:col";
import proc from "./_procExec.cp";

pub const WorkerResult = proc.WorkerResult;
pub const runWorkerWithTimeout = proc.runWorkerWithTimeout;

pub const DEFAULT_BIMCRAFT_TIMEOUT_SEC: u32 = 60;

fn resolveTimeout(timeout_sec: u32): u32 {
    return if (timeout_sec == 0) DEFAULT_BIMCRAFT_TIMEOUT_SEC else timeout_sec;
}

/// Configurable `BIMCraft` isolated OS worker client with custom binary path and default timeout.
pub struct BimcraftClient {
    pub bin_path: OwnedStr,
    pub default_timeout_sec: u32,

    pub static fn init(alloc: std.mem.Allocator, bin_path: []const u8, timeout_sec: u32): BimcraftClient! {
        return BimcraftClient{
            bin_path: OwnedStr.fromSlice(alloc, if (bin_path.len > 0) bin_path else "bin/bimcraft-cli")?,
            default_timeout_sec: resolveTimeout(timeout_sec),
        };
    }

    pub fn info(alloc: std.mem.Allocator, input_path: []const u8): WorkerResult! {
        const argv: [3][]const u8 = [ _.bin_path.asSlice(), "info", input_path ];
        return runWorkerWithTimeout(alloc, &argv, _.default_timeout_sec);
    }

    pub fn convert(alloc: std.mem.Allocator, input_path: []const u8, out_path: []const u8): WorkerResult! {
        const argv: [4][]const u8 = [ _.bin_path.asSlice(), "convert", input_path, out_path ];
        return runWorkerWithTimeout(alloc, &argv, _.default_timeout_sec);
    }

    pub fn sampleExport(alloc: std.mem.Allocator, out_path: []const u8): WorkerResult! {
        const argv: [5][]const u8 = [ _.bin_path.asSlice(), "run", "--sample", "--save", out_path ];
        return runWorkerWithTimeout(alloc, &argv, _.default_timeout_sec);
    }

    pub fn version(alloc: std.mem.Allocator): WorkerResult! {
        const argv: [2][]const u8 = [ _.bin_path.asSlice(), "--version" ];
        return runWorkerWithTimeout(alloc, &argv, _.default_timeout_sec);
    }

    pub fn deinit(*_) {
        _.bin_path.deinit();
    }

    ~init() {
        _.bin_path.~init();
    }
}

/// Inspect BIM model metadata via `bin/bimcraft-cli info <input_path>`.
pub fn bimcraftInfo(
    alloc: std.mem.Allocator,
    input_path: []const u8,
    timeout_sec: u32,
): WorkerResult! {
    const argv: [3][]const u8 = [ "bin/bimcraft-cli", "info", input_path ];
    return runWorkerWithTimeout(alloc, &argv, resolveTimeout(timeout_sec));
}

/// Convert BIM model formats via `bin/bimcraft-cli convert <input_path> <out_path>`.
pub fn bimcraftConvert(
    alloc: std.mem.Allocator,
    input_path: []const u8,
    out_path: []const u8,
    timeout_sec: u32,
): WorkerResult! {
    const argv: [4][]const u8 = [ "bin/bimcraft-cli", "convert", input_path, out_path ];
    return runWorkerWithTimeout(alloc, &argv, resolveTimeout(timeout_sec));
}

/// Generate and export sample BIM project via `bin/bimcraft-cli run --sample --save <out_path>`.
pub fn bimcraftSampleExport(
    alloc: std.mem.Allocator,
    out_path: []const u8,
    timeout_sec: u32,
): WorkerResult! {
    const argv: [5][]const u8 = [ "bin/bimcraft-cli", "run", "--sample", "--save", out_path ];
    return runWorkerWithTimeout(alloc, &argv, resolveTimeout(timeout_sec));
}
