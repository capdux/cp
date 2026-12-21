// tikv_jemalloc_ctl::stats_print — Structured jemalloc_stats_print options & text/JSON formatter (src/stats_print.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { MallctlEngine } from "./raw.cp";
import { StatsSnapshot } from "./stats.cp";

/// Options mirroring `tikv_jemalloc_ctl::stats_print::Options` (`g`, `m`, `d`, `a`, `b`, `l`, `e`, `x`, `J`).
pub struct StatsPrintOptions {
    pub skip_constants: bool = false, // 'g'
    pub skip_merged_arenas: bool = false, // 'm'
    pub skip_destroyed_arenas: bool = false, // 'd'
    pub skip_per_arena: bool = false, // 'a'
    pub skip_bin_stats: bool = false, // 'b'
    pub skip_large_stats: bool = false, // 'l'
    pub skip_extents: bool = false, // 'e'
    pub skip_mutex_stats: bool = false, // 'x'
    pub json_format: bool = false, // 'J'

    pub static fn defaults(): StatsPrintOptions {
        return .{};
    }

    pub static fn jsonOnly(): StatsPrintOptions {
        return .{
            .skip_per_arena = true,
            .skip_bin_stats = true,
            .skip_large_stats = true,
            .skip_extents = true,
            .json_format = true,
        };
    }

    pub static fn compactSummary(): StatsPrintOptions {
        return .{
            .skip_constants = true,
            .skip_per_arena = true,
            .skip_bin_stats = true,
            .skip_large_stats = true,
            .skip_extents = true,
            .skip_mutex_stats = true,
            .json_format = false,
        };
    }

    /// Encode options into jemalloc's single-character `opts` flag string.
    pub fn toFlagString(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        if (_.skip_constants) try out.appendByte('g');
        if (_.skip_merged_arenas) try out.appendByte('m');
        if (_.skip_destroyed_arenas) try out.appendByte('d');
        if (_.skip_per_arena) try out.appendByte('a');
        if (_.skip_bin_stats) try out.appendByte('b');
        if (_.skip_large_stats) try out.appendByte('l');
        if (_.skip_extents) try out.appendByte('e');
        if (_.skip_mutex_stats) try out.appendByte('x');
        if (_.json_format) try out.appendByte('J');
        return try out.toOwnedSlice();
    }
}

/// Format jemalloc statistics output (either human-readable or JSON) matching `stats_print::stats_print`.
pub fn formatStatsPrint(
    allocator: std.mem.Allocator,
    eng: *MallctlEngine,
    opts: StatsPrintOptions,
): ![]u8 {
    const snap = try StatsSnapshot.readFresh(allocator, eng);
    let ver_v = try eng.read(allocator, "version");
    defer ver_v.deinit(allocator);
    const ver = try ver_v.asStr();

    if (opts.json_format) {
        return try std.fmt.allocPrint(
            allocator,
            "{{\"jemalloc\":{{\"version\":\"{s}\",\"stats\":{{\"allocated\":{d},\"active\":{d},\"metadata\":{d},\"resident\":{d},\"mapped\":{d},\"retained\":{d}}}}}}}\n",
            .{ ver, snap.allocated, snap.active, snap.metadata, snap.resident, snap.mapped, snap.retained },
        );
    }

    let buf = OwnedBytes.init(allocator);

    try buf.appendSlice("___ Begin jemalloc statistics ___\n");
    if (!opts.skip_constants) {
        const header = try std.fmt.allocPrint(allocator, "Version: \"{s}\"\n", .{ver});
        defer { unsafe { allocator.free(header); } }
        try buf.appendSlice(header);
    }
    const body = try std.fmt.allocPrint(
        allocator,
        "Allocated: {d}, active: {d}, metadata: {d}, resident: {d}, mapped: {d}, retained: {d}\n",
        .{ snap.allocated, snap.active, snap.metadata, snap.resident, snap.mapped, snap.retained },
    );
    defer { unsafe { allocator.free(body); } }
    try buf.appendSlice(body);
    try buf.appendSlice("--- End jemalloc statistics ---\n");
    return try buf.toOwnedSlice();
}
