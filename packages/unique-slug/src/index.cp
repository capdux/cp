// Source: npm/unique-slug@7.0.0 (https://github.com/npm/unique-slug, ISC) | Upstream LOC: 11 -> CP LOC: 120 (1090.9%)

const std = @import("std");

const HEX_DIGITS: []const u8 = "0123456789abcdef";

/// Incremental MurmurHash3 (x86 32-bit) matching `imurmurhash` used by `unique-slug@7.0.0`.
pub struct MurmurHash3 {
    len: u32,
    rem: u32,
    k1: u32,
    h1: u32,

    pub static fn init(seed: u32): MurmurHash3 {
        return MurmurHash3 {
            len: 0,
            rem: 0,
            k1: 0,
            h1: seed,
        };
    }

    pub fn hash(*_, data: []const u8): *MurmurHash3 {
        let i: usize = 0;
        let len: u32 = @as(u32, @intCast(data.len));
        _.len +%= len;
        let k1: u32 = _.k1;
        let h1: u32 = _.h1;

        if (_.rem == 1 && len > 0) {
            k1 ^= (@as(u32, @intCast(data[i])) & 0xff) << 8;
            i += 1;
            len -= 1;
            _.rem = 2;
        }
        if (_.rem == 2 && len > 0) {
            k1 ^= (@as(u32, @intCast(data[i])) & 0xff) << 16;
            i += 1;
            len -= 1;
            _.rem = 3;
        }
        if (_.rem == 3 && len > 0) {
            k1 ^= (@as(u32, @intCast(data[i])) & 0xff) << 24;
            i += 1;
            len -= 1;
            k1 *%= 0xcc9e2d51;
            k1 = (k1 << 15) | (k1 >> 17);
            k1 *%= 0x1b873593;
            h1 ^= k1;
            h1 = (h1 << 13) | (h1 >> 19);
            h1 = h1 *% 5 +% 0xe6546b64;
            k1 = 0;
            _.rem = 0;
        }

        const rem = len & 3;
        const blocks_end = i + @as(usize, @intCast(len - rem));
        while (i < blocks_end) {
            let blk: u32 = (@as(u32, @intCast(data[i])) & 0xff)
                | ((@as(u32, @intCast(data[i + 1])) & 0xff) << 8)
                | ((@as(u32, @intCast(data[i + 2])) & 0xff) << 16)
                | ((@as(u32, @intCast(data[i + 3])) & 0xff) << 24);
            i += 4;
            blk *%= 0xcc9e2d51;
            blk = (blk << 15) | (blk >> 17);
            blk *%= 0x1b873593;
            h1 ^= blk;
            h1 = (h1 << 13) | (h1 >> 19);
            h1 = h1 *% 5 +% 0xe6546b64;
        }

        if (rem >= 1) {
            k1 = @as(u32, @intCast(data[i])) & 0xff;
            if (rem >= 2) {
                k1 ^= (@as(u32, @intCast(data[i + 1])) & 0xff) << 8;
            }
            if (rem == 3) {
                k1 ^= (@as(u32, @intCast(data[i + 2])) & 0xff) << 16;
            }
            _.rem = rem;
        }

        _.k1 = k1;
        _.h1 = h1;
        return _;
    }

    pub fn result(): u32 {
        let h1: u32 = _.h1;
        if (_.rem > 0) {
            let k1: u32 = _.k1;
            k1 *%= 0xcc9e2d51;
            k1 = (k1 << 15) | (k1 >> 17);
            k1 *%= 0x1b873593;
            h1 ^= k1;
        }
        h1 ^= _.len;
        h1 ^= h1 >> 16;
        h1 *%= 0x85ebca6b;
        h1 ^= h1 >> 13;
        h1 *%= 0xc2b2ae35;
        h1 ^= h1 >> 16;
        return h1;
    }
}

/// Format a 32-bit unsigned integer as an 8-character lowercase hex string.
pub fn formatHex8(value: u32): [8]u8 {
    let out: [8]u8 = [0; 8];
    let shift: u5 = 28;
    let i: usize = 0;
    while (i < 8) {
        const nibble: usize = @as(usize, @intCast((value >> shift) & 0x0f));
        out[i] = HEX_DIGITS[nibble];
        if (i < 7) {
            shift -= 4;
        }
        i += 1;
    }
    return out;
}

/// Generate a deterministic 8-hex-character slug for `uniq` (or random 8-hex slug when `uniq` is null/empty).
pub fn uniqueSlugBuf(uniq: ([]const u8)?): [8]u8 {
    if (uniq != null && uniq.?.len > 0) {
        let h = MurmurHash3.init(0);
        * = h.hash(uniq.?);
        return formatHex8(h.result());
    }
    let rand_bytes: [4]u8 = [0; 4];
    std.crypto.random.bytes(&rand_bytes);
    const val = std.mem.readInt(u32, &rand_bytes, .big);
    return formatHex8(val);
}

/// Allocated 8-hex-character unique slug (mirrors `uniqueSlug(uniq)`).
pub fn uniqueSlug(allocator: std.mem.Allocator, uniq: ([]const u8)?): ![]u8 {
    const buf = uniqueSlugBuf(uniq);
    return allocator.dupe(u8, &buf);
}
