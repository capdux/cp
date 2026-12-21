const std = @import("std");

pub const DB: u5 = 30;
pub const DB_USIZE: usize = 30;
pub const DV: u64 = @as(u64, 1) << 30;
pub const DM: u32 = (@as(u32, 1) << 30) - 1;

pub const BI_RM: []const u8 = "0123456789abcdefghijklmnopqrstuvwxyz";

pub const LOWPRIMES: [100]u32 = [
    2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71,
    73, 79, 83, 89, 97, 101, 103, 107, 109, 113, 127, 131, 137, 139, 149, 151, 157, 163, 167, 173,
    179, 181, 191, 193, 197, 199, 211, 223, 227, 229, 233, 239, 241, 251, 257, 263, 269, 271, 277, 281,
    283, 293, 307, 311, 313, 317, 331, 337, 347, 349, 353, 359, 367, 373, 379, 383, 389, 397, 401, 409,
    419, 421, 431, 433, 439, 443, 449, 457, 461, 463, 467, 479, 487, 491, 499, 503, 509, 521, 523, 541
];

pub fn int2char(n: usize): u8 {
    if (n < BI_RM.len) return BI_RM[n];
    return '0';
}

pub fn char2int(c: u8): i32 {
    if (c >= '0' && c <= '9') return @intCast(c - '0');
    if (c >= 'a' && c <= 'z') return @intCast(c - 'a' + 10);
    if (c >= 'A' && c <= 'Z') return @intCast(c - 'A' + 10);
    return -1;
}

pub fn nbits(xVal: u32): usize {
    let x = xVal;
    let r: usize = 1;
    if ((x >> 16) != 0) { x >>= 16; r += 16; }
    if ((x >> 8) != 0) { x >>= 8; r += 8; }
    if ((x >> 4) != 0) { x >>= 4; r += 4; }
    if ((x >> 2) != 0) { x >>= 2; r += 2; }
    if ((x >> 1) != 0) { r += 1; }
    return r;
}

pub fn clampList(list: *std.ArrayList(u32)) {
    while (list.items.len > 0 && list.items[list.items.len - 1] == 0) {
        * = list.pop();
    }
}

pub fn cmpMag(a: []const u32, b: []const u32): i32 {
    if (a.len != b.len) {
        return if (a.len > b.len) 1 else -1;
    }
    let i = a.len;
    while (i > 0) {
        i -= 1;
        if (a[i] != b[i]) {
            return if (a[i] > b[i]) 1 else -1;
        }
    }
    return 0;
}

pub fn addMag(allocator: std.mem.Allocator, a: []const u32, b: []const u32): ![]u32 {
    const maxLen = @max(a.len, b.len);
    let out = std.ArrayList(u32).empty;
    errdefer out.deinit(allocator);
    try out.ensureTotalCapacity(allocator, maxLen + 1);

    let carry: u64 = 0;
    for (i of 0..maxLen) {
        const av: u64 = if (i < a.len) a[i] else 0;
        const bv: u64 = if (i < b.len) b[i] else 0;
        const sum = av + bv + carry;
        try out.append(allocator, @intCast(sum & DM));
        carry = sum >> DB;
    }
    if (carry != 0) {
        try out.append(allocator, @intCast(carry));
    }
    clampList(&out);
    return try out.toOwnedSlice(allocator);
}

// Requires cmpMag(a, b) >= 0
pub fn subMag(allocator: std.mem.Allocator, a: []const u32, b: []const u32): ![]u32 {
    let out = std.ArrayList(u32).empty;
    errdefer out.deinit(allocator);
    try out.ensureTotalCapacity(allocator, a.len);

    let borrow: i64 = 0;
    for (i of 0..a.len) {
        const av: i64 = @intCast(a[i]);
        const bv: i64 = if (i < b.len) @intCast(b[i]) else 0;
        let diff = av - bv - borrow;
        if (diff < 0) {
            diff += @as(i64, @intCast(DV));
            borrow = 1;
        } else {
            borrow = 0;
        }
        try out.append(allocator, @intCast(diff));
    }
    clampList(&out);
    return try out.toOwnedSlice(allocator);
}

pub fn mulMag(allocator: std.mem.Allocator, a: []const u32, b: []const u32): ![]u32 {
    if (a.len == 0 || b.len == 0) return try unsafe { allocator.alloc(u32, 0) };
    let out = std.ArrayList(u32).empty;
    errdefer out.deinit(allocator);
    try out.resize(allocator, a.len + b.len);
    for (i of 0..out.items.len) out.items[i] = 0;

    for (i of 0..a.len) {
        const ai: u64 = a[i];
        if (ai == 0) continue;
        let carry: u64 = 0;
        for (j of 0..b.len) {
            const prod = ai * @as(u64, b[j]) + @as(u64, out.items[i + j]) + carry;
            out.items[i + j] = @intCast(prod & DM);
            carry = prod >> DB;
        }
        if (carry != 0) {
            out.items[i + b.len] = @intCast(@as(u64, out.items[i + b.len]) + carry);
        }
    }
    clampList(&out);
    return try out.toOwnedSlice(allocator);
}

pub fn squareMag(allocator: std.mem.Allocator, a: []const u32): ![]u32 {
    return try mulMag(allocator, a, a);
}

pub fn mulAddSmall(allocator: std.mem.Allocator, a: []const u32, mul: u32, addVal: u32): ![]u32 {
    let out = std.ArrayList(u32).empty;
    errdefer out.deinit(allocator);
    let carry: u64 = addVal;
    for (i of 0..a.len) {
        const prod = @as(u64, a[i]) * @as(u64, mul) + carry;
        try out.append(allocator, @intCast(prod & DM));
        carry = prod >> DB;
    }
    while (carry > 0) {
        try out.append(allocator, @intCast(carry & DM));
        carry >>= DB;
    }
    clampList(&out);
    return try out.toOwnedSlice(allocator);
}

pub struct DivRemSmallResult {
    quot: []u32,
    rem: u32,
}

pub fn divRemSmall(allocator: std.mem.Allocator, a: []const u32, d: u32): !DivRemSmallResult {
    if (d == 0) return error.DivisionByZero;
    if (a.len == 0) {
        return DivRemSmallResult{
            quot: try unsafe { allocator.alloc(u32, 0) },
            rem: 0,
        };
    }
    let q = std.ArrayList(u32).empty;
    errdefer q.deinit(allocator);
    try q.resize(allocator, a.len);

    let rem: u64 = 0;
    const d64: u64 = d;
    let i = a.len;
    while (i > 0) {
        i -= 1;
        const cur = (rem << DB) | @as(u64, a[i]);
        q.items[i] = @intCast(cur / d64);
        rem = cur % d64;
    }
    clampList(&q);
    return DivRemSmallResult{
        quot: try q.toOwnedSlice(allocator),
        rem: @intCast(rem),
    };
}

pub fn shlMag(allocator: std.mem.Allocator, a: []const u32, n: usize): ![]u32 {
    if (a.len == 0) return try unsafe { allocator.alloc(u32, 0) };
    if (n == 0) return try unsafe { allocator.dupe(u32, a) };
    const limbShift = n / DB_USIZE;
    const bitShift: u5 = @intCast(n % DB_USIZE);

    let out = std.ArrayList(u32).empty;
    errdefer out.deinit(allocator);
    try out.resize(allocator, a.len + limbShift + 1);
    for (i of 0..out.items.len) out.items[i] = 0;

    if (bitShift == 0) {
        for (i of 0..a.len) out.items[i + limbShift] = a[i];
    } else {
        let carry: u64 = 0;
        for (i of 0..a.len) {
            const shifted = (@as(u64, a[i]) << bitShift) | carry;
            out.items[i + limbShift] = @intCast(shifted & DM);
            carry = shifted >> DB;
        }
        out.items[a.len + limbShift] = @intCast(carry);
    }
    clampList(&out);
    return try out.toOwnedSlice(allocator);
}

pub fn shrMag(allocator: std.mem.Allocator, a: []const u32, n: usize): ![]u32 {
    if (a.len == 0) return try unsafe { allocator.alloc(u32, 0) };
    if (n == 0) return try unsafe { allocator.dupe(u32, a) };
    const limbShift = n / DB_USIZE;
    if (limbShift >= a.len) return try unsafe { allocator.alloc(u32, 0) };
    const bitShift: u5 = @intCast(n % DB_USIZE);

    let out = std.ArrayList(u32).empty;
    errdefer out.deinit(allocator);
    const outLen = a.len - limbShift;
    try out.resize(allocator, outLen);

    if (bitShift == 0) {
        for (i of 0..outLen) out.items[i] = a[i + limbShift];
    } else {
        const invShift: u5 = @intCast(DB_USIZE - @as(usize, bitShift));
        for (i of 0..outLen) {
            let v: u32 = a[i + limbShift] >> bitShift;
            if (i + limbShift + 1 < a.len) {
                v |= (a[i + limbShift + 1] << invShift) & DM;
            }
            out.items[i] = v;
        }
    }
    clampList(&out);
    return try out.toOwnedSlice(allocator);
}

pub fn bitLengthMag(a: []const u32): usize {
    if (a.len == 0) return 0;
    return (a.len - 1) * DB_USIZE + nbits(a[a.len - 1]);
}

pub fn testBitMag(a: []const u32, bit: usize): bool {
    const limbIdx = bit / DB_USIZE;
    if (limbIdx >= a.len) return false;
    const bitIdx: u5 = @intCast(bit % DB_USIZE);
    return ((a[limbIdx] >> bitIdx) & 1) != 0;
}

pub fn setBitMag(allocator: std.mem.Allocator, a: []const u32, bit: usize): ![]u32 {
    const limbIdx = bit / DB_USIZE;
    const bitIdx: u5 = @intCast(bit % DB_USIZE);
    const newLen = @max(a.len, limbIdx + 1);
    let out = std.ArrayList(u32).empty;
    errdefer out.deinit(allocator);
    try out.resize(allocator, newLen);
    for (i of 0..newLen) out.items[i] = if (i < a.len) a[i] else 0;
    out.items[limbIdx] |= (@as(u32, 1) << bitIdx);
    clampList(&out);
    return try out.toOwnedSlice(allocator);
}

pub fn clearBitMag(allocator: std.mem.Allocator, a: []const u32, bit: usize): ![]u32 {
    const limbIdx = bit / DB_USIZE;
    if (limbIdx >= a.len) return try unsafe { allocator.dupe(u32, a) };
    const bitIdx: u5 = @intCast(bit % DB_USIZE);
    let out = std.ArrayList(u32).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, a);
    out.items[limbIdx] &= ~(@as(u32, 1) << bitIdx);
    clampList(&out);
    return try out.toOwnedSlice(allocator);
}

pub fn lowestSetBitMag(a: []const u32): i64 {
    for (i of 0..a.len) {
        if (a[i] != 0) {
            let v = a[i];
            let b: usize = 0;
            while ((v & 1) == 0) {
                v >>= 1;
                b += 1;
            }
            return @intCast(i * DB_USIZE + b);
        }
    }
    return -1;
}

pub fn bitCountMag(a: []const u32): usize {
    let count: usize = 0;
    for (limb of a) {
        count += @popCount(limb);
    }
    return count;
}

pub struct DivRemMagResult {
    quot: []u32,
    rem: []u32,
}

// Binary long division on normalized magnitudes (exact, reliable for arbitrary precision)
pub fn divRemMag(allocator: std.mem.Allocator, a: []const u32, b: []const u32): !DivRemMagResult {
    if (b.len == 0) return error.DivisionByZero;
    const cmp = cmpMag(a, b);
    if (cmp < 0) {
        return DivRemMagResult{
            quot: try unsafe { allocator.alloc(u32, 0) },
            rem: try unsafe { allocator.dupe(u32, a) },
        };
    }
    if (cmp == 0) {
        let one = try unsafe { allocator.alloc(u32, 1) };
        one[0] = 1;
        return DivRemMagResult{
            quot: one,
            rem: try unsafe { allocator.alloc(u32, 0) },
        };
    }
    if (b.len == 1) {
        const dr = try divRemSmall(allocator, a, b[0]);
        if (dr.rem == 0) {
            return DivRemMagResult{ quot: dr.quot, rem: try unsafe { allocator.alloc(u32, 0) } };
        }
        let rArr = try unsafe { allocator.alloc(u32, 1) };
        rArr[0] = dr.rem;
        return DivRemMagResult{ quot: dr.quot, rem: rArr };
    }

    const aBits = bitLengthMag(a);
    const bBits = bitLengthMag(b);
    let shift = aBits - bBits;

    let rem = try unsafe { allocator.dupe(u32, a) };
    errdefer { unsafe { allocator.free(rem); } }
    let q = std.ArrayList(u32).empty;
    errdefer q.deinit(allocator);
    try q.resize(allocator, (shift / DB_USIZE) + 1);
    for (i of 0..q.items.len) q.items[i] = 0;

    let shiftedB = try shlMag(allocator, b, shift);
    defer { unsafe { allocator.free(shiftedB); } }

    while (true) {
        if (cmpMag(rem, shiftedB) >= 0) {
            const nextRem = try subMag(allocator, rem, shiftedB);
            unsafe { allocator.free(rem); }
            rem = nextRem;
            const lIdx = shift / DB_USIZE;
            const bIdx: u5 = @intCast(shift % DB_USIZE);
            q.items[lIdx] |= (@as(u32, 1) << bIdx);
        }
        if (shift == 0) break;
        shift -= 1;
        const nextB = try shrMag(allocator, shiftedB, 1);
        unsafe { allocator.free(shiftedB); }
        shiftedB = nextB;
    }

    clampList(&q);
    return DivRemMagResult{
        quot: try q.toOwnedSlice(allocator),
        rem: rem,
    };
}
