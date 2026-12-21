// Yeast: tiny growing base-64 URL-safe ID generator (contrib/yeast.js 1:1 port)
const std = @import("std");

pub const YEAST_ALPHABET: []const u8 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-_";
pub const YEAST_BASE: u64 = 64;

/// Map a single Yeast alphabet character to its 0..63 value.
pub fn yeastCharValue(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'A' && ch <= 'Z') return (ch - 'A') + 10;
    if (ch >= 'a' && ch <= 'z') return (ch - 'a') + 36;
    if (ch == '-') return 62;
    if (ch == '_') return 63;
    return null;
}

/// Encode a non-negative integer into a Yeast base-64 string (`encode`).
pub fn yeastEncode(alloc: std.mem.Allocator, num_in: u64): ![]u8 {
    let buf: [16]u8 = undefined;
    let pos: usize = 16;
    let num = num_in;
    while (true) {
        pos -= 1;
        const idx: usize = @intCast(num % YEAST_BASE);
        buf[pos] = YEAST_ALPHABET[idx];
        num = num / YEAST_BASE;
        if (num == 0) break;
    }
    return try unsafe { alloc.dupe(u8, buf[pos..16]) };
}

/// Decode a Yeast base-64 string back into an unsigned 64-bit integer (`decode`).
pub fn yeastDecode(str: []const u8): u64? {
    if (str.len == 0) return null;
    let decoded: u64 = 0;
    for (ch of str) {
        const v = yeastCharValue(ch) orelse return null;
        decoded = decoded * YEAST_BASE + @as(u64, v);
    }
    return decoded;
}

/// Stateful Yeast ID generator producing monotonically increasing, collision-free IDs.
pub struct YeastGenerator {
    pub seed: u64,
    pub prev_ts: u64,
    pub has_prev: bool,

    pub static fn init(): YeastGenerator {
        return YeastGenerator {
            seed: 0,
            prev_ts: 0,
            has_prev: false,
        };
    }

    /// Generate the next unique Yeast ID for the supplied millisecond timestamp.
    pub fn nextAt(*_, now_ms: u64): ![]u8 {
        return try _.nextAtAlloc(std.heap.page_allocator, now_ms);
    }

    /// Generate the next unique Yeast ID using an explicit allocator and timestamp.
    pub fn nextAtAlloc(*_, alloc: std.mem.Allocator, now_ms: u64): ![]u8 {
        const now_str = try yeastEncode(alloc, now_ms);
        if (!_.has_prev || now_ms != _.prev_ts) {
            _.seed = 0;
            _.prev_ts = now_ms;
            _.has_prev = true;
            return now_str;
        }
        defer { unsafe { alloc.free(now_str); } }
        const seed_str = try yeastEncode(alloc, _.seed);
        defer { unsafe { alloc.free(seed_str); } }
        _.seed += 1;
        return try std.fmt.allocPrint(alloc, "{s}.{s}", .{ now_str, seed_str });
    }
}
