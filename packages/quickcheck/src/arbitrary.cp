// Arbitrary value generators for primitives, strings, collections, networking, time, and ranges.
const std = @import("std");
import { Gen } from "./gen.cp";
import { isValidUnicodeScalar } from "./shrink.cp";

// --- Primitive Arbitrary Generators (with 10% boundary-value bias matching upstream) ---

pub fn arbitraryBool(g: *Gen): bool {
    return g.nextBool();
}

pub fn arbitraryU8(g: *Gen): u8 {
    if (g.rangeU64(0, 10) == 0) {
        const vals: [3]u8 = [0, 1, std.math.maxInt(u8)];
        return vals[g.rangeUsize(0, vals.len)];
    }
    return g.nextU8();
}

pub fn arbitraryU16(g: *Gen): u16 {
    if (g.rangeU64(0, 10) == 0) {
        const vals: [3]u16 = [0, 1, std.math.maxInt(u16)];
        return vals[g.rangeUsize(0, vals.len)];
    }
    return g.nextU16();
}

pub fn arbitraryU32(g: *Gen): u32 {
    if (g.rangeU64(0, 10) == 0) {
        const vals: [3]u32 = [0, 1, std.math.maxInt(u32)];
        return vals[g.rangeUsize(0, vals.len)];
    }
    return g.nextU32();
}

pub fn arbitraryU64(g: *Gen): u64 {
    if (g.rangeU64(0, 10) == 0) {
        const vals: [3]u64 = [0, 1, std.math.maxInt(u64)];
        return vals[g.rangeUsize(0, vals.len)];
    }
    return g.nextU64();
}

pub fn arbitraryU128(g: *Gen): u128 {
    if (g.rangeU64(0, 10) == 0) {
        const vals: [3]u128 = [0, 1, std.math.maxInt(u128)];
        return vals[g.rangeUsize(0, vals.len)];
    }
    return g.nextU128();
}

pub fn arbitraryUsize(g: *Gen): usize {
    if (g.rangeU64(0, 10) == 0) {
        const vals: [3]usize = [0, 1, std.math.maxInt(usize)];
        return vals[g.rangeUsize(0, vals.len)];
    }
    return g.nextUsize();
}

pub fn arbitraryI8(g: *Gen): i8 {
    if (g.rangeU64(0, 10) == 0) {
        const vals: [5]i8 = [std.math.minInt(i8), -1, 0, 1, std.math.maxInt(i8)];
        return vals[g.rangeUsize(0, vals.len)];
    }
    return g.nextI8();
}

pub fn arbitraryI16(g: *Gen): i16 {
    if (g.rangeU64(0, 10) == 0) {
        const vals: [5]i16 = [std.math.minInt(i16), -1, 0, 1, std.math.maxInt(i16)];
        return vals[g.rangeUsize(0, vals.len)];
    }
    return g.nextI16();
}

pub fn arbitraryI32(g: *Gen): i32 {
    if (g.rangeU64(0, 10) == 0) {
        const vals: [5]i32 = [std.math.minInt(i32), -1, 0, 1, std.math.maxInt(i32)];
        return vals[g.rangeUsize(0, vals.len)];
    }
    return g.nextI32();
}

pub fn arbitraryI64(g: *Gen): i64 {
    if (g.rangeU64(0, 10) == 0) {
        const vals: [5]i64 = [std.math.minInt(i64), -1, 0, 1, std.math.maxInt(i64)];
        return vals[g.rangeUsize(0, vals.len)];
    }
    return g.nextI64();
}

pub fn arbitraryI128(g: *Gen): i128 {
    if (g.rangeU64(0, 10) == 0) {
        const vals: [5]i128 = [std.math.minInt(i128), -1, 0, 1, std.math.maxInt(i128)];
        return vals[g.rangeUsize(0, vals.len)];
    }
    return g.nextI128();
}

pub fn arbitraryIsize(g: *Gen): isize {
    if (g.rangeU64(0, 10) == 0) {
        const vals: [5]isize = [std.math.minInt(isize), -1, 0, 1, std.math.maxInt(isize)];
        return vals[g.rangeUsize(0, vals.len)];
    }
    return g.nextIsize();
}

/// Arbitrary non-zero unsigned integers (matching `NonZeroU8..NonZeroUsize`).
pub fn arbitraryNonZeroU8(g: *Gen): u8 {
    const v = arbitraryU8(g);
    return if (v == 0) 1 else v;
}

pub fn arbitraryNonZeroU16(g: *Gen): u16 {
    const v = arbitraryU16(g);
    return if (v == 0) 1 else v;
}

pub fn arbitraryNonZeroU32(g: *Gen): u32 {
    const v = arbitraryU32(g);
    return if (v == 0) 1 else v;
}

pub fn arbitraryNonZeroU64(g: *Gen): u64 {
    const v = arbitraryU64(g);
    return if (v == 0) 1 else v;
}

pub fn arbitraryNonZeroUsize(g: *Gen): usize {
    const v = arbitraryUsize(g);
    return if (v == 0) 1 else v;
}

/// Arbitrary `f64` matching upstream distribution (normal floats + special IEEE 754 edge cases).
pub fn arbitraryF64(g: *Gen): f64 {
    const bucket = g.rangeU64(0, 20);
    if (bucket == 0) {
        const specials: [11]f64 = [
            0.0,
            -0.0,
            1.0,
            -1.0,
            std.math.inf(f64),
            -std.math.inf(f64),
            std.math.nan(f64),
            std.math.floatMax(f64),
            -std.math.floatMax(f64),
            std.math.floatMin(f64),
            std.math.floatEps(f64),
        ];
        return specials[g.rangeUsize(0, specials.len)];
    }
    // Scale by size for practical numeric properties
    const s: f64 = @floatFromInt(g.size());
    const u: f64 = g.nextUnitF64() * 2.0 - 1.0;
    return u * (if (s > 0.0) s else 1.0);
}

/// Arbitrary `f32` matching upstream distribution.
pub fn arbitraryF32(g: *Gen): f32 {
    const bucket = g.rangeU64(0, 20);
    if (bucket == 0) {
        const specials: [11]f32 = [
            0.0,
            -0.0,
            1.0,
            -1.0,
            std.math.inf(f32),
            -std.math.inf(f32),
            std.math.nan(f32),
            std.math.floatMax(f32),
            -std.math.floatMax(f32),
            std.math.floatMin(f32),
            std.math.floatEps(f32),
        ];
        return specials[g.rangeUsize(0, specials.len)];
    }
    const s: f32 = @floatFromInt(g.size());
    const u: f32 = g.nextUnitF32() * 2.0 - 1.0;
    return u * (if (s > 0.0) s else 1.0);
}

/// Arbitrary Unicode scalar value with weighted ASCII, control, tricky Unicode, and full range
/// (matching upstream `Arbitrary for char`).
pub fn arbitraryChar(g: *Gen): u21 {
    const mode = g.rangeU64(0, 100);
    if (mode < 50) {
        // ASCII printable + whitespace (0x20..0x7F)
        return @intCast(g.rangeU32(0x20, 0x7F));
    } else if (mode < 85) {
        // Full ASCII including control chars (0x00..0x80)
        return @intCast(g.rangeU32(0x00, 0x80));
    } else if (mode < 90) {
        // Tricky Unicode part 1: BOM, replacement char, non-breaking space, combining marks
        const tricky: [8]u21 = [
            0x00A0, 0x00AD, 0x0300, 0x0301, 0xFEFF, 0xFFFD, 0xFFFF, 0x10FFFF,
        ];
        return tricky[g.rangeUsize(0, tricky.len)];
    } else if (mode < 95) {
        // Tricky Unicode part 2: General Punctuation (U+2000..U+2070)
        return @intCast(g.rangeU32(0x2000, 0x2070));
    } else {
        // Arbitrary valid Unicode scalar
        while (true) {
            const cp = g.rangeU32(0, 0x110000);
            if (isValidUnicodeScalar(cp)) {
                return @intCast(cp);
            }
        }
    }
}

/// Arbitrary ASCII printable character (`0x20..=0x7E`).
pub fn arbitraryAsciiChar(g: *Gen): u8 {
    return g.rangeU8(0x20, 0x7F);
}

// --- Collection & String Generators ---

/// Arbitrary UTF-8 `String` with codepoint count in `0..=g.size()`.
pub fn arbitraryString(alloc: std.mem.Allocator, g: *Gen): ![]u8 {
    const len = g.rangeUsize(0, g.size() + 1);
    let buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);
    for (_i of 0..len) {
        const ch = arbitraryChar(g);
        let enc: [4]u8 = undefined;
        const n = std.unicode.utf8Encode(ch, &enc) catch 1;
        try buf.appendSlice(alloc, enc[0..n]);
    }
    return try buf.toOwnedSlice(alloc);
}

/// Arbitrary ASCII string of length `0..=g.size()`.
pub fn arbitraryAsciiString(alloc: std.mem.Allocator, g: *Gen): ![]u8 {
    const len = g.rangeUsize(0, g.size() + 1);
    let out = try unsafe { alloc.alloc(u8, len) };
    for (i of 0..len) {
        out[i] = arbitraryAsciiChar(g);
    }
    return out;
}

/// Arbitrary NUL-free C-compatible string bytes (matching `Arbitrary for CString`).
pub fn arbitraryCString(alloc: std.mem.Allocator, g: *Gen): ![]u8 {
    const len = g.rangeUsize(0, g.size() + 1);
    let out = try unsafe { alloc.alloc(u8, len) };
    for (i of 0..len) {
        const b = g.nextU8();
        out[i] = if (b == 0) 1 else b;
    }
    return out;
}

/// Arbitrary byte slice of length `0..=g.size()`.
pub fn arbitraryBytes(alloc: std.mem.Allocator, g: *Gen): ![]u8 {
    const len = g.rangeUsize(0, g.size() + 1);
    let out = try unsafe { alloc.alloc(u8, len) };
    g.fillBytes(out);
    return out;
}

/// Arbitrary `[]bool` of length `0..=g.size()`.
pub fn arbitraryVecBool(alloc: std.mem.Allocator, g: *Gen): ![]bool {
    const len = g.rangeUsize(0, g.size() + 1);
    let out = try unsafe { alloc.alloc(bool, len) };
    for (i of 0..len) {
        out[i] = arbitraryBool(g);
    }
    return out;
}

/// Arbitrary `[]i64` of length `0..=g.size()`.
pub fn arbitraryVecI64(alloc: std.mem.Allocator, g: *Gen): ![]i64 {
    const len = g.rangeUsize(0, g.size() + 1);
    let out = try unsafe { alloc.alloc(i64, len) };
    for (i of 0..len) {
        out[i] = arbitraryI64(g);
    }
    return out;
}

/// Arbitrary `[]u64` of length `0..=g.size()`.
pub fn arbitraryVecU64(alloc: std.mem.Allocator, g: *Gen): ![]u64 {
    const len = g.rangeUsize(0, g.size() + 1);
    let out = try unsafe { alloc.alloc(u64, len) };
    for (i of 0..len) {
        out[i] = arbitraryU64(g);
    }
    return out;
}

/// Arbitrary `[]i32` of length `0..=g.size()`.
pub fn arbitraryVecI32(alloc: std.mem.Allocator, g: *Gen): ![]i32 {
    const len = g.rangeUsize(0, g.size() + 1);
    let out = try unsafe { alloc.alloc(i32, len) };
    for (i of 0..len) {
        out[i] = arbitraryI32(g);
    }
    return out;
}

/// Arbitrary relative/absolute POSIX path string (matching `Arbitrary for PathBuf`).
pub fn arbitraryPath(alloc: std.mem.Allocator, g: *Gen): ![]u8 {
    const max_parts = if (g.size() > 8) 8 else g.size();
    const parts = g.rangeUsize(0, max_parts + 1);
    let buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);
    if (g.nextBool()) {
        try buf.append(alloc, '/');
    }
    for (p of 0..parts) {
        if (p > 0) {
            try buf.append(alloc, '/');
        }
        const seg_len = g.rangeUsize(1, 9);
        for (_c of 0..seg_len) {
            const c = g.rangeU8('a', 'z' + 1);
            try buf.append(alloc, c);
        }
    }
    return try buf.toOwnedSlice(alloc);
}

// --- Network Types (matching Arbitrary for IpAddr / SocketAddr) ---

pub struct Ipv4Addr {
    octets: [4]u8,

    pub static fn init(a: u8, b: u8, c: u8, d: u8): Ipv4Addr {
        return Ipv4Addr { octets: [a, b, c, d] };
    }

    pub static fn arbitrary(g: *Gen): Ipv4Addr {
        return Ipv4Addr.init(arbitraryU8(g), arbitraryU8(g), arbitraryU8(g), arbitraryU8(g));
    }

    pub fn eql(other: Ipv4Addr): bool {
        return _.octets[0] == other.octets[0]
            && _.octets[1] == other.octets[1]
            && _.octets[2] == other.octets[2]
            && _.octets[3] == other.octets[3];
    }
}

pub struct Ipv6Addr {
    segments: [8]u16,

    pub static fn init(segs: [8]u16): Ipv6Addr {
        return Ipv6Addr { segments: segs };
    }

    pub static fn arbitrary(g: *Gen): Ipv6Addr {
        let segs: [8]u16 = undefined;
        for (i of 0..8) {
            segs[i] = arbitraryU16(g);
        }
        return Ipv6Addr { segments: segs };
    }

    pub fn eql(other: Ipv6Addr): bool {
        for (i of 0..8) {
            if (_.segments[i] != other.segments[i]) {
                return false;
            }
        }
        return true;
    }
}

pub enum IpAddrTag {
    v4,
    v6,
}

pub struct IpAddr {
    tag: IpAddrTag,
    v4: Ipv4Addr,
    v6: Ipv6Addr,

    pub static fn fromV4(addr: Ipv4Addr): IpAddr {
        const zero_v6: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
        return IpAddr {
            tag: IpAddrTag.v4,
            v4: addr,
            v6: Ipv6Addr.init(zero_v6),
        };
    }

    pub static fn fromV6(addr: Ipv6Addr): IpAddr {
        return IpAddr {
            tag: IpAddrTag.v6,
            v4: Ipv4Addr.init(0, 0, 0, 0),
            v6: addr,
        };
    }

    pub static fn arbitrary(g: *Gen): IpAddr {
        if (g.nextBool()) {
            return IpAddr.fromV4(Ipv4Addr.arbitrary(g));
        }
        return IpAddr.fromV6(Ipv6Addr.arbitrary(g));
    }
}

pub struct SocketAddrV4 {
    ip: Ipv4Addr,
    port: u16,

    pub static fn init(ip: Ipv4Addr, port: u16): SocketAddrV4 {
        return SocketAddrV4 { ip: ip, port: port };
    }

    pub static fn arbitrary(g: *Gen): SocketAddrV4 {
        return SocketAddrV4 {
            ip: Ipv4Addr.arbitrary(g),
            port: arbitraryU16(g),
        };
    }
}

pub struct SocketAddrV6 {
    ip: Ipv6Addr,
    port: u16,
    flowinfo: u32,
    scope_id: u32,

    pub static fn init(ip: Ipv6Addr, port: u16, flowinfo: u32, scope_id: u32): SocketAddrV6 {
        return SocketAddrV6 {
            ip: ip,
            port: port,
            flowinfo: flowinfo,
            scope_id: scope_id,
        };
    }

    pub static fn arbitrary(g: *Gen): SocketAddrV6 {
        return SocketAddrV6 {
            ip: Ipv6Addr.arbitrary(g),
            port: arbitraryU16(g),
            flowinfo: arbitraryU32(g),
            scope_id: arbitraryU32(g),
        };
    }
}

pub struct SocketAddr {
    ip: IpAddr,
    port: u16,

    pub static fn arbitrary(g: *Gen): SocketAddr {
        return SocketAddr {
            ip: IpAddr.arbitrary(g),
            port: arbitraryU16(g),
        };
    }
}

// --- Time & Range Types (matching Arbitrary for Duration, SystemTime, Range*) ---

pub const NANOS_PER_SEC: u32 = 1_000_000_000;

pub struct QcDuration {
    secs: u64,
    nanos: u32,

    pub static fn init(secs: u64, nanos: u32): QcDuration {
        const extra_secs: u64 = @intCast(nanos / NANOS_PER_SEC);
        const rem_nanos: u32 = nanos % NANOS_PER_SEC;
        return QcDuration { secs: secs +% extra_secs, nanos: rem_nanos };
    }

    pub static fn arbitrary(g: *Gen): QcDuration {
        return QcDuration {
            secs: arbitraryU64(g),
            nanos: g.rangeU32(0, NANOS_PER_SEC),
        };
    }

    pub fn isZero(): bool {
        return _.secs == 0 && _.nanos == 0;
    }

    pub fn asMillis(): u128 {
        return @as(u128, _.secs) * 1000 + @as(u128, _.nanos / 1_000_000);
    }
}

pub struct QcSystemTime {
    unix_secs: i64,
    nanos: u32,

    pub static fn unixEpoch(): QcSystemTime {
        return QcSystemTime { unix_secs: 0, nanos: 0 };
    }

    pub static fn arbitrary(g: *Gen): QcSystemTime {
        // Keep within +/- 1000 years of UNIX epoch to avoid overflow
        const secs = g.rangeI64(-31_536_000_000, 31_536_000_000);
        const nanos = g.rangeU32(0, NANOS_PER_SEC);
        return QcSystemTime { unix_secs: secs, nanos: nanos };
    }
}

pub enum BoundKind {
    included,
    excluded,
    unbounded,
}

pub struct BoundI64 {
    kind: BoundKind,
    value: i64,

    pub static fn arbitrary(g: *Gen): BoundI64 {
        const tag = g.rangeU64(0, 3);
        if (tag == 0) {
            return BoundI64 { kind: BoundKind.included, value: arbitraryI64(g) };
        } else if (tag == 1) {
            return BoundI64 { kind: BoundKind.excluded, value: arbitraryI64(g) };
        }
        return BoundI64 { kind: BoundKind.unbounded, value: 0 };
    }
}

pub struct RangeI64 {
    start: i64,
    end: i64,

    pub static fn arbitrary(g: *Gen): RangeI64 {
        return RangeI64 {
            start: arbitraryI64(g),
            end: arbitraryI64(g),
        };
    }

    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }

    pub fn contains(x: i64): bool {
        return x >= _.start && x < _.end;
    }
}

pub struct RangeInclusiveI64 {
    start: i64,
    end: i64,

    pub static fn arbitrary(g: *Gen): RangeInclusiveI64 {
        return RangeInclusiveI64 {
            start: arbitraryI64(g),
            end: arbitraryI64(g),
        };
    }

    pub fn isEmpty(): bool {
        return _.start > _.end;
    }

    pub fn contains(x: i64): bool {
        return x >= _.start && x <= _.end;
    }
}

pub struct RangeFull {}
