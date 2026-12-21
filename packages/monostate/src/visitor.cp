// Serde-compatible Unexpected value diagnostics and typed MonostateVisitor.
// Mirrors crates.io/monostate@1.0.3 src/deserialize.rs visitor & error reporting.

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    MonostateErr,
    formatUnsignedRadix,
    formatSignedDec,
    formatDebugChar,
    decodeSingleCharUtf8,
    writeJsonQuotedStr,
} from "./format.cp";

/// Describes an unexpected deserialized value (mirrors `serde::de::Unexpected`).
pub const Unexpected = union(enum) {
    bool_val: bool,
    unsigned_val: u64,
    unsigned128_val: u128,
    signed_val: i64,
    signed128_val: i128,
    float_val: f64,
    char_val: u21,
    str_val: []const u8,
    bytes_val: []const u8,
    null_val: void,
    seq_val: void,
    map_val: void,
    other_val: []const u8,

    pub static fn fromJsonValue(jv: JsonValue): Unexpected {
        switch (jv.tag) {
            .Null => return .null_val,
            .Bool => return .{ .bool_val = jv.bool_val },
            .Number => {
                if (@floor(jv.num_val) == jv.num_val and jv.num_val >= -9007199254740992.0 and jv.num_val <= 9007199254740992.0) {
                    return .{ .signed_val = @intFromFloat(jv.num_val) };
                }
                return .{ .float_val = jv.num_val };
            },
            .String => return .{ .str_val = jv.str_val },
            .Array => return .seq_val,
            .Object => return .map_val,
        }
    }

    pub fn describe(allocator: std.mem.Allocator): ([]u8)! {
        switch (_.*) {
            .bool_val => |b| return unsafe { allocator.dupe(u8, if (b) "boolean `true`" else "boolean `false`") },
            .unsigned_val => |u| return std.fmt.allocPrint(allocator, "integer `{d}`", .{u}),
            .unsigned128_val => |u| {
                const s = try formatUnsignedRadix(allocator, u, 10, false, "");
                defer { unsafe { allocator.free(s); } }
                return std.fmt.allocPrint(allocator, "integer `{s}`", .{s});
            },
            .signed_val => |i| return std.fmt.allocPrint(allocator, "integer `{d}`", .{i}),
            .signed128_val => |i| {
                const s = try formatSignedDec(allocator, i);
                defer { unsafe { allocator.free(s); } }
                return std.fmt.allocPrint(allocator, "integer `{s}`", .{s});
            },
            .float_val => |f| return std.fmt.allocPrint(allocator, "floating point `{d}`", .{f}),
            .char_val => |c| {
                const dbg = try formatDebugChar(allocator, c);
                defer { unsafe { allocator.free(dbg); } }
                return std.fmt.allocPrint(allocator, "character {s}", .{dbg});
            },
            .str_val => |s| {
                let q: std.ArrayList(u8) = .empty;
                errdefer q.deinit(allocator);
                try writeJsonQuotedStr(allocator, &q, s);
                const quoted = try q.toOwnedSlice(allocator);
                defer { unsafe { allocator.free(quoted); } }
                return std.fmt.allocPrint(allocator, "string {s}", .{quoted});
            },
            .bytes_val => return unsafe { allocator.dupe(u8, "byte array") },
            .null_val => return unsafe { allocator.dupe(u8, "null") },
            .seq_val => return unsafe { allocator.dupe(u8, "sequence") },
            .map_val => return unsafe { allocator.dupe(u8, "map") },
            .other_val => |o| return unsafe { allocator.dupe(u8, o) },
        }
    }
};

/// Detailed validation failure message ("invalid value: <found>, expected <expected>").
pub struct ValidationReport {
    ok: bool;
    err_kind: MonostateErr?;
    detail: ([]u8)? = null;

    pub static fn success(): ValidationReport {
        return .{ .ok = true, .err_kind = null, .detail = null };
    }

    pub static fn failure(
        allocator: std.mem.Allocator,
        kind: MonostateErr,
        found: Unexpected,
        expected_desc: []const u8,
    ): ValidationReport! {
        const found_desc = try found.describe(allocator);
        defer { unsafe { allocator.free(found_desc); } }
        const msg = try std.fmt.allocPrint(
            allocator,
            "invalid value: {s}, expected {s}",
            .{ found_desc, expected_desc },
        );
        return .{ .ok = false, .err_kind = kind, .detail = msg };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn message(): []const u8 {
        return _.detail orelse "";
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (d := _.detail) {
            unsafe { allocator.free(d); }
            _.detail = null;
        }
    }
}

/// Visitor for `MustBeBool` validating boolean inputs with Serde-style diagnostics.
pub struct BoolVisitor {
    expected: bool;

    pub static fn init(expected: bool): BoolVisitor {
        return .{ .expected = expected };
    }

    pub fn expecting(): []const u8 {
        return if (_.expected) "boolean `true`" else "boolean `false`";
    }

    pub fn visitBool(v: bool): void! {
        if (v == _.expected) return;
        return MonostateErr.InvalidValue;
    }

    pub fn visitJsonReport(allocator: std.mem.Allocator, jv: JsonValue): ValidationReport! {
        if (jv.tag == .Bool and jv.bool_val == _.expected) {
            return ValidationReport.success();
        }
        const kind = if (jv.tag == .Bool) MonostateErr.InvalidValue else MonostateErr.InvalidType;
        return ValidationReport.failure(allocator, kind, Unexpected.fromJsonValue(jv), _.expecting());
    }
}

/// Visitor for `MustBeChar` validating single-codepoint Unicode scalar values.
pub struct CharVisitor {
    expected: u21;

    pub static fn init(expected: u21): CharVisitor {
        return .{ .expected = expected };
    }

    pub fn visitChar(v: u21): void! {
        if (v == _.expected) return;
        return MonostateErr.InvalidValue;
    }

    pub fn visitStr(s: []const u8): void! {
        const cp = try decodeSingleCharUtf8(s);
        return _.visitChar(cp);
    }

    pub fn visitJsonReport(allocator: std.mem.Allocator, jv: JsonValue): ValidationReport! {
        const dbg = try formatDebugChar(allocator, _.expected);
        defer { unsafe { allocator.free(dbg); } }
        const exp = try std.fmt.allocPrint(allocator, "char {s}", .{dbg});
        defer { unsafe { allocator.free(exp); } }

        if (jv.tag == .String) {
            const cp = decodeSingleCharUtf8(jv.str_val) catch {
                return ValidationReport.failure(allocator, MonostateErr.InvalidCharLength, Unexpected.fromJsonValue(jv), exp);
            };
            if (cp == _.expected) return ValidationReport.success();
            return ValidationReport.failure(allocator, MonostateErr.InvalidValue, .{ .char_val = cp }, exp);
        }
        return ValidationReport.failure(allocator, MonostateErr.InvalidType, Unexpected.fromJsonValue(jv), exp);
    }
}

/// Visitor for unsigned integer monostates (`MustBeU8`..`MustBeU128`, `MustBePosInt`).
/// Accepts any signed or unsigned integer representation whose mathematical value equals `expected`.
pub struct UnsignedVisitor {
    expected: u128;
    type_name: []const u8;

    pub static fn init(expected: u128, type_name: []const u8): UnsignedVisitor {
        return .{ .expected = expected, .type_name = type_name };
    }

    pub fn visitI64(v: i64): void! {
        if (v >= 0 and @as(u128, @intCast(v)) == _.expected) return;
        return MonostateErr.InvalidValue;
    }

    pub fn visitI128(v: i128): void! {
        if (v >= 0 and @as(u128, @intCast(v)) == _.expected) return;
        return MonostateErr.InvalidValue;
    }

    pub fn visitU64(v: u64): void! {
        if (@as(u128, v) == _.expected) return;
        return MonostateErr.InvalidValue;
    }

    pub fn visitU128(v: u128): void! {
        if (v == _.expected) return;
        return MonostateErr.InvalidValue;
    }

    pub fn visitJsonReport(allocator: std.mem.Allocator, jv: JsonValue): ValidationReport! {
        const num_str = try formatUnsignedRadix(allocator, _.expected, 10, false, "");
        defer { unsafe { allocator.free(num_str); } }
        const exp = try std.fmt.allocPrint(allocator, "{s} `{s}`", .{ _.type_name, num_str });
        defer { unsafe { allocator.free(exp); } }

        if (jv.tag == .Number and @floor(jv.num_val) == jv.num_val) {
            const iv: i64 = @intFromFloat(jv.num_val);
            if (iv >= 0 and @as(u128, @intCast(iv)) == _.expected) {
                return ValidationReport.success();
            }
            return ValidationReport.failure(allocator, MonostateErr.InvalidValue, .{ .signed_val = iv }, exp);
        }
        return ValidationReport.failure(allocator, MonostateErr.InvalidType, Unexpected.fromJsonValue(jv), exp);
    }
}

/// Visitor for signed integer monostates (`MustBeI8`..`MustBeI128`, `MustBeNegInt`, `MustBeInt`).
pub struct SignedVisitor {
    expected: i128;
    type_name: []const u8;

    pub static fn init(expected: i128, type_name: []const u8): SignedVisitor {
        return .{ .expected = expected, .type_name = type_name };
    }

    pub fn visitI64(v: i64): void! {
        if (@as(i128, v) == _.expected) return;
        return MonostateErr.InvalidValue;
    }

    pub fn visitI128(v: i128): void! {
        if (v == _.expected) return;
        return MonostateErr.InvalidValue;
    }

    pub fn visitU64(v: u64): void! {
        if (_.expected >= 0 and @as(u128, @intCast(_.expected)) == @as(u128, v)) return;
        return MonostateErr.InvalidValue;
    }

    pub fn visitU128(v: u128): void! {
        if (_.expected >= 0 and @as(u128, @intCast(_.expected)) == v) return;
        return MonostateErr.InvalidValue;
    }

    pub fn visitJsonReport(allocator: std.mem.Allocator, jv: JsonValue): ValidationReport! {
        const num_str = try formatSignedDec(allocator, _.expected);
        defer { unsafe { allocator.free(num_str); } }
        const exp = try std.fmt.allocPrint(allocator, "{s} `{s}`", .{ _.type_name, num_str });
        defer { unsafe { allocator.free(exp); } }

        if (jv.tag == .Number and @floor(jv.num_val) == jv.num_val) {
            const iv: i64 = @intFromFloat(jv.num_val);
            if (@as(i128, iv) == _.expected) {
                return ValidationReport.success();
            }
            return ValidationReport.failure(allocator, MonostateErr.InvalidValue, .{ .signed_val = iv }, exp);
        }
        return ValidationReport.failure(allocator, MonostateErr.InvalidType, Unexpected.fromJsonValue(jv), exp);
    }
}

/// Visitor for `MustBeStr` validating exact string or UTF-8 byte sequence matches.
pub struct StrVisitor {
    expected: []const u8;

    pub static fn init(expected: []const u8): StrVisitor {
        return .{ .expected = expected };
    }

    pub fn visitStr(s: []const u8): void! {
        if (std.mem.eql(u8, s, _.expected)) return;
        return MonostateErr.InvalidValue;
    }

    pub fn visitBytes(b: []const u8): void! {
        if (!std.unicode.utf8ValidateSlice(b)) return MonostateErr.InvalidUtf8;
        return _.visitStr(b);
    }

    pub fn visitJsonReport(allocator: std.mem.Allocator, jv: JsonValue): ValidationReport! {
        let q: std.ArrayList(u8) = .empty;
        errdefer q.deinit(allocator);
        try writeJsonQuotedStr(allocator, &q, _.expected);
        const quoted = try q.toOwnedSlice(allocator);
        defer { unsafe { allocator.free(quoted); } }
        const exp = try std.fmt.allocPrint(allocator, "string {s}", .{quoted});
        defer { unsafe { allocator.free(exp); } }

        if (jv.tag == .String) {
            if (std.mem.eql(u8, jv.str_val, _.expected)) {
                return ValidationReport.success();
            }
            return ValidationReport.failure(allocator, MonostateErr.InvalidValue, .{ .str_val = jv.str_val }, exp);
        }
        return ValidationReport.failure(allocator, MonostateErr.InvalidType, Unexpected.fromJsonValue(jv), exp);
    }
}
