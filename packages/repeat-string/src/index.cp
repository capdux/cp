// Source: npm/repeat-string@1.6.1 (https://github.com/jonschlinkert/repeat-string, MIT) | Upstream LOC: 70 -> CP LOC: 82 (117.1%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Results cache mirroring module-level `res` and `cache` in `repeat-string@1.6.1`.
pub struct RepeatCache {
    pub alloc: std.mem.Allocator,
    pub cache: ([]u8)?,
    pub res: std.ArrayListUnmanaged(u8),

    /// Initialize an empty `RepeatCache`.
    pub static fn init(alloc: std.mem.Allocator): RepeatCache {
        return RepeatCache { alloc: alloc, cache: null, res: std.ArrayListUnmanaged(u8).empty };
    }

    /// Free all owned buffers.
    pub fn deinit(*_) {
        if (c := _.cache) { unsafe { _.alloc.free(c); } _.cache = null; }
        _.res.deinit(_.alloc);
    }

    /// Repeat `str` `num` times using the cached buffer when possible.
    pub fn repeat(*_, str: []const u8, num_in: usize): ![]u8 {
        if (num_in == 0 || str.len == 0) return try unsafe { _.alloc.alloc(u8, 0) };
        if (num_in == 1) return try unsafe { _.alloc.dupe(u8, str) };
        if (num_in == 2) {
            let out = try unsafe { _.alloc.alloc(u8, str.len * 2) };
            @memcpy(out[0..str.len], str);
            @memcpy(out[str.len..], str);
            return out;
        }

        const max = str.len * num_in;
        const hit = if (c := _.cache) std.mem.eql(u8, c, str) else false;
        if (!hit) {
            if (old := _.cache) unsafe { _.alloc.free(old); }
            _.cache = try unsafe { _.alloc.dupe(u8, str) };
            _.res.clearRetainingCapacity();
        } else if (_.res.items.len >= max) {
            return try unsafe { _.alloc.dupe(u8, _.res.items[0..max]) };
        }

        let chunk = OwnedBytes.init(_.alloc);
        try chunk.appendSlice(str);

        let num = num_in;
        while (max > _.res.items.len && num > 1) {
            if ((num & 1) != 0) try _.res.appendSlice(_.alloc, chunk.items);
            num >>= 1;
            const cur_len = chunk.items.len;
            try chunk.ensureUnusedCapacity(cur_len);
            try chunk.appendSlice(chunk.items[0..cur_len]);
        }
        try _.res.appendSlice(_.alloc, chunk.items);
        if (_.res.items.len > max) _.res.shrinkRetainingCapacity(max);
        return try unsafe { _.alloc.dupe(u8, _.res.items[0..max]) };
    }
}

/// Repeat the given `str` the specified `num` of times.
/// Mirrors `repeat(str, num)` from `repeat-string@1.6.1`.
pub fn repeat(alloc: std.mem.Allocator, str: []const u8, num_in: usize): ![]u8 {
    if (num_in == 0 || str.len == 0) return try unsafe { alloc.alloc(u8, 0) };
    if (num_in == 1) return try unsafe { alloc.dupe(u8, str) };
    if (num_in == 2) {
        let out = try unsafe { alloc.alloc(u8, str.len * 2) };
        @memcpy(out[0..str.len], str);
        @memcpy(out[str.len..], str);
        return out;
    }

    const max = str.len * num_in;
    let out = try unsafe { alloc.alloc(u8, max) };
    @memcpy(out[0..str.len], str);
    let filled: usize = str.len;
    while (filled < max) {
        const copy_len = if (filled < max - filled) filled else max - filled;
        @memcpy(out[filled..(filled + copy_len)], out[0..copy_len]);
        filled += copy_len;
    }
    return out;
}
