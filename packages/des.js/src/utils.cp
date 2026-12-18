// Low-level DES bit permutation, expansion, S-box substitution, and byte helpers.
// Ported from indutny/des.js/lib/des/utils.js.

const std = @import("std");
import { readU32BE, writeU32BE } from "cap:bin";

pub fn readUInt32BE(bytes: []const u8, off: usize): u32 {
    return readU32BE(bytes, off) orelse 0;
}

pub fn writeUInt32BE(bytes: []u8, val: u32, off: usize) {
    writeU32BE(bytes, off, val);
}

pub fn ip(in_l: u32, in_r: u32, out: []u32, off: usize) {
    let out_l: u32 = 0;
    let out_r: u32 = 0;

    let i: i32 = 6;
    while (i >= 0) : (i -= 2) {
        let j: i32 = 0;
        while (j <= 24) : (j += 8) {
            out_l <<= 1;
            const sh: u5 = @intCast(j + i);
            out_l |= (in_r >> sh) & 1;
        }
        j = 0;
        while (j <= 24) : (j += 8) {
            out_l <<= 1;
            const sh: u5 = @intCast(j + i);
            out_l |= (in_l >> sh) & 1;
        }
    }

    i = 6;
    while (i >= 0) : (i -= 2) {
        let j: i32 = 1;
        while (j <= 25) : (j += 8) {
            out_r <<= 1;
            const sh: u5 = @intCast(j + i);
            out_r |= (in_r >> sh) & 1;
        }
        j = 1;
        while (j <= 25) : (j += 8) {
            out_r <<= 1;
            const sh: u5 = @intCast(j + i);
            out_r |= (in_l >> sh) & 1;
        }
    }

    out[off] = out_l;
    out[off + 1] = out_r;
}

pub fn rip(in_l: u32, in_r: u32, out: []u32, off: usize) {
    let out_l: u32 = 0;
    let out_r: u32 = 0;

    for (i of 0..4) {
        let j: i32 = 24;
        while (j >= 0) : (j -= 8) {
            const sh: u5 = @intCast(j + @as(i32, @intCast(i)));
            out_l <<= 1;
            out_l |= (in_r >> sh) & 1;
            out_l <<= 1;
            out_l |= (in_l >> sh) & 1;
        }
    }
    for (i of 4..8) {
        let j: i32 = 24;
        while (j >= 0) : (j -= 8) {
            const sh: u5 = @intCast(j + @as(i32, @intCast(i)));
            out_r <<= 1;
            out_r |= (in_r >> sh) & 1;
            out_r <<= 1;
            out_r |= (in_l >> sh) & 1;
        }
    }

    out[off] = out_l;
    out[off + 1] = out_r;
}

pub fn pc1(in_l: u32, in_r: u32, out: []u32, off: usize) {
    let out_l: u32 = 0;
    let out_r: u32 = 0;

    let i: i32 = 7;
    while (i >= 5) : (i -= 1) {
        let j: i32 = 0;
        while (j <= 24) : (j += 8) {
            const sh: u5 = @intCast(j + i);
            out_l <<= 1;
            out_l |= (in_r >> sh) & 1;
        }
        j = 0;
        while (j <= 24) : (j += 8) {
            const sh: u5 = @intCast(j + i);
            out_l <<= 1;
            out_l |= (in_l >> sh) & 1;
        }
    }
    {
        let j: i32 = 0;
        while (j <= 24) : (j += 8) {
            const sh: u5 = @intCast(j + 4);
            out_l <<= 1;
            out_l |= (in_r >> sh) & 1;
        }
    }

    i = 1;
    while (i <= 3) : (i += 1) {
        let j: i32 = 0;
        while (j <= 24) : (j += 8) {
            const sh: u5 = @intCast(j + i);
            out_r <<= 1;
            out_r |= (in_r >> sh) & 1;
        }
        j = 0;
        while (j <= 24) : (j += 8) {
            const sh: u5 = @intCast(j + i);
            out_r <<= 1;
            out_r |= (in_l >> sh) & 1;
        }
    }
    {
        let j: i32 = 0;
        while (j <= 24) : (j += 8) {
            const sh: u5 = @intCast(j + 4);
            out_r <<= 1;
            out_r |= (in_l >> sh) & 1;
        }
    }

    out[off] = out_l;
    out[off + 1] = out_r;
}

pub fn r28shl(num: u32, shift: u5): u32 {
    const rsh: u5 = @intCast(28 - @as(u32, shift));
    return ((num << shift) & 0x0fffffff) | (num >> rsh);
}

const PC2_TABLE: [48]u5 = [
    14, 11, 17, 4, 27, 23, 25, 0,
    13, 22, 7, 18, 5, 9, 16, 24,
    2, 20, 12, 21, 1, 8, 15, 26,
    15, 4, 25, 19, 9, 1, 26, 16,
    5, 11, 23, 8, 12, 7, 17, 0,
    22, 3, 10, 14, 6, 20, 27, 24,
];

pub fn pc2(in_l: u32, in_r: u32, out: []u32, off: usize) {
    let out_l: u32 = 0;
    let out_r: u32 = 0;
    for (i of 0..24) {
        out_l <<= 1;
        out_l |= (in_l >> PC2_TABLE[i]) & 1;
    }
    for (i of 24..48) {
        out_r <<= 1;
        out_r |= (in_r >> PC2_TABLE[i]) & 1;
    }
    out[off] = out_l;
    out[off + 1] = out_r;
}

pub fn expand(r: u32, out: []u32, off: usize) {
    let out_l: u32 = ((r & 1) << 5) | (r >> 27);
    let out_r: u32 = 0;
    let i: i32 = 23;
    while (i >= 15) : (i -= 4) {
        const sh: u5 = @intCast(i);
        out_l <<= 6;
        out_l |= (r >> sh) & 0x3f;
    }
    i = 11;
    while (i >= 3) : (i -= 4) {
        const sh: u5 = @intCast(i);
        out_r |= (r >> sh) & 0x3f;
        out_r <<= 6;
    }
    out_r |= ((r & 0x1f) << 1) | (r >> 31);
    out[off] = out_l;
    out[off + 1] = out_r;
}

const S_TABLE: [512]u8 = [
    14, 0, 4, 15, 13, 7, 1, 4, 2, 14, 15, 2, 11, 13, 8, 1,
    3, 10, 10, 6, 6, 12, 12, 11, 5, 9, 9, 5, 0, 3, 7, 8,
    4, 15, 1, 12, 14, 8, 8, 2, 13, 4, 6, 9, 2, 1, 11, 7,
    15, 5, 12, 11, 9, 3, 7, 14, 3, 10, 10, 0, 5, 6, 0, 13,
    15, 3, 1, 13, 8, 4, 14, 7, 6, 15, 11, 2, 3, 8, 4, 14,
    9, 12, 7, 0, 2, 1, 13, 10, 12, 6, 0, 9, 5, 11, 10, 5,
    0, 13, 14, 8, 7, 10, 11, 1, 10, 3, 4, 15, 13, 4, 1, 2,
    5, 11, 8, 6, 12, 7, 6, 12, 9, 0, 3, 5, 2, 14, 15, 9,
    10, 13, 0, 7, 9, 0, 14, 9, 6, 3, 3, 4, 15, 6, 5, 10,
    1, 2, 13, 8, 12, 5, 7, 14, 11, 12, 4, 11, 2, 15, 8, 1,
    13, 1, 6, 10, 4, 13, 9, 0, 8, 6, 15, 9, 3, 8, 0, 7,
    11, 4, 1, 15, 2, 14, 12, 3, 5, 11, 10, 5, 14, 2, 7, 12,
    7, 13, 13, 8, 14, 11, 3, 5, 0, 6, 6, 15, 9, 0, 10, 3,
    1, 4, 2, 7, 8, 2, 5, 12, 11, 1, 12, 10, 4, 14, 15, 9,
    10, 3, 6, 15, 9, 0, 0, 6, 12, 10, 11, 1, 7, 13, 13, 8,
    15, 9, 1, 4, 3, 5, 14, 11, 5, 12, 2, 7, 8, 2, 4, 14,
    2, 14, 12, 11, 4, 2, 1, 12, 7, 4, 10, 7, 11, 13, 6, 1,
    8, 5, 5, 0, 3, 15, 15, 10, 13, 3, 0, 9, 14, 8, 9, 6,
    4, 11, 2, 8, 1, 12, 11, 7, 10, 1, 13, 14, 7, 2, 8, 13,
    15, 6, 9, 15, 12, 0, 5, 9, 6, 10, 3, 4, 0, 5, 14, 3,
    12, 10, 1, 15, 10, 4, 15, 2, 9, 7, 2, 12, 6, 9, 8, 5,
    0, 6, 13, 1, 3, 13, 4, 14, 14, 0, 7, 11, 5, 3, 11, 8,
    9, 4, 14, 3, 15, 2, 5, 12, 2, 9, 8, 5, 12, 15, 3, 10,
    7, 11, 0, 14, 4, 1, 10, 7, 1, 6, 13, 0, 11, 8, 6, 13,
    4, 13, 11, 0, 2, 11, 14, 7, 15, 4, 0, 9, 8, 1, 13, 10,
    3, 14, 12, 3, 9, 5, 7, 12, 5, 2, 10, 15, 6, 8, 1, 6,
    1, 6, 4, 11, 11, 13, 13, 8, 12, 1, 3, 4, 7, 10, 14, 7,
    10, 9, 15, 5, 6, 0, 8, 15, 0, 14, 5, 2, 9, 3, 2, 12,
    13, 1, 2, 15, 8, 13, 4, 8, 6, 10, 15, 3, 11, 7, 1, 4,
    10, 12, 9, 5, 3, 6, 14, 11, 5, 0, 0, 14, 12, 9, 7, 2,
    7, 2, 11, 1, 4, 14, 1, 7, 9, 4, 12, 10, 14, 8, 2, 13,
    0, 15, 6, 12, 10, 9, 13, 0, 15, 3, 3, 5, 5, 6, 8, 11,
];

pub fn substitute(in_l: u32, in_r: u32): u32 {
    let out: u32 = 0;
    for (i of 0..4) {
        const sh: u5 = @intCast(18 - i * 6);
        const b: usize = @intCast((in_l >> sh) & 0x3f);
        out = (out << 4) | @as(u32, S_TABLE[i * 64 + b]);
    }
    for (i of 0..4) {
        const sh: u5 = @intCast(18 - i * 6);
        const b: usize = @intCast((in_r >> sh) & 0x3f);
        out = (out << 4) | @as(u32, S_TABLE[256 + i * 64 + b]);
    }
    return out;
}

const PERMUTE_TABLE: [32]u5 = [
    16, 25, 12, 11, 3, 20, 4, 15, 31, 17, 9, 6, 27, 14, 1, 22,
    30, 24, 8, 18, 0, 5, 29, 23, 13, 19, 2, 26, 10, 21, 28, 7,
];

pub fn permute(num: u32): u32 {
    let out: u32 = 0;
    for (i of 0..32) {
        out = (out << 1) | ((num >> PERMUTE_TABLE[i]) & 1);
    }
    return out;
}

pub fn padSplit(alloc: std.mem.Allocator, num: u32, size: usize, group: usize): ![]u8 {
    let list: std.ArrayListUnmanaged(u8) = .empty;
    errdefer list.deinit(alloc);
    let idx: usize = 0;
    while (idx < size) : (idx += 1) {
        if (idx > 0 && group > 0 && (idx % group) == 0) {
            try list.append(alloc, ' ');
        }
        const bit_pos: usize = size - 1 - idx;
        const bit: u8 = if (bit_pos < 32 && ((num >> @as(u5, @intCast(bit_pos))) & 1) != 0) { '1' } else { '0' };
        try list.append(alloc, bit);
    }
    return list.toOwnedSlice(alloc);
}
