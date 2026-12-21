// BSON wrapper types and unified BSONValue / BSONDocument model.
// Mirrors `int_32.ts`, `double.ts`, `timestamp.ts`, `code.ts`, `db_ref.ts`,
// `regexp.ts`, `symbol.ts`, `min_key.ts`, `max_key.ts`, and `bson_value.ts`.
const std = @import("std");
import { BSONError } from "./error.cp";
import { ObjectId } from "./objectid.cp";
import { Long } from "./long.cp";
import { Decimal128 } from "./decimal128.cp";
import { Binary } from "./binary.cp";

/// BSON 32-bit signed integer wrapper (`src/int_32.ts`).
pub struct Int32 {
    pub value: i32,

    pub static fn init(val: i32): Int32 {
        return Int32 { value: val };
    }

    pub static fn fromString(s: []const u8): !Int32 {
        const v = std.fmt.parseInt(i32, std.mem.trim(u8, s, " \t"), 10) catch return BSONError.InvalidLong;
        return Int32 { value: v };
    }

    pub fn valueOf(): i32 { return _.value; }
    pub fn equals(other: Int32): bool { return _.value == other.value; }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "{d}", .{ _.value });
    }
}

/// BSON 64-bit IEEE-754 floating-point wrapper (`src/double.ts`).
pub struct Double {
    pub value: f64,

    pub static fn init(val: f64): Double {
        return Double { value: val };
    }

    pub static fn fromString(s: []const u8): !Double {
        if (std.mem.eql(u8, s, "NaN")) return Double { value: std.math.nan(f64) };
        if (std.mem.eql(u8, s, "Infinity")) return Double { value: std.math.inf(f64) };
        if (std.mem.eql(u8, s, "-Infinity")) return Double { value: -std.math.inf(f64) };
        const v = std.fmt.parseFloat(f64, s) catch return BSONError.InvalidEJSON;
        return Double { value: v };
    }

    pub fn valueOf(): f64 { return _.value; }

    pub fn equals(other: Double): bool {
        if (std.math.isNan(_.value) and std.math.isNan(other.value)) return true;
        return _.value == other.value;
    }
}

/// BSON 64-bit internal MongoDB Timestamp (`src/timestamp.ts`).
/// Stored as unsigned 64-bit integer: low 32 bits = increment `i`, high 32 bits = timestamp `t` (seconds).
pub struct Timestamp {
    pub i: u32,
    pub t: u32,

    pub static fn init(t: u32, i: u32): Timestamp {
        return Timestamp { i: i, t: t };
    }

    pub static fn fromBits(low_i: u32, high_t: u32): Timestamp {
        return Timestamp { i: low_i, t: high_t };
    }

    pub static fn fromInt(val: u32): Timestamp {
        return Timestamp { i: val, t: 0 };
    }

    pub static fn fromU64(v: u64): Timestamp {
        return Timestamp {
            i: @truncate(v),
            t: @truncate(v >> 32),
        };
    }

    pub fn toU64(): u64 {
        return (@as(u64, _.t) << 32) | @as(u64, _.i);
    }

    pub fn toLong(): Long {
        return Long.fromUnsignedBigInt(_.toU64());
    }

    pub fn equals(other: Timestamp): bool {
        return _.t == other.t and _.i == other.i;
    }

    pub fn compare(other: Timestamp): i8 {
        if (_.t != other.t) return if (_.t < other.t) -1 else 1;
        if (_.i != other.i) return if (_.i < other.i) -1 else 1;
        return 0;
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "{d}", .{ _.toU64() });
    }
}

/// BSON Regular Expression (`src/regexp.ts`) with alphabetically sorted options.
pub struct BSONRegExp {
    pub pattern: []const u8,
    pub options: []const u8 = "",

    pub static fn init(alloc: std.mem.Allocator, pattern: []const u8, options: []const u8): !BSONRegExp {
        if (std.mem.indexOfScalar(u8, pattern, 0) != null) return BSONError.InvalidRegExp;
        if (std.mem.indexOfScalar(u8, options, 0) != null) return BSONError.InvalidRegExp;
        let sorted = try unsafe { alloc.dupe(u8, options) };
        std.mem.sort(u8, sorted, {}, std.sort.asc(u8));
        return BSONRegExp {
            pattern: try unsafe { alloc.dupe(u8, pattern) },
            options: sorted,
        };
    }

    pub fn equals(other: BSONRegExp): bool {
        return std.mem.eql(u8, _.pattern, other.pattern) and std.mem.eql(u8, _.options, other.options);
    }
}

/// BSON Symbol wrapper (`src/symbol.ts`).
pub struct BSONSymbol {
    pub value: []const u8,

    pub static fn init(val: []const u8): BSONSymbol {
        return BSONSymbol { value: val };
    }

    pub fn equals(other: BSONSymbol): bool {
        return std.mem.eql(u8, _.value, other.value);
    }
}

/// BSON JavaScript Code (with optional scope document) (`src/code.ts`).
pub struct Code {
    pub code: []const u8,
    pub scope: (*const BSONDocument)? = null,

    pub static fn init(code: []const u8, scope: (*const BSONDocument)?): Code {
        return Code { code: code, scope: scope };
    }
}

/// BSON DBRef representation (`src/db_ref.ts`).
pub struct DBRef {
    pub collection: []const u8,
    pub oid: ObjectId,
    pub db: ([]const u8)? = null,

    pub static fn init(collection: []const u8, oid: ObjectId, db: ([]const u8)?): DBRef {
        return DBRef { collection: collection, oid: oid, db: db };
    }

    pub fn equals(other: DBRef): bool {
        if (!std.mem.eql(u8, _.collection, other.collection)) return false;
        if (!_.oid.equals(other.oid)) return false;
        if (_.db == null and other.db == null) return true;
        if (_.db == null or other.db == null) return false;
        return std.mem.eql(u8, _.db.?, other.db.?);
    }
}

/// Deprecated BSON DBPointer (type 0x0C): namespace string + 12-byte ObjectId.
pub struct DBPointer {
    pub namespace: []const u8,
    pub oid: ObjectId,

    pub fn equals(other: DBPointer): bool {
        return std.mem.eql(u8, _.namespace, other.namespace) and _.oid.equals(other.oid);
    }
}

/// BSON MinKey sentinel (`src/min_key.ts`).
pub struct MinKey {}

/// BSON MaxKey sentinel (`src/max_key.ts`).
pub struct MaxKey {}

/// Single key-value field in a BSON document.
pub struct BSONElement {
    pub key: []const u8,
    pub val: BSONValue,
}

/// Ordered BSON document containing `BSONElement` key-value pairs.
pub struct BSONDocument {
    pub elements: []const BSONElement = &.{},

    pub static fn empty(): BSONDocument {
        return BSONDocument { elements: &.{} };
    }

    pub fn len(): usize {
        return _.elements.len;
    }

    pub fn isEmpty(): bool {
        return _.elements.len == 0;
    }

    pub fn get(key: []const u8): BSONValue? {
        for (el of _.elements) {
            if (std.mem.eql(u8, el.key, key)) return el.val;
        }
        return null;
    }

    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    pub fn equals(other: BSONDocument): bool {
        if (_.elements.len != other.elements.len) return false;
        for (i of 0.._.elements.len) {
            if (!std.mem.eql(u8, _.elements[i].key, other.elements[i].key)) return false;
            if (!_.elements[i].val.equals(other.elements[i].val)) return false;
        }
        return true;
    }
}

/// Mutable builder for constructing `BSONDocument` instances cleanly.
pub struct DocumentBuilder {
    alloc: std.mem.Allocator,
    items: std.ArrayListUnmanaged(BSONElement) = .empty,

    pub static fn init(alloc: std.mem.Allocator): DocumentBuilder {
        return DocumentBuilder { alloc: alloc };
    }

    pub fn deinit(*_) {
        _.items.deinit(_.alloc);
    }

    pub fn put(*_, key: []const u8, val: BSONValue): !*DocumentBuilder {
        try _.items.append(_.alloc, BSONElement { key: key, val: val });
        return _;
    }

    pub fn build(): BSONDocument {
        return BSONDocument { elements: _.items.items };
    }
}

/// Unified tagged union covering all 21 BSON 1.1 specification types.
pub const BSONValue = union(enum) {
    double: Double,
    string: []const u8,
    document: BSONDocument,
    array: []const BSONValue,
    binary: Binary,
    undefined_val,
    object_id: ObjectId,
    boolean: bool,
    datetime: i64,
    null_val,
    regexp: BSONRegExp,
    db_pointer: DBPointer,
    code: Code,
    symbol: BSONSymbol,
    int32: Int32,
    timestamp: Timestamp,
    long: Long,
    decimal128: Decimal128,
    min_key: MinKey,
    max_key: MaxKey,

    pub fn equals(other: BSONValue): bool {
        if (std.meta.activeTag(_) != std.meta.activeTag(other)) return false;
        return switch (_) {
            .double => |a| a.equals(other.double),
            .string => |a| std.mem.eql(u8, a, other.string),
            .document => |a| a.equals(other.document),
            .array => |a| blk: {
                const b = other.array;
                if (a.len != b.len) break :blk false;
                for (i of 0..a.len) {
                    if (!a[i].equals(b[i])) break :blk false;
                }
                break :blk true;
            },
            .binary => |a| a.equals(other.binary),
            .undefined_val, .null_val, .min_key, .max_key => true,
            .object_id => |a| a.equals(other.object_id),
            .boolean => |a| a == other.boolean,
            .datetime => |a| a == other.datetime,
            .regexp => |a| a.equals(other.regexp),
            .db_pointer => |a| a.equals(other.db_pointer),
            .code => |a| blk: {
                const b = other.code;
                if (!std.mem.eql(u8, a.code, b.code)) break :blk false;
                if (a.scope == null and b.scope == null) break :blk true;
                if (a.scope == null or b.scope == null) break :blk false;
                break :blk a.scope.?.equals(b.scope.?.*);
            },
            .symbol => |a| a.equals(other.symbol),
            .int32 => |a| a.equals(other.int32),
            .timestamp => |a| a.equals(other.timestamp),
            .long => |a| a.equals(other.long),
            .decimal128 => |a| a.equals(other.decimal128),
        };
    }
};
