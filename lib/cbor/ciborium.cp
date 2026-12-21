// Source: crates.io/ciborium v0.2.2 (https://github.com/enarx/ciborium)
// 1:1 CP port of `ciborium::value::Integer`, `ciborium::value::CanonicalValue`,
// `ciborium::value::Error`, `ciborium::value::Value` accessors, `implfrom!` macros,
// and `cbor!` value builder macro helper.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { CborValue, CborMapEntry, CborTag } from "./value.cp";
import { encode } from "./cbor.cp";

/// Compile-time feature gate mirroring `#[cfg(any(target_pointer_width = "32", target_pointer_width = "64"))]`.
const FEATURE_POINTER_WIDTH_32_64: bool = true;

/// Compile-time feature gate enabling RFC 8949 Section 4.2.3 canonical value comparison.
const FEATURE_CBOR_CANONICAL: bool = true;

/// Total ordering result mirroring `core::cmp::Ordering`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CborOrdering: i8 {
    /// Left operand sorts before right operand.
    Less = -1,
    /// Operands are canonically equal.
    Equal = 0,
    /// Left operand sorts after right operand.
    Greater = 1,
}

/// Error returned when converting an out-of-range integer (`core::num::TryFromIntError`).
pub enum CborIntError {
    /// Integer value does not fit in the target bit width or CBOR 64-bit integer range.
    OutOfRange,
}

/// An abstract CBOR integer value (`ciborium::value::Integer(i128)`).
///
/// Represents any signed or unsigned integer that can be encoded in CBOR major
/// types 0 (positive) or 1 (negative) without resorting to bignum tags
/// (`-(2^64) ..= 2^64 - 1`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CborInteger {
    /// Internal signed 128-bit representation.
    pub raw: i128 = 0,

    /// Returns the raw `i128` value (`From<Integer> for i128`).
    pub fn asI128(): i128 {
        return _.raw;
    }

    /// Returns `true` if the integer is strictly negative.
    pub fn isNegative(): bool {
        return _.raw < 0;
    }

    /// Returns `true` if the integer equals zero.
    pub fn isZero(): bool {
        return _.raw == 0;
    }

    /// Returns the canonical serialized byte length of this integer in CBOR
    /// (`Integer::canonical_len`).
    ///
    /// Used exclusively by `canonicalCmp` to sort keys by encoded length first
    /// in accordance with RFC 7049 Section 3.9 and RFC 8949 Section 4.2.3.
    pub fn canonicalLen(): usize {
        const x = _.raw;
        if (x >= 0 && x <= 255) {
            if (x < 24) {
                return 1;
            }
            return 2;
        }
        if (x >= -128 && x < 0) {
            if (x >= -24) {
                return 1;
            }
            return 2;
        }
        if ((x >= 0 && x <= 65535) || (x >= -32768 && x <= 32767)) {
            return 3;
        }
        if ((x >= 0 && x <= 4294967295) || (x >= -2147483648 && x <= 2147483647)) {
            return 5;
        }
        if ((x >= 0 && x <= 18446744073709551615) ||
            (x >= -9223372036854775808 && x <= 9223372036854775807))
        {
            return 9;
        }
        // BigPos/BigNeg fallback (16 bytes + 1-byte tag header).
        return 17;
    }

    /// Compares two integers in canonical CBOR byte order (`Integer::canonical_cmp`).
    ///
    /// Shorter canonical encodings sort earlier; for equal lengths, positive
    /// numbers (major type 0) sort before negative numbers (major type 1), and
    /// negative numbers closer to zero sort earlier (`-1 < -2`).
    pub fn canonicalCmp(other: CborInteger): CborOrdering {
        const len_a = _.canonicalLen();
        const len_b = other.canonicalLen();
        if (len_a < len_b) {
            return .Less;
        }
        if (len_a > len_b) {
            return .Greater;
        }
        const neg_a = _.raw < 0;
        const neg_b = other.raw < 0;
        if (!neg_a && neg_b) {
            return .Less;
        }
        if (neg_a && !neg_b) {
            return .Greater;
        }
        if (neg_a && neg_b) {
            if (_.raw < other.raw) {
                return .Greater;
            }
            if (_.raw > other.raw) {
                return .Less;
            }
            return .Equal;
        }
        if (_.raw < other.raw) {
            return .Less;
        }
        if (_.raw > other.raw) {
            return .Greater;
        }
        return .Equal;
    }

    // ------------------------------------------------------------------------
    // Migrated `implfrom!` Macro for `Integer` (`ciborium/src/value/integer.rs:4`)
    // ------------------------------------------------------------------------

    /// Construct `CborInteger` from `u8`.
    pub static fn fromU8(v: u8): CborInteger {
        return CborInteger{ raw: v as i128 };
    }

    /// Construct `CborInteger` from `u16`.
    pub static fn fromU16(v: u16): CborInteger {
        return CborInteger{ raw: v as i128 };
    }

    /// Construct `CborInteger` from `u32`.
    pub static fn fromU32(v: u32): CborInteger {
        return CborInteger{ raw: v as i128 };
    }

    /// Construct `CborInteger` from `u64`.
    pub static fn fromU64(v: u64): CborInteger {
        return CborInteger{ raw: v as i128 };
    }

    /// Construct `CborInteger` from `i8`.
    pub static fn fromI8(v: i8): CborInteger {
        return CborInteger{ raw: v as i128 };
    }

    /// Construct `CborInteger` from `i16`.
    pub static fn fromI16(v: i16): CborInteger {
        return CborInteger{ raw: v as i128 };
    }

    /// Construct `CborInteger` from `i32`.
    pub static fn fromI32(v: i32): CborInteger {
        return CborInteger{ raw: v as i128 };
    }

    /// Construct `CborInteger` from `i64`.
    pub static fn fromI64(v: i64): CborInteger {
        return CborInteger{ raw: v as i128 };
    }

    /// Construct `CborInteger` from `usize` (`#[cfg(any(target_pointer_width = "32", target_pointer_width = "64"))]`).
    @cfg(FEATURE_POINTER_WIDTH_32_64)
    pub static fn fromUsize(v: usize): CborInteger {
        return CborInteger{ raw: v as i128 };
    }

    /// Construct `CborInteger` from `isize` (`#[cfg(any(target_pointer_width = "32", target_pointer_width = "64"))]`).
    @cfg(FEATURE_POINTER_WIDTH_32_64)
    pub static fn fromIsize(v: isize): CborInteger {
        return CborInteger{ raw: v as i128 };
    }

    /// Checked conversion from `i128` into `CborInteger` (`TryFrom<i128> for Integer`).
    pub static fn tryFromI128(v: i128): CborIntError!CborInteger {
        const mag: i128 = if (v < 0) (v ^ -1) else v;
        if (mag < 0 || mag > 18446744073709551615) {
            return CborIntError.OutOfRange;
        }
        return CborInteger{ raw: v };
    }

    /// Checked conversion from `u128` into `CborInteger` (`TryFrom<u128> for Integer`).
    pub static fn tryFromU128(v: u128): CborIntError!CborInteger {
        if (v > 18446744073709551615) {
            return CborIntError.OutOfRange;
        }
        return CborInteger{ raw: v as i128 };
    }

    /// Checked narrowing conversion to `u8`.
    pub fn tryToU8(): CborIntError!u8 {
        if (_.raw < 0 || _.raw > 255) {
            return CborIntError.OutOfRange;
        }
        return _.raw as u8;
    }

    /// Checked narrowing conversion to `u16`.
    pub fn tryToU16(): CborIntError!u16 {
        if (_.raw < 0 || _.raw > 65535) {
            return CborIntError.OutOfRange;
        }
        return _.raw as u16;
    }

    /// Checked narrowing conversion to `u32`.
    pub fn tryToU32(): CborIntError!u32 {
        if (_.raw < 0 || _.raw > 4294967295) {
            return CborIntError.OutOfRange;
        }
        return _.raw as u32;
    }

    /// Checked narrowing conversion to `u64`.
    pub fn tryToU64(): CborIntError!u64 {
        if (_.raw < 0 || _.raw > 18446744073709551615) {
            return CborIntError.OutOfRange;
        }
        return _.raw as u64;
    }

    /// Checked narrowing conversion to `i8`.
    pub fn tryToI8(): CborIntError!i8 {
        if (_.raw < -128 || _.raw > 127) {
            return CborIntError.OutOfRange;
        }
        return _.raw as i8;
    }

    /// Checked narrowing conversion to `i16`.
    pub fn tryToI16(): CborIntError!i16 {
        if (_.raw < -32768 || _.raw > 32767) {
            return CborIntError.OutOfRange;
        }
        return _.raw as i16;
    }

    /// Checked narrowing conversion to `i32`.
    pub fn tryToI32(): CborIntError!i32 {
        if (_.raw < -2147483648 || _.raw > 2147483647) {
            return CborIntError.OutOfRange;
        }
        return _.raw as i32;
    }

    /// Checked narrowing conversion to `i64`.
    pub fn tryToI64(): CborIntError!i64 {
        if (_.raw < -9223372036854775808 || _.raw > 9223372036854775807) {
            return CborIntError.OutOfRange;
        }
        return _.raw as i64;
    }

    /// Checked narrowing conversion to `u128`.
    pub fn tryToU128(): CborIntError!u128 {
        if (_.raw < 0) {
            return CborIntError.OutOfRange;
        }
        return _.raw as u128;
    }

    /// Checked narrowing conversion to `usize`.
    @cfg(FEATURE_POINTER_WIDTH_32_64)
    pub fn tryToUsize(): CborIntError!usize {
        if (_.raw < 0 || _.raw > 18446744073709551615) {
            return CborIntError.OutOfRange;
        }
        return _.raw as usize;
    }

    /// Checked narrowing conversion to `isize`.
    @cfg(FEATURE_POINTER_WIDTH_32_64)
    pub fn tryToIsize(): CborIntError!isize {
        if (_.raw < -9223372036854775808 || _.raw > 9223372036854775807) {
            return CborIntError.OutOfRange;
        }
        return _.raw as isize;
    }
}

/// Error returned when converting to or from a `CborValue` (`ciborium::value::Error`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CborValueError {
    /// Custom diagnostic message describing the value conversion error.
    pub message: []const u8 = "",

    /// Construct a custom `CborValueError` (`Error::Custom`).
    pub static fn custom(msg: []const u8): CborValueError {
        return CborValueError{ message: msg };
    }

    /// Returns `true` if no error message was populated.
    pub fn isEmpty(): bool {
        return _.message.len == 0;
    }
}

/// Trait for types that can convert themselves into a `CborValue`.
pub trait ToCborValue {
    /// Converts `self` into a `CborValue`.
    fn toCborValue(): CborValue;
}

impl ToCborValue for CborInteger {
    pub fn toCborValue(): CborValue {
        if (_.raw >= 0 && _.raw <= 18446744073709551615) {
            return CborValue{ .uinteger = _.raw as u64 };
        }
        if (_.raw >= -9223372036854775808 && _.raw <= 9223372036854775807) {
            return CborValue{ .integer = _.raw as i64 };
        }
        return CborValue{ .integer = 0 };
    }
}

// ============================================================================
// RFC 7049 §3.9 / RFC 8949 §4.2.3 Canonical Ordering (`ciborium::value::canonical`)
// ============================================================================

fn compareByteSlicesCanonical(a: []const u8, b: []const u8): CborOrdering {
    if (a.len < b.len) {
        return .Less;
    }
    if (a.len > b.len) {
        return .Greater;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] < b[i]) {
            return .Less;
        }
        if (a[i] > b[i]) {
            return .Greater;
        }
        i += 1;
    }
    return .Equal;
}

fn serializedCanonicalCmp(allocator: std.mem.Allocator, v1: CborValue, v2: CborValue): CborOrdering {
    const b1 = encode(allocator, v1) catch {
        return .Equal;
    };
    defer unsafe { allocator.free(b1); }
    const b2 = encode(allocator, v2) catch {
        return .Equal;
    };
    defer unsafe { allocator.free(b2); }
    return compareByteSlicesCanonical(b1, b2);
}

fn cborValueToInteger(v: CborValue): CborInteger? {
    switch (v) {
        .integer => |i| return CborInteger.fromI64(i),
        .uinteger => |u| return CborInteger.fromU64(u),
        else => return null,
    }
}

/// Compares two `CborValue` items using canonical CBOR ordering
/// (`ciborium::value::canonical::cmp_value`), as defined in RFC 7049 Section 3.9
/// and RFC 8949 Section 4.2.3:
///
/// - Shorter canonical byte representations sort earlier.
/// - Equal-length representations are compared byte-wise lexicographically.
@cfg(FEATURE_CBOR_CANONICAL)
pub fn cmpCborValue(allocator: std.mem.Allocator, v1: CborValue, v2: CborValue): CborOrdering {
    if (int1 := cborValueToInteger(v1)) {
        if (int2 := cborValueToInteger(v2)) {
            return int1.canonicalCmp(int2);
        }
    }
    switch (v1) {
        .text => |s1| {
            switch (v2) {
                .text => |s2| return compareByteSlicesCanonical(s1, s2),
                else => return serializedCanonicalCmp(allocator, v1, v2),
            }
        },
        .boolean => |b1| {
            switch (v2) {
                .boolean => |b2| {
                    if (b1 == b2) {
                        return .Equal;
                    }
                    return if (!b1 && b2) .Less else .Greater;
                },
                else => return serializedCanonicalCmp(allocator, v1, v2),
            }
        },
        .null_val => {
            switch (v2) {
                .null_val => return .Equal,
                else => return serializedCanonicalCmp(allocator, v1, v2),
            }
        },
        .tag => |t1| {
            switch (v2) {
                .tag => |t2| {
                    const ord = CborInteger.fromU64(t1.tag).canonicalCmp(CborInteger.fromU64(t2.tag));
                    if (ord != .Equal) {
                        return ord;
                    }
                    return cmpCborValue(allocator, t1.value.*, t2.value.*);
                },
                else => return serializedCanonicalCmp(allocator, v1, v2),
            }
        },
        else => return serializedCanonicalCmp(allocator, v1, v2),
    }
}

/// A `CborValue` wrapper providing canonical `Ord` and `Eq` semantics
/// (`ciborium::value::CanonicalValue`).
@cfg(FEATURE_CBOR_CANONICAL)
pub struct CanonicalValue {
    /// Wrapped CBOR value.
    pub inner: CborValue,

    /// Wrap a `CborValue` as a `CanonicalValue` (`From<Value> for CanonicalValue`).
    pub static fn fromValue(v: CborValue): CanonicalValue {
        return CanonicalValue{ inner: v };
    }

    /// Unwrap into the underlying `CborValue` (`From<CanonicalValue> for Value`).
    pub fn intoValue(): CborValue {
        return _.inner;
    }

    /// Compare canonically with `other` (`Ord::cmp`).
    pub fn cmp(allocator: std.mem.Allocator, other: CanonicalValue): CborOrdering {
        return cmpCborValue(allocator, _.inner, other.inner);
    }

    /// Canonical equality check (`PartialEq::eq`).
    pub fn eql(allocator: std.mem.Allocator, other: CanonicalValue): bool {
        return _.cmp(allocator, other) == .Equal;
    }
}

impl ToCborValue for CanonicalValue {
    pub fn toCborValue(): CborValue {
        return _.inner;
    }
}

// ============================================================================
// `ciborium::value::Value` Inspection & Migrated `implfrom!` (Value) Helpers
// ============================================================================

/// Returns `true` if `v` is a signed or unsigned CBOR integer (`Value::is_integer`).
pub fn cborIsInteger(v: CborValue): bool {
    switch (v) {
        .integer, .uinteger => return true,
        else => return false,
    }
}

/// Extracts a `CborInteger` if `v` is an integer (`Value::as_integer`).
pub fn cborAsInteger(v: CborValue): CborInteger? {
    return cborValueToInteger(v);
}

/// Returns `true` if `v` is a CBOR byte string (`Value::is_bytes`).
pub fn cborIsBytes(v: CborValue): bool {
    switch (v) {
        .bytes => return true,
        else => return false,
    }
}

/// Extracts the byte slice if `v` is a byte string (`Value::as_bytes`).
pub fn cborAsBytes(v: CborValue): ([]const u8)? {
    switch (v) {
        .bytes => |b| return b,
        else => return null,
    }
}

/// Returns `true` if `v` is a CBOR floating-point number (`Value::is_float`).
pub fn cborIsFloat(v: CborValue): bool {
    switch (v) {
        .float_val => return true,
        else => return false,
    }
}

/// Extracts the `f64` value if `v` is a float (`Value::as_float`).
pub fn cborAsFloat(v: CborValue): f64? {
    switch (v) {
        .float_val => |f| return f,
        else => return null,
    }
}

/// Returns `true` if `v` is a CBOR UTF-8 text string (`Value::is_text`).
pub fn cborIsText(v: CborValue): bool {
    switch (v) {
        .text => return true,
        else => return false,
    }
}

/// Extracts the UTF-8 slice if `v` is text (`Value::as_text`).
pub fn cborAsText(v: CborValue): ([]const u8)? {
    switch (v) {
        .text => |s| return s,
        else => return null,
    }
}

/// Returns `true` if `v` is a CBOR boolean (`Value::is_bool`).
pub fn cborIsBool(v: CborValue): bool {
    switch (v) {
        .boolean => return true,
        else => return false,
    }
}

/// Extracts the `bool` value if `v` is a boolean (`Value::as_bool`).
pub fn cborAsBool(v: CborValue): bool? {
    switch (v) {
        .boolean => |b| return b,
        else => return null,
    }
}

/// Returns `true` if `v` is CBOR null (`Value::is_null`).
pub fn cborIsNull(v: CborValue): bool {
    switch (v) {
        .null_val => return true,
        else => return false,
    }
}

/// Returns `true` if `v` is a CBOR tagged item (`Value::is_tag`).
pub fn cborIsTag(v: CborValue): bool {
    switch (v) {
        .tag => return true,
        else => return false,
    }
}

/// Extracts the `CborTag` if `v` is tagged (`Value::as_tag`).
pub fn cborAsTag(v: CborValue): CborTag? {
    switch (v) {
        .tag => |t| return t,
        else => return null,
    }
}

/// Returns `true` if `v` is a CBOR array (`Value::is_array`).
pub fn cborIsArray(v: CborValue): bool {
    switch (v) {
        .array => return true,
        else => return false,
    }
}

/// Extracts the element slice if `v` is an array (`Value::as_array`).
pub fn cborAsArray(v: CborValue): ([]const CborValue)? {
    switch (v) {
        .array => |a| return a,
        else => return null,
    }
}

/// Returns `true` if `v` is a CBOR map (`Value::is_map`).
pub fn cborIsMap(v: CborValue): bool {
    switch (v) {
        .map => return true,
        else => return false,
    }
}

/// Extracts the map entry slice if `v` is a map (`Value::as_map`).
pub fn cborAsMap(v: CborValue): ([]const CborMapEntry)? {
    switch (v) {
        .map => |m| return m,
        else => return null,
    }
}

// ============================================================================
// Migrated `cbor!` Value Builder Macro (`ciborium-0.2.2/src/lib.rs:130`)
// ============================================================================

/// Construct a CBOR `null` value (mirrors `cbor!(null)`).
pub fn cborNull(): CborValue {
    return CborValue{ .null_val = {} };
}

/// Construct a CBOR boolean value (mirrors `cbor!(true)` / `cbor!(false)`).
pub fn cborBool(v: bool): CborValue {
    return CborValue{ .boolean = v };
}

/// Construct a CBOR signed integer value (mirrors `cbor!(-42)`).
pub fn cborInt(v: i64): CborValue {
    return CborValue{ .integer = v };
}

/// Construct a CBOR unsigned integer value (mirrors `cbor!(42)`).
pub fn cborUint(v: u64): CborValue {
    return CborValue{ .uinteger = v };
}

/// Construct a CBOR floating-point value (mirrors `cbor!(3.14)`).
pub fn cborFloat(v: f64): CborValue {
    return CborValue{ .float_val = v };
}

/// Construct a CBOR text value (mirrors `cbor!("hello")`).
pub fn cborText(v: []const u8): CborValue {
    return CborValue{ .text = v };
}

/// Construct a CBOR byte string value (mirrors `cbor!(bytes)`).
pub fn cborBytes(v: []const u8): CborValue {
    return CborValue{ .bytes = v };
}

/// Construct a CBOR array value from a slice (mirrors `cbor!([ ... ])`).
pub fn cborArray(items: []CborValue): CborValue {
    return CborValue{ .array = items };
}

/// Construct a CBOR map value from a slice of entries (mirrors `cbor!({ ... })`).
pub fn cborMap(entries: []CborMapEntry): CborValue {
    return CborValue{ .map = entries };
}

/// Ergonomic builder for constructing CBOR arrays (CP equivalent of `cbor!([ ... ])`).
pub struct CborArrayBuilder {
    /// Accumulated array elements.
    pub items: ManagedVec<CborValue>,
    /// Allocator owning the element buffer.
    pub allocator: std.mem.Allocator,

    /// Begin a new `CborArrayBuilder`.
    pub static fn init(allocator: std.mem.Allocator): CborArrayBuilder {
        return CborArrayBuilder{ items: ManagedVec<CborValue>.init(allocator), allocator: allocator };
    }

    /// Release intermediate storage if `build()` was not called.
    pub fn deinit(*_) {
        _.items.deinit();
    }

    /// Append a `CborValue` element to the array.
    pub fn push(*_, val: CborValue): !void {
        try _.items.push(val);
    }

    /// Append a `null` element.
    pub fn pushNull(*_): !void {
        try _.push(cborNull());
    }

    /// Append a boolean element.
    pub fn pushBool(*_, v: bool): !void {
        try _.push(cborBool(v));
    }

    /// Append a signed integer element.
    pub fn pushInt(*_, v: i64): !void {
        try _.push(cborInt(v));
    }

    /// Append a text element.
    pub fn pushText(*_, v: []const u8): !void {
        try _.push(cborText(v));
    }

    /// Finalize into a `CborValue.array` owning its slice.
    pub fn build(*_): !CborValue {
        let owned: []CborValue = undefined;
        unsafe {
            owned = try _.allocator.dupe(CborValue, _.items.asSlice());
        }
        _.items.deinit();
        return CborValue{ .array = owned };
    }
}

/// Ergonomic builder for constructing CBOR maps (CP equivalent of `cbor!({ k => v, ... })`).
pub struct CborMapBuilder {
    /// Accumulated key-value map entries.
    pub entries: ManagedVec<CborMapEntry>,
    /// Allocator owning the entry buffer.
    pub allocator: std.mem.Allocator,

    /// Begin a new `CborMapBuilder`.
    pub static fn init(allocator: std.mem.Allocator): CborMapBuilder {
        return CborMapBuilder{ entries: ManagedVec<CborMapEntry>.init(allocator), allocator: allocator };
    }

    /// Release intermediate storage if `build()` was not called.
    pub fn deinit(*_) {
        _.entries.deinit();
    }

    /// Insert a `(key, value)` pair into the map.
    pub fn put(*_, key: CborValue, val: CborValue): !void {
        try _.entries.push(CborMapEntry{ key: key, value: val });
    }

    /// Insert a text-keyed entry into the map.
    pub fn putText(*_, key: []const u8, val: CborValue): !void {
        try _.put(cborText(key), val);
    }

    /// Finalize into a `CborValue.map` owning its entry slice.
    pub fn build(*_): !CborValue {
        let owned: []CborMapEntry = undefined;
        unsafe {
            owned = try _.allocator.dupe(CborMapEntry, _.entries.asSlice());
        }
        _.entries.deinit();
        return CborValue{ .map = owned };
    }
}
