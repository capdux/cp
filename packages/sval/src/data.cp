// Data primitives for sval: Label, Index, Null, BinarySlice, Number formatting/validation.
// Ported 1:1 from crates.io/sval@2.22.0 src/data.rs and src/data/*.rs.

import { isDigit } from "cap:ascii";
import { Tag, VALUE_IDENT, VALUE_OFFSET } from "./tags.cp";

const std = @import("std");

// ============================================================================
// Label (src/data.rs)
// ============================================================================

/// A textual label for some value (e.g. struct name, record field name, enum variant name).
pub struct Label {
    pub value: []const u8,
    pub is_static: bool,
    pub tag_hint: Tag?,

    /// Create a new label from a static string slice.
    pub static fn init(label: []const u8): Label {
        return Label {
            value: label,
            is_static: true,
            tag_hint: null,
        };
    }

    /// Create a new label from a computed (non-static) string slice.
    pub static fn newComputed(label: []const u8): Label {
        return Label {
            value: label,
            is_static: false,
            tag_hint: null,
        };
    }

    /// Create a new identifier label tagged with `VALUE_IDENT`.
    pub static fn ident(label: []const u8): Label {
        return Label {
            value: label,
            is_static: true,
            tag_hint: VALUE_IDENT,
        };
    }

    /// Return the label string.
    pub fn asStr(): []const u8 {
        return _.value;
    }

    /// Return the label string only if it was created as static.
    pub fn asStaticStr(): ([]const u8)? {
        if (_.is_static) {
            return _.value;
        }
        return null;
    }

    /// Return a copy of this label with the given tag hint attached.
    pub fn withTag(t: Tag): Label {
        return Label {
            value: _.value,
            is_static: _.is_static,
            tag_hint: t,
        };
    }

    /// Return the optional tag hint associated with this label.
    pub fn tag(): Tag? {
        return _.tag_hint;
    }

    /// Test equality by label string value (tags do not affect equality).
    pub fn eql(other: Label): bool {
        return std.mem.eql(u8, _.value, other.value);
    }

    /// Test equality against a raw string slice.
    pub fn eqlStr(s: []const u8): bool {
        return std.mem.eql(u8, _.value, s);
    }

    /// Lexicographic ordering by label string value.
    pub fn cmp(other: Label): i8 {
        const min_len = if (_.value.len < other.value.len) _.value.len else other.value.len;
        let i: usize = 0;
        while (i < min_len) {
            if (_.value[i] < other.value[i]) return -1;
            if (_.value[i] > other.value[i]) return 1;
            i += 1;
        }
        if (_.value.len < other.value.len) return -1;
        if (_.value.len > other.value.len) return 1;
        return 0;
    }

    /// Clone label into heap-owned memory using `allocator`.
    pub fn toOwned(allocator: std.mem.Allocator): !Label {
        const copy = try unsafe { allocator.dupe(u8, _.value) };
        return Label {
            value: copy,
            is_static: false,
            tag_hint: _.tag_hint,
        };
    }
}

/// Compare two optional labels for equality.
pub fn optLabelEql(a: Label?, b: Label?): bool {
    if (a == null && b == null) return true;
    if (a == null || b == null) return false;
    return a.?.eql(b.?);
}

// ============================================================================
// Index (src/data.rs)
// ============================================================================

/// A numeric index for some value (e.g. tuple field index, enum discriminant).
pub struct Index {
    pub value: i128,
    pub tag_hint: Tag?,

    /// Create a new index from an `isize`.
    pub static fn init(idx: isize): Index {
        return Index {
            value: @as(i128, idx),
            tag_hint: null,
        };
    }

    /// Create a new index from an `i128`.
    pub static fn newI128(idx: i128): Index {
        return Index {
            value: idx,
            tag_hint: null,
        };
    }

    /// Create a new index from a `u128` (clamped if needed).
    pub static fn newU128(idx: u128): Index {
        return Index {
            value: @intCast(idx),
            tag_hint: null,
        };
    }

    /// Create a new index from a `usize`.
    pub static fn fromUsize(idx: usize): Index {
        return Index {
            value: @intCast(idx),
            tag_hint: null,
        };
    }

    /// Create a zero-based offset index tagged with `VALUE_OFFSET`.
    pub static fn offset(idx: usize): Index {
        return Index {
            value: @intCast(idx),
            tag_hint: VALUE_OFFSET,
        };
    }

    /// Create a new index from an `i64`.
    pub static fn fromI64(idx: i64): Index {
        return Index {
            value: @as(i128, idx),
            tag_hint: null,
        };
    }

    /// Create a new index from a `u64`.
    pub static fn fromU64(idx: u64): Index {
        return Index {
            value: @as(i128, idx),
            tag_hint: null,
        };
    }

    /// Return a copy of this index with the given tag hint attached.
    pub fn withTag(t: Tag): Index {
        return Index {
            value: _.value,
            tag_hint: t,
        };
    }

    /// Return the optional tag hint associated with this index.
    pub fn tag(): Tag? {
        return _.tag_hint;
    }

    /// Try converting this index to `i32`.
    pub fn toI32(): i32? {
        if (_.value >= std.math.minInt(i32) && _.value <= std.math.maxInt(i32)) {
            return @intCast(_.value);
        }
        return null;
    }

    /// Try converting this index to `i64`.
    pub fn toI64(): i64? {
        if (_.value >= std.math.minInt(i64) && _.value <= std.math.maxInt(i64)) {
            return @intCast(_.value);
        }
        return null;
    }

    /// Return the raw `i128` value.
    pub fn toI128(): i128 {
        return _.value;
    }

    /// Try converting this index to `u32`.
    pub fn toU32(): u32? {
        if (_.value >= 0 && _.value <= std.math.maxInt(u32)) {
            return @intCast(_.value);
        }
        return null;
    }

    /// Try converting this index to `u64`.
    pub fn toU64(): u64? {
        if (_.value >= 0 && _.value <= std.math.maxInt(u64)) {
            return @intCast(_.value);
        }
        return null;
    }

    /// Try converting this index to `usize`.
    pub fn toUsize(): usize? {
        if (_.value >= 0 && _.value <= std.math.maxInt(usize)) {
            return @intCast(_.value);
        }
        return null;
    }

    /// Test equality by numeric value (tags do not affect equality).
    pub fn eql(other: Index): bool {
        return _.value == other.value;
    }

    /// Compare two indexes numerically.
    pub fn cmp(other: Index): i8 {
        if (_.value < other.value) return -1;
        if (_.value > other.value) return 1;
        return 0;
    }
}

/// Compare two optional indexes for equality.
pub fn optIndexEql(a: Index?, b: Index?): bool {
    if (a == null && b == null) return true;
    if (a == null || b == null) return false;
    return a.?.eql(b.?);
}

// ============================================================================
// Null, BinarySlice, Number helpers (src/data/option.rs, binary.rs, number.rs)
// ============================================================================

/// A value that always streams as `null`.
pub struct Null {
    pub _unused: u8,

    pub static fn init(): Null {
        return Null { _unused: 0 };
    }
}

/// A wrapper around a byte slice that streams as a binary blob rather than a sequence of u8.
pub struct BinarySlice {
    pub bytes: []const u8,

    pub static fn init(bytes: []const u8): BinarySlice {
        return BinarySlice { bytes: bytes };
    }

    pub fn asSlice(): []const u8 {
        return _.bytes;
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }
}

/// A wrapper around a decimal number string tagged with `tags::NUMBER`.
pub struct NumberStr {
    pub text: []const u8,

    pub static fn init(text: []const u8): NumberStr {
        return NumberStr { text: text };
    }

    pub fn asStr(): []const u8 {
        return _.text;
    }

    pub fn isValid(): bool {
        return isValidNumber(_.text);
    }
}

/// Validate a string against `sval::tags::NUMBER` grammar:
/// `^[+-]?[0-9]+(\.[0-9]+)?([eE][+-]?[0-9]+)?$`
pub fn isValidNumber(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;

    if (s[i] == '+' || s[i] == '-') {
        i += 1;
        if (i >= s.len) return false;
    }

    const int_start = i;
    while (i < s.len && isDigit(s[i])) {
        i += 1;
    }
    if (i == int_start) return false;

    if (i < s.len && s[i] == '.') {
        i += 1;
        const frac_start = i;
        while (i < s.len && isDigit(s[i])) {
            i += 1;
        }
        if (i == frac_start) return false;
    }

    if (i < s.len && (s[i] == 'e' || s[i] == 'E')) {
        i += 1;
        if (i < s.len && (s[i] == '+' || s[i] == '-')) {
            i += 1;
        }
        const exp_start = i;
        while (i < s.len && isDigit(s[i])) {
            i += 1;
        }
        if (i == exp_start) return false;
    }

    return i == s.len;
}

/// Format an `i128` into an ASCII decimal buffer, returning the formatted slice.
pub fn formatI128(value: i128, buf: []u8): []const u8 {
    return std.fmt.bufPrint(buf, "{d}", .{value}) catch "0";
}

/// Format a `u128` into an ASCII decimal buffer, returning the formatted slice.
pub fn formatU128(value: u128, buf: []u8): []const u8 {
    return std.fmt.bufPrint(buf, "{d}", .{value}) catch "0";
}

/// Format an `i64` into an ASCII decimal buffer, returning the formatted slice.
pub fn formatI64(value: i64, buf: []u8): []const u8 {
    return std.fmt.bufPrint(buf, "{d}", .{value}) catch "0";
}

/// Format a `u64` into an ASCII decimal buffer, returning the formatted slice.
pub fn formatU64(value: u64, buf: []u8): []const u8 {
    return std.fmt.bufPrint(buf, "{d}", .{value}) catch "0";
}

/// Format an `f64` into an ASCII decimal buffer, returning the formatted slice.
pub fn formatF64(value: f64, buf: []u8): []const u8 {
    return std.fmt.bufPrint(buf, "{d}", .{value}) catch "0";
}

/// Format an `f32` into an ASCII decimal buffer, returning the formatted slice.
pub fn formatF32(value: f32, buf: []u8): []const u8 {
    return std.fmt.bufPrint(buf, "{d}", .{value}) catch "0";
}
