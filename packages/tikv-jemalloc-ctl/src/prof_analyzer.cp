// tikv_jemalloc_ctl::prof_analyzer — MALLOC_CONF parser/validator & heap profile callsite analyzer
const std = @import("std");
import { JemallocError } from "./error.cp";

/// Parsed `key:value` entry from `MALLOC_CONF` (e.g. `"prof:true,lg_prof_sample:19,dirty_decay_ms:5000"`).
pub struct MallocConfEntry {
    pub key: []u8,
    pub value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.key);
        allocator.free(_.value);
    }
}

/// Parsed `MALLOC_CONF` configuration set.
pub struct MallocConf {
    pub entries: std.ArrayList(MallocConfEntry),

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): !MallocConf {
        let entries: std.ArrayList(MallocConfEntry) = .empty;
        errdefer {
            let i: usize = 0;
            while (i < entries.items.len) : (i += 1) entries.items[i].deinit(allocator);
            entries.deinit(allocator);
        }

        const trimmed = std.mem.trim(u8, raw, " \t\r\n");
        if (trimmed.len == 0) return .{ .entries = entries };

        let it = std.mem.splitScalar(u8, trimmed, ',');
        while (part := it.next()) {
            const p = std.mem.trim(u8, part, " \t");
            if (p.len == 0) continue;
            const colon = std.mem.indexOfScalar(u8, p, ':') orelse return JemallocError.InvalidArgument;
            const k = std.mem.trim(u8, p[0..colon], " \t");
            const v = std.mem.trim(u8, p[colon + 1 ..], " \t");
            if (k.len == 0 or v.len == 0) return JemallocError.InvalidArgument;
            const dk = try allocator.dupe(u8, k);
            errdefer allocator.free(dk);
            const dv = try allocator.dupe(u8, v);
            try entries.append(allocator, .{ .key = dk, .value = dv });
        }
        return .{ .entries = entries };
    }

    pub fn get(key: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) return e.value;
        }
        return null;
    }

    pub fn getBool(key: []const u8): bool? {
        const v = _.get(key) orelse return null;
        if (std.mem.eql(u8, v, "true")) return true;
        if (std.mem.eql(u8, v, "false")) return false;
        return null;
    }

    pub fn getInt(key: []const u8): i64? {
        const v = _.get(key) orelse return null;
        return std.fmt.parseInt(i64, v, 10) catch null;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (i > 0) try out.append(allocator, ',');
            try out.appendSlice(allocator, _.entries.items[i].key);
            try out.append(allocator, ':');
            try out.appendSlice(allocator, _.entries.items[i].value);
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) _.entries.items[i].deinit(allocator);
        _.entries.deinit(allocator);
    }
}

/// Single sampled allocation callsite in a jemalloc heap profile (`jeprof`).
pub struct HeapCallsite {
    pub stack_trace: []u8,
    pub live_objects: u64,
    pub live_bytes: u64,
    pub total_objects: u64,
    pub total_bytes: u64,

    pub fn avgObjectSize(): u64 {
        if (_.live_objects == 0) return 0;
        return _.live_bytes / _.live_objects;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.stack_trace);
    }
}

/// Aggregated heap profile report supporting folded flamegraph export and leak detection.
pub struct HeapProfileReport {
    pub callsites: std.ArrayList(HeapCallsite),

    pub static fn init(): HeapProfileReport {
        return .{ .callsites = .empty };
    }

    pub fn addSample(*_, allocator: std.mem.Allocator, stack_trace: []const u8, live_objs: u64, live_bytes: u64, total_objs: u64, total_bytes: u64): !void {
        try _.callsites.append(allocator, .{
            .stack_trace = try allocator.dupe(u8, stack_trace),
            .live_objects = live_objs,
            .live_bytes = live_bytes,
            .total_objects = total_objs,
            .total_bytes = total_bytes,
        });
    }

    pub fn totalLiveBytes(): u64 {
        let sum: u64 = 0;
        for (c of _.callsites.items) sum += c.live_bytes;
        return sum;
    }

    pub fn totalAllocatedBytes(): u64 {
        let sum: u64 = 0;
        for (c of _.callsites.items) sum += c.total_bytes;
        return sum;
    }

    /// Export all callsites in folded stack format (`frame1;frame2 <live_bytes>`) for flamegraphs.
    pub fn formatFoldedFlamegraph(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        for (c of _.callsites.items) {
            if (c.live_bytes == 0) continue;
            const line = try std.fmt.allocPrint(allocator, "{s} {d}\n", .{ c.stack_trace, c.live_bytes });
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn count(): usize {
        return _.callsites.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.callsites.items.len) : (i += 1) _.callsites.items[i].deinit(allocator);
        _.callsites.deinit(allocator);
    }
}
