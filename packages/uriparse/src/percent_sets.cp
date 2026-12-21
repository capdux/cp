// WHATWG & RFC 3986 named percent-encoding character sets and custom set encoder.
const std = @import("std");
import { HEX_UPPER, isUnreserved } from "./utility.cp";

/// A 256-bit bitmap defining which byte values MUST be percent-encoded.
pub struct PercentEncodeSet {
    pub mask: [4]u64,

    pub static fn empty(): PercentEncodeSet {
        return PercentEncodeSet { mask: [ 0, 0, 0, 0 ] };
    }

    /// Marks byte `b` as requiring percent-encoding.
    pub fn add(*_, b: u8) {
        const w: usize = @as(usize, b) >> 6;
        const bit: u6 = @intCast(b & 63);
        _.mask[w] |= (@as(u64, 1) << bit);
    }

    /// Unmarks byte `b` (allows it unencoded).
    pub fn remove(*_, b: u8) {
        const w: usize = @as(usize, b) >> 6;
        const bit: u6 = @intCast(b & 63);
        _.mask[w] &= ~(@as(u64, 1) << bit);
    }

    /// Marks an inclusive range `lo..=hi` as requiring percent-encoding.
    pub fn addRange(*_, lo: u8, hi: u8) {
        let cur: usize = @as(usize, lo);
        const end: usize = @as(usize, hi);
        while (cur <= end) {
            _.add(@intCast(cur));
            cur += 1;
        }
    }

    /// Marks every byte in `bytes` as requiring percent-encoding.
    pub fn addSlice(*_, bytes: []const u8) {
        for (i of 0..bytes.len) {
            _.add(bytes[i]);
        }
    }

    /// Returns true if byte `b` must be percent-encoded under this set.
    pub fn shouldEncode(b: u8): bool {
        const w: usize = @as(usize, b) >> 6;
        const bit: u6 = @intCast(b & 63);
        return (_.mask[w] & (@as(u64, 1) << bit)) != 0;
    }

    /// Returns a new set equal to the union of `this` and `other`.
    pub fn unionWith(other: PercentEncodeSet): PercentEncodeSet {
        return PercentEncodeSet {
            mask: [
                _.mask[0] | other.mask[0],
                _.mask[1] | other.mask[1],
                _.mask[2] | other.mask[2],
                _.mask[3] | other.mask[3],
            ],
        };
    }

    /// WHATWG C0 control percent-encode set (`0x00..=0x1F` and `0x7F..=0xFF`).
    pub static fn controls(): PercentEncodeSet {
        let s = PercentEncodeSet.empty();
        s.addRange(0x00, 0x1F);
        s.addRange(0x7F, 0xFF);
        return s;
    }

    /// WHATWG fragment percent-encode set: controls + space, `"`, `<`, `>`, `` ` ``.
    pub static fn fragment(): PercentEncodeSet {
        let s = PercentEncodeSet.controls();
        s.addSlice(" \"<>`");
        return s;
    }

    /// WHATWG query percent-encode set: controls + space, `"`, `#`, `<`, `>`.
    pub static fn query(): PercentEncodeSet {
        let s = PercentEncodeSet.controls();
        s.addSlice(" \"#<>");
        return s;
    }

    /// WHATWG path percent-encode set: fragment + `#`, `?`, `{`, `}`.
    pub static fn path(): PercentEncodeSet {
        let s = PercentEncodeSet.fragment();
        s.addSlice("#?{}");
        return s;
    }

    /// WHATWG userinfo percent-encode set: path + `/`, `:`, `;`, `=`, `@`, `[`, `\`, `]`, `^`, `|`.
    pub static fn userinfo(): PercentEncodeSet {
        let s = PercentEncodeSet.path();
        s.addSlice("/:;<=>?@[\\]^|");
        return s;
    }

    /// WHATWG component percent-encode set (equivalent to JS `encodeURIComponent`).
    pub static fn component(): PercentEncodeSet {
        let s = PercentEncodeSet.userinfo();
        s.addSlice("$%&+,");
        return s;
    }

    /// Strict RFC 3986 unreserved-only encode set (encodes everything except ALPHA/DIGIT/`-._~`).
    pub static fn rfc3986Unreserved(): PercentEncodeSet {
        let s = PercentEncodeSet.empty();
        for (i of 0..256) {
            const b: u8 = @intCast(i);
            if (!isUnreserved(b)) s.add(b);
        }
        return s;
    }

    /// Computes exact encoded byte length of `input` under this encode set.
    pub fn encodedLen(input: []const u8): usize {
        let total: usize = 0;
        for (i of 0..input.len) {
            total += if (_.shouldEncode(input[i])) 3 else 1;
        }
        return total;
    }

    /// Returns true if any byte in `input` requires encoding under this set.
    pub fn needsEncoding(input: []const u8): bool {
        for (i of 0..input.len) {
            if (_.shouldEncode(input[i])) return true;
        }
        return false;
    }

    /// Encodes `input` into an owned slice using this `PercentEncodeSet`.
    pub fn encode(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
        const out_len = _.encodedLen(input);
        let out = try unsafe { alloc.alloc(u8, out_len) };
        let pos: usize = 0;
        for (i of 0..input.len) {
            const b = input[i];
            if (_.shouldEncode(b)) {
                out[pos] = '%';
                out[pos + 1] = HEX_UPPER[@as(usize, b >> 4)];
                out[pos + 2] = HEX_UPPER[@as(usize, b & 0x0F)];
                pos += 3;
            } else {
                out[pos] = b;
                pos += 1;
            }
        }
        return out;
    }

    /// Appends the encoded form of `input` into `out`.
    pub fn encodeInto(input: []const u8, out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        try out.ensureUnusedCapacity(alloc, _.encodedLen(input));
        for (i of 0..input.len) {
            const b = input[i];
            if (_.shouldEncode(b)) {
                try out.append(alloc, '%');
                try out.append(alloc, HEX_UPPER[@as(usize, b >> 4)]);
                try out.append(alloc, HEX_UPPER[@as(usize, b & 0x0F)]);
            } else {
                try out.append(alloc, b);
            }
        }
    }
}

/// Convenience helper: encodes `input` using the WHATWG `component` set (like `encodeURIComponent`).
pub fn encodeUriComponent(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return PercentEncodeSet.component().encode(alloc, input);
}

/// Convenience helper: encodes `input` using the WHATWG `path` set.
pub fn encodeUriPath(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return PercentEncodeSet.path().encode(alloc, input);
}

/// Convenience helper: encodes `input` using the WHATWG `query` set.
pub fn encodeUriQuery(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return PercentEncodeSet.query().encode(alloc, input);
}
