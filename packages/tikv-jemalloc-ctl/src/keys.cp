// tikv_jemalloc_ctl::keys — Name, Mib, MibStr, and hierarchical MIB lookup/translation (src/keys.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { JemallocError } from "./error.cp";

/// Maximum numeric MIB depth supported by jemalloc (`[usize; 8]`).
pub const MAX_MIB_DEPTH: usize = 8;

/// Validated mallctl key name (`tikv_jemalloc_ctl::Name`).
pub struct Name {
    pub raw: []u8,

    pub static fn fromSlice(allocator: std.mem.Allocator, key: []const u8): !Name {
        const trimmed = std.mem.trimEnd(u8, key, "\x00");
        if (trimmed.len == 0) return JemallocError.InvalidKeyName;
        if (std.mem.indexOfScalar(u8, trimmed, 0) != null) return JemallocError.InvalidKeyName;
        if (trimmed[0] == '.' or trimmed[trimmed.len - 1] == '.') return JemallocError.InvalidKeyName;
        return .{ .raw = try unsafe { allocator.dupe(u8, trimmed) } };
    }

    pub fn asStr(): []const u8 {
        return _.raw;
    }

    pub fn segmentCount(): usize {
        let count: usize = 1;
        for (c of _.raw) {
            if (c == '.') count += 1;
        }
        return count;
    }

    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.raw, prefix);
    }

    pub fn eql(other: Name): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }

    pub fn clone(allocator: std.mem.Allocator): !Name {
        return .{ .raw = try unsafe { allocator.dupe(u8, _.raw) } };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.raw); }
    }
}

/// Numeric Management Information Base (MIB) path (`tikv_jemalloc_ctl::Mib`).
pub struct Mib {
    pub ids: [MAX_MIB_DEPTH]usize,
    pub len: usize,

    pub static fn empty(): Mib {
        return .{
            .ids = std.mem.zeroes([MAX_MIB_DEPTH]usize),
            .len = 0,
        };
    }

    pub static fn fromSlice(slice: []const usize): !Mib {
        if (slice.len == 0 or slice.len > MAX_MIB_DEPTH) return JemallocError.MibOverflow;
        let ids: [MAX_MIB_DEPTH]usize = std.mem.zeroes([MAX_MIB_DEPTH]usize);
        let i: usize = 0;
        while (i < slice.len) : (i += 1) ids[i] = slice[i];
        return .{ .ids = ids, .len = slice.len };
    }

    pub fn push(*_, id: usize): !void {
        if (_.len >= MAX_MIB_DEPTH) return JemallocError.MibOverflow;
        _.ids[_.len] = id;
        _.len += 1;
    }

    pub fn asSlice(*_): []const usize {
        return _.ids[0.._.len];
    }

    pub fn eql(other: Mib): bool {
        if (_.len != other.len) return false;
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.ids[i] != other.ids[i]) return false;
        }
        return true;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendByte('[');
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (i > 0) try out.appendSlice(", ");
            const num = try std.fmt.allocPrint(allocator, "{d}", .{_.ids[i]});
            defer { unsafe { allocator.free(num); } }
            try out.appendSlice(num);
        }
        try out.appendByte(']');
        return try out.toOwnedSlice();
    }
}

/// Mapping entry pairing a canonical mallctl key name with its numeric `Mib`.
pub struct MibMapping {
    pub name: []u8,
    pub mib: Mib,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
    }
}

/// Deterministic hierarchical MIB table assigning stable numeric MIB paths to dotted mallctl names.
pub struct MibTable {
    pub entries: std.ArrayList(MibMapping),
    pub next_leaf_id: usize,

    pub static fn init(): MibTable {
        return .{
            .entries = .empty,
            .next_leaf_id = 1,
        };
    }

    fn topNamespaceId(seg: []const u8): usize {
        if (std.mem.eql(u8, seg, "version")) return 1;
        if (std.mem.eql(u8, seg, "epoch")) return 2;
        if (std.mem.eql(u8, seg, "background_thread")) return 3;
        if (std.mem.eql(u8, seg, "max_background_threads")) return 4;
        if (std.mem.eql(u8, seg, "config")) return 5;
        if (std.mem.eql(u8, seg, "opt")) return 6;
        if (std.mem.eql(u8, seg, "thread")) return 7;
        if (std.mem.eql(u8, seg, "tcache")) return 8;
        if (std.mem.eql(u8, seg, "arena")) return 9;
        if (std.mem.eql(u8, seg, "arenas")) return 10;
        if (std.mem.eql(u8, seg, "prof")) return 11;
        if (std.mem.eql(u8, seg, "stats")) return 12;
        return 99;
    }

    /// Register or look up a numeric `Mib` for a dotted mallctl key name (`mallctlnametomib`).
    pub fn intern(*_, allocator: std.mem.Allocator, key: []const u8): !Mib {
        const clean = std.mem.trimEnd(u8, key, "\x00");
        if (clean.len == 0) return JemallocError.InvalidKeyName;
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.name, clean)) return e.mib;
        }

        let mib = Mib.empty();
        let it = std.mem.splitScalar(u8, clean, '.');
        let seg_idx: usize = 0;
        while (seg := it.next()) {
            if (seg.len == 0) return JemallocError.InvalidKeyName;
            if (seg_idx == 0) {
                try mib.push(topNamespaceId(seg));
            } else if (num := std.fmt.parseInt(usize, seg, 10) catch null) {
                try mib.push(num);
            } else {
                const leaf = _.next_leaf_id;
                _.next_leaf_id += 1;
                try mib.push(leaf);
            }
            seg_idx += 1;
        }

        try _.entries.append(allocator, .{
            .name = try unsafe { allocator.dupe(u8, clean) },
            .mib = mib,
        });
        return mib;
    }

    /// Look up an existing `Mib` by name without creating one.
    pub fn lookupByName(key: []const u8): Mib? {
        const clean = std.mem.trimEnd(u8, key, "\x00");
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.name, clean)) return e.mib;
        }
        return null;
    }

    /// Reverse-lookup a key name from a numeric `Mib`.
    pub fn lookupByMib(mib: Mib): ([]const u8)? {
        for (e of _.entries.items) {
            if (e.mib.eql(mib)) return e.name;
        }
        return null;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) _.entries.items[i].deinit(allocator);
        _.entries.deinit(allocator);
    }
}

/// Split a dotted mallctl key into segments (`"stats.arenas.0.small.allocated"` -> 5 segments).
pub fn splitKeySegments(allocator: std.mem.Allocator, key: []const u8): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);
    let it = std.mem.splitScalar(u8, std.mem.trimEnd(u8, key, "\x00"), '.');
    while (seg := it.next()) {
        if (seg.len == 0) return JemallocError.InvalidKeyName;
        try out.append(allocator, seg);
    }
    return try out.toOwnedSlice(allocator);
}
