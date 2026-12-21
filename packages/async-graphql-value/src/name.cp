// GraphQL Name and Number primitives.
// Mirrors crates.io/async-graphql-value Name and serde_json::Number integration.
const std = @import("std");

/// A GraphQL Name identifier (https://spec.graphql.org/June2018/#Name).
pub struct Name {
    raw: []const u8,
    owned: bool,

    pub static fn init(alloc: std.mem.Allocator, s: []const u8): !Name {
        const dup = try unsafe { alloc.dupe(u8, s) };
        return Name { raw: dup, owned: true };
    }

    pub static fn borrowed(s: []const u8): Name {
        return Name { raw: s, owned: false };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.raw.len > 0) {
            unsafe { alloc.free(_.raw); }
        }
        _.raw = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): !Name {
        return try Name.init(alloc, _.raw);
    }

    pub fn asStr(): []const u8 {
        return _.raw;
    }

    pub fn eql(other: Name): bool {
        return std.mem.eql(u8, _.raw, other.raw);
    }

    pub fn eqlStr(s: []const u8): bool {
        return std.mem.eql(u8, _.raw, s);
    }

    pub fn order(other: Name): std.math.Order {
        return std.mem.order(u8, _.raw, other.raw);
    }

    /// Validate against GraphQL Name grammar: `/^[_A-Za-z][_0-9A-Za-z]*$/`.
    pub static fn isValid(s: []const u8): bool {
        if (s.len == 0) return false;
        const c0 = s[0];
        if (!(c0 == '_' || std.ascii.isAlphabetic(c0))) return false;
        let i: usize = 1;
        while (i < s.len) {
            const c = s[i];
            if (!(c == '_' || std.ascii.isAlphabetic(c) || std.ascii.isDigit(c))) return false;
            i += 1;
        }
        return true;
    }
}

/// Tag distinguishing signed integer, unsigned integer, and finite floating-point numbers.
pub enum NumberKind: u8 {
    PosInt,
    NegInt,
    Float,
}

/// Exact JSON/GraphQL Number (matching serde_json::Number semantics).
pub struct Number {
    kind: NumberKind,
    pos_val: u64,
    neg_val: i64,
    float_val: f64,

    pub static fn fromI64(v: i64): Number {
        if (v >= 0) {
            return Number { kind: NumberKind.PosInt, pos_val: @intCast(v), neg_val: 0, float_val: 0.0 };
        }
        return Number { kind: NumberKind.NegInt, pos_val: 0, neg_val: v, float_val: 0.0 };
    }

    pub static fn fromU64(v: u64): Number {
        return Number { kind: NumberKind.PosInt, pos_val: v, neg_val: 0, float_val: 0.0 };
    }

    pub static fn fromF64(v: f64): Number? {
        if (std.math.isNan(v) || std.math.isInf(v)) return null;
        return Number { kind: NumberKind.Float, pos_val: 0, neg_val: 0, float_val: v };
    }

    pub fn isI64(): bool {
        return switch (_.kind) {
            NumberKind.PosInt => _.pos_val <= @as(u64, std.math.maxInt(i64)),
            NumberKind.NegInt => true,
            NumberKind.Float => false,
        };
    }

    pub fn isU64(): bool {
        return _.kind == NumberKind.PosInt;
    }

    pub fn isF64(): bool {
        return _.kind == NumberKind.Float;
    }

    pub fn asI64(): i64? {
        return switch (_.kind) {
            NumberKind.PosInt => if (_.pos_val <= @as(u64, std.math.maxInt(i64))) @as(i64, @intCast(_.pos_val)) else null,
            NumberKind.NegInt => _.neg_val,
            NumberKind.Float => null,
        };
    }

    pub fn asU64(): u64? {
        return switch (_.kind) {
            NumberKind.PosInt => _.pos_val,
            NumberKind.NegInt, NumberKind.Float => null,
        };
    }

    pub fn asF64(): f64 {
        return switch (_.kind) {
            NumberKind.PosInt => @floatFromInt(_.pos_val),
            NumberKind.NegInt => @floatFromInt(_.neg_val),
            NumberKind.Float => _.float_val,
        };
    }

    pub fn eql(other: Number): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            NumberKind.PosInt => _.pos_val == other.pos_val,
            NumberKind.NegInt => _.neg_val == other.neg_val,
            NumberKind.Float => _.float_val == other.float_val,
        };
    }

    pub fn formatTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        const s = switch (_.kind) {
            NumberKind.PosInt => try std.fmt.allocPrint(alloc, "{d}", .{_.pos_val}),
            NumberKind.NegInt => try std.fmt.allocPrint(alloc, "{d}", .{_.neg_val}),
            NumberKind.Float => try std.fmt.allocPrint(alloc, "{d}", .{_.float_val}),
        };
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.formatTo(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }

    pub static fn parse(s: []const u8): !Number {
        if (s.len == 0) return error.InvalidNumber;
        let is_float = false;
        for (c of s) {
            if (c == '.' || c == 'e' || c == 'E') {
                is_float = true;
                break;
            }
        }
        if (is_float) {
            const f = std.fmt.parseFloat(f64, s) catch return error.InvalidNumber;
            return Number.fromF64(f) orelse error.InvalidNumber;
        }
        if (s[0] == '-') {
            const v = std.fmt.parseInt(i64, s, 10) catch return error.InvalidNumber;
            return Number.fromI64(v);
        }
        const u = std.fmt.parseInt(u64, s, 10) catch return error.InvalidNumber;
        return Number.fromU64(u);
    }
}
