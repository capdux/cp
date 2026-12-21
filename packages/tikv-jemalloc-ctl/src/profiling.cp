// tikv_jemalloc_ctl::profiling — Heap profiling controls (prof.active, prof.dump, prof.gdump, prof.reset)
const std = @import("std");
import { JemallocError } from "./error.cp";
import { MallctlEngine } from "./raw.cp";

/// Recorded heap profile dump metadata.
pub struct HeapProfileDump {
    pub path: []u8,
    pub epoch: u64,
    pub lg_sample: usize,
    pub total_samples: u64,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
    }
}

/// High-level jemalloc heap profiler controller (`tikv_jemalloc_ctl::profiling`).
pub struct ProfController {
    pub active: bool = false,
    pub thread_active_init: bool = true,
    pub gdump: bool = false,
    pub lg_sample: usize = 19, // 2^19 = 512 KiB default sampling interval
    pub sample_counter: u64 = 0,
    pub dumps: std.ArrayList(HeapProfileDump),

    pub static fn init(): ProfController {
        return .{
            .active = false,
            .thread_active_init = true,
            .gdump = false,
            .lg_sample = 19,
            .sample_counter = 0,
            .dumps = .empty,
        };
    }

    pub fn activate(*_, allocator: std.mem.Allocator, eng: *MallctlEngine): !void {
        try eng.write(allocator, "prof.active", .{ .bool_val = true });
        _.active = true;
    }

    pub fn deactivate(*_, allocator: std.mem.Allocator, eng: *MallctlEngine): !void {
        try eng.write(allocator, "prof.active", .{ .bool_val = false });
        _.active = false;
    }

    pub fn isActive(allocator: std.mem.Allocator, eng: *const MallctlEngine): !bool {
        * = allocator;
        return try eng.readBool("prof.active");
    }

    pub fn setGdump(*_, allocator: std.mem.Allocator, eng: *MallctlEngine, enabled: bool): !void {
        try eng.write(allocator, "prof.gdump", .{ .bool_val = enabled });
        _.gdump = enabled;
    }

    pub fn setThreadActiveInit(*_, allocator: std.mem.Allocator, eng: *MallctlEngine, enabled: bool): !void {
        try eng.write(allocator, "prof.thread_active_init", .{ .bool_val = enabled });
        _.thread_active_init = enabled;
    }

    /// Reset all accumulated profiling statistics and update `lg_prof_sample` (`prof.reset`).
    pub fn reset(*_, allocator: std.mem.Allocator, eng: *MallctlEngine, new_lg_sample: usize): !void {
        if (new_lg_sample > 62) return JemallocError.InvalidArgument;
        try eng.write(allocator, "prof.reset", .{ .usize_val = new_lg_sample });
        _.lg_sample = new_lg_sample;
        _.sample_counter = 0;
    }

    /// Record a simulated allocation sample when profiling is active.
    pub fn recordSample(*_) {
        if (_.active) _.sample_counter += 1;
    }

    /// Trigger a heap profile dump to `path` (`prof.dump`).
    pub fn dump(*_, allocator: std.mem.Allocator, eng: *MallctlEngine, path: []const u8): !void {
        if (path.len == 0) return JemallocError.InvalidArgument;
        const dup = try unsafe { allocator.dupe(u8, path) };
        defer { unsafe { allocator.free(dup); } }
        try eng.write(allocator, "prof.dump", .{ .str_val = dup });
        try _.dumps.append(allocator, .{
            .path = try unsafe { allocator.dupe(u8, path) },
            .epoch = eng.epoch_counter,
            .lg_sample = _.lg_sample,
            .total_samples = _.sample_counter,
        });
    }

    pub fn sampleIntervalBytes(): usize {
        if (_.lg_sample >= 63) return 0;
        const sh: u6 = @intCast(_.lg_sample);
        return @as(usize, 1) << sh;
    }

    pub fn dumpCount(): usize {
        return _.dumps.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.dumps.items.len) : (i += 1) _.dumps.items[i].deinit(allocator);
        _.dumps.deinit(allocator);
    }
}
