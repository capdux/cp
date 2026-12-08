const std = @import("std");
import { isAlpha, isAlnum } from "cap:ascii";

pub const REFERENCES_KEY: []const u8 = "__SEROVAL_REFS__";
pub const GLOBAL_CONTEXT_R: []const u8 = "self.$R";

// Feature bitflags (mirrors src/core/compat.ts)
pub const FEATURE_AGGREGATE_ERROR: u32 = 1 << 0;
pub const FEATURE_ARROW_FUNCTION: u32 = 1 << 1;
pub const FEATURE_ERROR_PROTOTYPE_STACK: u32 = 1 << 2;
pub const FEATURE_OBJECT_ASSIGN: u32 = 1 << 3;
pub const FEATURE_BIGINT: u32 = 1 << 4;
pub const FEATURE_BIGINT_TYPED_ARRAY: u32 = 1 << 5;
pub const FEATURE_SYMBOL: u32 = 1 << 6;
pub const FEATURE_VANILLA: u32 = 1 << 7;
pub const FEATURE_MAP: u32 = 1 << 8;
pub const FEATURE_SET: u32 = 1 << 9;
pub const FEATURE_ARRAY_PROTOTYPE_VALUES: u32 = 1 << 10;
pub const FEATURE_REGEXP: u32 = 1 << 11;
pub const FEATURE_DATE: u32 = 1 << 12;
pub const FEATURE_PROMISE: u32 = 1 << 13;
pub const FEATURE_ERROR: u32 = 1 << 14;
pub const FEATURE_TYPED_ARRAY: u32 = 1 << 15;
pub const FEATURE_ARRAY_BUFFER: u32 = 1 << 16;
pub const FEATURE_DATA_VIEW: u32 = 1 << 17;
pub const FEATURE_TEMPORAL: u32 = 1 << 18;
pub const FEATURE_ALL_ENABLED: u32 = 0x7FFFF;

pub fn isFeatureEnabled(disabled_features: u32, flag: u32): bool {
    return (disabled_features & flag) == 0;
}

pub enum SerovalConstant: u8 {
    Null = 0,
    Undefined = 1,
    True = 2,
    False = 3,
    NegativeZero = 4,
    Infinity = 5,
    NegativeInfinity = 6,
    NaN = 7,
}

pub fn constantToString(c: SerovalConstant): []const u8 {
    if (c == SerovalConstant.Null) return "null";
    if (c == SerovalConstant.Undefined) return "void 0";
    if (c == SerovalConstant.True) return "!0";
    if (c == SerovalConstant.False) return "!1";
    if (c == SerovalConstant.NegativeZero) return "-0";
    if (c == SerovalConstant.Infinity) return "1/0";
    if (c == SerovalConstant.NegativeInfinity) return "-1/0";
    return "0/0";
}

pub fn constantFromTag(tag: u8): SerovalConstant? {
    if (tag == 0) return SerovalConstant.Null;
    if (tag == 1) return SerovalConstant.Undefined;
    if (tag == 2) return SerovalConstant.True;
    if (tag == 3) return SerovalConstant.False;
    if (tag == 4) return SerovalConstant.NegativeZero;
    if (tag == 5) return SerovalConstant.Infinity;
    if (tag == 6) return SerovalConstant.NegativeInfinity;
    if (tag == 7) return SerovalConstant.NaN;
    return null;
}

pub enum SerovalNodeType: u8 {
    Number = 0,
    String = 1,
    Constant = 2,
    BigInt = 3,
    IndexedValue = 4,
    Date = 5,
    RegExp = 6,
    Set = 7,
    Map = 8,
    Array = 9,
    Object = 10,
    NullConstructor = 11,
    Promise = 12,
    Error = 13,
    AggregateError = 14,
    TypedArray = 15,
    BigIntTypedArray = 16,
    WKSymbol = 17,
    Reference = 18,
    ArrayBuffer = 19,
    DataView = 20,
    Boxed = 21,
    Custom = 22,
    SpecialReference = 23,
    IteratorFactory = 24,
    IteratorFactoryInstance = 25,
    AsyncIteratorFactory = 26,
    AsyncIteratorFactoryInstance = 27,
    StreamConstructor = 28,
    StreamNext = 29,
    StreamThrow = 30,
    StreamReturn = 31,
    PromiseConstructor = 32,
    PromiseSuccess = 33,
    PromiseFailure = 34,
    Sequence = 35,
    TemporalInstant = 36,
    TemporalDuration = 37,
    TemporalPlainDate = 38,
    TemporalPlainDateTime = 39,
    TemporalPlainMonthDay = 40,
    TemporalPlainTime = 41,
    TemporalPlainYearMonth = 42,
    TemporalZonedDateTime = 43,
    OpaqueReference = 44,
}

pub enum ObjectFlag: u8 {
    None = 0,
    NonExtensible = 1,
    Sealed = 2,
    Frozen = 3,
}

pub enum WellKnownSymbol: u8 {
    AsyncIterator = 0,
    HasInstance = 1,
    IsConcatSpreadable = 2,
    Iterator = 3,
    Match = 4,
    MatchAll = 5,
    Replace = 6,
    Search = 7,
    Species = 8,
    Split = 9,
    ToPrimitive = 10,
    ToStringTag = 11,
    Unscopables = 12,
}

pub fn symbolDescription(sym: WellKnownSymbol): []const u8 {
    if (sym == WellKnownSymbol.AsyncIterator) return "Symbol.asyncIterator";
    if (sym == WellKnownSymbol.HasInstance) return "Symbol.hasInstance";
    if (sym == WellKnownSymbol.IsConcatSpreadable) return "Symbol.isConcatSpreadable";
    if (sym == WellKnownSymbol.Iterator) return "Symbol.iterator";
    if (sym == WellKnownSymbol.Match) return "Symbol.match";
    if (sym == WellKnownSymbol.MatchAll) return "Symbol.matchAll";
    if (sym == WellKnownSymbol.Replace) return "Symbol.replace";
    if (sym == WellKnownSymbol.Search) return "Symbol.search";
    if (sym == WellKnownSymbol.Species) return "Symbol.species";
    if (sym == WellKnownSymbol.Split) return "Symbol.split";
    if (sym == WellKnownSymbol.ToPrimitive) return "Symbol.toPrimitive";
    if (sym == WellKnownSymbol.ToStringTag) return "Symbol.toStringTag";
    return "Symbol.unscopables";
}

pub fn symbolFromTag(tag: u8): WellKnownSymbol? {
    if (tag == 0) return WellKnownSymbol.AsyncIterator;
    if (tag == 1) return WellKnownSymbol.HasInstance;
    if (tag == 2) return WellKnownSymbol.IsConcatSpreadable;
    if (tag == 3) return WellKnownSymbol.Iterator;
    if (tag == 4) return WellKnownSymbol.Match;
    if (tag == 5) return WellKnownSymbol.MatchAll;
    if (tag == 6) return WellKnownSymbol.Replace;
    if (tag == 7) return WellKnownSymbol.Search;
    if (tag == 8) return WellKnownSymbol.Species;
    if (tag == 9) return WellKnownSymbol.Split;
    if (tag == 10) return WellKnownSymbol.ToPrimitive;
    if (tag == 11) return WellKnownSymbol.ToStringTag;
    if (tag == 12) return WellKnownSymbol.Unscopables;
    return null;
}

pub enum ErrorKind: u8 {
    Error = 0,
    EvalError = 1,
    RangeError = 2,
    ReferenceError = 3,
    SyntaxError = 4,
    TypeError = 5,
    URIError = 6,
}

pub fn errorKindName(kind: ErrorKind): []const u8 {
    if (kind == ErrorKind.Error) return "Error";
    if (kind == ErrorKind.EvalError) return "EvalError";
    if (kind == ErrorKind.RangeError) return "RangeError";
    if (kind == ErrorKind.ReferenceError) return "ReferenceError";
    if (kind == ErrorKind.SyntaxError) return "SyntaxError";
    if (kind == ErrorKind.TypeError) return "TypeError";
    return "URIError";
}

pub fn errorKindFromTag(tag: u8): ErrorKind? {
    if (tag == 0) return ErrorKind.Error;
    if (tag == 1) return ErrorKind.EvalError;
    if (tag == 2) return ErrorKind.RangeError;
    if (tag == 3) return ErrorKind.ReferenceError;
    if (tag == 4) return ErrorKind.SyntaxError;
    if (tag == 5) return ErrorKind.TypeError;
    if (tag == 6) return ErrorKind.URIError;
    return null;
}

pub enum TypedArrayTag: u8 {
    Int8Array = 1,
    Int16Array = 2,
    Int32Array = 3,
    Uint8Array = 4,
    Uint16Array = 5,
    Uint32Array = 6,
    Uint8ClampedArray = 7,
    Float32Array = 8,
    Float64Array = 9,
}

pub fn typedArrayName(tag: TypedArrayTag): []const u8 {
    if (tag == TypedArrayTag.Int8Array) return "Int8Array";
    if (tag == TypedArrayTag.Int16Array) return "Int16Array";
    if (tag == TypedArrayTag.Int32Array) return "Int32Array";
    if (tag == TypedArrayTag.Uint8Array) return "Uint8Array";
    if (tag == TypedArrayTag.Uint16Array) return "Uint16Array";
    if (tag == TypedArrayTag.Uint32Array) return "Uint32Array";
    if (tag == TypedArrayTag.Uint8ClampedArray) return "Uint8ClampedArray";
    if (tag == TypedArrayTag.Float32Array) return "Float32Array";
    return "Float64Array";
}

pub fn typedArrayBytesPerElement(tag: TypedArrayTag): usize {
    if (tag == TypedArrayTag.Int8Array || tag == TypedArrayTag.Uint8Array || tag == TypedArrayTag.Uint8ClampedArray) return 1;
    if (tag == TypedArrayTag.Int16Array || tag == TypedArrayTag.Uint16Array) return 2;
    if (tag == TypedArrayTag.Int32Array || tag == TypedArrayTag.Uint32Array || tag == TypedArrayTag.Float32Array) return 4;
    return 8;
}

pub fn typedArrayFromTag(tag: u8): TypedArrayTag? {
    if (tag == 1) return TypedArrayTag.Int8Array;
    if (tag == 2) return TypedArrayTag.Int16Array;
    if (tag == 3) return TypedArrayTag.Int32Array;
    if (tag == 4) return TypedArrayTag.Uint8Array;
    if (tag == 5) return TypedArrayTag.Uint16Array;
    if (tag == 6) return TypedArrayTag.Uint32Array;
    if (tag == 7) return TypedArrayTag.Uint8ClampedArray;
    if (tag == 8) return TypedArrayTag.Float32Array;
    if (tag == 9) return TypedArrayTag.Float64Array;
    return null;
}

pub enum BigIntTypedArrayTag: u8 {
    BigInt64Array = 1,
    BigUint64Array = 2,
}

pub fn bigIntTypedArrayName(tag: BigIntTypedArrayTag): []const u8 {
    if (tag == BigIntTypedArrayTag.BigInt64Array) return "BigInt64Array";
    return "BigUint64Array";
}

pub fn bigIntTypedArrayFromTag(tag: u8): BigIntTypedArrayTag? {
    if (tag == 1) return BigIntTypedArrayTag.BigInt64Array;
    if (tag == 2) return BigIntTypedArrayTag.BigUint64Array;
    return null;
}

pub enum TemporalKind: u8 {
    Instant = 0,
    Duration = 1,
    PlainDate = 2,
    PlainDateTime = 3,
    PlainMonthDay = 4,
    PlainTime = 5,
    PlainYearMonth = 6,
    ZonedDateTime = 7,
}

pub fn temporalKindName(kind: TemporalKind): []const u8 {
    if (kind == TemporalKind.Instant) return "Instant";
    if (kind == TemporalKind.Duration) return "Duration";
    if (kind == TemporalKind.PlainDate) return "PlainDate";
    if (kind == TemporalKind.PlainDateTime) return "PlainDateTime";
    if (kind == TemporalKind.PlainMonthDay) return "PlainMonthDay";
    if (kind == TemporalKind.PlainTime) return "PlainTime";
    if (kind == TemporalKind.PlainYearMonth) return "PlainYearMonth";
    return "ZonedDateTime";
}

pub fn temporalKindFromTag(tag: u8): TemporalKind? {
    if (tag == 0) return TemporalKind.Instant;
    if (tag == 1) return TemporalKind.Duration;
    if (tag == 2) return TemporalKind.PlainDate;
    if (tag == 3) return TemporalKind.PlainDateTime;
    if (tag == 4) return TemporalKind.PlainMonthDay;
    if (tag == 5) return TemporalKind.PlainTime;
    if (tag == 6) return TemporalKind.PlainYearMonth;
    if (tag == 7) return TemporalKind.ZonedDateTime;
    return null;
}

pub enum SpecialReference: u8 {
    MapSentinel = 0,
    PromiseConstructor = 1,
    PromiseSuccess = 2,
    PromiseFailure = 3,
    StreamConstructor = 4,
    StreamNext = 5,
    StreamThrow = 6,
    StreamReturn = 7,
    IteratorFactory = 8,
    AsyncIteratorFactory = 9,
    Sequence = 10,
}

pub fn getCrossReferenceHeader(allocator: std.mem.Allocator, scope_id: ([]const u8)?): ![]u8 {
    if (sid := scope_id) {
        const esc = try escapeJsString(allocator, sid);
        defer allocator.free(esc);
        return try std.fmt.allocPrint(allocator, "self.$R=self.$R||{{}};self.$R[\"{s}\"]=self.$R[\"{s}\"]||[];", .{ esc, esc });
    }
    return try allocator.dupe(u8, "self.$R=self.$R||[];");
}

// Mirrors src/core/utils/valid-properties.ts
pub fn isValidPropertyKey(key: []const u8): bool {
    if (std.mem.eql(u8, key, "constructor")) return false;
    if (std.mem.eql(u8, key, "__proto__")) return false;
    if (std.mem.eql(u8, key, "prototype")) return false;
    return true;
}

// Mirrors src/core/utils/is-valid-identifier.ts
pub fn isValidIdentifier(name: []const u8): bool {
    if (name.len == 0) return false;
    const first = name[0];
    if (!isAlpha(first) && first != '_' && first != '$') return false;
    let i: usize = 1;
    while (i < name.len) : (i += 1) {
        const c = name[i];
        if (!isAlnum(c) && c != '_' && c != '$') return false;
    }
    return true;
}

const IDENT_FIRST: []const u8 = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_$";
const IDENT_REST: []const u8 = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_$";

// Mirrors src/core/utils/get-identifier.ts
pub fn getIdentifier(allocator: std.mem.Allocator, index: usize): ![]u8 {
    let buf: std.ArrayList(u8) = .empty;
    errdefer buf.deinit(allocator);
    let n = index;
    const base_first = IDENT_FIRST.len;
    const base_rest = IDENT_REST.len;
    try buf.append(allocator, IDENT_FIRST[n % base_first]);
    n = n / base_first;
    while (n > 0) {
        n -= 1;
        try buf.append(allocator, IDENT_REST[n % base_rest]);
        n = n / base_rest;
    }
    return try buf.toOwnedSlice(allocator);
}

// Mirrors src/core/string.ts (XSS-safe JS string escaping)
pub fn escapeJsString(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
    let buf: std.ArrayList(u8) = .empty;
    errdefer buf.deinit(allocator);
    let i: usize = 0;
    while (i < str.len) : (i += 1) {
        const c = str[i];
        if (c == '"') {
            try buf.appendSlice(allocator, "\\\"");
        } else if (c == '\\') {
            try buf.appendSlice(allocator, "\\\\");
        } else if (c == '\n') {
            try buf.appendSlice(allocator, "\\n");
        } else if (c == '\r') {
            try buf.appendSlice(allocator, "\\r");
        } else if (c == '\t') {
            try buf.appendSlice(allocator, "\\t");
        } else if (c == 0x08) {
            try buf.appendSlice(allocator, "\\b");
        } else if (c == 0x0C) {
            try buf.appendSlice(allocator, "\\f");
        } else if (c == '<') {
            // Escape </script>, <!-- to prevent HTML script injection
            if (i + 1 < str.len && (str[i + 1] == '/' || str[i + 1] == '!')) {
                try buf.appendSlice(allocator, "\\x3C");
            } else {
                try buf.append(allocator, '<');
            }
        } else if (c == '-' && i + 2 < str.len && str[i + 1] == '-' && str[i + 2] == '>') {
            try buf.appendSlice(allocator, "--\\x3E");
            i += 2;
        } else if (c == 0xE2 && i + 2 < str.len && str[i + 1] == 0x80 && (str[i + 2] == 0xA8 || str[i + 2] == 0xA9)) {
            // U+2028 / U+2029 line/paragraph separators
            if (str[i + 2] == 0xA8) {
                try buf.appendSlice(allocator, "\\u2028");
            } else {
                try buf.appendSlice(allocator, "\\u2029");
            }
            i += 2;
        } else if (c < 0x20) {
            const esc = try std.fmt.allocPrint(allocator, "\\x{x:0>2}", .{c});
            defer allocator.free(esc);
            try buf.appendSlice(allocator, esc);
        } else {
            try buf.append(allocator, c);
        }
    }
    return try buf.toOwnedSlice(allocator);
}

pub fn formatJsNumber(allocator: std.mem.Allocator, n: f64): ![]u8 {
    if (std.math.isNan(n)) return try allocator.dupe(u8, "0/0");
    if (std.math.isPositiveInf(n)) return try allocator.dupe(u8, "1/0");
    if (std.math.isNegativeInf(n)) return try allocator.dupe(u8, "-1/0");
    if (n == 0.0) {
        const bits: u64 = @bitCast(n);
        if ((bits >> 63) != 0) return try allocator.dupe(u8, "-0");
        return try allocator.dupe(u8, "0");
    }
    const rounded = @trunc(n);
    if (rounded == n && n >= -9007199254740991.0 && n <= 9007199254740991.0) {
        const iv: i64 = @intFromFloat(n);
        return try std.fmt.allocPrint(allocator, "{d}", .{iv});
    }
    return try std.fmt.allocPrint(allocator, "{d}", .{n});
}
