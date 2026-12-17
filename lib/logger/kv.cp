// Source: crates.io/log v0.4.29 (https://github.com/rust-lang/log)
// 1:1 CP port of `log::kv` (`Error`, `Key`, `ToKey`, `Value`, `ToValue`,
// `VisitValue`, `Source`, `VisitSource`, `Visitor`, and all 8 kv `macro_rules!`:
// `impl_to_value_primitive!`, `impl_to_value_nonzero_primitive!`,
// `impl_value_to_primitive!`, `as_debug!`, `as_display!`, `as_error!`,
// `as_serde!`, `as_sval!`).

const std = @import("std");

/// Compile-time feature gate mirroring `#[cfg(feature = "kv")]`.
const FEATURE_KV: bool = true;

/// Compile-time feature gate mirroring `#[cfg(feature = "kv_std")]`.
const FEATURE_KV_STD: bool = true;

/// Compile-time feature gate mirroring `#[cfg(feature = "kv_serde")]`.
const FEATURE_KV_SERDE: bool = true;

/// Compile-time feature gate mirroring `#[cfg(feature = "kv_sval")]`.
const FEATURE_KV_SVAL: bool = true;

// ============================================================================
// `log::kv::Error` (`log-0.4.29/src/kv/error.rs`)
// ============================================================================

/// Internal discriminant for `kv::Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ErrorKind: u8 {
    /// Static message error (`Inner::Msg`).
    Msg = 0,
    /// Formatting error (`Inner::Fmt`).
    Fmt = 1,
    /// Boxed standard error (`Inner::Boxed`, gated on `kv_std`).
    Boxed = 2,
    /// Value inspection error (`Inner::Value`).
    Value = 3,
}

/// An error encountered while working with structured key-value data (`log::kv::Error`).
@cfg(FEATURE_KV)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Error {
    /// Error discriminant.
    pub kind: ErrorKind = .Msg,
    /// Human-readable error message.
    pub message: []const u8 = "",

    /// Create an error from a static message (`Error::msg`).
    pub static fn msg(text: []const u8): Error {
        return Error{ kind: .Msg, message: text };
    }

    /// Create a formatting error (`From<fmt::Error> for Error`).
    pub static fn fmtError(): Error {
        return Error{ kind: .Fmt, message: "formatting error" };
    }

    /// Create an error from a standard error message (`Error::boxed`).
    @cfg(FEATURE_KV_STD)
    pub static fn boxed(text: []const u8): Error {
        return Error{ kind: .Boxed, message: text };
    }

    /// Create an error from a value inspection failure (`Error::from_value`).
    pub static fn fromValue(text: []const u8): Error {
        return Error{ kind: .Value, message: text };
    }

    /// Returns `true` if this error originated from a static message.
    pub fn isMsg(): bool {
        return _.kind == .Msg;
    }

    /// Returns `true` if this error originated from `fmt::Error`.
    pub fn isFmt(): bool {
        return _.kind == .Fmt;
    }

    /// Returns `true` if this error wraps a boxed standard error.
    pub fn isBoxed(): bool {
        return _.kind == .Boxed;
    }

    /// Returns the human-readable error message.
    pub fn asStr(): []const u8 {
        return _.message;
    }
}

// ============================================================================
// `log::kv::Key` & `ToKey` (`log-0.4.29/src/kv/key.rs`)
// ============================================================================

/// A key in a structured key-value pair (`log::kv::Key<'k>`).
@cfg(FEATURE_KV)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Key {
    /// Underlying UTF-8 key string slice.
    pub key: []const u8 = "",

    /// Get a `Key` from a borrowed string slice (`Key::from_str`).
    pub static fn fromStr(s: []const u8): Key {
        return Key{ key: s };
    }

    /// Get a borrowed string from this key (`Key::as_str`).
    pub fn asStr(): []const u8 {
        return _.key;
    }

    /// Try to get a borrowed string for the lifetime of the key (`Key::to_borrowed_str`).
    pub fn toBorrowedStr(): ([]const u8)? {
        return _.key;
    }

    /// Returns the byte length of the key string.
    pub fn len(): usize {
        return _.key.len;
    }

    /// Returns `true` if the key string is empty.
    pub fn isEmpty(): bool {
        return _.key.len == 0;
    }

    /// Compares two keys for byte-wise equality.
    pub fn eql(other: Key): bool {
        return std.mem.eql(u8, _.key, other.key);
    }
}

/// A type that can be converted into a `Key` (`log::kv::ToKey`).
@cfg(FEATURE_KV)
pub trait ToKey {
    /// Perform the conversion into a `Key`.
    fn toKey(): Key;
}

impl ToKey for Key {
    pub fn toKey(): Key {
        return Key{ key: _.key };
    }
}

// ============================================================================
// `log::kv::Value`, `ToValue`, `VisitValue` (`log-0.4.29/src/kv/value.rs`)
// ============================================================================

/// Discriminant tag for the structured datum stored inside `Value`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ValueKind: u8 {
    /// Explicit null / absent value (`Value::null`).
    Null = 0,
    /// Boolean value (`bool`).
    Bool = 1,
    /// Signed 64-bit integer (`i64`).
    I64 = 2,
    /// Unsigned 64-bit integer (`u64`).
    U64 = 3,
    /// Signed 128-bit integer (`i128`).
    I128 = 4,
    /// Unsigned 128-bit integer (`u128`).
    U128 = 5,
    /// 64-bit IEEE-754 floating-point number (`f64`).
    F64 = 6,
    /// Unicode scalar value (`u21` / `char`).
    Char = 7,
    /// Borrowed UTF-8 string slice (`&str`).
    Str = 8,
    /// Value captured via `Debug` formatting (`as_debug!`).
    Debug = 9,
    /// Value captured via `Display` formatting (`as_display!`).
    Display = 10,
    /// Value captured via `std::error::Error` (`as_error!`).
    Error = 11,
    /// Value captured via `serde::Serialize` (`as_serde!`).
    Serde = 12,
    /// Value captured via `sval::Value` (`as_sval!`).
    Sval = 13,
}

/// A value in a structured key-value pair (`log::kv::Value<'v>`).
///
/// Values are an anonymous bag containing a typed structured datum (null,
/// boolean, signed/unsigned integers up to 128 bits, floats, chars, strings,
/// errors, or formatted debug/display/serde/sval captures).
@cfg(FEATURE_KV)
@[Copy, Clone, PartialEq, Debug]
pub struct Value {
    /// Discriminant describing the active payload field.
    pub kind: ValueKind = .Null,
    /// Boolean payload when `kind == .Bool`.
    pub bool_val: bool = false,
    /// Signed 64-bit payload when `kind == .I64`.
    pub i64_val: i64 = 0,
    /// Unsigned 64-bit payload when `kind == .U64`.
    pub u64_val: u64 = 0,
    /// Signed 128-bit payload when `kind == .I128`.
    pub i128_val: i128 = 0,
    /// Unsigned 128-bit payload when `kind == .U128`.
    pub u128_val: u128 = 0,
    /// Floating-point payload when `kind == .F64`.
    pub f64_val: f64 = 0.0,
    /// Unicode codepoint payload when `kind == .Char`.
    pub char_val: u21 = 0,
    /// String / formatted payload for `.Str`, `.Debug`, `.Display`, `.Error`, `.Serde`, `.Sval`.
    pub str_val: []const u8 = "",

    /// Construct an explicit null value (`Value::null`).
    pub static fn nullVal(): Value {
        return Value{ kind: .Null };
    }

    // ------------------------------------------------------------------------
    // Migrated `impl_to_value_primitive!` (`log-0.4.29/src/kv/value.rs:288`)
    // ------------------------------------------------------------------------

    /// Capture a `bool` (`From<bool> for Value`).
    pub static fn fromBool(v: bool): Value {
        return Value{ kind: .Bool, bool_val: v };
    }

    /// Capture a `u8`.
    pub static fn fromU8(v: u8): Value {
        return Value{ kind: .U64, u64_val: v as u64 };
    }

    /// Capture a `u16`.
    pub static fn fromU16(v: u16): Value {
        return Value{ kind: .U64, u64_val: v as u64 };
    }

    /// Capture a `u32`.
    pub static fn fromU32(v: u32): Value {
        return Value{ kind: .U64, u64_val: v as u64 };
    }

    /// Capture a `u64`.
    pub static fn fromU64(v: u64): Value {
        return Value{ kind: .U64, u64_val: v };
    }

    /// Capture a `usize`.
    pub static fn fromUsize(v: usize): Value {
        return Value{ kind: .U64, u64_val: v as u64 };
    }

    /// Capture a `u128`.
    pub static fn fromU128(v: u128): Value {
        return Value{ kind: .U128, u128_val: v };
    }

    /// Capture an `i8`.
    pub static fn fromI8(v: i8): Value {
        return Value{ kind: .I64, i64_val: v as i64 };
    }

    /// Capture an `i16`.
    pub static fn fromI16(v: i16): Value {
        return Value{ kind: .I64, i64_val: v as i64 };
    }

    /// Capture an `i32`.
    pub static fn fromI32(v: i32): Value {
        return Value{ kind: .I64, i64_val: v as i64 };
    }

    /// Capture an `i64`.
    pub static fn fromI64(v: i64): Value {
        return Value{ kind: .I64, i64_val: v };
    }

    /// Capture an `isize`.
    pub static fn fromIsize(v: isize): Value {
        return Value{ kind: .I64, i64_val: v as i64 };
    }

    /// Capture an `i128`.
    pub static fn fromI128(v: i128): Value {
        return Value{ kind: .I128, i128_val: v };
    }

    /// Capture an `f32`.
    pub static fn fromF32(v: f32): Value {
        return Value{ kind: .F64, f64_val: v as f64 };
    }

    /// Capture an `f64`.
    pub static fn fromF64(v: f64): Value {
        return Value{ kind: .F64, f64_val: v };
    }

    /// Capture a Unicode scalar `char`.
    pub static fn fromChar(v: u21): Value {
        return Value{ kind: .Char, char_val: v };
    }

    /// Capture a borrowed UTF-8 string slice.
    pub static fn fromStr(v: []const u8): Value {
        return Value{ kind: .Str, str_val: v };
    }

    // ------------------------------------------------------------------------
    // Migrated `impl_to_value_nonzero_primitive!` (`log-0.4.29/src/kv/value.rs:312`)
    // ------------------------------------------------------------------------

    /// Capture a non-zero `u64` (returns `nullVal` if `v == 0`).
    pub static fn fromNonZeroU64(v: u64): Value {
        if (v == 0) {
            return Value.nullVal();
        }
        return Value.fromU64(v);
    }

    /// Capture a non-zero `i64` (returns `nullVal` if `v == 0`).
    pub static fn fromNonZeroI64(v: i64): Value {
        if (v == 0) {
            return Value.nullVal();
        }
        return Value.fromI64(v);
    }

    /// Capture a non-zero `usize` (returns `nullVal` if `v == 0`).
    pub static fn fromNonZeroUsize(v: usize): Value {
        if (v == 0) {
            return Value.nullVal();
        }
        return Value.fromUsize(v);
    }

    // ------------------------------------------------------------------------
    // Capture constructors (`Value::from_debug`, `from_display`, `from_dyn_error`,
    // `from_serde`, `from_sval`)
    // ------------------------------------------------------------------------

    /// Capture a `Debug`-formatted representation (`Value::from_debug`).
    pub static fn fromDebug(repr: []const u8): Value {
        return Value{ kind: .Debug, str_val: repr };
    }

    /// Capture a `Display`-formatted representation (`Value::from_display`).
    pub static fn fromDisplay(repr: []const u8): Value {
        return Value{ kind: .Display, str_val: repr };
    }

    /// Capture an error description (`Value::from_dyn_error`).
    @cfg(FEATURE_KV_STD)
    pub static fn fromDynError(msg: []const u8): Value {
        return Value{ kind: .Error, str_val: msg };
    }

    /// Capture a `serde`-serialized representation (`Value::from_serde`).
    @cfg(FEATURE_KV_SERDE)
    pub static fn fromSerde(repr: []const u8): Value {
        return Value{ kind: .Serde, str_val: repr };
    }

    /// Capture an `sval`-streamed representation (`Value::from_sval`).
    @cfg(FEATURE_KV_SVAL)
    pub static fn fromSval(repr: []const u8): Value {
        return Value{ kind: .Sval, str_val: repr };
    }

    // ------------------------------------------------------------------------
    // Migrated `impl_value_to_primitive!` (`log-0.4.29/src/kv/value.rs:336`)
    // ------------------------------------------------------------------------

    /// Returns `true` if this value is `ValueKind.Null`.
    pub fn isNull(): bool {
        return _.kind == .Null;
    }

    /// Try to extract a `bool` (`Value::to_bool`).
    pub fn toBool(): bool? {
        if (_.kind == .Bool) {
            return _.bool_val;
        }
        return null;
    }

    /// Try to extract a `u64` (`Value::to_u64`).
    pub fn toU64(): u64? {
        if (_.kind == .U64) {
            return _.u64_val;
        }
        if (_.kind == .I64 && _.i64_val >= 0) {
            return _.i64_val as u64;
        }
        if (_.kind == .U128 && _.u128_val <= 18446744073709551615) {
            return _.u128_val as u64;
        }
        return null;
    }

    /// Try to extract an `i64` (`Value::to_i64`).
    pub fn toI64(): i64? {
        if (_.kind == .I64) {
            return _.i64_val;
        }
        if (_.kind == .U64 && _.u64_val <= 9223372036854775807) {
            return _.u64_val as i64;
        }
        if (_.kind == .I128 &&
            _.i128_val >= -9223372036854775808 &&
            _.i128_val <= 9223372036854775807)
        {
            return _.i128_val as i64;
        }
        return null;
    }

    /// Try to extract a `u128` (`Value::to_u128`).
    pub fn toU128(): u128? {
        if (_.kind == .U128) {
            return _.u128_val;
        }
        if (_.kind == .U64) {
            return _.u64_val as u128;
        }
        if (_.kind == .I64 && _.i64_val >= 0) {
            return _.i64_val as u128;
        }
        if (_.kind == .I128 && _.i128_val >= 0) {
            return _.i128_val as u128;
        }
        return null;
    }

    /// Try to extract an `i128` (`Value::to_i128`).
    pub fn toI128(): i128? {
        if (_.kind == .I128) {
            return _.i128_val;
        }
        if (_.kind == .I64) {
            return _.i64_val as i128;
        }
        if (_.kind == .U64) {
            return _.u64_val as i128;
        }
        return null;
    }

    /// Try to extract an `f64` (`Value::to_f64`).
    pub fn toF64(): f64? {
        if (_.kind == .F64) {
            return _.f64_val;
        }
        if (_.kind == .I64) {
            return @floatFromInt(_.i64_val);
        }
        if (_.kind == .U64) {
            return @floatFromInt(_.u64_val);
        }
        return null;
    }

    /// Try to extract a `char` (`Value::to_char`).
    pub fn toChar(): u21? {
        if (_.kind == .Char) {
            return _.char_val;
        }
        return null;
    }

    /// Try to extract a borrowed UTF-8 string slice (`Value::to_borrowed_str`).
    pub fn toBorrowedStr(): ([]const u8)? {
        if (_.kind == .Str) {
            return _.str_val;
        }
        return null;
    }

    /// Try to extract an error message if captured via `fromDynError` (`Value::to_borrowed_error`).
    @cfg(FEATURE_KV_STD)
    pub fn toBorrowedError(): ([]const u8)? {
        if (_.kind == .Error) {
            return _.str_val;
        }
        return null;
    }
}

/// A type that can be converted into a `Value` (`log::kv::ToValue`).
@cfg(FEATURE_KV)
pub trait ToValue {
    /// Perform the conversion into a `Value`.
    fn toValue(): Value;
}

impl ToValue for Value {
    pub fn toValue(): Value {
        return _;
    }
}

/// A visitor for inspecting the typed contents of a `Value` (`log::kv::VisitValue`).
@cfg(FEATURE_KV)
pub trait VisitValue {
    /// Visit an untyped fallback `Value`.
    fn visitAny(*_, value: Value): bool;

    /// Visit an explicit `null` value.
    fn visitNull(*_): bool;

    /// Visit a `u64` value.
    fn visitU64(*_, value: u64): bool;

    /// Visit an `i64` value.
    fn visitI64(*_, value: i64): bool;

    /// Visit a `u128` value.
    fn visitU128(*_, value: u128): bool;

    /// Visit an `i128` value.
    fn visitI128(*_, value: i128): bool;

    /// Visit an `f64` value.
    fn visitF64(*_, value: f64): bool;

    /// Visit a `bool` value.
    fn visitBool(*_, value: bool): bool;

    /// Visit a borrowed UTF-8 string slice.
    fn visitStr(*_, value: []const u8): bool;

    /// Visit a Unicode scalar value.
    fn visitChar(*_, value: u21): bool;

    /// Visit an error message value.
    fn visitError(*_, msg: []const u8): bool;
}

// ============================================================================
// Migrated Capture Macros: `as_debug!`, `as_display!`, `as_error!`,
// `as_serde!`, `as_sval!` (`log-0.4.29/src/kv/value.rs:1129-1175`)
// ============================================================================

/// Capture a value using its `Debug` representation (migrated `as_debug!`).
pub fn asDebug(repr: []const u8): Value {
    return Value.fromDebug(repr);
}

/// Capture a value using its `Display` representation (migrated `as_display!`).
pub fn asDisplay(repr: []const u8): Value {
    return Value.fromDisplay(repr);
}

/// Capture a value using its `Error` representation (migrated `as_error!`).
@cfg(FEATURE_KV_STD)
pub fn asError(msg: []const u8): Value {
    return Value.fromDynError(msg);
}

/// Capture a value using its `serde` representation (migrated `as_serde!`).
@cfg(FEATURE_KV_SERDE)
pub fn asSerde(repr: []const u8): Value {
    return Value.fromSerde(repr);
}

/// Capture a value using its `sval` representation (migrated `as_sval!`).
@cfg(FEATURE_KV_SVAL)
pub fn asSval(repr: []const u8): Value {
    return Value.fromSval(repr);
}

// ============================================================================
// `log::kv::Source`, `VisitSource`, `Visitor` (`log-0.4.29/src/kv/source.rs`)
// ============================================================================

/// A single structured `(Key, Value)` pair.
@cfg(FEATURE_KV)
@[Copy, Clone, PartialEq, Debug]
pub struct KvPair {
    /// Structured key.
    pub key: Key,
    /// Structured value.
    pub value: Value,

    /// Construct a `KvPair` from a string key and `Value`.
    pub static fn new(key_str: []const u8, value: Value): KvPair {
        return KvPair{
            key: Key.fromStr(key_str),
            value: value,
        };
    }
}

/// A push-based visitor for enumerating key-value pairs in a `Source`
/// (`log::kv::VisitSource<'kvs>`).
@cfg(FEATURE_KV)
pub trait VisitSource {
    /// Receive the next `(key, value)` pair; return `false` to stop early.
    fn visitPair(*_, key: Key, value: Value): bool;
}

/// Legacy structured key-value visitor trait (`log::kv::Visitor<'kvs>`).
@cfg(FEATURE_KV)
pub trait Visitor {
    /// Receive the next `(key, value)` pair; return `false` to stop early.
    fn visitPair(*_, key: Key, value: Value): bool;
}

/// A source of structured key-value pairs (`log::kv::Source`).
///
/// The source may be a single pair, a slice of pairs, or a filter over pairs.
@cfg(FEATURE_KV)
pub trait KvSource {
    /// Get the value for a given `key`, or `null` if not present (`Source::get`).
    fn get(key: Key): Value?;

    /// Count the number of key-value pairs in this source (`Source::count`).
    fn count(): usize;
}

impl KvSource for KvPair {
    pub fn get(key: Key): Value? {
        if (_.key.eql(key)) {
            return _.value;
        }
        return null;
    }

    pub fn count(): usize {
        return 1;
    }
}

/// A slice-backed `Source` of structured key-value pairs.
@cfg(FEATURE_KV)
@[Copy, Clone, Debug]
pub struct KvSliceSource {
    /// Slice of `(Key, Value)` entries.
    pub pairs: []const KvPair = &.{},

    /// Construct an empty `KvSliceSource`.
    pub static fn empty(): KvSliceSource {
        return KvSliceSource{ pairs: &.{} };
    }

    /// Construct a `KvSliceSource` over an existing slice of `KvPair`.
    pub static fn fromSlice(pairs: []const KvPair): KvSliceSource {
        return KvSliceSource{ pairs: pairs };
    }

    /// Returns `true` if the source contains zero key-value pairs.
    pub fn isEmpty(): bool {
        return _.pairs.len == 0;
    }

    /// Looks up a key by raw string name.
    pub fn getStr(name: []const u8): Value? {
        return _.get(Key.fromStr(name));
    }
}

impl KvSource for KvSliceSource {
    pub fn get(key: Key): Value? {
        let i: usize = 0;
        while (i < _.pairs.len) {
            if (_.pairs[i].key.eql(key)) {
                return _.pairs[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn count(): usize {
        return _.pairs.len;
    }
}

/// A counting visitor implementing both `VisitSource` and `Visitor`.
@cfg(FEATURE_KV)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct KvCountVisitor {
    /// Total number of key-value pairs visited so far.
    pub total: usize = 0,

    /// Construct a zeroed `KvCountVisitor`.
    pub static fn new(): KvCountVisitor {
        return KvCountVisitor{ total: 0 };
    }
}

impl VisitSource for KvCountVisitor {
    pub fn visitPair(*_, key: Key, value: Value): bool {
        * = key;
        * = value;
        _.total += 1;
        return true;
    }
}

impl Visitor for KvCountVisitor {
    pub fn visitPair(*_, key: Key, value: Value): bool {
        * = key;
        * = value;
        _.total += 1;
        return true;
    }
}

/// A lookup visitor that finds the first `Value` matching `target_key`.
@cfg(FEATURE_KV)
@[Copy, Clone, PartialEq, Debug]
pub struct KvFindVisitor {
    /// Key being searched for.
    pub target_key: Key,
    /// First matched value, or `null` if not found.
    pub found: Value? = null,

    /// Construct a `KvFindVisitor` searching for `key`.
    pub static fn new(key: Key): KvFindVisitor {
        return KvFindVisitor{ target_key: key, found: null };
    }
}

impl VisitSource for KvFindVisitor {
    pub fn visitPair(*_, key: Key, value: Value): bool {
        if (_.target_key.eql(key)) {
            _.found = value;
            return false;
        }
        return true;
    }
}

impl Visitor for KvFindVisitor {
    pub fn visitPair(*_, key: Key, value: Value): bool {
        if (_.target_key.eql(key)) {
            _.found = value;
            return false;
        }
        return true;
    }
}
