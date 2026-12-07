// gix-trace/src/field.cp — Structured key-value fields attached to tracing spans and events.
// Mirrors upstream `gix-trace/src/forest/tree/field.rs`.

const std = @import("std");

/// Maximum inline fields stored directly on a span or event without heap allocation.
pub const MAX_INLINE_FIELDS: usize = 16;

/// Tag distinguishing `FieldValue` variants.
pub enum FieldValueKind: u8 {
    Empty = 0,
    Str = 1,
    I64 = 2,
    U64 = 3,
    F64 = 4,
    Bool = 5,
}

/// Typed value stored inside a tracing `Field`.
pub struct FieldValue {
    kind: FieldValueKind = FieldValueKind.Empty,
    str_val: []const u8 = "",
    i64_val: i64 = 0,
    u64_val: u64 = 0,
    f64_val: f64 = 0.0,
    bool_val: bool = false,

    pub static fn empty(): FieldValue {
        return FieldValue { kind: FieldValueKind.Empty };
    }

    pub static fn fromStr(s: []const u8): FieldValue {
        return FieldValue { kind: FieldValueKind.Str, str_val: s };
    }

    pub static fn fromI64(v: i64): FieldValue {
        return FieldValue { kind: FieldValueKind.I64, i64_val: v };
    }

    pub static fn fromU64(v: u64): FieldValue {
        return FieldValue { kind: FieldValueKind.U64, u64_val: v };
    }

    pub static fn fromF64(v: f64): FieldValue {
        return FieldValue { kind: FieldValueKind.F64, f64_val: v };
    }

    pub static fn fromBool(v: bool): FieldValue {
        return FieldValue { kind: FieldValueKind.Bool, bool_val: v };
    }

    pub fn isEmpty(): bool {
        return _.kind == FieldValueKind.Empty;
    }

    /// Format this field value into `buf`.
    pub fn formatInto(buf: []u8): []const u8 {
        return switch (_.kind) {
            .Empty => buf[0..0],
            .Str => {
                const n = if (_.str_val.len < buf.len) _.str_val.len else buf.len;
                @memcpy(buf[0..n], _.str_val[0..n]);
                return buf[0..n];
            },
            .I64 => std.fmt.bufPrint(buf, "{d}", .{_.i64_val}) catch buf[0..0],
            .U64 => std.fmt.bufPrint(buf, "{d}", .{_.u64_val}) catch buf[0..0],
            .F64 => std.fmt.bufPrint(buf, "{d:.3}", .{_.f64_val}) catch buf[0..0],
            .Bool => {
                const lit: []const u8 = if (_.bool_val) "true" else "false";
                const n = if (lit.len < buf.len) lit.len else buf.len;
                @memcpy(buf[0..n], lit[0..n]);
                return buf[0..n];
            },
        };
    }

    /// Compare two `FieldValue`s for equality.
    pub fn eql(other: FieldValue): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .Empty => true,
            .Str => std.mem.eql(u8, _.str_val, other.str_val),
            .I64 => _.i64_val == other.i64_val,
            .U64 => _.u64_val == other.u64_val,
            .F64 => _.f64_val == other.f64_val,
            .Bool => _.bool_val == other.bool_val,
        };
    }
}

/// A single key-value field on a span or event (`gix_trace::forest::tree::Field`).
pub struct Field {
    key: []const u8 = "",
    value: FieldValue = FieldValue.empty(),

    pub static fn fromStr(k: []const u8, v: []const u8): Field {
        return Field { key: k, value: FieldValue.fromStr(v) };
    }

    pub static fn fromI64(k: []const u8, v: i64): Field {
        return Field { key: k, value: FieldValue.fromI64(v) };
    }

    pub static fn fromU64(k: []const u8, v: u64): Field {
        return Field { key: k, value: FieldValue.fromU64(v) };
    }

    pub static fn fromF64(k: []const u8, v: f64): Field {
        return Field { key: k, value: FieldValue.fromF64(v) };
    }

    pub static fn fromBool(k: []const u8, v: bool): Field {
        return Field { key: k, value: FieldValue.fromBool(v) };
    }

    pub fn eql(other: Field): bool {
        return std.mem.eql(u8, _.key, other.key) && _.value.eql(other.value);
    }

    /// Format as `key=value` into `buf`.
    pub fn formatKeyValue(buf: []u8): []const u8 {
        let vbuf: [128]u8 = undefined;
        const vstr = _.value.formatInto(&vbuf);
        return std.fmt.bufPrint(buf, "{s}={s}", .{ _.key, vstr }) catch buf[0..0];
    }
}

/// Fixed-capacity ordered set of tracing `Field`s (upserts by key, zero heap allocation).
pub struct FieldSet {
    items: [MAX_INLINE_FIELDS]Field = std.mem.zeroes([MAX_INLINE_FIELDS]Field),
    count: usize = 0,

    pub static fn init(): FieldSet {
        return FieldSet {
            items: std.mem.zeroes([MAX_INLINE_FIELDS]Field),
            count: 0,
        };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn clear(*_) {
        _.count = 0;
    }

    /// Insert or update a field by key. Returns `true` if stored, `false` if capacity full.
    pub fn set(*_, field: Field): bool {
        for (i of 0.._.count) {
            if (std.mem.eql(u8, _.items[i].key, field.key)) {
                _.items[i].value = field.value;
                return true;
            }
        }
        if (_.count >= MAX_INLINE_FIELDS) return false;
        _.items[_.count] = field;
        _.count += 1;
        return true;
    }

    /// Lookup a field by key.
    pub fn get(key: []const u8): Field? {
        for (i of 0.._.count) {
            if (std.mem.eql(u8, _.items[i].key, key)) {
                return _.items[i];
            }
        }
        return null;
    }

    /// Return `true` if a field with `key` is present.
    pub fn contains(key: []const u8): bool {
        return _.get(key) != null;
    }

    /// Return slice of active fields.
    pub fn asSlice(): []const Field {
        return _.items[0.._.count];
    }

    /// Merge all fields from `other` into this set.
    pub fn mergeFrom(*_, other: FieldSet) {
        for (i of 0..other.count) {
            * = _.set(other.items[i]);
        }
    }

    /// Format all fields into `buf` separated by `sep` (e.g. `", "` or `" "`).
    pub fn formatAll(buf: []u8, sep: []const u8): []const u8 {
        let pos: usize = 0;
        let kv_buf: [192]u8 = undefined;
        for (i of 0.._.count) {
            if (i > 0) {
                if (pos + sep.len > buf.len) break;
                @memcpy(buf[pos .. pos + sep.len], sep);
                pos += sep.len;
            }
            const kv = _.items[i].formatKeyValue(&kv_buf);
            if (pos + kv.len > buf.len) break;
            @memcpy(buf[pos .. pos + kv.len], kv);
            pos += kv.len;
        }
        return buf[0..pos];
    }
}
