// Ramda 0.32.0 — Core Dynamic Value, Type Introspection, Deep Equality, Cloning & Formatting
// Provides RValue, ObjEntry, PathSegment, ValueKind, and Ramda's Type / Value primitives.

import { strEq, eqIgnoreCase } from "cap:ascii";
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Runtime type tag mirroring Ramda's `R.type` classification.
pub enum ValueKind {
    Nil,
    Bool,
    Int,
    Float,
    Str,
    List,
    Obj,
    Reduced,
    Placeholder,
}

/// Key-value pair representing an entry inside an `RValue` object.
pub struct ObjEntry {
    key: []const u8,
    value: RValue,
}

/// Segment of a nested property/index path (used by `path`, `assocPath`, `dissocPath`, `lensPath`, etc.).
pub enum PathSegKind {
    Key,
    Index,
}

pub struct PathSegment {
    kind: PathSegKind,
    key: []const u8 = "",
    index: i64 = 0,

    pub static fn fromKey(k: []const u8): PathSegment {
        return PathSegment{ kind: .Key, key: k, index: 0 };
    }

    pub static fn fromIndex(idx: i64): PathSegment {
        return PathSegment{ kind: .Index, key: "", index: idx };
    }
}

/// Tagged dynamic value supporting all Ramda polymorphic operations across
/// primitives, lists, objects, reduced sentinels, and currying placeholders (`__`).
pub struct RValue {
    tag: ValueKind,
    bool_v: bool = false,
    int_v: i64 = 0,
    float_v: f64 = 0.0,
    str_v: []const u8 = "",
    list_v: []const RValue = [],
    obj_v: []const ObjEntry = [],
    inner_v: (*const RValue)? = null,

    pub static fn nil(): RValue {
        return RValue{ tag: .Nil };
    }

    pub static fn placeholder(): RValue {
        return RValue{ tag: .Placeholder };
    }

    pub static fn fromBool(v: bool): RValue {
        return RValue{ tag: .Bool, bool_v: v };
    }

    pub static fn fromInt(v: i64): RValue {
        return RValue{ tag: .Int, int_v: v };
    }

    pub static fn fromFloat(v: f64): RValue {
        return RValue{ tag: .Float, float_v: v };
    }

    pub static fn fromStr(v: []const u8): RValue {
        return RValue{ tag: .Str, str_v: v };
    }

    pub static fn fromList(v: []const RValue): RValue {
        return RValue{ tag: .List, list_v: v };
    }

    pub static fn fromObj(v: []const ObjEntry): RValue {
        return RValue{ tag: .Obj, obj_v: v };
    }

    pub static fn makeReduced(alloc: std.mem.Allocator, val: RValue): RValue! {
        let ptr = try unsafe { alloc.create(RValue) };
        ptr.* = val;
        return RValue{ tag: .Reduced, inner_v: ptr };
    }

    pub fn isNilVal(): bool {
        return _.tag == .Nil;
    }

    pub fn isPlaceholderVal(): bool {
        return _.tag == .Placeholder;
    }

    pub fn isReducedVal(): bool {
        return _.tag == .Reduced;
    }

    pub fn isBool(): bool {
        return _.tag == .Bool;
    }

    pub fn isInt(): bool {
        return _.tag == .Int;
    }

    pub fn isFloat(): bool {
        return _.tag == .Float;
    }

    pub fn isNumber(): bool {
        return _.tag == .Int || _.tag == .Float;
    }

    pub fn isStr(): bool {
        return _.tag == .Str;
    }

    pub fn isList(): bool {
        return _.tag == .List;
    }

    pub fn isObj(): bool {
        return _.tag == .Obj;
    }

    pub fn asNumber(): f64? {
        if (_.tag == .Int) return @floatFromInt(_.int_v);
        if (_.tag == .Float) return _.float_v;
        return null;
    }

    pub fn asInt(): i64? {
        if (_.tag == .Int) return _.int_v;
        if (_.tag == .Float) return @intFromFloat(_.float_v);
        return null;
    }

    pub fn asBool(): bool {
        return switch (_.tag) {
            .Nil => false,
            .Placeholder => false,
            .Bool => _.bool_v,
            .Int => _.int_v != 0,
            .Float => _.float_v != 0.0 && !std.math.isNan(_.float_v),
            .Str => _.str_v.len > 0,
            .List => true,
            .Obj => true,
            .Reduced => true,
        };
    }

    pub fn asStr(): ([]const u8)? {
        if (_.tag == .Str) return _.str_v;
        return null;
    }

    pub fn asList(): ([]const RValue)? {
        if (_.tag == .List) return _.list_v;
        return null;
    }

    pub fn asObj(): ([]const ObjEntry)? {
        if (_.tag == .Obj) return _.obj_v;
        return null;
    }

    pub fn unwrapReduced(): RValue {
        if (_.tag == .Reduced) {
            if (p := _.inner_v) {
                return p.*;
            }
        }
        return _.*;
    }
}

/// Ramda's special placeholder value `__` used for partial application and currying.
pub const __: RValue = RValue{ tag: .Placeholder };

/// Checks whether a value is Ramda's `__` placeholder.
pub fn isPlaceholder(v: RValue): bool {
    return v.tag == .Placeholder;
}

/// Wraps a value in a Reduced sentinel to signal early termination in `reduce` / `transduce`.
pub fn reduced(alloc: std.mem.Allocator, v: RValue): RValue! {
    if (v.tag == .Reduced) return v;
    return RValue.makeReduced(alloc, v);
}

/// Returns true if `v` is wrapped in a Reduced sentinel.
pub fn isReduced(v: RValue): bool {
    return v.tag == .Reduced;
}

/// Unwraps a Reduced value, or returns `v` unchanged if not reduced.
pub fn unreduced(v: RValue): RValue {
    return v.unwrapReduced();
}

/// Returns a single-word string describing the type of a value, matching Ramda's `R.type`:
/// `"Null"`, `"Boolean"`, `"Number"`, `"String"`, `"Array"`, `"Object"`, `"Reduced"`, `"Placeholder"`.
pub fn typeOf(v: RValue): []const u8 {
    return switch (v.tag) {
        .Nil => "Null",
        .Bool => "Boolean",
        .Int => "Number",
        .Float => "Number",
        .Str => "String",
        .List => "Array",
        .Obj => "Object",
        .Reduced => "Reduced",
        .Placeholder => "Placeholder",
    };
}

/// Alias for `typeOf`.
pub fn typeName(v: RValue): []const u8 {
    return typeOf(v);
}

/// Checks if a value matches the given `ValueKind` tag (with `Int` and `Float` both matching `Number`).
pub fn is(expected: ValueKind, v: RValue): bool {
    if (expected == v.tag) return true;
    if ((expected == .Int || expected == .Float) && (v.tag == .Int || v.tag == .Float)) return true;
    return false;
}

/// Checks if a value matches a Ramda type name string (e.g. `"Number"`, `"String"`, `"Array"`, `"Object"`, `"Boolean"`, `"Null"`).
pub fn isType(expected_name: []const u8, v: RValue): bool {
    return strEq(typeOf(v), expected_name);
}

/// Returns `true` if the value is `Nil`.
pub fn isNil(v: RValue): bool {
    return v.tag == .Nil;
}

/// Returns `true` if the value is not `Nil`.
pub fn isNotNil(v: RValue): bool {
    return v.tag != .Nil;
}

/// Returns `true` if the given value is its type's empty value (`""`, `[]`, `{}`).
pub fn isEmpty(v: RValue): bool {
    return switch (v.tag) {
        .Str => v.str_v.len == 0,
        .List => v.list_v.len == 0,
        .Obj => v.obj_v.len == 0,
        else => false,
    };
}

/// Returns `true` if the given value is not its type's empty value.
pub fn isNotEmpty(v: RValue): bool {
    return !isEmpty(v);
}

/// Returns the empty value of the given value's type (`""`, `[]`, `{}`), or `Nil` for others.
pub fn empty(v: RValue): RValue {
    return switch (v.tag) {
        .Str => RValue.fromStr(""),
        .List => RValue.fromList([]),
        .Obj => RValue.fromObj([]),
        else => RValue.nil(),
    };
}

/// Returns the default value `d` if `v` is `Nil` or `NaN`, otherwise returns `v`.
pub fn defaultTo(d: RValue, v: RValue): RValue {
    if (v.tag == .Nil) return d;
    if (v.tag == .Float && std.math.isNan(v.float_v)) return d;
    return v;
}

/// Typed `defaultTo` for optional values.
pub fn defaultToOpt(comptime T: type, fallback: T, v: T?): T {
    if (val := v) return val;
    return fallback;
}

/// Typed `defaultTo` for `f64` handling `NaN`.
pub fn defaultToF64(fallback: f64, v: f64?): f64 {
    if (val := v) {
        if (std.math.isNan(val)) return fallback;
        return val;
    }
    return fallback;
}

/// IEEE-754 SameValue comparison (Object.is semantics: NaN == NaN, +0 != -0).
pub fn identicalF64(a: f64, b: f64): bool {
    if (std.math.isNan(a) && std.math.isNan(b)) return true;
    const ba: u64 = @bitCast(a);
    const bb: u64 = @bitCast(b);
    return ba == bb;
}

/// Ramda `identical`: Object.is-like identity comparison for `RValue`.
/// Primitives compare by exact value (with NaN === NaN and +0 !== -0).
/// Lists and Objects compare by pointer+length identity.
pub fn identical(a: RValue, b: RValue): bool {
    if (a.tag != b.tag) {
        if (a.isNumber() && b.isNumber()) {
            const fa = a.asNumber().?;
            const fb = b.asNumber().?;
            return identicalF64(fa, fb);
        }
        return false;
    }
    return switch (a.tag) {
        .Nil => true,
        .Placeholder => true,
        .Bool => a.bool_v == b.bool_v,
        .Int => a.int_v == b.int_v,
        .Float => identicalF64(a.float_v, b.float_v),
        .Str => strEq(a.str_v, b.str_v),
        .List => a.list_v.ptr == b.list_v.ptr && a.list_v.len == b.list_v.len,
        .Obj => a.obj_v.ptr == b.obj_v.ptr && a.obj_v.len == b.obj_v.len,
        .Reduced => {
            if (pa := a.inner_v) {
                if (pb := b.inner_v) {
                    return identical(pa.*, pb.*);
                }
            }
            return false;
        },
    };
}

/// Deep structural equality for `RValue` (matching Ramda's `R.equals`).
/// - Handles `Int`/`Float` numeric equivalence (including `NaN == NaN` and `+0 != -0`).
/// - Compares lists element-by-element in order.
/// - Compares objects by key set and recursive value equality (order-independent).
pub fn equals(a: RValue, b: RValue): bool {
    return equalsDepth(a, b, 0);
}

fn equalsDepth(a: RValue, b: RValue, depth: usize): bool {
    if (depth > 128) return identical(a, b);
    if (a.tag != b.tag) {
        if (a.isNumber() && b.isNumber()) {
            const fa = a.asNumber().?;
            const fb = b.asNumber().?;
            return identicalF64(fa, fb);
        }
        return false;
    }
    return switch (a.tag) {
        .Nil => true,
        .Placeholder => true,
        .Bool => a.bool_v == b.bool_v,
        .Int => a.int_v == b.int_v,
        .Float => identicalF64(a.float_v, b.float_v),
        .Str => strEq(a.str_v, b.str_v),
        .List => {
            if (a.list_v.len != b.list_v.len) return false;
            let i: usize = 0;
            while (i < a.list_v.len) : (i += 1) {
                if (!equalsDepth(a.list_v[i], b.list_v[i], depth + 1)) return false;
            }
            return true;
        },
        .Obj => {
            if (a.obj_v.len != b.obj_v.len) return false;
            let i: usize = 0;
            while (i < a.obj_v.len) : (i += 1) {
                const entry_a = a.obj_v[i];
                let found = false;
                let j: usize = 0;
                while (j < b.obj_v.len) : (j += 1) {
                    if (strEq(entry_a.key, b.obj_v[j].key)) {
                        if (!equalsDepth(entry_a.value, b.obj_v[j].value, depth + 1)) return false;
                        found = true;
                        break;
                    }
                }
                if (!found) return false;
            }
            return true;
        },
        .Reduced => {
            if (pa := a.inner_v) {
                if (pb := b.inner_v) {
                    return equalsDepth(pa.*, pb.*, depth + 1);
                }
            }
            return false;
        },
    };
}

/// Generic deep equality for slices of comparable scalar types.
pub fn equalsSlice(comptime T: type, a: []const T, b: []const T): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

/// Total ordering comparator on `RValue`, returning `-1`, `0`, or `1`.
pub fn compareValues(a: RValue, b: RValue): i32 {
    if (a.isNumber() && b.isNumber()) {
        const fa = a.asNumber().?;
        const fb = b.asNumber().?;
        if (std.math.isNan(fa) && std.math.isNan(fb)) return 0;
        if (std.math.isNan(fa)) return -1;
        if (std.math.isNan(fb)) return 1;
        if (fa < fb) return -1;
        if (fa > fb) return 1;
        return 0;
    }
    if (a.tag != b.tag) {
        const ta: i32 = @intFromEnum(a.tag);
        const tb: i32 = @intFromEnum(b.tag);
        return if (ta < tb) -1 else 1;
    }
    return switch (a.tag) {
        .Nil => 0,
        .Placeholder => 0,
        .Bool => {
            if (a.bool_v == b.bool_v) return 0;
            return if (!a.bool_v) -1 else 1;
        },
        .Int => if (a.int_v < b.int_v) -1 else if (a.int_v > b.int_v) 1 else 0,
        .Float => {
            if (a.float_v < b.float_v) return -1;
            if (a.float_v > b.float_v) return 1;
            return 0;
        },
        .Str => {
            const ord = std.mem.order(u8, a.str_v, b.str_v);
            return switch (ord) {
                .lt => -1,
                .eq => 0,
                .gt => 1,
            };
        },
        .List => {
            const min_len = if (a.list_v.len < b.list_v.len) a.list_v.len else b.list_v.len;
            let i: usize = 0;
            while (i < min_len) : (i += 1) {
                const c = compareValues(a.list_v[i], b.list_v[i]);
                if (c != 0) return c;
            }
            if (a.list_v.len < b.list_v.len) return -1;
            if (a.list_v.len > b.list_v.len) return 1;
            return 0;
        },
        .Obj => {
            if (a.obj_v.len < b.obj_v.len) return -1;
            if (a.obj_v.len > b.obj_v.len) return 1;
            let i: usize = 0;
            while (i < a.obj_v.len) : (i += 1) {
                const ko = std.mem.order(u8, a.obj_v[i].key, b.obj_v[i].key);
                if (ko == .lt) return -1;
                if (ko == .gt) return 1;
                const vc = compareValues(a.obj_v[i].value, b.obj_v[i].value);
                if (vc != 0) return vc;
            }
            return 0;
        },
        .Reduced => compareValues(a.unwrapReduced(), b.unwrapReduced()),
    };
}

/// Deep clone of an `RValue` using the given allocator (Ramda `R.clone`).
pub fn clone(alloc: std.mem.Allocator, v: RValue): RValue! {
    return switch (v.tag) {
        .Nil => RValue.nil(),
        .Placeholder => RValue.placeholder(),
        .Bool => RValue.fromBool(v.bool_v),
        .Int => RValue.fromInt(v.int_v),
        .Float => RValue.fromFloat(v.float_v),
        .Str => {
            const dup = try unsafe { alloc.dupe(u8, v.str_v) };
            return RValue.fromStr(dup);
        },
        .List => {
            let out = try unsafe { alloc.alloc(RValue, v.list_v.len) };
            let i: usize = 0;
            while (i < v.list_v.len) : (i += 1) {
                out[i] = try clone(alloc, v.list_v[i]);
            }
            return RValue.fromList(out);
        },
        .Obj => {
            let out = try unsafe { alloc.alloc(ObjEntry, v.obj_v.len) };
            let i: usize = 0;
            while (i < v.obj_v.len) : (i += 1) {
                const k = try unsafe { alloc.dupe(u8, v.obj_v[i].key) };
                const val = try clone(alloc, v.obj_v[i].value);
                out[i] = ObjEntry{ key: k, value: val };
            }
            return RValue.fromObj(out);
        },
        .Reduced => {
            const inner = try clone(alloc, v.unwrapReduced());
            return RValue.makeReduced(alloc, inner);
        },
    };
}

/// Deep clone of a typed slice.
pub fn cloneSlice(comptime T: type, alloc: std.mem.Allocator, slice: []const T): ([]T)! {
    return unsafe { alloc.dupe(T, slice) };
}

/// Formats an `RValue` into its Ramda-compatible string representation (`R.toString`).
pub fn toString(alloc: std.mem.Allocator, v: RValue): ([]u8)! {
    let buf = OwnedBytes.init(alloc);
    try writeValueString(alloc, *buf, v);
    return buf.toOwnedSlice();
}

fn writeEscapedStr(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), s: []const u8): void! {
    try buf.append(alloc, '"');
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        switch (c) {
            '"' => try buf.appendSlice(alloc, "\\\""),
            '\\' => try buf.appendSlice(alloc, "\\\\"),
            '\n' => try buf.appendSlice(alloc, "\\n"),
            '\r' => try buf.appendSlice(alloc, "\\r"),
            '\t' => try buf.appendSlice(alloc, "\\t"),
            else => try buf.append(alloc, c),
        }
    }
    try buf.append(alloc, '"');
}

fn writeIntDecimal(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), val: i64): void! {
    if (val == 0) {
        try buf.append(alloc, '0');
        return;
    }
    let digits: [32]u8 = undefined;
    let n: usize = 0;
    let neg = val < 0;
    let cur: u64 = if (neg) @intCast(-val) else @intCast(val);
    while (cur > 0) {
        digits[n] = @as(u8, @intCast(cur % 10)) + '0';
        n += 1;
        cur /= 10;
    }
    if (neg) try buf.append(alloc, '-');
    while (n > 0) {
        n -= 1;
        try buf.append(alloc, digits[n]);
    }
}

fn writeValueString(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), v: RValue): void! {
    switch (v.tag) {
        .Nil => try buf.appendSlice(alloc, "null"),
        .Placeholder => try buf.appendSlice(alloc, "{\"@@functional/placeholder\": true}"),
        .Bool => try buf.appendSlice(alloc, if (v.bool_v) "true" else "false"),
        .Int => try writeIntDecimal(alloc, buf, v.int_v),
        .Float => {
            if (std.math.isNan(v.float_v)) {
                try buf.appendSlice(alloc, "NaN");
            } else if (std.math.isPositiveInf(v.float_v)) {
                try buf.appendSlice(alloc, "Infinity");
            } else if (std.math.isNegativeInf(v.float_v)) {
                try buf.appendSlice(alloc, "-Infinity");
            } else {
                const whole: i64 = @intFromFloat(@trunc(v.float_v));
                try writeIntDecimal(alloc, buf, whole);
                const frac = @abs(v.float_v - @as(f64, @floatFromInt(whole)));
                if (frac > 1e-12) {
                    try buf.append(alloc, '.');
                    const scaled: i64 = @intFromFloat(@round(frac * 1000000.0));
                    try writeIntDecimal(alloc, buf, scaled);
                }
            }
        },
        .Str => try writeEscapedStr(alloc, buf, v.str_v),
        .List => {
            try buf.append(alloc, '[');
            let i: usize = 0;
            while (i < v.list_v.len) : (i += 1) {
                if (i > 0) try buf.appendSlice(alloc, ", ");
                try writeValueString(alloc, buf, v.list_v[i]);
            }
            try buf.append(alloc, ']');
        },
        .Obj => {
            try buf.append(alloc, '{');
            let i: usize = 0;
            while (i < v.obj_v.len) : (i += 1) {
                if (i > 0) try buf.appendSlice(alloc, ", ");
                try writeEscapedStr(alloc, buf, v.obj_v[i].key);
                try buf.appendSlice(alloc, ": ");
                try writeValueString(alloc, buf, v.obj_v[i].value);
            }
            try buf.append(alloc, '}');
        },
        .Reduced => {
            try buf.appendSlice(alloc, "Reduced(");
            try writeValueString(alloc, buf, v.unwrapReduced());
            try buf.append(alloc, ')');
        },
    }
}

/// Computes a 64-bit FNV-1a structural hash of an `RValue` (used by `uniq`, `difference`, `intersection`, `union`).
pub fn hashValue(v: RValue): u64 {
    let h: u64 = 14695981039346656037;
    return hashValueMix(h, v, 0);
}

fn fnvMixByte(h: u64, b: u8): u64 {
    return (h ^ (b as u64)) *% 1099511628211;
}

fn fnvMixU64(h: u64, x: u64): u64 {
    let acc = h;
    let i: u6 = 0;
    while (true) {
        acc = fnvMixByte(acc, ((x >> (i * 8)) & 0xFF) as u8);
        if (i == 7) break;
        i += 1;
    }
    return acc;
}

fn hashValueMix(h: u64, v: RValue, depth: usize): u64 {
    if (depth > 32) return h;
    let acc = fnvMixByte(h, @intFromEnum(v.tag));
    return switch (v.tag) {
        .Nil => acc,
        .Placeholder => acc,
        .Bool => fnvMixByte(acc, if (v.bool_v) 1 else 0),
        .Int => {
            const f: f64 = @floatFromInt(v.int_v);
            const bits: u64 = @bitCast(f);
            return fnvMixU64(acc, bits);
        },
        .Float => {
            if (std.math.isNan(v.float_v)) return fnvMixU64(acc, 0x7FF8000000000000);
            const bits: u64 = @bitCast(v.float_v);
            return fnvMixU64(acc, bits);
        },
        .Str => {
            let i: usize = 0;
            while (i < v.str_v.len) : (i += 1) {
                acc = fnvMixByte(acc, v.str_v[i]);
            }
            return acc;
        },
        .List => {
            acc = fnvMixU64(acc, v.list_v.len as u64);
            let i: usize = 0;
            while (i < v.list_v.len) : (i += 1) {
                acc = hashValueMix(acc, v.list_v[i], depth + 1);
            }
            return acc;
        },
        .Obj => {
            // Order-independent XOR sum over entries so `{a:1,b:2}` and `{b:2,a:1}` share hash.
            let combined: u64 = 0;
            let i: usize = 0;
            while (i < v.obj_v.len) : (i += 1) {
                let eh: u64 = 14695981039346656037;
                let k: usize = 0;
                while (k < v.obj_v[i].key.len) : (k += 1) {
                    eh = fnvMixByte(eh, v.obj_v[i].key[k]);
                }
                eh = hashValueMix(eh, v.obj_v[i].value, depth + 1);
                combined ^= eh;
            }
            return fnvMixU64(acc, combined);
        },
        .Reduced => hashValueMix(acc, v.unwrapReduced(), depth + 1),
    };
}

/// Helper to build a single-key `ObjEntry`.
pub fn makeEntry(key: []const u8, value: RValue): ObjEntry {
    return ObjEntry{ key: key, value: value };
}

/// Checks if a string key exists in an `ObjEntry` slice (case-sensitive).
pub fn hasEntry(entries: []const ObjEntry, key: []const u8): bool {
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (strEq(entries[i].key, key)) return true;
    }
    return false;
}

/// Checks if a string key exists ignoring ASCII case.
pub fn hasEntryIgnoreCase(entries: []const ObjEntry, key: []const u8): bool {
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (eqIgnoreCase(entries[i].key, key)) return true;
    }
    return false;
}

/// Looks up a key in an `ObjEntry` slice.
pub fn getEntry(entries: []const ObjEntry, key: []const u8): RValue? {
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (strEq(entries[i].key, key)) return entries[i].value;
    }
    return null;
}

/// Normalizes a possibly-negative index against a list/string length (returns `null` if out of bounds).
pub fn normalizeIndex(idx: i64, len: usize): usize? {
    const ilen: i64 = @intCast(len);
    const resolved: i64 = if (idx < 0) ilen + idx else idx;
    if (resolved < 0 || resolved >= ilen) return null;
    return @intCast(resolved);
}

/// Clamps a slice boundary index (possibly negative) into `[0, len]`.
pub fn clampSliceIndex(idx: i64, len: usize): usize {
    const ilen: i64 = @intCast(len);
    const resolved: i64 = if (idx < 0) ilen + idx else idx;
    if (resolved <= 0) return 0;
    if (resolved >= ilen) return len;
    return @intCast(resolved);
}

/// Convenience builder for creating a list `RValue` from `i64` slice.
pub fn listFromI64(alloc: std.mem.Allocator, nums: []const i64): RValue! {
    let out = try unsafe { alloc.alloc(RValue, nums.len) };
    let i: usize = 0;
    while (i < nums.len) : (i += 1) {
        out[i] = RValue.fromInt(nums[i]);
    }
    return RValue.fromList(out);
}

/// Convenience builder for creating a list `RValue` from `f64` slice.
pub fn listFromF64(alloc: std.mem.Allocator, nums: []const f64): RValue! {
    let out = try unsafe { alloc.alloc(RValue, nums.len) };
    let i: usize = 0;
    while (i < nums.len) : (i += 1) {
        out[i] = RValue.fromFloat(nums[i]);
    }
    return RValue.fromList(out);
}

/// Convenience builder for creating a list `RValue` from string slice.
pub fn listFromStrings(alloc: std.mem.Allocator, strs: []const []const u8): RValue! {
    let out = try unsafe { alloc.alloc(RValue, strs.len) };
    let i: usize = 0;
    while (i < strs.len) : (i += 1) {
        out[i] = RValue.fromStr(strs[i]);
    }
    return RValue.fromList(out);
}
