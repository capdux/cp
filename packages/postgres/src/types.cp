// packages/postgres/src/types.cp
// Pure-CP port of `postgres@4.2.0` `src/types.js`: OIDs, PgValue, binary & text codecs,
// array parser, UUID/bytea/jsonb/timestamp helpers, and case transformers.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { readU16BE, readU32BE, readU64BE, writeU16BE, writeU32BE, writeU64BE } from "cap:bin";
import { eqIgnoreCase, trim } from "cap:ascii";

// Standard PostgreSQL Built-in Type OIDs
pub const OID_BOOL: u32 = 16;
pub const OID_BYTEA: u32 = 17;
pub const OID_CHAR: u32 = 18;
pub const OID_NAME: u32 = 19;
pub const OID_INT8: u32 = 20;
pub const OID_INT2: u32 = 21;
pub const OID_INT4: u32 = 23;
pub const OID_REGPROC: u32 = 24;
pub const OID_TEXT: u32 = 25;
pub const OID_OID: u32 = 26;
pub const OID_TID: u32 = 27;
pub const OID_XID: u32 = 28;
pub const OID_CID: u32 = 29;
pub const OID_JSON: u32 = 114;
pub const OID_XML: u32 = 142;
pub const OID_FLOAT4: u32 = 700;
pub const OID_FLOAT8: u32 = 701;
pub const OID_UNKNOWN: u32 = 705;
pub const OID_MONEY: u32 = 790;
pub const OID_MACADDR: u32 = 829;
pub const OID_INET: u32 = 869;
pub const OID_CIDR: u32 = 650;
pub const OID_BPCHAR: u32 = 1042;
pub const OID_VARCHAR: u32 = 1043;
pub const OID_DATE: u32 = 1082;
pub const OID_TIME: u32 = 1083;
pub const OID_TIMESTAMP: u32 = 1114;
pub const OID_TIMESTAMPTZ: u32 = 1184;
pub const OID_INTERVAL: u32 = 1186;
pub const OID_TIMETZ: u32 = 1266;
pub const OID_NUMERIC: u32 = 1700;
pub const OID_UUID: u32 = 2950;
pub const OID_JSONB: u32 = 3802;

// Array OIDs
pub const OID_BOOL_ARRAY: u32 = 1000;
pub const OID_BYTEA_ARRAY: u32 = 1001;
pub const OID_INT2_ARRAY: u32 = 1005;
pub const OID_INT4_ARRAY: u32 = 1007;
pub const OID_TEXT_ARRAY: u32 = 1009;
pub const OID_VARCHAR_ARRAY: u32 = 1015;
pub const OID_INT8_ARRAY: u32 = 1016;
pub const OID_FLOAT4_ARRAY: u32 = 1021;
pub const OID_FLOAT8_ARRAY: u32 = 1022;
pub const OID_NUMERIC_ARRAY: u32 = 1231;
pub const OID_UUID_ARRAY: u32 = 2951;
pub const OID_JSON_ARRAY: u32 = 199;
pub const OID_JSONB_ARRAY: u32 = 3807;

/// Microseconds between Unix epoch (1970-01-01) and PostgreSQL epoch (2000-01-01).
pub const PG_EPOCH_OFFSET_US: i64 = 946684800000000;

/// Wire format indicator: 0 = text, 1 = binary.
pub enum WireFormat {
    Text = 0,
    Binary = 1,
}

/// Typed value representation for PostgreSQL parameters and row cells.
pub enum PgValueKind {
    Null = 0,
    Bool = 1,
    Int2 = 2,
    Int4 = 3,
    Int8 = 4,
    Float4 = 5,
    Float8 = 6,
    Text = 7,
    Bytea = 8,
    Json = 9,
    Uuid = 10,
    TimestampUs = 11,
}

pub struct PgValue {
    pub kind: PgValueKind = PgValueKind.Null;
    pub oid: u32 = 0;
    pub boolVal: bool = false;
    pub intVal: i64 = 0;
    pub floatVal: f64 = 0.0;
    pub bytesVal: []const u8 = "";

    pub static fn nullVal(): PgValue {
        return PgValue{ kind: PgValueKind.Null, oid: 0 };
    }

    pub static fn fromBool(v: bool): PgValue {
        return PgValue{ kind: PgValueKind.Bool, oid: OID_BOOL, boolVal: v };
    }

    pub static fn fromInt2(v: i16): PgValue {
        return PgValue{ kind: PgValueKind.Int2, oid: OID_INT2, intVal: i64(v) };
    }

    pub static fn fromInt4(v: i32): PgValue {
        return PgValue{ kind: PgValueKind.Int4, oid: OID_INT4, intVal: i64(v) };
    }

    pub static fn fromInt8(v: i64): PgValue {
        return PgValue{ kind: PgValueKind.Int8, oid: OID_INT8, intVal: v };
    }

    pub static fn fromFloat4(v: f32): PgValue {
        return PgValue{ kind: PgValueKind.Float4, oid: OID_FLOAT4, floatVal: f64(v) };
    }

    pub static fn fromFloat8(v: f64): PgValue {
        return PgValue{ kind: PgValueKind.Float8, oid: OID_FLOAT8, floatVal: v };
    }

    pub static fn fromText(s: string): PgValue {
        return PgValue{ kind: PgValueKind.Text, oid: OID_TEXT, bytesVal: s };
    }

    pub static fn fromBytea(b: []const u8): PgValue {
        return PgValue{ kind: PgValueKind.Bytea, oid: OID_BYTEA, bytesVal: b };
    }

    pub static fn fromJson(s: string): PgValue {
        return PgValue{ kind: PgValueKind.Json, oid: OID_JSONB, bytesVal: s };
    }

    pub static fn fromUuid(s: string): PgValue {
        return PgValue{ kind: PgValueKind.Uuid, oid: OID_UUID, bytesVal: s };
    }

    pub static fn fromUnixMicros(us: i64): PgValue {
        return PgValue{ kind: PgValueKind.TimestampUs, oid: OID_TIMESTAMPTZ, intVal: us };
    }

    pub fn isNull(): bool {
        return _.kind == PgValueKind.Null;
    }
}

/// Infer PostgreSQL OID for a `PgValue` (`infer` in `src/types.js`).
pub fn inferOid(v: PgValue): u32 {
    if (v.oid != 0) return v.oid;
    return switch (v.kind) {
        PgValueKind.Null => 0,
        PgValueKind.Bool => OID_BOOL,
        PgValueKind.Int2 => OID_INT2,
        PgValueKind.Int4 => OID_INT4,
        PgValueKind.Int8 => OID_INT8,
        PgValueKind.Float4 => OID_FLOAT4,
        PgValueKind.Float8 => OID_FLOAT8,
        PgValueKind.Text => OID_TEXT,
        PgValueKind.Bytea => OID_BYTEA,
        PgValueKind.Json => OID_JSONB,
        PgValueKind.Uuid => OID_UUID,
        PgValueKind.TimestampUs => OID_TIMESTAMPTZ,
    };
}

/// Map element OID to its PostgreSQL array OID.
pub fn elementToArrayOid(elemOid: u32): u32 {
    return switch (elemOid) {
        OID_BOOL => OID_BOOL_ARRAY,
        OID_BYTEA => OID_BYTEA_ARRAY,
        OID_INT2 => OID_INT2_ARRAY,
        OID_INT4 => OID_INT4_ARRAY,
        OID_INT8 => OID_INT8_ARRAY,
        OID_FLOAT4 => OID_FLOAT4_ARRAY,
        OID_FLOAT8 => OID_FLOAT8_ARRAY,
        OID_TEXT => OID_TEXT_ARRAY,
        OID_VARCHAR => OID_VARCHAR_ARRAY,
        OID_NUMERIC => OID_NUMERIC_ARRAY,
        OID_UUID => OID_UUID_ARRAY,
        OID_JSON => OID_JSON_ARRAY,
        OID_JSONB => OID_JSONB_ARRAY,
        else => 0,
    };
}

/// Map array OID back to its element OID.
pub fn arrayToElementOid(arrOid: u32): u32 {
    return switch (arrOid) {
        OID_BOOL_ARRAY => OID_BOOL,
        OID_BYTEA_ARRAY => OID_BYTEA,
        OID_INT2_ARRAY => OID_INT2,
        OID_INT4_ARRAY => OID_INT4,
        OID_INT8_ARRAY => OID_INT8,
        OID_FLOAT4_ARRAY => OID_FLOAT4,
        OID_FLOAT8_ARRAY => OID_FLOAT8,
        OID_TEXT_ARRAY => OID_TEXT,
        OID_VARCHAR_ARRAY => OID_VARCHAR,
        OID_NUMERIC_ARRAY => OID_NUMERIC,
        OID_UUID_ARRAY => OID_UUID,
        OID_JSON_ARRAY => OID_JSON,
        OID_JSONB_ARRAY => OID_JSONB,
        else => 0,
    };
}

/// Check whether a type OID supports native binary wire decoding/encoding.
pub fn supportsBinaryOid(oid: u32): bool {
    return switch (oid) {
        OID_BOOL, OID_BYTEA, OID_INT2, OID_INT4, OID_INT8, OID_FLOAT4, OID_FLOAT8, OID_TEXT, OID_VARCHAR, OID_UUID, OID_JSONB, OID_TIMESTAMPTZ, OID_TIMESTAMP => true,
        else => false,
    };
}

/// Encode a `PgValue` into PostgreSQL text wire format (`null` returns `null`).
pub fn encodeTextValue(alloc: std.mem.Allocator, v: PgValue): ([]u8)?! {
    switch (v.kind) {
        PgValueKind.Null => return null,
        PgValueKind.Bool => return try unsafe { alloc.dupe(u8, if (v.boolVal) "t" else "f") },
        PgValueKind.Int2, PgValueKind.Int4, PgValueKind.Int8 => return try std.fmt.allocPrint(alloc, "{d}", .{ v.intVal }),
        PgValueKind.Float4, PgValueKind.Float8 => return try std.fmt.allocPrint(alloc, "{d}", .{ v.floatVal }),
        PgValueKind.Text, PgValueKind.Json, PgValueKind.Uuid => return try unsafe { alloc.dupe(u8, v.bytesVal) },
        PgValueKind.Bytea => return try encodeByteaHex(alloc, v.bytesVal),
        PgValueKind.TimestampUs => return try std.fmt.allocPrint(alloc, "{d}", .{ v.intVal }),
    }
}

/// Encode a `PgValue` into PostgreSQL binary wire format.
pub fn encodeBinaryValue(alloc: std.mem.Allocator, v: PgValue): ([]u8)?! {
    switch (v.kind) {
        PgValueKind.Null => return null,
        PgValueKind.Bool => {
            let buf = try unsafe { alloc.alloc(u8, 1) };
            buf[0] = if (v.boolVal) 1 else 0;
            return buf;
        },
        PgValueKind.Int2 => {
            const buf = try unsafe { alloc.alloc(u8, 2) };
            const u: u16 = @bitCast(i16(v.intVal));
            writeU16BE(buf, 0, u);
            return buf;
        },
        PgValueKind.Int4 => {
            const buf = try unsafe { alloc.alloc(u8, 4) };
            const u: u32 = @bitCast(i32(v.intVal));
            writeU32BE(buf, 0, u);
            return buf;
        },
        PgValueKind.Int8 => {
            const buf = try unsafe { alloc.alloc(u8, 8) };
            const u: u64 = @bitCast(v.intVal);
            writeU64BE(buf, 0, u);
            return buf;
        },
        PgValueKind.Float4 => {
            const buf = try unsafe { alloc.alloc(u8, 4) };
            const f: f32 = f32(v.floatVal);
            const u: u32 = @bitCast(f);
            writeU32BE(buf, 0, u);
            return buf;
        },
        PgValueKind.Float8 => {
            const buf = try unsafe { alloc.alloc(u8, 8) };
            const u: u64 = @bitCast(v.floatVal);
            writeU64BE(buf, 0, u);
            return buf;
        },
        PgValueKind.Text, PgValueKind.Bytea => return try unsafe { alloc.dupe(u8, v.bytesVal) },
        PgValueKind.Json => {
            // JSONB binary format prefixes 1-byte version = 1
            let buf = try unsafe { alloc.alloc(u8, 1 + v.bytesVal.len) };
            buf[0] = 1;
            @memcpy(buf[1..], v.bytesVal);
            return buf;
        },
        PgValueKind.Uuid => return try encodeUuidBinary(alloc, v.bytesVal),
        PgValueKind.TimestampUs => {
            const buf = try unsafe { alloc.alloc(u8, 8) };
            const pgUs = v.intVal - PG_EPOCH_OFFSET_US;
            const u: u64 = @bitCast(pgUs);
            writeU64BE(buf, 0, u);
            return buf;
        },
    }
}

/// Decode a PostgreSQL binary wire payload into `PgValue`.
pub fn decodeBinaryValue(oid: u32, data: []const u8): PgValue {
    switch (oid) {
        OID_BOOL => {
            if (data.len >= 1) return PgValue.fromBool(data[0] != 0);
        },
        OID_INT2 => {
            if (data.len >= 2) {
                const u = (readU16BE(data, 0) ?? 0);
                const s: i16 = @bitCast(u);
                return PgValue.fromInt2(s);
            }
        },
        OID_INT4 => {
            if (data.len >= 4) {
                const u = (readU32BE(data, 0) ?? 0);
                const s: i32 = @bitCast(u);
                return PgValue.fromInt4(s);
            }
        },
        OID_INT8 => {
            if (data.len >= 8) {
                const u = (readU64BE(data, 0) ?? 0);
                const s: i64 = @bitCast(u);
                return PgValue.fromInt8(s);
            }
        },
        OID_FLOAT4 => {
            if (data.len >= 4) {
                const u = (readU32BE(data, 0) ?? 0);
                const f: f32 = @bitCast(u);
                return PgValue.fromFloat4(f);
            }
        },
        OID_FLOAT8 => {
            if (data.len >= 8) {
                const u = (readU64BE(data, 0) ?? 0);
                const f: f64 = @bitCast(u);
                return PgValue.fromFloat8(f);
            }
        },
        OID_JSONB => {
            if (data.len >= 1 && data[0] == 1) {
                return PgValue.fromJson(data[1..]);
            }
            return PgValue.fromJson(data);
        },
        OID_TIMESTAMPTZ, OID_TIMESTAMP => {
            if (data.len >= 8) {
                const u = (readU64BE(data, 0) ?? 0);
                const pgUs: i64 = @bitCast(u);
                return PgValue.fromUnixMicros(pgUs + PG_EPOCH_OFFSET_US);
            }
        },
        OID_BYTEA => return PgValue.fromBytea(data),
        else => return PgValue.fromText(data),
    }
    return PgValue.fromText(data);
}

/// Decode a PostgreSQL text wire payload into `PgValue`.
pub fn decodeTextValue(oid: u32, data: string): PgValue {
    switch (oid) {
        OID_BOOL => {
            const isTrue = data.len > 0 && (data[0] == 't' || data[0] == 'T' || data[0] == '1');
            return PgValue.fromBool(isTrue);
        },
        OID_INT2 => {
            const v = std.fmt.parseInt(i16, trim(data), 10) catch return PgValue.fromText(data);
            return PgValue.fromInt2(v);
        },
        OID_INT4 => {
            const v = std.fmt.parseInt(i32, trim(data), 10) catch return PgValue.fromText(data);
            return PgValue.fromInt4(v);
        },
        OID_INT8 => {
            const v = std.fmt.parseInt(i64, trim(data), 10) catch return PgValue.fromText(data);
            return PgValue.fromInt8(v);
        },
        OID_FLOAT4 => {
            const v = std.fmt.parseFloat(f32, trim(data)) catch return PgValue.fromText(data);
            return PgValue.fromFloat4(v);
        },
        OID_FLOAT8 => {
            const v = std.fmt.parseFloat(f64, trim(data)) catch return PgValue.fromText(data);
            return PgValue.fromFloat8(v);
        },
        OID_JSON, OID_JSONB => return PgValue.fromJson(data),
        OID_UUID => return PgValue.fromUuid(data),
        else => return PgValue.fromText(data),
    }
}

/// Encode bytes into PostgreSQL hex bytea literal (`\xdeadbeef`).
pub fn encodeByteaHex(alloc: std.mem.Allocator, data: []const u8): []u8! {
    const hex = "0123456789abcdef";
    let out = try unsafe { alloc.alloc(u8, 2 + data.len * 2) };
    out[0] = '\\';
    out[1] = 'x';
    let i: usize = 0;
    while (i < data.len) {
        out[2 + i * 2] = hex[(data[i] >> 4) & 0x0f];
        out[2 + i * 2 + 1] = hex[data[i] & 0x0f];
        i += 1;
    }
    return out;
}

/// Decode PostgreSQL hex bytea (`\xdeadbeef`) to raw bytes.
pub fn decodeByteaHex(alloc: std.mem.Allocator, raw: string): []u8! {
    let s = raw;
    if (s.len >= 2 && s[0] == '\\' && (s[1] == 'x' || s[1] == 'X')) {
        s = s[2..];
    }
    const outLen = s.len / 2;
    let out = try unsafe { alloc.alloc(u8, outLen) };
    let i: usize = 0;
    while (i < outLen) {
        const hi = hexNibble(s[i * 2]);
        const lo = hexNibble(s[i * 2 + 1]);
        out[i] = (hi << 4) | lo;
        i += 1;
    }
    return out;
}

fn hexNibble(ch: u8): u8 {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return 0;
}

/// Encode canonical UUID string (`xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`) into 16 binary bytes.
pub fn encodeUuidBinary(alloc: std.mem.Allocator, uuidStr: string): []u8! {
    let out = try unsafe { alloc.alloc(u8, 16) };
    @memset(out, 0);
    let byteIdx: usize = 0;
    let hiSet = false;
    let hi: u8 = 0;
    let i: usize = 0;
    while (i < uuidStr.len && byteIdx < 16) {
        const ch = uuidStr[i];
        i += 1;
        if (ch == '-') continue;
        const nib = hexNibble(ch);
        if (!hiSet) {
            hi = nib;
            hiSet = true;
        } else {
            out[byteIdx] = (hi << 4) | nib;
            byteIdx += 1;
            hiSet = false;
        }
    }
    return out;
}

/// Decode 16-byte binary UUID into canonical lowercase hyphenated 36-char string.
pub fn decodeUuidBinary(alloc: std.mem.Allocator, bytes: []const u8): []u8! {
    const hex = "0123456789abcdef";
    let out = try unsafe { alloc.alloc(u8, 36) };
    let p: usize = 0;
    let i: usize = 0;
    while (i < 16 && i < bytes.len) {
        if (i == 4 || i == 6 || i == 8 || i == 10) {
            out[p] = '-';
            p += 1;
        }
        out[p] = hex[(bytes[i] >> 4) & 0x0f];
        out[p + 1] = hex[bytes[i] & 0x0f];
        p += 2;
        i += 1;
    }
    return out;
}

/// Parse a 1D PostgreSQL text array literal (`{foo,"bar\"baz",NULL}`) into optional strings.
pub fn parsePgTextArray(alloc: std.mem.Allocator, raw: string): std.ArrayListUnmanaged(([]u8)?)! {
    let out: std.ArrayListUnmanaged(([]u8)?) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            if (s := out.items[k]) unsafe { alloc.free(s); }
            k += 1;
        }
        out.deinit(alloc);
    }

    const s = trim(raw);
    if (s.len < 2 || s[0] != '{' || s[s.len - 1] != '}') return out;
    const inner = s[1 .. s.len - 1];
    if (inner.len == 0) return out;

    let i: usize = 0;
    while (i < inner.len) {
        if (inner[i] == '"') {
            i += 1;
            let buf: std.ArrayListUnmanaged(u8) = .empty;
            errdefer buf.deinit(alloc);
            while (i < inner.len) {
                if (inner[i] == '\\' && i + 1 < inner.len) {
                    try buf.append(alloc, inner[i + 1]);
                    i += 2;
                } else if (inner[i] == '"') {
                    i += 1;
                    break;
                } else {
                    try buf.append(alloc, inner[i]);
                    i += 1;
                }
            }
            try out.append(alloc, try buf.toOwnedSlice(alloc));
            if (i < inner.len && inner[i] == ',') i += 1;
        } else {
            const start = i;
            while (i < inner.len && inner[i] != ',') i += 1;
            const elem = inner[start..i];
            if (eqIgnoreCase(elem, "NULL")) {
                try out.append(alloc, null);
            } else {
                try out.append(alloc, try unsafe { alloc.dupe(u8, elem) });
            }
            if (i < inner.len && inner[i] == ',') i += 1;
        }
    }
    return out;
}

/// Convert `snake_case` column name to `camelCase` (`postgres.toCamel`).
pub fn toCamel(alloc: std.mem.Allocator, input: string): []u8! {
    let out = OwnedBytes.init(alloc);
    let upperNext = false;
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        if (ch == '_') {
            upperNext = true;
        } else if (upperNext && ch >= 'a' && ch <= 'z') {
            try out.appendByte(ch - 32);
            upperNext = false;
        } else {
            try out.appendByte(ch);
            upperNext = false;
        }
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Convert `camelCase` JS property name to `snake_case` SQL column (`postgres.fromCamel`).
pub fn fromCamel(alloc: std.mem.Allocator, input: string): []u8! {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        if (ch >= 'A' && ch <= 'Z') {
            if (i > 0) try out.appendByte('_');
            try out.appendByte(ch + 32);
        } else {
            try out.appendByte(ch);
        }
        i += 1;
    }
    return out.toOwnedSlice();
}
