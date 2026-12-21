// Capability-confined temporary file and directory primitives with automatic cleanup.
const std = @import("std");
import { CapIoError } from "./errors.cp";
import { DirOptions, OpenOptions } from "./fs_types.cp";
import {
    CapDirHandle,
    CapFileHandle,
    createDirBeneath,
    openBeneath,
    openDirBeneath,
    removeDirAllBeneath,
    removeFileBeneath,
} from "./posix_backend.cp";

/// Deterministic/PRNG unique name generator for capability-scoped temporary entries.
pub struct TempNameGenerator {
    state: u64;

    pub static fn init(seed: u64): TempNameGenerator {
        const s = if (seed == 0) 0x9E37_79B9_7F4A_7C15 else seed;
        return .{ .state = s };
    }

    pub static fn fromClock(): TempNameGenerator {
        const ns_i128: i128 = std.Io.Clock.real.now(std.Io.Threaded.global_single_threaded.io()).nanoseconds;
        const ns: u64 = @truncate(@as(u128, @bitCast(ns_i128)));
        return TempNameGenerator.init(ns ^ 0xA5A5_5A5A_1234_5678);
    }

    pub fn nextU64(*_): u64 {
        // xorshift64*
        let x = _.state;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        _.state = x;
        return x *% 0x2545_F491_4F6C_DD1D;
    }

    pub fn nextNameAlloc(*_, allocator: std.mem.Allocator, prefix: []const u8, suffix: []const u8): ([]u8)! {
        const val = _.nextU64();
        return std.fmt.allocPrint(allocator, "{s}{x:0>16}{s}", .{ prefix, val, suffix });
    }
}

/// Capability-confined temporary file created with `O_CREAT | O_EXCL` beneath a `CapDirHandle`.
/// Automatically deletes the file on `deinit()` unless `keep()` is called.
pub struct CapTempFile {
    allocator: std.mem.Allocator;
    parent: CapDirHandle;
    rel_name: []u8;
    file: CapFileHandle;
    persist: bool;

    pub static fn createIn(
        allocator: std.mem.Allocator,
        parent: CapDirHandle,
        prefix: []const u8,
        suffix: []const u8,
    ): CapTempFile! {
        let gen = TempNameGenerator.fromClock();
        let opts = OpenOptions.init();
        * = opts.setRead(true).setWrite(true).setCreateNew(true).setMode(0o600);

        let attempts: u32 = 0;
        while (attempts < 64) {
            const candidate = try gen.nextNameAlloc(allocator, prefix, suffix);
            const opened = openBeneath(allocator, parent, candidate, opts) catch |e| {
                unsafe { allocator.free(candidate); }
                if (e == CapIoError.AlreadyExists) {
                    attempts += 1;
                    continue;
                }
                return e;
            };
            return .{
                .allocator = allocator,
                .parent = parent,
                .rel_name = candidate,
                .file = opened,
                .persist = false,
            };
        }
        return CapIoError.AlreadyExists;
    }

    pub fn name(): []const u8 {
        return _.rel_name;
    }

    pub fn fileMut(*_): *CapFileHandle {
        return &_.file;
    }

    pub fn keep(*_) {
        _.persist = true;
    }

    pub fn deinit(*_) {
        _.file.close();
        if (!_.persist) {
            removeFileBeneath(_.allocator, _.parent, _.rel_name) catch {};
        }
        unsafe { _.allocator.free(_.rel_name); }
    }
}

/// Capability-confined temporary subdirectory created beneath a `CapDirHandle`.
/// Automatically removes the directory tree on `deinit()` unless `keep()` is called.
pub struct CapTempDir {
    allocator: std.mem.Allocator;
    parent: CapDirHandle;
    rel_name: []u8;
    dir: CapDirHandle;
    persist: bool;

    pub static fn createIn(
        allocator: std.mem.Allocator,
        parent: CapDirHandle,
        prefix: []const u8,
    ): CapTempDir! {
        let gen = TempNameGenerator.fromClock();
        let opts = DirOptions.init();
        * = opts.setMode(0o700);

        let attempts: u32 = 0;
        while (attempts < 64) {
            const candidate = try gen.nextNameAlloc(allocator, prefix, "");
            createDirBeneath(allocator, parent, candidate, opts) catch |e| {
                unsafe { allocator.free(candidate); }
                if (e == CapIoError.AlreadyExists) {
                    attempts += 1;
                    continue;
                }
                return e;
            };
            const opened = openDirBeneath(allocator, parent, candidate) catch |e| {
                removeDirAllBeneath(allocator, parent, candidate) catch {};
                unsafe { allocator.free(candidate); }
                return e;
            };
            return .{
                .allocator = allocator,
                .parent = parent,
                .rel_name = candidate,
                .dir = opened,
                .persist = false,
            };
        }
        return CapIoError.AlreadyExists;
    }

    pub fn name(): []const u8 {
        return _.rel_name;
    }

    pub fn handle(): CapDirHandle {
        return _.dir;
    }

    pub fn keep(*_) {
        _.persist = true;
    }

    pub fn deinit(*_) {
        _.dir.close();
        if (!_.persist) {
            removeDirAllBeneath(_.allocator, _.parent, _.rel_name) catch {};
        }
        unsafe { _.allocator.free(_.rel_name); }
    }
}
