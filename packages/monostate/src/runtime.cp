// Runtime MonostateValue & UntaggedSchema dispatcher for heterogeneous JSON enum tags.
// Enables dynamic validation of untagged JSON variants with arbitrary tag keys & types.

const std = @import("std");
import { JSON, JsonValue } from "cap:json";
import {
    MonostateErr,
    formatUnsignedRadix,
    formatSignedDec,
    formatSignedRadix,
    formatUnsignedExp,
    formatSignedExp,
    formatDebugChar,
    encodeCharUtf8,
    writeJsonQuotedStr,
} from "./format.cp";
import {
    Ordering,
    hashBool,
    hashU128,
    hashI128,
    hashStr,
    cmpBool,
    cmpU128,
    cmpI128,
    cmpStr,
} from "./hash_cmp.cp";
import {
    ValidationReport,
    BoolVisitor,
    CharVisitor,
    UnsignedVisitor,
    SignedVisitor,
    StrVisitor,
} from "./visitor.cp";

/// Dynamic representation of any monostate singleton constant value.
pub const MonostateValue = union(enum) {
    bool_val: bool,
    char_val: u21,
    u8_val: u8,
    u16_val: u16,
    u32_val: u32,
    u64_val: u64,
    u128_val: u128,
    i8_val: i8,
    i16_val: i16,
    i32_val: i32,
    i64_val: i64,
    i128_val: i128,
    str_val: []const u8,

    pub static fn fromBool(v: bool): MonostateValue {
        return .{ .bool_val = v };
    }

    pub static fn fromChar(v: u21): MonostateValue {
        return .{ .char_val = v };
    }

    pub static fn fromU8(v: u8): MonostateValue {
        return .{ .u8_val = v };
    }

    pub static fn fromU16(v: u16): MonostateValue {
        return .{ .u16_val = v };
    }

    pub static fn fromU32(v: u32): MonostateValue {
        return .{ .u32_val = v };
    }

    pub static fn fromU64(v: u64): MonostateValue {
        return .{ .u64_val = v };
    }

    pub static fn fromU128(v: u128): MonostateValue {
        return .{ .u128_val = v };
    }

    pub static fn fromI8(v: i8): MonostateValue {
        return .{ .i8_val = v };
    }

    pub static fn fromI16(v: i16): MonostateValue {
        return .{ .i16_val = v };
    }

    pub static fn fromI32(v: i32): MonostateValue {
        return .{ .i32_val = v };
    }

    pub static fn fromI64(v: i64): MonostateValue {
        return .{ .i64_val = v };
    }

    pub static fn fromI128(v: i128): MonostateValue {
        return .{ .i128_val = v };
    }

    pub static fn fromStr(v: []const u8): MonostateValue {
        return .{ .str_val = v };
    }

    pub fn typeName(): []const u8 {
        switch (_.*) {
            .bool_val => return "bool",
            .char_val => return "char",
            .u8_val => return "u8",
            .u16_val => return "u16",
            .u32_val => return "u32",
            .u64_val => return "u64",
            .u128_val => return "u128",
            .i8_val => return "i8",
            .i16_val => return "i16",
            .i32_val => return "i32",
            .i64_val => return "i64",
            .i128_val => return "i128",
            .str_val => return "str",
        }
    }

    pub fn hash(): u64 {
        switch (_.*) {
            .bool_val => |v| return hashBool(v),
            .char_val => |v| return hashU128(v),
            .u8_val => |v| return hashU128(v),
            .u16_val => |v| return hashU128(v),
            .u32_val => |v| return hashU128(v),
            .u64_val => |v| return hashU128(v),
            .u128_val => |v| return hashU128(v),
            .i8_val => |v| return hashI128(v),
            .i16_val => |v| return hashI128(v),
            .i32_val => |v| return hashI128(v),
            .i64_val => |v| return hashI128(v),
            .i128_val => |v| return hashI128(v),
            .str_val => |v| return hashStr(v),
        }
    }

    pub fn eql(other: MonostateValue): bool {
        switch (_.*) {
            .bool_val => |a| return switch (other) { .bool_val => |b| a == b, else => false },
            .char_val => |a| return switch (other) { .char_val => |b| a == b, else => false },
            .u8_val => |a| return switch (other) { .u8_val => |b| a == b, else => false },
            .u16_val => |a| return switch (other) { .u16_val => |b| a == b, else => false },
            .u32_val => |a| return switch (other) { .u32_val => |b| a == b, else => false },
            .u64_val => |a| return switch (other) { .u64_val => |b| a == b, else => false },
            .u128_val => |a| return switch (other) { .u128_val => |b| a == b, else => false },
            .i8_val => |a| return switch (other) { .i8_val => |b| a == b, else => false },
            .i16_val => |a| return switch (other) { .i16_val => |b| a == b, else => false },
            .i32_val => |a| return switch (other) { .i32_val => |b| a == b, else => false },
            .i64_val => |a| return switch (other) { .i64_val => |b| a == b, else => false },
            .i128_val => |a| return switch (other) { .i128_val => |b| a == b, else => false },
            .str_val => |a| return switch (other) { .str_val => |b| std.mem.eql(u8, a, b), else => false },
        }
    }

    pub fn display(allocator: std.mem.Allocator): ([]u8)! {
        switch (_.*) {
            .bool_val => |v| return unsafe { allocator.dupe(u8, if (v) "true" else "false") },
            .char_val => |v| return encodeCharUtf8(allocator, v),
            .u8_val => |v| return formatUnsignedRadix(allocator, v, 10, false, ""),
            .u16_val => |v| return formatUnsignedRadix(allocator, v, 10, false, ""),
            .u32_val => |v| return formatUnsignedRadix(allocator, v, 10, false, ""),
            .u64_val => |v| return formatUnsignedRadix(allocator, v, 10, false, ""),
            .u128_val => |v| return formatUnsignedRadix(allocator, v, 10, false, ""),
            .i8_val => |v| return formatSignedDec(allocator, v),
            .i16_val => |v| return formatSignedDec(allocator, v),
            .i32_val => |v| return formatSignedDec(allocator, v),
            .i64_val => |v| return formatSignedDec(allocator, v),
            .i128_val => |v| return formatSignedDec(allocator, v),
            .str_val => |v| return unsafe { allocator.dupe(u8, v) },
        }
    }

    pub fn debug(allocator: std.mem.Allocator): ([]u8)! {
        switch (_.*) {
            .char_val => |v| return formatDebugChar(allocator, v),
            .str_val => |v| {
                let out: std.ArrayList(u8) = .empty;
                errdefer out.deinit(allocator);
                try writeJsonQuotedStr(allocator, &out, v);
                return out.toOwnedSlice(allocator);
            },
            else => return _.display(allocator),
        }
    }

    pub fn formatHex(allocator: std.mem.Allocator, uppercase: bool, alternate: bool): ([]u8)! {
        const prefix = if (alternate) "0x" else "";
        switch (_.*) {
            .u8_val => |v| return formatUnsignedRadix(allocator, v, 16, uppercase, prefix),
            .u16_val => |v| return formatUnsignedRadix(allocator, v, 16, uppercase, prefix),
            .u32_val => |v| return formatUnsignedRadix(allocator, v, 16, uppercase, prefix),
            .u64_val => |v| return formatUnsignedRadix(allocator, v, 16, uppercase, prefix),
            .u128_val => |v| return formatUnsignedRadix(allocator, v, 16, uppercase, prefix),
            .i8_val => |v| return formatSignedRadix(allocator, v, 8, 16, uppercase, prefix),
            .i16_val => |v| return formatSignedRadix(allocator, v, 16, 16, uppercase, prefix),
            .i32_val => |v| return formatSignedRadix(allocator, v, 32, 16, uppercase, prefix),
            .i64_val => |v| return formatSignedRadix(allocator, v, 64, 16, uppercase, prefix),
            .i128_val => |v| return formatSignedRadix(allocator, v, 128, 16, uppercase, prefix),
            else => return MonostateErr.InvalidType,
        }
    }

    pub fn formatExp(allocator: std.mem.Allocator, uppercase: bool): ([]u8)! {
        switch (_.*) {
            .u8_val => |v| return formatUnsignedExp(allocator, v, uppercase),
            .u16_val => |v| return formatUnsignedExp(allocator, v, uppercase),
            .u32_val => |v| return formatUnsignedExp(allocator, v, uppercase),
            .u64_val => |v| return formatUnsignedExp(allocator, v, uppercase),
            .u128_val => |v| return formatUnsignedExp(allocator, v, uppercase),
            .i8_val => |v| return formatSignedExp(allocator, v, uppercase),
            .i16_val => |v| return formatSignedExp(allocator, v, uppercase),
            .i32_val => |v| return formatSignedExp(allocator, v, uppercase),
            .i64_val => |v| return formatSignedExp(allocator, v, uppercase),
            .i128_val => |v| return formatSignedExp(allocator, v, uppercase),
            else => return MonostateErr.InvalidType,
        }
    }

    pub fn serializeJson(allocator: std.mem.Allocator): ([]u8)! {
        switch (_.*) {
            .char_val => |v| {
                const utf8 = try encodeCharUtf8(allocator, v);
                defer { unsafe { allocator.free(utf8); } }
                let out: std.ArrayList(u8) = .empty;
                errdefer out.deinit(allocator);
                try writeJsonQuotedStr(allocator, &out, utf8);
                return out.toOwnedSlice(allocator);
            },
            .str_val => |v| {
                let out: std.ArrayList(u8) = .empty;
                errdefer out.deinit(allocator);
                try writeJsonQuotedStr(allocator, &out, v);
                return out.toOwnedSlice(allocator);
            },
            else => return _.display(allocator),
        }
    }

    pub fn validateJsonValueReport(allocator: std.mem.Allocator, jv: JsonValue): ValidationReport! {
        switch (_.*) {
            .bool_val => |v| return BoolVisitor.init(v).visitJsonReport(allocator, jv),
            .char_val => |v| return CharVisitor.init(v).visitJsonReport(allocator, jv),
            .u8_val => |v| return UnsignedVisitor.init(v, "u8").visitJsonReport(allocator, jv),
            .u16_val => |v| return UnsignedVisitor.init(v, "u16").visitJsonReport(allocator, jv),
            .u32_val => |v| return UnsignedVisitor.init(v, "u32").visitJsonReport(allocator, jv),
            .u64_val => |v| return UnsignedVisitor.init(v, "u64").visitJsonReport(allocator, jv),
            .u128_val => |v| return UnsignedVisitor.init(v, "u128").visitJsonReport(allocator, jv),
            .i8_val => |v| return SignedVisitor.init(v, "i8").visitJsonReport(allocator, jv),
            .i16_val => |v| return SignedVisitor.init(v, "i16").visitJsonReport(allocator, jv),
            .i32_val => |v| return SignedVisitor.init(v, "i32").visitJsonReport(allocator, jv),
            .i64_val => |v| return SignedVisitor.init(v, "i64").visitJsonReport(allocator, jv),
            .i128_val => |v| return SignedVisitor.init(v, "i128").visitJsonReport(allocator, jv),
            .str_val => |v| return StrVisitor.init(v).visitJsonReport(allocator, jv),
        }
    }

    pub fn matchesJsonValue(allocator: std.mem.Allocator, jv: JsonValue): bool! {
        let rep = try _.validateJsonValueReport(allocator, jv);
        defer rep.deinit(allocator);
        return rep.isOk();
    }
};

/// A single key=value monostate constraint inside a JSON object variant.
pub struct FieldConstraint {
    key: []const u8;
    expected: MonostateValue;

    pub static fn init(key: []const u8, expected: MonostateValue): FieldConstraint {
        return .{ .key = key, .expected = expected };
    }
}

/// Named variant rule for discriminating untagged JSON objects using one or more monostate tags.
pub struct VariantRule {
    name: []const u8;
    constraints: []const FieldConstraint;

    pub static fn init(name: []const u8, constraints: []const FieldConstraint): VariantRule {
        return .{ .name = name, .constraints = constraints };
    }

    pub fn matchesObject(allocator: std.mem.Allocator, obj: JsonValue): bool! {
        if (obj.tag != .Object) return false;
        for (c of _.constraints) {
            let found = false;
            for (field of obj.obj_val) {
                if (std.mem.eql(u8, field.key, c.key)) {
                    if (!(try c.expected.matchesJsonValue(allocator, field.value))) {
                        return false;
                    }
                    found = true;
                    break;
                }
            }
            if (!found) return false;
        }
        return true;
    }
}

/// Matches a parsed JSON object against an ordered list of untagged `VariantRule` definitions,
/// returning the first matching variant's name or `null` if none match.
pub fn discriminateObject(
    allocator: std.mem.Allocator,
    obj: JsonValue,
    rules: []const VariantRule,
): (([]const u8)?)! {
    for (rule of rules) {
        if (try rule.matchesObject(allocator, obj)) {
            return rule.name;
        }
    }
    return null;
}

/// Parses a JSON object string and discriminates which untagged `VariantRule` matches.
pub fn discriminateJson(
    allocator: std.mem.Allocator,
    json_src: []const u8,
    rules: []const VariantRule,
): (([]const u8)?)! {
    let parsed = try JSON.parse(allocator, json_src);
    defer parsed.deinit(allocator);
    return discriminateObject(allocator, parsed, rules);
}
