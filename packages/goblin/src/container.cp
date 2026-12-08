// goblin/src/container.cp — Binary container size, byte-order context, and scroll-style byte reading helpers

import { GoblinError } from "./error.cp";

pub enum Endian {
    Little,
    Big,

    pub fn isLittle(): bool {
        return _ == Endian.Little;
    }

    pub fn isBig(): bool {
        return _ == Endian.Big;
    }

    pub static fn native(): Endian {
        return Endian.Little;
    }
}

pub const LE: Endian = Endian.Little;
pub const BE: Endian = Endian.Big;

pub enum Container {
    Little,
    Big,

    pub fn isBig(): bool {
        return _ == Container.Big;
    }

    pub fn isLittle(): bool {
        return _ == Container.Little;
    }

    pub static fn defaultContainer(): Container {
        return Container.Big;
    }
}

pub const CONTAINER: Container = Container.Big;

pub struct Ctx {
    pub container: Container;
    pub le: Endian;

    pub static fn init(container: Container, le: Endian): Ctx {
        return Ctx{ container: container, le: le };
    }

    pub static fn defaultCtx(): Ctx {
        return Ctx{ container: CONTAINER, le: LE };
    }

    pub static fn fromContainer(container: Container): Ctx {
        return Ctx{ container: container, le: LE };
    }

    pub static fn fromEndian(le: Endian): Ctx {
        return Ctx{ container: CONTAINER, le: le };
    }

    pub fn isBig(): bool {
        return _.container.isBig();
    }

    pub fn isLittleEndian(): bool {
        return _.le.isLittle();
    }

    pub fn size(): usize {
        if (_.container == Container.Little) {
            return 4;
        }
        return 8;
    }
}

// ============================================================================
// Scroll-style pread / gread byte-reading primitives
// ============================================================================

pub fn checkedAdd(a: usize, b: usize): !usize {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) return GoblinError.IntegerOverflow;
    return res[0];
}

pub fn checkedMul(a: usize, b: usize): !usize {
    const res = @mulWithOverflow(a, b);
    if (res[1] != 0) return GoblinError.IntegerOverflow;
    return res[0];
}

pub fn checkedAddU64(a: u64, b: u64): !u64 {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) return GoblinError.IntegerOverflow;
    return res[0];
}

pub fn checkedSub(a: usize, b: usize): !usize {
    if (b > a) return GoblinError.IntegerOverflow;
    return a - b;
}

pub fn preadSlice(bytes: []const u8, offset: usize, len: usize): ![]const u8 {
    const end = try checkedAdd(offset, len);
    if (end > bytes.len) return GoblinError.BadOffset;
    return bytes[offset..end];
}

pub fn preadU8(bytes: []const u8, offset: usize): !u8 {
    if (offset >= bytes.len) return GoblinError.BadOffset;
    return bytes[offset];
}

pub fn preadI8(bytes: []const u8, offset: usize): !i8 {
    const v = try preadU8(bytes, offset);
    return @bitCast(v);
}

pub fn preadU16(bytes: []const u8, offset: usize, endian: Endian): !u16 {
    const s = try preadSlice(bytes, offset, 2);
    if (endian == Endian.Little) {
        return (@as(u16, s[0])) | (@as(u16, s[1]) << 8);
    }
    return (@as(u16, s[0]) << 8) | (@as(u16, s[1]));
}

pub fn preadI16(bytes: []const u8, offset: usize, endian: Endian): !i16 {
    const v = try preadU16(bytes, offset, endian);
    return @bitCast(v);
}

pub fn preadU32(bytes: []const u8, offset: usize, endian: Endian): !u32 {
    const s = try preadSlice(bytes, offset, 4);
    if (endian == Endian.Little) {
        return (@as(u32, s[0])) |
            (@as(u32, s[1]) << 8) |
            (@as(u32, s[2]) << 16) |
            (@as(u32, s[3]) << 24);
    }
    return (@as(u32, s[0]) << 24) |
        (@as(u32, s[1]) << 16) |
        (@as(u32, s[2]) << 8) |
        (@as(u32, s[3]));
}

pub fn preadI32(bytes: []const u8, offset: usize, endian: Endian): !i32 {
    const v = try preadU32(bytes, offset, endian);
    return @bitCast(v);
}

pub fn preadU64(bytes: []const u8, offset: usize, endian: Endian): !u64 {
    const s = try preadSlice(bytes, offset, 8);
    if (endian == Endian.Little) {
        return (@as(u64, s[0])) |
            (@as(u64, s[1]) << 8) |
            (@as(u64, s[2]) << 16) |
            (@as(u64, s[3]) << 24) |
            (@as(u64, s[4]) << 32) |
            (@as(u64, s[5]) << 40) |
            (@as(u64, s[6]) << 48) |
            (@as(u64, s[7]) << 56);
    }
    return (@as(u64, s[0]) << 56) |
        (@as(u64, s[1]) << 48) |
        (@as(u64, s[2]) << 40) |
        (@as(u64, s[3]) << 32) |
        (@as(u64, s[4]) << 24) |
        (@as(u64, s[5]) << 16) |
        (@as(u64, s[6]) << 8) |
        (@as(u64, s[7]));
}

pub fn preadI64(bytes: []const u8, offset: usize, endian: Endian): !i64 {
    const v = try preadU64(bytes, offset, endian);
    return @bitCast(v);
}

pub fn greadU8(bytes: []const u8, offset: *usize): !u8 {
    const v = try preadU8(bytes, offset.*);
    offset.* += 1;
    return v;
}

pub fn greadI8(bytes: []const u8, offset: *usize): !i8 {
    const v = try preadI8(bytes, offset.*);
    offset.* += 1;
    return v;
}

pub fn greadU16(bytes: []const u8, offset: *usize, endian: Endian): !u16 {
    const v = try preadU16(bytes, offset.*, endian);
    offset.* += 2;
    return v;
}

pub fn greadI16(bytes: []const u8, offset: *usize, endian: Endian): !i16 {
    const v = try preadI16(bytes, offset.*, endian);
    offset.* += 2;
    return v;
}

pub fn greadU32(bytes: []const u8, offset: *usize, endian: Endian): !u32 {
    const v = try preadU32(bytes, offset.*, endian);
    offset.* += 4;
    return v;
}

pub fn greadI32(bytes: []const u8, offset: *usize, endian: Endian): !i32 {
    const v = try preadI32(bytes, offset.*, endian);
    offset.* += 4;
    return v;
}

pub fn greadU64(bytes: []const u8, offset: *usize, endian: Endian): !u64 {
    const v = try preadU64(bytes, offset.*, endian);
    offset.* += 8;
    return v;
}

pub fn greadI64(bytes: []const u8, offset: *usize, endian: Endian): !i64 {
    const v = try preadI64(bytes, offset.*, endian);
    offset.* += 8;
    return v;
}

pub fn greadSlice(bytes: []const u8, offset: *usize, len: usize): ![]const u8 {
    const s = try preadSlice(bytes, offset.*, len);
    offset.* += len;
    return s;
}

pub fn greadUleb128(bytes: []const u8, offset: *usize): !u64 {
    let result: u64 = 0;
    let shift: u6 = 0;
    let count: usize = 0;
    while (true) {
        const byte = try greadU8(bytes, offset);
        const low: u64 = @as(u64, byte & 0x7f);
        if (count >= 10) return GoblinError.BadInput;
        if (count == 9 and (byte & 0x7e) != 0) return GoblinError.BadInput;
        result |= low << shift;
        if ((byte & 0x80) == 0) {
            return result;
        }
        shift += 7;
        count += 1;
    }
}

pub fn greadSleb128(bytes: []const u8, offset: *usize): !i64 {
    let result: u64 = 0;
    let shift: u7 = 0;
    let byte: u8 = 0;
    let count: usize = 0;
    while (true) {
        byte = try greadU8(bytes, offset);
        if (count >= 10) return GoblinError.BadInput;
        if (shift < 64) {
            const sh: u6 = @intCast(shift);
            result |= @as(u64, byte & 0x7f) << sh;
        }
        shift += 7;
        count += 1;
        if ((byte & 0x80) == 0) {
            break;
        }
    }
    if (shift < 64 and (byte & 0x40) != 0) {
        const sh: u6 = @intCast(shift);
        result |= (~@as(u64, 0)) << sh;
    }
    return @bitCast(result);
}

pub fn preadDelimitedStr(bytes: []const u8, offset: usize, delim: u8): ![]const u8 {
    if (offset >= bytes.len) return GoblinError.BadOffset;
    let i: usize = offset;
    while (i < bytes.len) {
        if (bytes[i] == delim) {
            break;
        }
        i += 1;
    }
    const slice = bytes[offset..i];
    if (!std.unicode.utf8ValidateSlice(slice)) {
        return GoblinError.InvalidUtf8;
    }
    return slice;
}

pub fn preadCStr(bytes: []const u8, offset: usize): ![]const u8 {
    return preadDelimitedStr(bytes, offset, 0);
}

pub fn greadCStr(bytes: []const u8, offset: *usize): ![]const u8 {
    const s = try preadCStr(bytes, offset.*);
    const next = offset.* + s.len;
    if (next < bytes.len and bytes[next] == 0) {
        offset.* = next + 1;
    } else {
        offset.* = next;
    }
    return s;
}

pub fn pwriteU16(buf: []u8, offset: usize, val: u16, endian: Endian): !void {
    const end = try checkedAdd(offset, 2);
    if (end > buf.len) return GoblinError.BadOffset;
    if (endian == Endian.Little) {
        buf[offset] = @truncate(val);
        buf[offset + 1] = @truncate(val >> 8);
    } else {
        buf[offset] = @truncate(val >> 8);
        buf[offset + 1] = @truncate(val);
    }
}

pub fn pwriteU32(buf: []u8, offset: usize, val: u32, endian: Endian): !void {
    const end = try checkedAdd(offset, 4);
    if (end > buf.len) return GoblinError.BadOffset;
    if (endian == Endian.Little) {
        buf[offset] = @truncate(val);
        buf[offset + 1] = @truncate(val >> 8);
        buf[offset + 2] = @truncate(val >> 16);
        buf[offset + 3] = @truncate(val >> 24);
    } else {
        buf[offset] = @truncate(val >> 24);
        buf[offset + 1] = @truncate(val >> 16);
        buf[offset + 2] = @truncate(val >> 8);
        buf[offset + 3] = @truncate(val);
    }
}

pub fn pwriteU64(buf: []u8, offset: usize, val: u64, endian: Endian): !void {
    const end = try checkedAdd(offset, 8);
    if (end > buf.len) return GoblinError.BadOffset;
    if (endian == Endian.Little) {
        buf[offset] = @truncate(val);
        buf[offset + 1] = @truncate(val >> 8);
        buf[offset + 2] = @truncate(val >> 16);
        buf[offset + 3] = @truncate(val >> 24);
        buf[offset + 4] = @truncate(val >> 32);
        buf[offset + 5] = @truncate(val >> 40);
        buf[offset + 6] = @truncate(val >> 48);
        buf[offset + 7] = @truncate(val >> 56);
    } else {
        buf[offset] = @truncate(val >> 56);
        buf[offset + 1] = @truncate(val >> 48);
        buf[offset + 2] = @truncate(val >> 40);
        buf[offset + 3] = @truncate(val >> 32);
        buf[offset + 4] = @truncate(val >> 24);
        buf[offset + 5] = @truncate(val >> 16);
        buf[offset + 6] = @truncate(val >> 8);
        buf[offset + 7] = @truncate(val);
    }
}

pub fn bytesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

pub fn startsWith(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return bytesEqual(haystack[0..prefix.len], prefix);
}
