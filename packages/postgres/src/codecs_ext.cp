// packages/postgres/src/codecs_ext.cp
// Extended PostgreSQL binary & text codecs: Date, Time, Timestamp, Interval, Numeric, Inet/CIDR,
// Geometry (Point/Box/Circle), Binary Arrays, and custom TypeRegistry.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { readU16BE, readU32BE, readU64BE, writeU16BE, writeU32BE, writeU64BE } from "cap:bin";
import { OID_DATE, OID_TIME, OID_TIMESTAMP, OID_TIMESTAMPTZ, OID_INTERVAL, OID_NUMERIC, OID_INET, OID_CIDR, PG_EPOCH_OFFSET_US } from "./types.cp";

/// Days between 1970-01-01 and 2000-01-01 (PostgreSQL Date epoch).
pub const PG_DATE_EPOCH_DAYS: i32 = 10957;

/// Calendar date (`YYYY-MM-DD`).
pub struct PgDate {
    pub year: i32 = 2000;
    pub month: u8 = 1;
    pub day: u8 = 1;

    /// Convert to PostgreSQL binary date representation (days since 2000-01-01).
    pub fn toPgDays(): i32 {
        return civilToUnixDays(_.year, _.month, _.day) - PG_DATE_EPOCH_DAYS;
    }

    /// Construct from PostgreSQL binary date (days since 2000-01-01).
    pub static fn fromPgDays(pgDays: i32): PgDate {
        return unixDaysToCivil(pgDays + PG_DATE_EPOCH_DAYS);
    }

    /// Format as ISO-8601 `YYYY-MM-DD`.
    pub fn formatIso(alloc: std.mem.Allocator): []u8! {
        return std.fmt.allocPrint(alloc, "{d:0>4}-{d:0>2}-{d:0>2}", .{ u32(if (_.year < 0) 0 else _.year), _.month, _.day });
    }
}

/// Howard Hinnant civil-from-days algorithm (days since 1970-01-01).
pub fn unixDaysToCivil(zIn: i32): PgDate {
    const z: i64 = i64(zIn) + 719468;
    const era: i64 = @divFloor(z, 146097);
    const doe: u64 = u64(z - era * 146097);
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const y: i64 = i64(yoe) + era * 400;
    const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp: u64 = (5 * doy + 2) / 153;
    const d: u8 = u8(doy - (153 * mp + 2) / 5 + 1);
    const m: u8 = u8(if (mp < 10) mp + 3 else mp - 9);
    const yr: i32 = i32(y + (if (m <= 2) @as(i64, 1) else @as(i64, 0)));
    return PgDate{ year: yr, month: m, day: d };
}

/// Howard Hinnant days-from-civil algorithm (days since 1970-01-01).
pub fn civilToUnixDays(yearIn: i32, month: u8, day: u8): i32 {
    const y: i64 = i64(yearIn) - (if (month <= 2) @as(i64, 1) else @as(i64, 0));
    const era: i64 = @divFloor(y, 400);
    const yoe: u64 = u64(y - era * 400);
    const mAdj: u64 = if (month > 2) u64(month - 3) else u64(month + 9);
    const doy: u64 = (153 * mAdj + 2) / 5 + u64(day) - 1;
    const doe: u64 = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return i32(era * 146097 + i64(doe) - 719468);
}

/// Parse ISO `YYYY-MM-DD` date string.
pub fn parseIsoDate(raw: string): PgDate? {
    if (raw.len < 10 || raw[4] != '-' || raw[7] != '-') return null;
    const y = std.fmt.parseInt(i32, raw[0..4], 10) catch return null;
    const m = std.fmt.parseInt(u8, raw[5..7], 10) catch return null;
    const d = std.fmt.parseInt(u8, raw[8..10], 10) catch return null;
    if (m < 1 || m > 12 || d < 1 || d > 31) return null;
    return PgDate{ year: y, month: m, day: d };
}

/// Time of day (`HH:MM:SS.ffffff`).
pub struct PgTime {
    pub hour: u8 = 0;
    pub minute: u8 = 0;
    pub second: u8 = 0;
    pub microsecond: u32 = 0;

    pub fn toMicros(): i64 {
        return (i64(_.hour) * 3600 + i64(_.minute) * 60 + i64(_.second)) * 1000000 + i64(_.microsecond);
    }

    pub static fn fromMicros(usIn: i64): PgTime {
        const us: u64 = u64(if (usIn < 0) 0 else usIn);
        const totalSec = us / 1000000;
        const frac = u32(us % 1000000);
        return PgTime{
            hour: u8((totalSec / 3600) % 24),
            minute: u8((totalSec / 60) % 60),
            second: u8(totalSec % 60),
            microsecond: frac,
        };
    }

    pub fn formatIso(alloc: std.mem.Allocator): []u8! {
        if (_.microsecond == 0) {
            return std.fmt.allocPrint(alloc, "{d:0>2}:{d:0>2}:{d:0>2}", .{ _.hour, _.minute, _.second });
        }
        return std.fmt.allocPrint(alloc, "{d:0>2}:{d:0>2}:{d:0>2}.{d:0>6}", .{ _.hour, _.minute, _.second, _.microsecond });
    }
}

/// PostgreSQL Interval (16-byte binary: 8-byte micros + 4-byte days + 4-byte months).
pub struct PgInterval {
    pub microseconds: i64 = 0;
    pub days: i32 = 0;
    pub months: i32 = 0;

    pub fn encodeBinary(out: *[16]u8) {
        const usU: u64 = @bitCast(_.microseconds);
        const dU: u32 = @bitCast(_.days);
        const mU: u32 = @bitCast(_.months);
        writeU64BE(out, 0, usU);
        writeU32BE(out, 8, dU);
        writeU32BE(out, 12, mU);
    }

    pub static fn decodeBinary(data: []const u8): PgInterval? {
        if (data.len < 16) return null;
        const us: i64 = @bitCast((readU64BE(data, 0) ?? 0));
        const d: i32 = @bitCast((readU32BE(data, 8) ?? 0));
        const m: i32 = @bitCast((readU32BE(data, 12) ?? 0));
        return PgInterval{ microseconds: us, days: d, months: m };
    }
}

/// PostgreSQL binary NUMERIC sign constants.
pub const NUMERIC_POS: u16 = 0x0000;
pub const NUMERIC_NEG: u16 = 0x4000;
pub const NUMERIC_NAN: u16 = 0xC000;
pub const NUMERIC_PINF: u16 = 0xD000;
pub const NUMERIC_NINF: u16 = 0xF000;

/// Decode PostgreSQL binary NUMERIC (base-10000 digit groups) into canonical decimal string.
pub fn decodeNumericBinary(alloc: std.mem.Allocator, data: []const u8): []u8! {
    if (data.len < 8) return unsafe { alloc.dupe(u8, "0") };
    const ndigits = (readU16BE(data, 0) ?? 0);
    const weight: i16 = @bitCast((readU16BE(data, 2) ?? 0));
    const sign = (readU16BE(data, 4) ?? 0);
    const dscale = (readU16BE(data, 6) ?? 0);

    if (sign == NUMERIC_NAN) return unsafe { alloc.dupe(u8, "NaN") };
    if (sign == NUMERIC_PINF) return unsafe { alloc.dupe(u8, "Infinity") };
    if (sign == NUMERIC_NINF) return unsafe { alloc.dupe(u8, "-Infinity") };

    let out = OwnedBytes.init(alloc);
    if (sign == NUMERIC_NEG) try out.appendByte('-');

    if (ndigits == 0) {
        try out.appendByte('0');
        if (dscale > 0) {
            try out.appendByte('.');
            let z: u16 = 0;
            while (z < dscale) {
                try out.appendByte('0');
                z += 1;
            }
        }
        return out.toOwnedSlice();
    }

    // Integer part
    let dIdx: usize = 0;
    if (weight < 0) {
        try out.appendByte('0');
    } else {
        let w: i32 = 0;
        while (w <= i32(weight)) {
            const grp: u16 = if (dIdx < ndigits && 8 + dIdx * 2 + 2 <= data.len)
                (readU16BE(data, 8 + dIdx * 2) ?? 0)
            else
                0;
            dIdx += 1;
            if (w == 0) {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{ grp });
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(s);
            } else {
                const s = try std.fmt.allocPrint(alloc, "{d:0>4}", .{ grp });
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(s);
            }
            w += 1;
        }
    }

    // Fractional part
    if (dscale > 0) {
        try out.appendByte('.');
        let fracWritten: u16 = 0;
        if (weight < -1) {
            let padGroups: i32 = -1 - i32(weight);
            while (padGroups > 0 && fracWritten < dscale) {
                let k: u16 = 0;
                while (k < 4 && fracWritten < dscale) {
                    try out.appendByte('0');
                    fracWritten += 1;
                    k += 1;
                }
                padGroups -= 1;
            }
        }
        while (fracWritten < dscale) {
            const grp: u16 = if (dIdx < ndigits && 8 + dIdx * 2 + 2 <= data.len)
                (readU16BE(data, 8 + dIdx * 2) ?? 0)
            else
                0;
            dIdx += 1;
            const s = try std.fmt.allocPrint(alloc, "{d:0>4}", .{ grp });
            defer { unsafe { alloc.free(s); } }
            let k: usize = 0;
            while (k < 4 && fracWritten < dscale) {
                try out.appendByte(s[k]);
                fracWritten += 1;
                k += 1;
            }
        }
    }
    return out.toOwnedSlice();
}

/// PostgreSQL INET / CIDR binary representation (AF_INET=2, AF_INET6=3).
pub struct PgInet {
    pub family: u8 = 2;
    pub netmaskBits: u8 = 32;
    pub isCidr: bool = false;
    pub addrLen: u8 = 4;
    pub addr: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];

    pub static fn decodeBinary(data: []const u8): PgInet? {
        if (data.len < 4) return null;
        const fam = data[0];
        const bits = data[1];
        const isCidr = data[2] != 0;
        const nb = data[3];
        if (nb != 4 && nb != 16) return null;
        if (data.len < 4 + usize(nb)) return null;
        let out = PgInet{
            family: fam,
            netmaskBits: bits,
            isCidr: isCidr,
            addrLen: nb,
        };
        let i: usize = 0;
        while (i < usize(nb)) {
            out.addr[i] = data[4 + i];
            i += 1;
        }
        return out;
    }

    pub fn formatIpv4(alloc: std.mem.Allocator): []u8! {
        if (_.isCidr || _.netmaskBits < 32) {
            return std.fmt.allocPrint(alloc, "{d}.{d}.{d}.{d}/{d}", .{ _.addr[0], _.addr[1], _.addr[2], _.addr[3], _.netmaskBits });
        }
        return std.fmt.allocPrint(alloc, "{d}.{d}.{d}.{d}", .{ _.addr[0], _.addr[1], _.addr[2], _.addr[3] });
    }
}

/// PostgreSQL geometric types (`point`, `box`, `circle`).
pub struct PgPoint {
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;

    pub static fn decodeBinary(data: []const u8): PgPoint? {
        if (data.len < 16) return null;
        const xu = (readU64BE(data, 0) ?? 0);
        const yu = (readU64BE(data, 8) ?? 0);
        return PgPoint{ x: @bitCast(xu), y: @bitCast(yu) };
    }
}

pub struct PgCircle {
    pub center: PgPoint = PgPoint{},
    pub radius: f64 = 0.0;

    pub static fn decodeBinary(data: []const u8): PgCircle? {
        if (data.len < 24) return null;
        const c = PgPoint.decodeBinary(data[0..16]) orelse return null;
        const ru = (readU64BE(data, 16) ?? 0);
        return PgCircle{ center: c, radius: @bitCast(ru) };
    }
}

/// Decoded PostgreSQL binary array payload (`src/types.js` `binaryArray`).
pub struct BinaryArrayView {
    pub ndim: u32 = 0;
    pub hasNull: bool = false;
    pub elemOid: u32 = 0;
    pub dimLen: u32 = 0;
    pub lowerBound: i32 = 1;
    pub elements: std.ArrayListUnmanaged(([]const u8)?) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.elements.deinit(alloc);
    }
}

/// Decode a 1D PostgreSQL binary array wire payload.
pub fn decodeBinaryArray(alloc: std.mem.Allocator, data: []const u8): BinaryArrayView! {
    let view = BinaryArrayView{};
    errdefer view.deinit(alloc);
    if (data.len < 12) return view;
    view.ndim = (readU32BE(data, 0) ?? 0);
    view.hasNull = (readU32BE(data, 4) ?? 0) != 0;
    view.elemOid = (readU32BE(data, 8) ?? 0);
    if (view.ndim == 0) return view;

    let pos: usize = 12;
    let totalElems: usize = 1;
    let d: u32 = 0;
    while (d < view.ndim && pos + 8 <= data.len) {
        const dLen = (readU32BE(data, pos) ?? 0);
        const lb: i32 = @bitCast((readU32BE(data, pos + 4) ?? 0));
        if (d == 0) {
            view.dimLen = dLen;
            view.lowerBound = lb;
        }
        totalElems *= usize(dLen);
        pos += 8;
        d += 1;
    }

    let i: usize = 0;
    while (i < totalElems && pos + 4 <= data.len) {
        const elemLen: i32 = @bitCast((readU32BE(data, pos) ?? 0));
        pos += 4;
        if (elemLen < 0) {
            try view.elements.append(alloc, null);
        } else {
            const n = usize(elemLen);
            if (pos + n > data.len) break;
            try view.elements.append(alloc, data[pos .. pos + n]);
            pos += n;
        }
        i += 1;
    }
    return view;
}

/// Custom type OID registry (`postgres({ types: { ... } })`).
pub struct CustomTypeEntry {
    pub name: string = "";
    pub toOid: u32 = 0;
    pub fromOid: u32 = 0;
    pub isBinary: bool = false;
}

pub struct CustomTypeRegistry {
    pub entries: std.ArrayListUnmanaged(CustomTypeEntry);

    pub static fn init(): CustomTypeRegistry {
        return CustomTypeRegistry{ entries: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    pub fn register(*_, alloc: std.mem.Allocator, entry: CustomTypeEntry): void! {
        try _.entries.append(alloc, entry);
    }

    pub fn findByOid(oid: u32): CustomTypeEntry? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].fromOid == oid || _.entries.items[i].toOid == oid) {
                return _.entries.items[i];
            }
            i += 1;
        }
        return null;
    }
}
