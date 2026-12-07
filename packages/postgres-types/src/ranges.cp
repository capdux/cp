// Typed PostgreSQL Range and Multirange codecs
// (`INT4RANGE`, `INT8RANGE`, `DATERANGE`, `TSRANGE`, `TSTZRANGE`,
// `INT4MULTIRANGE`, `INT8MULTIRANGE`).
const std = @import("std");
import {
    IsNull,
    ByteBuf,
    ByteCursor,
    fromUsizeI32,
    int4ToSql,
    int4FromSql,
    int8ToSql,
    int8FromSql,
    dateToSql,
    dateFromSql,
    timestampToSql,
    timestampFromSql,
    RangeBound,
    Range,
    emptyRangeToSql,
    rangeToSql,
    rangeFromSql,
} from "../../postgres-protocol/src/index.cp";
import { Type } from "./type_gen.cp";

/// Bound for a 32-bit integer range (`INT4RANGE` / `DATERANGE`).
pub union BoundI32 {
    Inclusive: i32,
    Exclusive: i32,
    Unbounded: void,
}

/// Bound for a 64-bit integer range (`INT8RANGE` / `TSRANGE` / `TSTZRANGE`).
pub union BoundI64 {
    Inclusive: i64,
    Exclusive: i64,
    Unbounded: void,
}

/// Typed PostgreSQL `INT4RANGE` / `DATERANGE` value.
pub union Int4Range {
    Empty: void,
    Nonempty: struct {
        lower: BoundI32,
        upper: BoundI32,
    },

    pub static fn empty(): Int4Range {
        return Int4Range { Empty: {} };
    }

    pub static fn closedOpen(lo: i32, hi: i32): Int4Range {
        return Int4Range {
            Nonempty: .{
                .lower = BoundI32 { Inclusive: lo },
                .upper = BoundI32 { Exclusive: hi },
            },
        };
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.INT4_RANGE) or ty.eql(Type.DATE_RANGE);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !Int4Range {
        if (!Int4Range.accepts(ty)) return error.WrongType;
        const r = try rangeFromSql(raw);
        return switch (r) {
            .Empty => Int4Range { Empty: {} },
            .Nonempty => |ne| blk: {
                const lo: BoundI32 = switch (ne.lower) {
                    .Inclusive => |b| BoundI32 { Inclusive: try int4FromSql(b) },
                    .Exclusive => |b| BoundI32 { Exclusive: try int4FromSql(b) },
                    .Unbounded => BoundI32 { Unbounded: {} },
                };
                const hi: BoundI32 = switch (ne.upper) {
                    .Inclusive => |b| BoundI32 { Inclusive: try int4FromSql(b) },
                    .Exclusive => |b| BoundI32 { Exclusive: try int4FromSql(b) },
                    .Unbounded => BoundI32 { Unbounded: {} },
                };
                break :blk Int4Range { Nonempty: .{ .lower = lo, .upper = hi } };
            },
        };
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!Int4Range.accepts(ty)) return error.WrongType;
        switch (_.*) {
            .Empty => try emptyRangeToSql(out),
            .Nonempty => |ne| {
                let lo_buf: [4]u8 = undefined;
                let hi_buf: [4]u8 = undefined;
                const lo_b: RangeBound = switch (ne.lower) {
                    .Inclusive => |v| blk: {
                        std.mem.writeInt(i32, &lo_buf, v, .big);
                        break :blk RangeBound { Inclusive: &lo_buf };
                    },
                    .Exclusive => |v| blk: {
                        std.mem.writeInt(i32, &lo_buf, v, .big);
                        break :blk RangeBound { Exclusive: &lo_buf };
                    },
                    .Unbounded => RangeBound { Unbounded: {} },
                };
                const hi_b: RangeBound = switch (ne.upper) {
                    .Inclusive => |v| blk: {
                        std.mem.writeInt(i32, &hi_buf, v, .big);
                        break :blk RangeBound { Inclusive: &hi_buf };
                    },
                    .Exclusive => |v| blk: {
                        std.mem.writeInt(i32, &hi_buf, v, .big);
                        break :blk RangeBound { Exclusive: &hi_buf };
                    },
                    .Unbounded => RangeBound { Unbounded: {} },
                };
                try rangeToSql(lo_b, hi_b, out);
            },
        }
        return IsNull.No;
    }
}

/// Typed PostgreSQL `INT8RANGE` / `TSRANGE` / `TSTZRANGE` value.
pub union Int8Range {
    Empty: void,
    Nonempty: struct {
        lower: BoundI64,
        upper: BoundI64,
    },

    pub static fn empty(): Int8Range {
        return Int8Range { Empty: {} };
    }

    pub static fn closedOpen(lo: i64, hi: i64): Int8Range {
        return Int8Range {
            Nonempty: .{
                .lower = BoundI64 { Inclusive: lo },
                .upper = BoundI64 { Exclusive: hi },
            },
        };
    }

    pub static fn accepts(ty: Type): bool {
        return ty.eql(Type.INT8_RANGE) or ty.eql(Type.TS_RANGE) or ty.eql(Type.TSTZ_RANGE);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !Int8Range {
        if (!Int8Range.accepts(ty)) return error.WrongType;
        const r = try rangeFromSql(raw);
        return switch (r) {
            .Empty => Int8Range { Empty: {} },
            .Nonempty => |ne| blk: {
                const lo: BoundI64 = switch (ne.lower) {
                    .Inclusive => |b| BoundI64 { Inclusive: try int8FromSql(b) },
                    .Exclusive => |b| BoundI64 { Exclusive: try int8FromSql(b) },
                    .Unbounded => BoundI64 { Unbounded: {} },
                };
                const hi: BoundI64 = switch (ne.upper) {
                    .Inclusive => |b| BoundI64 { Inclusive: try int8FromSql(b) },
                    .Exclusive => |b| BoundI64 { Exclusive: try int8FromSql(b) },
                    .Unbounded => BoundI64 { Unbounded: {} },
                };
                break :blk Int8Range { Nonempty: .{ .lower = lo, .upper = hi } };
            },
        };
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!Int8Range.accepts(ty)) return error.WrongType;
        switch (_.*) {
            .Empty => try emptyRangeToSql(out),
            .Nonempty => |ne| {
                let lo_buf: [8]u8 = undefined;
                let hi_buf: [8]u8 = undefined;
                const lo_b: RangeBound = switch (ne.lower) {
                    .Inclusive => |v| blk: {
                        std.mem.writeInt(i64, &lo_buf, v, .big);
                        break :blk RangeBound { Inclusive: &lo_buf };
                    },
                    .Exclusive => |v| blk: {
                        std.mem.writeInt(i64, &lo_buf, v, .big);
                        break :blk RangeBound { Exclusive: &lo_buf };
                    },
                    .Unbounded => RangeBound { Unbounded: {} },
                };
                const hi_b: RangeBound = switch (ne.upper) {
                    .Inclusive => |v| blk: {
                        std.mem.writeInt(i64, &hi_buf, v, .big);
                        break :blk RangeBound { Inclusive: &hi_buf };
                    },
                    .Exclusive => |v| blk: {
                        std.mem.writeInt(i64, &hi_buf, v, .big);
                        break :blk RangeBound { Exclusive: &hi_buf };
                    },
                    .Unbounded => RangeBound { Unbounded: {} },
                };
                try rangeToSql(lo_b, hi_b, out);
            },
        }
        return IsNull.No;
    }
}

/// Encodes a PostgreSQL 14+ `INT4MULTIRANGE` (`i32 count | (i32 len | range_bytes)...`).
pub fn int4MultirangeToSql(alloc: std.mem.Allocator, ranges: []const Int4Range, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.INT4MULTIRANGE) and !ty.eql(Type.DATEMULTIRANGE)) return error.WrongType;
    try out.putI32(try fromUsizeI32(ranges.len));
    const elem_ty = if (ty.eql(Type.DATEMULTIRANGE)) Type.DATE_RANGE else Type.INT4_RANGE;
    let tmp = ByteBuf.new(alloc);
    defer tmp.deinit();
    for (i of 0..ranges.len) {
        tmp.clear();
        * = try ranges[i].toSql(elem_ty, &tmp);
        try out.putI32(try fromUsizeI32(tmp.len()));
        try out.putSlice(tmp.asSlice());
    }
    return IsNull.No;
}

/// Decodes a PostgreSQL 14+ `INT4MULTIRANGE` into an owned `[]Int4Range`.
pub fn int4MultirangeFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![]Int4Range {
    if (!ty.eql(Type.INT4MULTIRANGE) and !ty.eql(Type.DATEMULTIRANGE)) return error.WrongType;
    const elem_ty = if (ty.eql(Type.DATEMULTIRANGE)) Type.DATE_RANGE else Type.INT4_RANGE;
    let cursor = ByteCursor.new(raw);
    const count = try cursor.readI32();
    if (count < 0) return error.InvalidMultirange;
    let out = std.ArrayList(Int4Range).empty;
    errdefer out.deinit(alloc);
    let i: i32 = 0;
    while (i < count) {
        const rlen = try cursor.readI32();
        if (rlen < 0) return error.InvalidMultirange;
        const rbytes = try cursor.readBytes(@intCast(rlen));
        try out.append(alloc, try Int4Range.fromSql(elem_ty, rbytes));
        i += 1;
    }
    if (!cursor.isEmpty()) return error.InvalidBufferSize;
    return out.toOwnedSlice(alloc);
}

/// Encodes a PostgreSQL 14+ `INT8MULTIRANGE`.
pub fn int8MultirangeToSql(alloc: std.mem.Allocator, ranges: []const Int8Range, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.INT8MULTIRANGE) and !ty.eql(Type.TSMULTIRANGE) and !ty.eql(Type.TSTZMULTIRANGE)) {
        return error.WrongType;
    }
    try out.putI32(try fromUsizeI32(ranges.len));
    const elem_ty = if (ty.eql(Type.TSMULTIRANGE))
        Type.TS_RANGE
    else if (ty.eql(Type.TSTZMULTIRANGE))
        Type.TSTZ_RANGE
    else
        Type.INT8_RANGE;
    let tmp = ByteBuf.new(alloc);
    defer tmp.deinit();
    for (i of 0..ranges.len) {
        tmp.clear();
        * = try ranges[i].toSql(elem_ty, &tmp);
        try out.putI32(try fromUsizeI32(tmp.len()));
        try out.putSlice(tmp.asSlice());
    }
    return IsNull.No;
}

/// Decodes a PostgreSQL 14+ `INT8MULTIRANGE` into an owned `[]Int8Range`.
pub fn int8MultirangeFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![]Int8Range {
    if (!ty.eql(Type.INT8MULTIRANGE) and !ty.eql(Type.TSMULTIRANGE) and !ty.eql(Type.TSTZMULTIRANGE)) {
        return error.WrongType;
    }
    const elem_ty = if (ty.eql(Type.TSMULTIRANGE))
        Type.TS_RANGE
    else if (ty.eql(Type.TSTZMULTIRANGE))
        Type.TSTZ_RANGE
    else
        Type.INT8_RANGE;
    let cursor = ByteCursor.new(raw);
    const count = try cursor.readI32();
    if (count < 0) return error.InvalidMultirange;
    let out = std.ArrayList(Int8Range).empty;
    errdefer out.deinit(alloc);
    let i: i32 = 0;
    while (i < count) {
        const rlen = try cursor.readI32();
        if (rlen < 0) return error.InvalidMultirange;
        const rbytes = try cursor.readBytes(@intCast(rlen));
        try out.append(alloc, try Int8Range.fromSql(elem_ty, rbytes));
        i += 1;
    }
    if (!cursor.isEmpty()) return error.InvalidBufferSize;
    return out.toOwnedSlice(alloc);
}
