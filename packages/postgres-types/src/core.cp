// Core `FromSql` / `ToSql` wire conversion helpers, error types, format descriptors,
// primitive & array codecs, hstore, SystemTime, and composite record helpers.
// 1:1 port of crates.io/postgres-types@0.2.15 `src/lib.rs` and `src/private.rs`.
const std = @import("std");
import {
    Oid,
    Lsn,
    IsNull,
    ByteBuf,
    ByteCursor,
    fromUsizeI32,
    boolToSql,
    boolFromSql,
    byteaToSql,
    byteaFromSql,
    textToSql,
    textFromSql,
    charToSql,
    charFromSql,
    int2ToSql,
    int2FromSql,
    int4ToSql,
    int4FromSql,
    oidToSql,
    oidFromSql,
    int8ToSql,
    int8FromSql,
    float4ToSql,
    float4FromSql,
    float8ToSql,
    float8FromSql,
    timestampToSql,
    timestampFromSql,
    dateToSql,
    dateFromSql,
    timeToSql,
    timeFromSql,
    macaddrToSql,
    macaddrFromSql,
    uuidToSql,
    uuidFromSql,
    HstoreEntry,
    HstoreEntries,
    hstoreToSql,
    hstoreFromSql,
    ArrayDimension,
    arrayToSql,
    arrayFromSql,
    IpAddr,
    Inet,
    inetToSql,
    inetFromSql,
    ltreeToSql,
    ltreeFromSql,
    lqueryToSql,
    lqueryFromSql,
    ltxtqueryToSql,
    ltxtqueryFromSql,
} from "../../postgres-protocol/src/index.cp";
import { Type, Kind } from "./type_gen.cp";

/// Wire encoding format of a PostgreSQL parameter or column value.
/// Mirrors `postgres_types::Format`.
pub enum Format {
    /// Text format (wire code `0`).
    Text,
    /// Binary format (wire code `1`).
    Binary,

    pub fn code(): i16 {
        return switch (_) {
            .Text => 0,
            .Binary => 1,
        };
    }

    pub static fn fromCode(c: i16): !Format {
        return switch (c) {
            0 => Format.Text,
            1 => Format.Binary,
            else => error.InvalidFormatCode,
        };
    }
}

/// An error indicating that a `NULL` Postgres value was passed to a `FromSql`
/// implementation that does not support `NULL`.
/// Mirrors `postgres_types::WasNull`.
pub struct WasNull {
    pub static fn message(): []const u8 {
        return "a Postgres value was `NULL`";
    }
}

/// An error indicating that a Postgres type could not be converted to/from a target type.
/// Mirrors `postgres_types::WrongType`.
pub struct WrongType {
    pub postgres: Type,
    pub target: []const u8,

    pub static fn new(pg_ty: Type, target_name: []const u8): WrongType {
        return WrongType {
            postgres: pg_ty,
            target: target_name,
        };
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            alloc,
            "cannot convert between the Rust/CP type `{s}` and the Postgres type `{s}`",
            .{ _.target, _.postgres.name() },
        );
    }
}

/// PostgreSQL epoch (`2000-01-01T00:00:00Z`) expressed as Unix seconds since `1970-01-01T00:00:00Z`.
pub const PG_EPOCH_UNIX_SECS: i64 = 946_684_800;

/// PostgreSQL epoch (`2000-01-01`) expressed as days since `1970-01-01`.
pub const PG_EPOCH_UNIX_DAYS: i32 = 10_957;

/// Microseconds per second.
pub const MICROS_PER_SEC: i64 = 1_000_000;

/// Microseconds per day.
pub const MICROS_PER_DAY: i64 = 86_400_000_000;

// ======================== Type Acceptance Predicates ========================

pub fn acceptsBool(ty: Type): bool {
    return ty.eql(Type.BOOL);
}

pub fn acceptsBytea(ty: Type): bool {
    return ty.eql(Type.BYTEA);
}

pub fn acceptsChar(ty: Type): bool {
    return ty.eql(Type.CHAR);
}

pub fn acceptsInt2(ty: Type): bool {
    return ty.eql(Type.INT2);
}

pub fn acceptsInt4(ty: Type): bool {
    return ty.eql(Type.INT4);
}

pub fn acceptsOid(ty: Type): bool {
    return ty.eql(Type.OID);
}

pub fn acceptsInt8(ty: Type): bool {
    return ty.eql(Type.INT8);
}

pub fn acceptsFloat4(ty: Type): bool {
    return ty.eql(Type.FLOAT4);
}

pub fn acceptsFloat8(ty: Type): bool {
    return ty.eql(Type.FLOAT8);
}

/// Accepts all PostgreSQL text-like types (`VARCHAR`, `TEXT`, `BPCHAR`, `NAME`,
/// `UNKNOWN`, `CITEXT`, `LTREE`, `LQUERY`, `LTXTQUERY`, and `Kind::Enum`).
/// Mirrors `impl FromSql for &str` / `ToSql for str` in `postgres-types/src/lib.rs`.
pub fn acceptsText(ty: Type): bool {
    if (ty.eql(Type.VARCHAR) or
        ty.eql(Type.TEXT) or
        ty.eql(Type.BPCHAR) or
        ty.eql(Type.NAME) or
        ty.eql(Type.UNKNOWN))
    {
        return true;
    }
    const nm = ty.name();
    if (std.mem.eql(u8, nm, "citext") or
        std.mem.eql(u8, nm, "ltree") or
        std.mem.eql(u8, nm, "lquery") or
        std.mem.eql(u8, nm, "ltxtquery"))
    {
        return true;
    }
    return switch (ty.kind()) {
        .Enum => true,
        else => false,
    };
}

pub fn acceptsHstore(ty: Type): bool {
    return std.mem.eql(u8, ty.name(), "hstore");
}

pub fn acceptsTimestamp(ty: Type): bool {
    return ty.eql(Type.TIMESTAMP) or ty.eql(Type.TIMESTAMPTZ);
}

pub fn acceptsDate(ty: Type): bool {
    return ty.eql(Type.DATE);
}

pub fn acceptsTime(ty: Type): bool {
    return ty.eql(Type.TIME);
}

pub fn acceptsInet(ty: Type): bool {
    return ty.eql(Type.INET) or ty.eql(Type.CIDR);
}

pub fn acceptsUuid(ty: Type): bool {
    return ty.eql(Type.UUID);
}

pub fn acceptsMacaddr(ty: Type): bool {
    return ty.eql(Type.MACADDR);
}

pub fn acceptsJson(ty: Type): bool {
    return ty.eql(Type.JSON) or ty.eql(Type.JSONB);
}

pub fn acceptsVarbit(ty: Type): bool {
    return ty.eql(Type.BIT) or ty.eql(Type.VARBIT);
}

// ======================== Checked Scalar FromSql / ToSql ========================

pub fn boolFromSqlChecked(ty: Type, raw: ([]const u8)?): !bool {
    if (!acceptsBool(ty)) return error.WrongType;
    const bytes = raw orelse return error.WasNull;
    return boolFromSql(bytes);
}

pub fn boolToSqlChecked(v: bool, ty: Type, out: *ByteBuf): !IsNull {
    if (!acceptsBool(ty)) return error.WrongType;
    try boolToSql(v, out);
    return IsNull.No;
}

pub fn byteaFromSqlChecked(ty: Type, raw: ([]const u8)?): ![]const u8 {
    if (!acceptsBytea(ty)) return error.WrongType;
    const bytes = raw orelse return error.WasNull;
    return byteaFromSql(bytes);
}

pub fn byteaToSqlChecked(v: []const u8, ty: Type, out: *ByteBuf): !IsNull {
    if (!acceptsBytea(ty)) return error.WrongType;
    try byteaToSql(v, out);
    return IsNull.No;
}

pub fn charFromSqlChecked(ty: Type, raw: ([]const u8)?): !i8 {
    if (!acceptsChar(ty)) return error.WrongType;
    const bytes = raw orelse return error.WasNull;
    return charFromSql(bytes);
}

pub fn charToSqlChecked(v: i8, ty: Type, out: *ByteBuf): !IsNull {
    if (!acceptsChar(ty)) return error.WrongType;
    try charToSql(v, out);
    return IsNull.No;
}

pub fn int2FromSqlChecked(ty: Type, raw: ([]const u8)?): !i16 {
    if (!acceptsInt2(ty)) return error.WrongType;
    const bytes = raw orelse return error.WasNull;
    return int2FromSql(bytes);
}

pub fn int2ToSqlChecked(v: i16, ty: Type, out: *ByteBuf): !IsNull {
    if (!acceptsInt2(ty)) return error.WrongType;
    try int2ToSql(v, out);
    return IsNull.No;
}

pub fn int4FromSqlChecked(ty: Type, raw: ([]const u8)?): !i32 {
    if (!acceptsInt4(ty)) return error.WrongType;
    const bytes = raw orelse return error.WasNull;
    return int4FromSql(bytes);
}

pub fn int4ToSqlChecked(v: i32, ty: Type, out: *ByteBuf): !IsNull {
    if (!acceptsInt4(ty)) return error.WrongType;
    try int4ToSql(v, out);
    return IsNull.No;
}

pub fn oidFromSqlChecked(ty: Type, raw: ([]const u8)?): !Oid {
    if (!acceptsOid(ty)) return error.WrongType;
    const bytes = raw orelse return error.WasNull;
    return oidFromSql(bytes);
}

pub fn oidToSqlChecked(v: Oid, ty: Type, out: *ByteBuf): !IsNull {
    if (!acceptsOid(ty)) return error.WrongType;
    try oidToSql(v, out);
    return IsNull.No;
}

pub fn int8FromSqlChecked(ty: Type, raw: ([]const u8)?): !i64 {
    if (!acceptsInt8(ty)) return error.WrongType;
    const bytes = raw orelse return error.WasNull;
    return int8FromSql(bytes);
}

pub fn int8ToSqlChecked(v: i64, ty: Type, out: *ByteBuf): !IsNull {
    if (!acceptsInt8(ty)) return error.WrongType;
    try int8ToSql(v, out);
    return IsNull.No;
}

pub fn float4FromSqlChecked(ty: Type, raw: ([]const u8)?): !f32 {
    if (!acceptsFloat4(ty)) return error.WrongType;
    const bytes = raw orelse return error.WasNull;
    return float4FromSql(bytes);
}

pub fn float4ToSqlChecked(v: f32, ty: Type, out: *ByteBuf): !IsNull {
    if (!acceptsFloat4(ty)) return error.WrongType;
    try float4ToSql(v, out);
    return IsNull.No;
}

pub fn float8FromSqlChecked(ty: Type, raw: ([]const u8)?): !f64 {
    if (!acceptsFloat8(ty)) return error.WrongType;
    const bytes = raw orelse return error.WasNull;
    return float8FromSql(bytes);
}

pub fn float8ToSqlChecked(v: f64, ty: Type, out: *ByteBuf): !IsNull {
    if (!acceptsFloat8(ty)) return error.WrongType;
    try float8ToSql(v, out);
    return IsNull.No;
}

/// Decodes `TEXT` / `VARCHAR` / `BPCHAR` / `NAME` / `UNKNOWN` / `CITEXT` / `LTREE` / `LQUERY` / `LTXTQUERY`.
pub fn textFromSqlChecked(ty: Type, raw: ([]const u8)?): ![]const u8 {
    if (!acceptsText(ty)) return error.WrongType;
    const bytes = raw orelse return error.WasNull;
    const nm = ty.name();
    if (std.mem.eql(u8, nm, "ltree")) return ltreeFromSql(bytes);
    if (std.mem.eql(u8, nm, "lquery")) return lqueryFromSql(bytes);
    if (std.mem.eql(u8, nm, "ltxtquery")) return ltxtqueryFromSql(bytes);
    return textFromSql(bytes);
}

/// Encodes `TEXT` / `VARCHAR` / `BPCHAR` / `NAME` / `UNKNOWN` / `CITEXT` / `LTREE` / `LQUERY` / `LTXTQUERY`.
pub fn textToSqlChecked(v: []const u8, ty: Type, out: *ByteBuf): !IsNull {
    if (!acceptsText(ty)) return error.WrongType;
    const nm = ty.name();
    if (std.mem.eql(u8, nm, "ltree")) {
        try ltreeToSql(v, out);
    } else if (std.mem.eql(u8, nm, "lquery")) {
        try lqueryToSql(v, out);
    } else if (std.mem.eql(u8, nm, "ltxtquery")) {
        try ltxtqueryToSql(v, out);
    } else {
        try textToSql(v, out);
    }
    return IsNull.No;
}

// ======================== SystemTime (Unix seconds + nanos) ========================

/// POSIX timestamp mirroring `std::time::SystemTime` conversion in `postgres-types/src/lib.rs`.
pub struct SystemTime {
    pub unix_secs: i64,
    pub subsec_nanos: u32,

    pub static fn fromUnix(secs: i64, nanos: u32): SystemTime {
        return SystemTime { unix_secs: secs, subsec_nanos: nanos };
    }

    pub static fn accepts(ty: Type): bool {
        return acceptsTimestamp(ty);
    }

    pub static fn fromSql(ty: Type, raw: []const u8): !SystemTime {
        if (!acceptsTimestamp(ty)) return error.WrongType;
        const pg_micros = try timestampFromSql(raw);
        let secs = @divFloor(pg_micros, MICROS_PER_SEC);
        let rem_micros = @mod(pg_micros, MICROS_PER_SEC);
        if (rem_micros < 0) {
            rem_micros += MICROS_PER_SEC;
            secs -= 1;
        }
        return SystemTime {
            unix_secs: secs + PG_EPOCH_UNIX_SECS,
            subsec_nanos: @intCast(rem_micros * 1000),
        };
    }

    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        if (!acceptsTimestamp(ty)) return error.WrongType;
        const rel_secs = _.unix_secs - PG_EPOCH_UNIX_SECS;
        const pg_micros = rel_secs * MICROS_PER_SEC + @as(i64, _.subsec_nanos / 1000);
        try timestampToSql(pg_micros, out);
        return IsNull.No;
    }

    pub fn eql(other: SystemTime): bool {
        return _.unix_secs == other.unix_secs and _.subsec_nanos == other.subsec_nanos;
    }
}

// ======================== Array Codecs (1D Typed Arrays) ========================

/// Encodes a 1D slice of `i32` as PostgreSQL `INT4[]` (`Type.INT4_ARRAY`).
pub fn int4ArrayToSql(alloc: std.mem.Allocator, values: []const i32, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.INT4_ARRAY)) return error.WrongType;
    let elems = try unsafe { alloc.alloc(([]const u8)?, values.len) };
    defer { unsafe { alloc.free(elems); } }
    let raw_storage = try unsafe { alloc.alloc(u8, values.len * 4) };
    defer { unsafe { alloc.free(raw_storage); } }

    for (i of 0..values.len) {
        std.mem.writeInt(i32, raw_storage[i * 4 ..][0..4], values[i], .big);
        elems[i] = raw_storage[i * 4 .. i * 4 + 4];
    }
    const dims: [1]ArrayDimension = [ArrayDimension { len: try fromUsizeI32(values.len), lower_bound: 1 }];
    if (values.len == 0) {
        const empty_dims: [0]ArrayDimension = [];
        const empty_elems: [0]([]const u8)? = [];
        try arrayToSql(Type.INT4.oid(), &empty_dims, &empty_elems, out);
    } else {
        try arrayToSql(Type.INT4.oid(), &dims, elems, out);
    }
    return IsNull.No;
}

/// Decodes a 1D PostgreSQL `INT4[]` (`Type.INT4_ARRAY`) into an owned `[]i32`.
pub fn int4ArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![]i32 {
    if (!ty.eql(Type.INT4_ARRAY)) return error.WrongType;
    const arr = try arrayFromSql(raw);
    let out = std.ArrayList(i32).empty;
    errdefer out.deinit(alloc);

    let vals = arr.values();
    while (entry := try vals.next()) {
        const bytes = entry orelse return error.WasNull;
        try out.append(alloc, try int4FromSql(bytes));
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes a 1D slice of `i64` as PostgreSQL `INT8[]` (`Type.INT8_ARRAY`).
pub fn int8ArrayToSql(alloc: std.mem.Allocator, values: []const i64, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.INT8_ARRAY)) return error.WrongType;
    let elems = try unsafe { alloc.alloc(([]const u8)?, values.len) };
    defer { unsafe { alloc.free(elems); } }
    let raw_storage = try unsafe { alloc.alloc(u8, values.len * 8) };
    defer { unsafe { alloc.free(raw_storage); } }

    for (i of 0..values.len) {
        std.mem.writeInt(i64, raw_storage[i * 8 ..][0..8], values[i], .big);
        elems[i] = raw_storage[i * 8 .. i * 8 + 8];
    }
    const dims: [1]ArrayDimension = [ArrayDimension { len: try fromUsizeI32(values.len), lower_bound: 1 }];
    if (values.len == 0) {
        const empty_dims: [0]ArrayDimension = [];
        const empty_elems: [0]([]const u8)? = [];
        try arrayToSql(Type.INT8.oid(), &empty_dims, &empty_elems, out);
    } else {
        try arrayToSql(Type.INT8.oid(), &dims, elems, out);
    }
    return IsNull.No;
}

/// Decodes a 1D PostgreSQL `INT8[]` (`Type.INT8_ARRAY`) into an owned `[]i64`.
pub fn int8ArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![]i64 {
    if (!ty.eql(Type.INT8_ARRAY)) return error.WrongType;
    const arr = try arrayFromSql(raw);
    let out = std.ArrayList(i64).empty;
    errdefer out.deinit(alloc);

    let vals = arr.values();
    while (entry := try vals.next()) {
        const bytes = entry orelse return error.WasNull;
        try out.append(alloc, try int8FromSql(bytes));
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes a 1D slice of UTF-8 strings as PostgreSQL `TEXT[]` (`Type.TEXT_ARRAY` or `Type.VARCHAR_ARRAY`).
pub fn textArrayToSql(alloc: std.mem.Allocator, values: []const []const u8, ty: Type, out: *ByteBuf): !IsNull {
    if (!ty.eql(Type.TEXT_ARRAY) and !ty.eql(Type.VARCHAR_ARRAY)) return error.WrongType;
    let elems = try unsafe { alloc.alloc(([]const u8)?, values.len) };
    defer { unsafe { alloc.free(elems); } }
    for (i of 0..values.len) {
        elems[i] = values[i];
    }
    const elem_oid = if (ty.eql(Type.VARCHAR_ARRAY)) Type.VARCHAR.oid() else Type.TEXT.oid();
    const dims: [1]ArrayDimension = [ArrayDimension { len: try fromUsizeI32(values.len), lower_bound: 1 }];
    if (values.len == 0) {
        const empty_dims: [0]ArrayDimension = [];
        const empty_elems: [0]([]const u8)? = [];
        try arrayToSql(elem_oid, &empty_dims, &empty_elems, out);
    } else {
        try arrayToSql(elem_oid, &dims, elems, out);
    }
    return IsNull.No;
}

/// Decodes a 1D PostgreSQL `TEXT[]` / `VARCHAR[]` into an owned slice of borrowed string slices.
pub fn textArrayFromSql(alloc: std.mem.Allocator, ty: Type, raw: []const u8): ![][]const u8 {
    if (!ty.eql(Type.TEXT_ARRAY) and !ty.eql(Type.VARCHAR_ARRAY)) return error.WrongType;
    const arr = try arrayFromSql(raw);
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(alloc);

    let vals = arr.values();
    while (entry := try vals.next()) {
        const bytes = entry orelse return error.WasNull;
        try out.append(alloc, try textFromSql(bytes));
    }
    return out.toOwnedSlice(alloc);
}

// ======================== Composite Record Helpers (src/private.rs) ========================

/// Reads a big-endian `i32` from a mutable slice cursor, advancing the slice.
/// Mirrors `postgres_types::private::read_be_i32`.
pub fn readBeI32(cursor: *ByteCursor): !i32 {
    return cursor.readI32();
}

/// A single decoded field from a PostgreSQL composite record binary payload.
pub struct CompositeValue {
    pub type_oid: Oid,
    pub raw: ([]const u8)?,
}

/// Reads the next `(type_oid, nullable_bytes)` field from a PostgreSQL composite record.
/// Mirrors `postgres_types::private::read_value`.
pub fn readCompositeField(cursor: *ByteCursor): !CompositeValue {
    const oid = try cursor.readU32();
    const len = try cursor.readI32();
    if (len < 0) {
        return CompositeValue { type_oid: oid, raw: null };
    }
    const bytes = try cursor.readBytes(@intCast(len));
    return CompositeValue { type_oid: oid, raw: bytes };
}

/// Writes a composite record header (field count) and each `(type_oid, nullable_bytes)` field.
pub fn writeCompositeRecord(fields: []const CompositeValue, out: *ByteBuf): !void {
    try out.putI32(try fromUsizeI32(fields.len));
    for (i of 0..fields.len) {
        try out.putU32(fields[i].type_oid);
        if (bytes := fields[i].raw) {
            try out.putI32(try fromUsizeI32(bytes.len));
            try out.putSlice(bytes);
        } else {
            try out.putI32(-1);
        }
    }
}

/// Dynamic SQL value union supporting roundtrip `toSql` / `fromSql` dispatch.
pub const SqlValue = union(enum) {
    Null: void,
    Bool: bool,
    Char: i8,
    Int2: i16,
    Int4: i32,
    Oid: Oid,
    Int8: i64,
    Float4: f32,
    Float8: f64,
    Text: []const u8,
    Bytea: []const u8,
    Timestamp: i64,
    Date: i32,
    Time: i64,
    Uuid: [16]u8,
    Macaddr: [6]u8,
    Inet: Inet,

    /// Serializes this `SqlValue` into `out` according to `ty`.
    pub fn toSql(ty: Type, out: *ByteBuf): !IsNull {
        return switch (_) {
            .Null => IsNull.Yes,
            .Bool => |v| boolToSqlChecked(v, ty, out),
            .Char => |v| charToSqlChecked(v, ty, out),
            .Int2 => |v| int2ToSqlChecked(v, ty, out),
            .Int4 => |v| int4ToSqlChecked(v, ty, out),
            .Oid => |v| oidToSqlChecked(v, ty, out),
            .Int8 => |v| int8ToSqlChecked(v, ty, out),
            .Float4 => |v| float4ToSqlChecked(v, ty, out),
            .Float8 => |v| float8ToSqlChecked(v, ty, out),
            .Text => |v| textToSqlChecked(v, ty, out),
            .Bytea => |v| byteaToSqlChecked(v, ty, out),
            .Timestamp => |v| blk: {
                if (!acceptsTimestamp(ty)) return error.WrongType;
                try timestampToSql(v, out);
                break :blk IsNull.No;
            },
            .Date => |v| blk: {
                if (!acceptsDate(ty)) return error.WrongType;
                try dateToSql(v, out);
                break :blk IsNull.No;
            },
            .Time => |v| blk: {
                if (!acceptsTime(ty)) return error.WrongType;
                try timeToSql(v, out);
                break :blk IsNull.No;
            },
            .Uuid => |v| blk: {
                if (!acceptsUuid(ty)) return error.WrongType;
                try uuidToSql(v, out);
                break :blk IsNull.No;
            },
            .Macaddr => |v| blk: {
                if (!acceptsMacaddr(ty)) return error.WrongType;
                try macaddrToSql(v, out);
                break :blk IsNull.No;
            },
            .Inet => |v| blk: {
                if (!acceptsInet(ty)) return error.WrongType;
                try inetToSql(v.addr(), v.netmask(), out);
                break :blk IsNull.No;
            },
        };
    }

    /// Decodes a binary PostgreSQL payload into a `SqlValue` based on `ty`.
    pub static fn fromSql(ty: Type, raw: ([]const u8)?): !SqlValue {
        const bytes = raw orelse return .Null;
        if (ty.eql(Type.BOOL)) return SqlValue { Bool: try boolFromSql(bytes) };
        if (ty.eql(Type.CHAR)) return SqlValue { Char: try charFromSql(bytes) };
        if (ty.eql(Type.INT2)) return SqlValue { Int2: try int2FromSql(bytes) };
        if (ty.eql(Type.INT4)) return SqlValue { Int4: try int4FromSql(bytes) };
        if (ty.eql(Type.OID)) return SqlValue { Oid: try oidFromSql(bytes) };
        if (ty.eql(Type.INT8)) return SqlValue { Int8: try int8FromSql(bytes) };
        if (ty.eql(Type.FLOAT4)) return SqlValue { Float4: try float4FromSql(bytes) };
        if (ty.eql(Type.FLOAT8)) return SqlValue { Float8: try float8FromSql(bytes) };
        if (ty.eql(Type.BYTEA)) return SqlValue { Bytea: byteaFromSql(bytes) };
        if (ty.eql(Type.TIMESTAMP) or ty.eql(Type.TIMESTAMPTZ)) {
            return SqlValue { Timestamp: try timestampFromSql(bytes) };
        }
        if (ty.eql(Type.DATE)) return SqlValue { Date: try dateFromSql(bytes) };
        if (ty.eql(Type.TIME)) return SqlValue { Time: try timeFromSql(bytes) };
        if (ty.eql(Type.UUID)) return SqlValue { Uuid: try uuidFromSql(bytes) };
        if (ty.eql(Type.MACADDR)) return SqlValue { Macaddr: try macaddrFromSql(bytes) };
        if (ty.eql(Type.INET) or ty.eql(Type.CIDR)) return SqlValue { Inet: try inetFromSql(bytes) };
        if (acceptsText(ty)) return SqlValue { Text: try textFromSqlChecked(ty, bytes) };
        return error.UnsupportedType;
    }
};
