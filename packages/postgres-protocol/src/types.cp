// PostgreSQL binary wire type codecs — 1:1 port of crates.io/postgres-protocol@0.6.13 src/types/mod.rs.
const std = @import("std");
import {
    Oid,
    Lsn,
    IsNull,
    ByteBuf,
    ByteCursor,
    fromUsizeI32,
} from "./buf.cp";

const RANGE_UPPER_UNBOUNDED: u8 = 0b0001_0000;
const RANGE_LOWER_UNBOUNDED: u8 = 0b0000_1000;
const RANGE_UPPER_INCLUSIVE: u8 = 0b0000_0100;
const RANGE_LOWER_INCLUSIVE: u8 = 0b0000_0010;
const RANGE_EMPTY: u8 = 0b0000_0001;

const PGSQL_AF_INET: u8 = 2;
const PGSQL_AF_INET6: u8 = 3;

// ======================== Scalar Types ========================

pub fn boolToSql(v: bool, buf: *ByteBuf): !void {
    try buf.putU8(if (v) 1 else 0);
}

pub fn boolFromSql(buf: []const u8): !bool {
    if (buf.len != 1) return error.InvalidBufferSize;
    return buf[0] != 0;
}

pub fn byteaToSql(v: []const u8, buf: *ByteBuf): !void {
    try buf.putSlice(v);
}

pub fn byteaFromSql(buf: []const u8): []const u8 {
    return buf;
}

pub fn textToSql(v: []const u8, buf: *ByteBuf): !void {
    try buf.putSlice(v);
}

pub fn textFromSql(buf: []const u8): ![]const u8 {
    if (!std.unicode.utf8ValidateSlice(buf)) {
        return error.InvalidUtf8;
    }
    return buf;
}

pub fn charToSql(v: i8, buf: *ByteBuf): !void {
    try buf.putI8(v);
}

pub fn charFromSql(buf: []const u8): !i8 {
    if (buf.len != 1) return error.InvalidBufferSize;
    return @bitCast(buf[0]);
}

pub fn int2ToSql(v: i16, buf: *ByteBuf): !void {
    try buf.putI16(v);
}

pub fn int2FromSql(buf: []const u8): !i16 {
    if (buf.len != 2) return error.InvalidBufferSize;
    return std.mem.readInt(i16, buf[0..2], .big);
}

pub fn int4ToSql(v: i32, buf: *ByteBuf): !void {
    try buf.putI32(v);
}

pub fn int4FromSql(buf: []const u8): !i32 {
    if (buf.len != 4) return error.InvalidBufferSize;
    return std.mem.readInt(i32, buf[0..4], .big);
}

pub fn oidToSql(v: Oid, buf: *ByteBuf): !void {
    try buf.putU32(v);
}

pub fn oidFromSql(buf: []const u8): !Oid {
    if (buf.len != 4) return error.InvalidBufferSize;
    return std.mem.readInt(u32, buf[0..4], .big);
}

pub fn int8ToSql(v: i64, buf: *ByteBuf): !void {
    try buf.putI64(v);
}

pub fn int8FromSql(buf: []const u8): !i64 {
    if (buf.len != 8) return error.InvalidBufferSize;
    return std.mem.readInt(i64, buf[0..8], .big);
}

pub fn lsnToSql(v: Lsn, buf: *ByteBuf): !void {
    try buf.putU64(v);
}

pub fn lsnFromSql(buf: []const u8): !Lsn {
    if (buf.len != 8) return error.InvalidBufferSize;
    return std.mem.readInt(u64, buf[0..8], .big);
}

pub fn float4ToSql(v: f32, buf: *ByteBuf): !void {
    try buf.putF32(v);
}

pub fn float4FromSql(buf: []const u8): !f32 {
    if (buf.len != 4) return error.InvalidBufferSize;
    return @bitCast(std.mem.readInt(u32, buf[0..4], .big));
}

pub fn float8ToSql(v: f64, buf: *ByteBuf): !void {
    try buf.putF64(v);
}

pub fn float8FromSql(buf: []const u8): !f64 {
    if (buf.len != 8) return error.InvalidBufferSize;
    return @bitCast(std.mem.readInt(u64, buf[0..8], .big));
}

/// Serializes a `TIMESTAMP` / `TIMESTAMPTZ` value (microseconds since 2000-01-01 00:00:00).
pub fn timestampToSql(v: i64, buf: *ByteBuf): !void {
    try buf.putI64(v);
}

pub fn timestampFromSql(buf: []const u8): !i64 {
    return int8FromSql(buf);
}

/// Serializes a `DATE` value (days since 2000-01-01).
pub fn dateToSql(v: i32, buf: *ByteBuf): !void {
    try buf.putI32(v);
}

pub fn dateFromSql(buf: []const u8): !i32 {
    return int4FromSql(buf);
}

/// Serializes a `TIME` value (microseconds since midnight).
pub fn timeToSql(v: i64, buf: *ByteBuf): !void {
    try buf.putI64(v);
}

pub fn timeFromSql(buf: []const u8): !i64 {
    return int8FromSql(buf);
}

pub fn macaddrToSql(v: [6]u8, buf: *ByteBuf): !void {
    try buf.putSlice(&v);
}

pub fn macaddrFromSql(buf: []const u8): ![6]u8 {
    if (buf.len != 6) return error.InvalidBufferSize;
    const out: [6]u8 = [buf[0], buf[1], buf[2], buf[3], buf[4], buf[5]];
    return out;
}

pub fn uuidToSql(v: [16]u8, buf: *ByteBuf): !void {
    try buf.putSlice(&v);
}

pub fn uuidFromSql(buf: []const u8): ![16]u8 {
    if (buf.len != 16) return error.InvalidBufferSize;
    let out: [16]u8 = undefined;
    @memcpy(&out, buf);
    return out;
}

// ======================== Hstore ========================

pub struct HstoreEntry {
    pub key: []const u8,
    pub value: ([]const u8)?,
}

pub fn hstoreToSql(entries: []const HstoreEntry, buf: *ByteBuf): !void {
    const base = try buf.beginLengthPrefixed();
    let count: i32 = 0;
    for (i of 0..entries.len) {
        const entry = entries[i];
        if (count == std.math.maxInt(i32)) {
            return error.ValueTooLarge;
        }
        count += 1;
        try buf.putI32(try fromUsizeI32(entry.key.len));
        try buf.putSlice(entry.key);
        if (val := entry.value) {
            try buf.putI32(try fromUsizeI32(val.len));
            try buf.putSlice(val);
        } else {
            try buf.putI32(-1);
        }
    }
    buf.writeI32At(base, count);
}

pub struct HstoreEntries {
    pub remaining_count: i32,
    pub cursor: ByteCursor,

    pub fn next(*_): !HstoreEntry? {
        if (_.remaining_count == 0) {
            if (!_.cursor.isEmpty()) {
                return error.InvalidBufferSize;
            }
            return null;
        }
        _.remaining_count -= 1;

        const key_len = try _.cursor.readI32();
        if (key_len < 0) return error.InvalidHstore;
        const key_bytes = try _.cursor.readBytes(@intCast(key_len));
        const key = try textFromSql(key_bytes);

        const val_len = try _.cursor.readI32();
        let val: ([]const u8)? = null;
        if (val_len >= 0) {
            const val_bytes = try _.cursor.readBytes(@intCast(val_len));
            val = try textFromSql(val_bytes);
        }
        return HstoreEntry { key: key, value: val };
    }
}

pub fn hstoreFromSql(buf: []const u8): !HstoreEntries {
    let cursor = ByteCursor.new(buf);
    const count = try cursor.readI32();
    if (count < 0) return error.InvalidHstore;
    return HstoreEntries { remaining_count: count, cursor: cursor };
}

// ======================== Varbit ========================

pub struct Varbit {
    pub num_bits: usize,
    pub raw_bytes: []const u8,

    pub fn len(): usize {
        return _.num_bits;
    }

    pub fn isEmpty(): bool {
        return _.num_bits == 0;
    }

    pub fn bytes(): []const u8 {
        return _.raw_bytes;
    }
}

pub fn varbitToSql(bit_len: usize, bytes: []const u8, buf: *ByteBuf): !void {
    const len_i32 = try fromUsizeI32(bit_len);
    try buf.putI32(len_i32);
    try buf.putSlice(bytes);
}

pub fn varbitFromSql(buf: []const u8): !Varbit {
    let cursor = ByteCursor.new(buf);
    const len_i32 = try cursor.readI32();
    if (len_i32 < 0) return error.InvalidVarbit;
    const ulen: usize = @intCast(len_i32);
    const expected_bytes = (ulen + 7) / 8;
    const rem = cursor.rest();
    if (rem.len != expected_bytes) {
        return error.InvalidBufferSize;
    }
    return Varbit { num_bits: ulen, raw_bytes: rem };
}

// ======================== Array ========================

pub struct ArrayDimension {
    pub len: i32,
    pub lower_bound: i32,
}

pub struct ArrayDimensions {
    pub cursor: ByteCursor,

    pub fn next(*_): !ArrayDimension? {
        if (_.cursor.isEmpty()) {
            return null;
        }
        const len = try _.cursor.readI32();
        const lower_bound = try _.cursor.readI32();
        return ArrayDimension { len: len, lower_bound: lower_bound };
    }
}

pub struct ArrayValues {
    pub cursor: ByteCursor,

    /// Returns `null` when iteration ends; otherwise returns `([]const u8)?` (`null` = SQL NULL).
    pub fn next(*_): !(([]const u8)?)? {
        if (_.cursor.isEmpty()) {
            return null;
        }
        const len = try _.cursor.readI32();
        if (len < 0) {
            return @as(([]const u8)?, null);
        }
        const bytes = try _.cursor.readBytes(@intCast(len));
        return @as(([]const u8)?, bytes);
    }
}

pub struct Array {
    pub dims_raw: []const u8,
    pub vals_raw: []const u8,
    pub elem_type: Oid,
    pub has_nulls_flag: bool,

    pub fn elementType(): Oid {
        return _.elem_type;
    }

    pub fn hasNulls(): bool {
        return _.has_nulls_flag;
    }

    pub fn dimensions(): ArrayDimensions {
        return ArrayDimensions { cursor: ByteCursor.new(_.dims_raw) };
    }

    pub fn values(): ArrayValues {
        return ArrayValues { cursor: ByteCursor.new(_.vals_raw) };
    }
}

/// Serializes a PostgreSQL binary array from pre-encoded optional element payloads.
pub fn arrayToSql(
    element_type: Oid,
    dimensions: []const ArrayDimension,
    elements: []const ([]const u8)?,
    buf: *ByteBuf,
): !void {
    const ndim = try fromUsizeI32(dimensions.len);
    let has_nulls: i32 = 0;
    for (i of 0..elements.len) {
        if (elements[i] == null) {
            has_nulls = 1;
            break;
        }
    }

    try buf.putI32(ndim);
    try buf.putI32(has_nulls);
    try buf.putU32(element_type);

    for (i of 0..dimensions.len) {
        try buf.putI32(dimensions[i].len);
        try buf.putI32(dimensions[i].lower_bound);
    }

    for (i of 0..elements.len) {
        if (elem := elements[i]) {
            try buf.putI32(try fromUsizeI32(elem.len));
            try buf.putSlice(elem);
        } else {
            try buf.putI32(-1);
        }
    }
}

pub fn arrayFromSql(buf: []const u8): !Array {
    let cursor = ByteCursor.new(buf);
    const ndim = try cursor.readI32();
    const has_nulls = try cursor.readI32();
    const elem_type = try cursor.readU32();
    if (ndim < 0) return error.InvalidArray;

    const dims_byte_len: usize = @as(usize, @intCast(ndim)) * 8;
    const dims_raw = try cursor.readBytes(dims_byte_len);
    return Array {
        dims_raw: dims_raw,
        vals_raw: cursor.rest(),
        elem_type: elem_type,
        has_nulls_flag: has_nulls != 0,
    };
}

// ======================== Range ========================

pub union RangeBound {
    Inclusive: []const u8,
    Exclusive: []const u8,
    Unbounded: void,
}

pub union Range {
    Empty: void,
    Nonempty: struct {
        lower: RangeBound,
        upper: RangeBound,
    },
}

pub fn emptyRangeToSql(buf: *ByteBuf): !void {
    try buf.putU8(RANGE_EMPTY);
}

pub fn rangeToSql(lower: RangeBound, upper: RangeBound, buf: *ByteBuf): !void {
    let tag: u8 = 0;
    switch (lower) {
        .Inclusive => { tag |= RANGE_LOWER_INCLUSIVE; },
        .Exclusive => {},
        .Unbounded => { tag |= RANGE_LOWER_UNBOUNDED; },
    }
    switch (upper) {
        .Inclusive => { tag |= RANGE_UPPER_INCLUSIVE; },
        .Exclusive => {},
        .Unbounded => { tag |= RANGE_UPPER_UNBOUNDED; },
    }

    try buf.putU8(tag);

    switch (lower) {
        .Inclusive => |b| {
            try buf.putI32(try fromUsizeI32(b.len));
            try buf.putSlice(b);
        },
        .Exclusive => |b| {
            try buf.putI32(try fromUsizeI32(b.len));
            try buf.putSlice(b);
        },
        .Unbounded => {},
    }

    switch (upper) {
        .Inclusive => |b| {
            try buf.putI32(try fromUsizeI32(b.len));
            try buf.putSlice(b);
        },
        .Exclusive => |b| {
            try buf.putI32(try fromUsizeI32(b.len));
            try buf.putSlice(b);
        },
        .Unbounded => {},
    }
}

pub fn rangeFromSql(buf: []const u8): !Range {
    let cursor = ByteCursor.new(buf);
    const tag = try cursor.readU8();

    if (tag == RANGE_EMPTY) {
        if (!cursor.isEmpty()) return error.InvalidBufferSize;
        return Range { Empty: {} };
    }

    let lower: RangeBound = RangeBound { Unbounded: {} };
    if ((tag & RANGE_LOWER_UNBOUNDED) == 0) {
        const len = try cursor.readI32();
        if (len < 0) return error.InvalidRange;
        const bytes = try cursor.readBytes(@intCast(len));
        if ((tag & RANGE_LOWER_INCLUSIVE) != 0) {
            lower = RangeBound { Inclusive: bytes };
        } else {
            lower = RangeBound { Exclusive: bytes };
        }
    }

    let upper: RangeBound = RangeBound { Unbounded: {} };
    if ((tag & RANGE_UPPER_UNBOUNDED) == 0) {
        const len = try cursor.readI32();
        if (len < 0) return error.InvalidRange;
        const bytes = try cursor.readBytes(@intCast(len));
        if ((tag & RANGE_UPPER_INCLUSIVE) != 0) {
            upper = RangeBound { Inclusive: bytes };
        } else {
            upper = RangeBound { Exclusive: bytes };
        }
    }

    if (!cursor.isEmpty()) return error.InvalidBufferSize;
    return Range { Nonempty: .{ .lower = lower, .upper = upper } };
}

// ======================== Geometry (Point, Box, Path) ========================

pub struct Point {
    pub x_val: f64,
    pub y_val: f64,

    pub fn x(): f64 { return _.x_val; }
    pub fn y(): f64 { return _.y_val; }
}

pub fn pointToSql(x: f64, y: f64, buf: *ByteBuf): !void {
    try buf.putF64(x);
    try buf.putF64(y);
}

pub fn pointFromSql(buf: []const u8): !Point {
    let cursor = ByteCursor.new(buf);
    const x = try cursor.readF64();
    const y = try cursor.readF64();
    if (!cursor.isEmpty()) return error.InvalidBufferSize;
    return Point { x_val: x, y_val: y };
}

pub struct PgBox {
    pub upper_right_val: Point,
    pub lower_left_val: Point,

    pub fn upperRight(): Point { return _.upper_right_val; }
    pub fn lowerLeft(): Point { return _.lower_left_val; }
}

pub fn boxToSql(x1: f64, y1: f64, x2: f64, y2: f64, buf: *ByteBuf): !void {
    try buf.putF64(x1);
    try buf.putF64(y1);
    try buf.putF64(x2);
    try buf.putF64(y2);
}

pub fn boxFromSql(buf: []const u8): !PgBox {
    let cursor = ByteCursor.new(buf);
    const x1 = try cursor.readF64();
    const y1 = try cursor.readF64();
    const x2 = try cursor.readF64();
    const y2 = try cursor.readF64();
    if (!cursor.isEmpty()) return error.InvalidBufferSize;
    return PgBox {
        upper_right_val: Point { x_val: x1, y_val: y1 },
        lower_left_val: Point { x_val: x2, y_val: y2 },
    };
}

pub struct PathPoints {
    pub cursor: ByteCursor,
    pub remaining_pts: i32,

    pub fn next(*_): !Point? {
        if (_.remaining_pts == 0) {
            return null;
        }
        const x = try _.cursor.readF64();
        const y = try _.cursor.readF64();
        _.remaining_pts -= 1;
        return Point { x_val: x, y_val: y };
    }
}

pub struct Path {
    pub closed_flag: bool,
    pub num_points: i32,
    pub raw_points: []const u8,

    pub fn closed(): bool { return _.closed_flag; }

    pub fn points(): PathPoints {
        return PathPoints {
            cursor: ByteCursor.new(_.raw_points),
            remaining_pts: _.num_points,
        };
    }
}

pub fn pathToSql(closed: bool, pts: []const Point, buf: *ByteBuf): !void {
    try buf.putU8(if (closed) 1 else 0);
    try buf.putI32(try fromUsizeI32(pts.len));
    for (i of 0..pts.len) {
        try buf.putF64(pts[i].x_val);
        try buf.putF64(pts[i].y_val);
    }
}

pub fn pathFromSql(buf: []const u8): !Path {
    let cursor = ByteCursor.new(buf);
    const closed_b = try cursor.readU8();
    const npts = try cursor.readI32();
    if (npts < 0) return error.InvalidPath;
    const expected_bytes: usize = @as(usize, @intCast(npts)) * 16;
    const rem = cursor.rest();
    if (rem.len != expected_bytes) return error.InvalidBufferSize;
    return Path {
        closed_flag: closed_b != 0,
        num_points: npts,
        raw_points: rem,
    };
}

// ======================== Network (Inet) ========================

pub union IpAddr {
    V4: [4]u8,
    V6: [16]u8,
}

pub struct Inet {
    pub addr_val: IpAddr,
    pub netmask_val: u8,

    pub fn addr(): IpAddr { return _.addr_val; }
    pub fn netmask(): u8 { return _.netmask_val; }
}

pub fn inetToSql(addr: IpAddr, netmask: u8, buf: *ByteBuf): !void {
    switch (addr) {
        .V4 => |octets| {
            try buf.putU8(PGSQL_AF_INET);
            try buf.putU8(netmask);
            try buf.putU8(0); // is_cidr = false
            try buf.putU8(4);
            try buf.putSlice(&octets);
        },
        .V6 => |octets| {
            try buf.putU8(PGSQL_AF_INET6);
            try buf.putU8(netmask);
            try buf.putU8(0); // is_cidr = false
            try buf.putU8(16);
            try buf.putSlice(&octets);
        },
    }
}

pub fn inetFromSql(buf: []const u8): !Inet {
    let cursor = ByteCursor.new(buf);
    const family = try cursor.readU8();
    const netmask = try cursor.readU8();
    * = try cursor.readU8(); // is_cidr
    const len = try cursor.readU8();

    let addr: IpAddr = undefined;
    if (family == PGSQL_AF_INET) {
        if (netmask > 32 or len != 4) return error.InvalidInet;
        const b = try cursor.readBytes(4);
        const v4: [4]u8 = [b[0], b[1], b[2], b[3]];
        addr = IpAddr { V4: v4 };
    } else if (family == PGSQL_AF_INET6) {
        if (netmask > 128 or len != 16) return error.InvalidInet;
        const b = try cursor.readBytes(16);
        let arr: [16]u8 = undefined;
        @memcpy(&arr, b);
        addr = IpAddr { V6: arr };
    } else {
        return error.InvalidInet;
    }

    if (!cursor.isEmpty()) return error.InvalidBufferSize;
    return Inet { addr_val: addr, netmask_val: netmask };
}

// ======================== Ltree / Lquery / Ltxtquery ========================

pub fn ltreeToSql(v: []const u8, buf: *ByteBuf): !void {
    try buf.putU8(1);
    try buf.putSlice(v);
}

pub fn ltreeFromSql(buf: []const u8): ![]const u8 {
    if (buf.len == 0 or buf[0] != 1) return error.InvalidLtreeVersion;
    return textFromSql(buf[1..]);
}

pub fn lqueryToSql(v: []const u8, buf: *ByteBuf): !void {
    try buf.putU8(1);
    try buf.putSlice(v);
}

pub fn lqueryFromSql(buf: []const u8): ![]const u8 {
    if (buf.len == 0 or buf[0] != 1) return error.InvalidLqueryVersion;
    return textFromSql(buf[1..]);
}

pub fn ltxtqueryToSql(v: []const u8, buf: *ByteBuf): !void {
    try buf.putU8(1);
    try buf.putSlice(v);
}

pub fn ltxtqueryFromSql(buf: []const u8): ![]const u8 {
    if (buf.len == 0 or buf[0] != 1) return error.InvalidLtxtqueryVersion;
    return textFromSql(buf[1..]);
}
