// Source: crates.io/bytestring@1.6.1 (https://github.com/actix/actix-net/tree/main/bytestring, MIT OR Apache-2.0) | Upstream LOC: 735 -> CP LOC: 765 (104.1%)

//! # ByteString
//!
//! A UTF-8 encoded immutable string using `Bytes` (from `packages/bytes`) as
//! its zero-copy backing storage.
//!
//! Pure CP 1:1 port of `crates.io/bytestring@1.6.1`, including:
//! - Chunked 64-byte ASCII fast-path UTF-8 validation with exact `Utf8Error`
//!   (`valid_up_to` and `error_len`) reporting.
//! - Zero-copy `slice`, `sliceRange`, `sliceRef`, `splitOff`, `splitTo`,
//!   `splitAt`, `truncate`, and `advance` with strict UTF-8 char-boundary checks.
//! - `FromUtf8Error` preserving the original `Bytes` on validation failure.
//! - JSON string serialization/deserialization mirroring `src/serde.rs`.

const std = @import("std");
import {
    Bytes,
    BytesMut,
    Ordering,
} from "../../bytes/src/index.cp";

pub const UTF8_CHUNK_SIZE: usize = 64;

/// Errors that can occur when attempting to interpret a sequence of `u8` as UTF-8.
///
/// Mirrors `core::str::Utf8Error`.
pub struct Utf8Error {
    pub valid_up_to: usize,
    pub error_len: usize?,

    /// Returns the index in the given byte slice up to which valid UTF-8 was verified.
    pub fn validUpTo(): usize {
        return _.valid_up_to;
    }

    /// Provides more information about the failure:
    /// - `null`: the end of the input was reached unexpectedly.
    /// - `n`: an unexpected byte sequence of length `n` was encountered.
    pub fn errorLen(): usize? {
        return _.error_len;
    }

    /// Equality comparison against another `Utf8Error`.
    pub fn eql(other: Utf8Error): bool {
        if (_.valid_up_to != other.valid_up_to) {
            return false;
        }
        if (_.error_len == null and other.error_len == null) {
            return true;
        }
        if (a := _.error_len) {
            if (b := other.error_len) {
                return a == b;
            }
        }
        return false;
    }

    /// Human-readable error description mirroring Rust `fmt::Display for Utf8Error`.
    pub fn description(): []const u8 {
        if (_.error_len != null) {
            return "invalid utf-8 sequence";
        }
        return "incomplete utf-8 byte sequence";
    }
}

/// An error from `ByteString.fromUtf8` that retains the original `Bytes`.
///
/// Mirrors `bytestring::FromUtf8Error`.
pub struct FromUtf8Error {
    pub bytes: Bytes,
    pub err: Utf8Error,

    /// Returns the original `Bytes` without copying them.
    pub fn intoBytes(): Bytes {
        return _.bytes;
    }

    /// Returns a read-only slice view of the original bytes.
    pub fn asBytes(): []const u8 {
        return _.bytes.asSlice();
    }

    /// Returns details of the UTF-8 validation failure.
    pub fn utf8Error(): Utf8Error {
        return _.err;
    }

    /// Equality comparison against another `FromUtf8Error`.
    pub fn eql(other: FromUtf8Error): bool {
        return _.bytes.eqBytes(other.bytes) and _.err.eql(other.err);
    }

    /// Human-readable error description.
    pub fn description(): []const u8 {
        return _.err.description();
    }
}

/// Result of `ByteString.fromUtf8`, preserving the original `Bytes` on error.
pub union(enum) FromUtf8Result {
    Ok: ByteString,
    Err: FromUtf8Error,

    /// Returns `true` if UTF-8 validation succeeded.
    pub fn isOk(): bool {
        return switch (_) {
            .Ok => true,
            .Err => false,
        };
    }

    /// Returns `true` if UTF-8 validation failed.
    pub fn isErr(): bool {
        return !_.isOk();
    }

    /// Unwraps the `ByteString` or returns `error.InvalidUtf8`.
    pub fn unwrap(): !ByteString {
        return switch (_) {
            .Ok => |s| s,
            .Err => error.InvalidUtf8,
        };
    }

    /// Unwraps the `FromUtf8Error` or returns `error.NotAnError`.
    pub fn unwrapErr(): !FromUtf8Error {
        return switch (_) {
            .Ok => error.NotAnError,
            .Err => |e| e,
        };
    }
}

/// Endpoint of a range, mirroring `core::ops::Bound<usize>`.
pub union(enum) Bound {
    Included: usize,
    Excluded: usize,
    Unbounded: void,
}

/// Range specification for `ByteString.sliceRange`, mirroring `core::ops::RangeBounds<usize>`.
pub struct RangeBounds {
    pub start: Bound,
    pub end: Bound,

    /// Half-open range `start..end`.
    pub static fn range(start: usize, end: usize): RangeBounds {
        return RangeBounds {
            start: Bound { Included: start },
            end: Bound { Excluded: end },
        };
    }

    /// Inclusive range `start..=end`.
    pub static fn rangeInclusive(start: usize, end: usize): RangeBounds {
        return RangeBounds {
            start: Bound { Included: start },
            end: Bound { Included: end },
        };
    }

    /// Open-ended range `start..`.
    pub static fn rangeFrom(start: usize): RangeBounds {
        return RangeBounds {
            start: Bound { Included: start },
            end: Bound { Unbounded: {} },
        };
    }

    /// Range from zero `..end`.
    pub static fn rangeTo(end: usize): RangeBounds {
        return RangeBounds {
            start: Bound { Unbounded: {} },
            end: Bound { Excluded: end },
        };
    }

    /// Range from zero inclusive `..=end`.
    pub static fn rangeToInclusive(end: usize): RangeBounds {
        return RangeBounds {
            start: Bound { Unbounded: {} },
            end: Bound { Included: end },
        };
    }

    /// Full range `..`.
    pub static fn rangeFull(): RangeBounds {
        return RangeBounds {
            start: Bound { Unbounded: {} },
            end: Bound { Unbounded: {} },
        };
    }
}

/// Pair of `ByteString` values returned by `ByteString.splitAt`.
pub struct SplitPair {
    pub first: ByteString,
    pub second: ByteString,
}

/// Returns `true` if all bytes in `slice` are ASCII (`< 0x80`).
pub fn isAsciiSlice(slice: []const u8): bool {
    let i: usize = 0;
    while (i + 8 <= slice.len) {
        const w: u64 = std.mem.readInt(u64, slice[i..][0..8], .little);
        if ((w & 0x8080808080808080) != 0) {
            return false;
        }
        i += 8;
    }
    while (i < slice.len) {
        if ((slice[i] & 0x80) != 0) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Strict RFC 3629 UTF-8 validator returning exact `Utf8Error` (`valid_up_to`, `error_len`).
fn validateUtf8Strict(bytes: []const u8): Utf8Error? {
    let i: usize = 0;
    const n = bytes.len;
    while (i < n) {
        const b0 = bytes[i];
        if (b0 < 0x80) {
            i += 1;
            continue;
        }

        // 2-byte sequence: C2..=DF, 80..=BF
        if (b0 >= 0xC2 and b0 <= 0xDF) {
            if (i + 1 >= n) {
                return Utf8Error { valid_up_to: i, error_len: null };
            }
            const b1 = bytes[i + 1];
            if ((b1 & 0xC0) != 0x80) {
                return Utf8Error { valid_up_to: i, error_len: 1 };
            }
            i += 2;
            continue;
        }

        // 3-byte sequence: E0..=EF
        if (b0 >= 0xE0 and b0 <= 0xEF) {
            if (i + 1 >= n) {
                return Utf8Error { valid_up_to: i, error_len: null };
            }
            const b1 = bytes[i + 1];
            const b1_ok = if (b0 == 0xE0)
                (b1 >= 0xA0 and b1 <= 0xBF)
            else if (b0 == 0xED)
                (b1 >= 0x80 and b1 <= 0x9F)
            else
                ((b1 & 0xC0) == 0x80);
            if (!b1_ok) {
                return Utf8Error { valid_up_to: i, error_len: 1 };
            }
            if (i + 2 >= n) {
                return Utf8Error { valid_up_to: i, error_len: null };
            }
            const b2 = bytes[i + 2];
            if ((b2 & 0xC0) != 0x80) {
                return Utf8Error { valid_up_to: i, error_len: 2 };
            }
            i += 3;
            continue;
        }

        // 4-byte sequence: F0..=F4
        if (b0 >= 0xF0 and b0 <= 0xF4) {
            if (i + 1 >= n) {
                return Utf8Error { valid_up_to: i, error_len: null };
            }
            const b1 = bytes[i + 1];
            const b1_ok = if (b0 == 0xF0)
                (b1 >= 0x90 and b1 <= 0xBF)
            else if (b0 == 0xF4)
                (b1 >= 0x80 and b1 <= 0x8F)
            else
                ((b1 & 0xC0) == 0x80);
            if (!b1_ok) {
                return Utf8Error { valid_up_to: i, error_len: 1 };
            }
            if (i + 2 >= n) {
                return Utf8Error { valid_up_to: i, error_len: null };
            }
            const b2 = bytes[i + 2];
            if ((b2 & 0xC0) != 0x80) {
                return Utf8Error { valid_up_to: i, error_len: 2 };
            }
            if (i + 3 >= n) {
                return Utf8Error { valid_up_to: i, error_len: null };
            }
            const b3 = bytes[i + 3];
            if ((b3 & 0xC0) != 0x80) {
                return Utf8Error { valid_up_to: i, error_len: 3 };
            }
            i += 4;
            continue;
        }

        // Invalid lead byte (0x80..=0xC1, 0xF5..=0xFF)
        return Utf8Error { valid_up_to: i, error_len: 1 };
    }
    return null;
}

/// Validates that `bytes` is valid UTF-8, using a 64-byte chunked ASCII fast path
/// to avoid double-scanning an ASCII prefix before a late non-ASCII byte while
/// preserving exact `Utf8Error` values.
///
/// Mirrors `bytestring::validate_utf8`.
pub fn validateUtf8(bytes: []const u8): Utf8Error? {
    let offset: usize = 0;
    while (offset + UTF8_CHUNK_SIZE <= bytes.len) {
        const chunk = bytes[offset .. offset + UTF8_CHUNK_SIZE];
        if (!isAsciiSlice(chunk)) {
            const tail = bytes[offset..];
            if (err := validateUtf8Strict(tail)) {
                return Utf8Error {
                    valid_up_to: offset + err.valid_up_to,
                    error_len: err.error_len,
                };
            }
            return null;
        }
        offset += UTF8_CHUNK_SIZE;
    }

    const remainder = bytes[offset..];
    if (isAsciiSlice(remainder)) {
        return null;
    }
    if (err := validateUtf8Strict(remainder)) {
        return Utf8Error {
            valid_up_to: offset + err.valid_up_to,
            error_len: err.error_len,
        };
    }
    return null;
}

/// Returns `true` if `idx` lies on a UTF-8 code point boundary within `s`.
pub fn isCharBoundary(s: []const u8, idx: usize): bool {
    return isUtf8CharBoundary(s, idx);
}

fn isUtf8CharBoundary(s: []const u8, idx: usize): bool {
    if (idx == 0 or idx == s.len) {
        return true;
    }
    if (idx > s.len) {
        return false;
    }
    return (s[idx] & 0xC0) != 0x80;
}

/// An immutable UTF-8 encoded string using `Bytes` as its backing storage.
///
/// Mirrors `bytestring::ByteString`.
pub struct ByteString {
    pub inner: Bytes,

    /// Creates a new empty `ByteString`.
    pub static fn new(): ByteString {
        return ByteString { inner: Bytes.new() };
    }

    /// Creates a default (empty) `ByteString`.
    pub static fn default(): ByteString {
        return ByteString.new();
    }

    /// Creates a new `ByteString` from a static UTF-8 string slice without copying.
    pub static fn fromStatic(src: []const u8): ByteString {
        return ByteString { inner: Bytes.fromStatic(src) };
    }

    /// Creates a `ByteString` whose storage remains owned by `owner`.
    pub static fn fromOwner(owner: []const u8): !ByteString {
        if (validateUtf8(owner) != null) {
            return error.InvalidUtf8;
        }
        return ByteString { inner: Bytes.fromOwner(owner) };
    }

    /// Converts `Bytes` to a `ByteString`, retaining the bytes in `FromUtf8Error`
    /// if UTF-8 validation fails.
    pub static fn fromUtf8(bytes: Bytes): FromUtf8Result {
        if (err := validateUtf8(bytes.asSlice())) {
            return FromUtf8Result {
                Err: FromUtf8Error {
                    bytes: bytes,
                    err: err,
                },
            };
        }
        return FromUtf8Result {
            Ok: ByteString { inner: bytes },
        };
    }

    /// Creates a new `ByteString` from `Bytes` without checking UTF-8 validity.
    ///
    /// Caller must ensure `src` contains valid UTF-8.
    pub static fn fromBytesUnchecked(src: Bytes): ByteString {
        return ByteString { inner: src };
    }

    /// Copies a string slice into a `ByteString`, validating UTF-8.
    pub static fn fromStr(value: []const u8): !ByteString {
        if (validateUtf8(value) != null) {
            return error.InvalidUtf8;
        }
        return ByteString { inner: Bytes.copyFromSlice(value) };
    }

    /// Copies a byte slice into a `ByteString`, validating UTF-8.
    /// Mirrors `TryFrom<&[u8]> for ByteString`.
    pub static fn tryFromSlice(value: []const u8): !ByteString {
        if (validateUtf8(value) != null) {
            return error.InvalidUtf8;
        }
        return ByteString { inner: Bytes.copyFromSlice(value) };
    }

    /// Converts `Bytes` into a `ByteString`, returning `error.InvalidUtf8` on failure.
    /// Mirrors `TryFrom<Bytes> for ByteString`.
    pub static fn tryFromBytes(value: Bytes): !ByteString {
        if (validateUtf8(value.asSlice()) != null) {
            return error.InvalidUtf8;
        }
        return ByteString { inner: value };
    }

    /// Freezes a `BytesMut` into a `ByteString`, validating UTF-8.
    /// Mirrors `TryFrom<BytesMut> for ByteString`.
    pub static fn tryFromBytesMut(value: BytesMut): !ByteString {
        const frozen = value.freeze();
        if (validateUtf8(frozen.asSlice()) != null) {
            return error.InvalidUtf8;
        }
        return ByteString { inner: frozen };
    }

    /// Returns the length in bytes.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns `true` if this string has length 0.
    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    /// Returns the string contents as a UTF-8 byte slice.
    pub fn asStr(): []const u8 {
        return _.inner.asSlice();
    }

    /// Returns a copy/view of the underlying `Bytes` handle.
    pub fn asBytes(): Bytes {
        return _.inner;
    }

    /// Returns the underlying bytes as a slice (`AsRef<[u8]>`).
    pub fn asSlice(): []const u8 {
        return _.inner.asSlice();
    }

    /// Unwraps this `ByteString` into the underlying `Bytes` object.
    pub fn intoBytes(): Bytes {
        return _.inner;
    }

    /// Cheaply clones this `ByteString` (O(1) reference/slice clone).
    pub fn clone(): ByteString {
        return ByteString { inner: _.inner.cloneBytes() };
    }

    /// Returns `true` if `idx` is on a UTF-8 code point boundary.
    pub fn isCharBoundary(idx: usize): bool {
        return isUtf8CharBoundary(_.asStr(), idx);
    }

    /// Returns a shared slice for the half-open byte range `start..end`.
    ///
    /// Returns `error.OutOfBounds` if reversed or out of bounds, or
    /// `error.InvalidCharBoundary` if `start` or `end` is not on a UTF-8 boundary.
    pub fn slice(start: usize, end: usize): !ByteString {
        const s = _.asStr();
        if (start > end or end > s.len) {
            return error.OutOfBounds;
        }
        if (!isUtf8CharBoundary(s, start) or !isUtf8CharBoundary(s, end)) {
            return error.InvalidCharBoundary;
        }
        return ByteString { inner: _.inner.slice(start, end) };
    }

    /// Returns a shared slice for a `RangeBounds` specification.
    ///
    /// Mirrors `ByteString::slice(&self, range: impl RangeBounds<usize>)`.
    pub fn sliceRange(range: RangeBounds): !ByteString {
        const start: usize = switch (range.start) {
            .Included => |n| n,
            .Excluded => |n| blk: {
                if (n == std.math.maxInt(usize)) {
                    return error.RangeOverflow;
                }
                break :blk n + 1;
            },
            .Unbounded => 0,
        };

        const end: usize = switch (range.end) {
            .Included => |n| blk: {
                if (n == std.math.maxInt(usize)) {
                    return error.RangeOverflow;
                }
                break :blk n + 1;
            },
            .Excluded => |n| n,
            .Unbounded => _.len(),
        };

        return _.slice(start, end);
    }

    /// Returns a new `ByteString` that is equivalent to the given `subset` sub-slice
    /// derived from this `ByteString` in O(1) time without copying.
    ///
    /// Returns `error.NotASubslice` if `subset` does not point within this string's buffer.
    /// Mirrors `ByteString::slice_ref`.
    pub fn sliceRef(subset: []const u8): !ByteString {
        if (subset.len == 0) {
            return ByteString.new();
        }
        const base = _.asStr();
        if (base.len == 0) {
            return error.NotASubslice;
        }
        const base_addr = unsafe { @intFromPtr(base.ptr) };
        const sub_addr = unsafe { @intFromPtr(subset.ptr) };
        if (sub_addr < base_addr) {
            return error.NotASubslice;
        }
        const offset = sub_addr - base_addr;
        if (offset > base.len or subset.len > base.len - offset) {
            return error.NotASubslice;
        }
        return _.slice(offset, offset + subset.len);
    }

    /// Splits off the suffix at the given byte index, retaining `[0..at]` in place.
    ///
    /// Returns `error.InvalidSplitBoundary` if `at` is out of bounds or not on a
    /// UTF-8 code point boundary.
    pub fn splitOff(*_, at: usize): !ByteString {
        if (!isUtf8CharBoundary(_.asStr(), at)) {
            return error.InvalidSplitBoundary;
        }
        const suffix = _.inner.splitOff(at);
        return ByteString { inner: suffix };
    }

    /// Splits off the prefix `[0..at]`, retaining `[at..len]` in place.
    ///
    /// Returns `error.InvalidSplitBoundary` if `at` is out of bounds or not on a
    /// UTF-8 code point boundary.
    pub fn splitTo(*_, at: usize): !ByteString {
        if (!isUtf8CharBoundary(_.asStr(), at)) {
            return error.InvalidSplitBoundary;
        }
        const prefix = _.inner.splitTo(at);
        return ByteString { inner: prefix };
    }

    /// Divides this `ByteString` into two at `mid`, returning both parts without
    /// mutating the original.
    pub fn splitAt(mid: usize): !SplitPair {
        if (!isUtf8CharBoundary(_.asStr(), mid)) {
            return error.InvalidSplitBoundary;
        }
        let cloned = _.inner.cloneBytes();
        const first = cloned.splitTo(mid);
        return SplitPair {
            first: ByteString { inner: first },
            second: ByteString { inner: cloned },
        };
    }

    /// Retains the first `new_len` bytes. Does nothing if `new_len >= self.len()`.
    ///
    /// Returns `error.InvalidTruncateBoundary` if `new_len` is within the string
    /// and does not fall on a UTF-8 code point boundary.
    pub fn truncate(*_, new_len: usize): !void {
        if (new_len < _.len() and !isUtf8CharBoundary(_.asStr(), new_len)) {
            return error.InvalidTruncateBoundary;
        }
        _.inner.truncate(new_len);
    }

    /// Removes the first `cnt` bytes without copying the remaining contents.
    ///
    /// Returns `error.InvalidAdvanceBoundary` if `cnt` is out of bounds or not on
    /// a UTF-8 code point boundary.
    pub fn advance(*_, cnt: usize): !void {
        if (!isUtf8CharBoundary(_.asStr(), cnt)) {
            return error.InvalidAdvanceBoundary;
        }
        _.inner.advance(cnt);
    }

    /// Equality comparison against another `ByteString`.
    pub fn eql(other: ByteString): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Equality comparison against a string slice (`PartialEq<str>`).
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical ordering against another `ByteString` (`Ord`).
    pub fn cmp(other: ByteString): Ordering {
        return _.inner.cmpBytes(other.inner);
    }

    /// Lexicographical ordering against a string slice.
    pub fn cmpStr(other: []const u8): Ordering {
        return _.inner.cmpSlice(other);
    }

    /// Computes a 64-bit hash of the string contents (`Hash`).
    pub fn hash(): u64 {
        return _.inner.hashBytes();
    }

    /// Returns `true` if the string starts with `prefix`.
    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.inner.asSlice(), prefix);
    }

    /// Returns `true` if the string ends with `suffix`.
    pub fn endsWith(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.inner.asSlice(), suffix);
    }

    /// Returns a trimmed slice view (leading and trailing ASCII whitespace removed).
    pub fn trimSlice(): []const u8 {
        return std.mem.trim(u8, _.asStr(), " \t\r\n");
    }

    /// Returns a zero-copy trimmed `ByteString` using `sliceRef`.
    pub fn trim(): ByteString {
        const sub = _.trimSlice();
        return _.sliceRef(sub) catch ByteString.new();
    }

    /// Returns `true` if `needle` occurs as a substring.
    pub fn contains(needle: []const u8): bool {
        return std.mem.indexOf(u8, _.asStr(), needle) != null;
    }

    /// Allocates an owned copy of the string bytes (`From<ByteString> for String`).
    pub fn toOwnedString(alloc: std.mem.Allocator): ![]u8 {
        return alloc.dupe(u8, _.asStr());
    }

    /// Serializes this `ByteString` as a JSON string literal (mirroring `src/serde.rs`).
    pub fn serializeJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, '"');
        const s = _.asStr();
        for (i of 0..s.len) {
            const c = s[i];
            switch (c) {
                '"' => try out.appendSlice(alloc, "\\\""),
                '\\' => try out.appendSlice(alloc, "\\\\"),
                0x08 => try out.appendSlice(alloc, "\\b"),
                0x0C => try out.appendSlice(alloc, "\\f"),
                '\n' => try out.appendSlice(alloc, "\\n"),
                '\r' => try out.appendSlice(alloc, "\\r"),
                '\t' => try out.appendSlice(alloc, "\\t"),
                else => {
                    if (c < 0x20) {
                        const hex = "0123456789abcdef";
                        const esc: [6]u8 = [
                            '\\',
                            'u',
                            '0',
                            '0',
                            hex[c >> 4],
                            hex[c & 0x0F],
                        ];
                        try out.appendSlice(alloc, &esc);
                    } else {
                        try out.append(alloc, c);
                    }
                },
            }
        }
        try out.append(alloc, '"');
        return out.toOwnedSlice(alloc);
    }

    /// Deserializes a JSON string literal into a `ByteString` (mirroring `src/serde.rs`).
    pub static fn deserializeJson(alloc: std.mem.Allocator, input: []const u8): !ByteString {
        const trimmed = std.mem.trim(u8, input, " \t\r\n");
        if (trimmed.len < 2 or trimmed[0] != '"' or trimmed[trimmed.len - 1] != '"') {
            return error.InvalidJsonString;
        }
        let out = std.ArrayList(u8).empty;
        defer out.deinit(alloc);

        const body = trimmed[1 .. trimmed.len - 1];
        let i: usize = 0;
        while (i < body.len) {
            const c = body[i];
            if (c == '\\') {
                i += 1;
                if (i >= body.len) {
                    return error.InvalidJsonEscape;
                }
                const esc = body[i];
                switch (esc) {
                    '"' => try out.append(alloc, '"'),
                    '\\' => try out.append(alloc, '\\'),
                    '/' => try out.append(alloc, '/'),
                    'b' => try out.append(alloc, 0x08),
                    'f' => try out.append(alloc, 0x0C),
                    'n' => try out.append(alloc, '\n'),
                    'r' => try out.append(alloc, '\r'),
                    't' => try out.append(alloc, '\t'),
                    'u' => {
                        if (i + 4 >= body.len) {
                            return error.InvalidJsonEscape;
                        }
                        const cp = std.fmt.parseInt(u21, body[i + 1 .. i + 5], 16) catch {
                            return error.InvalidJsonEscape;
                        };
                        let utf8_buf: [4]u8 = undefined;
                        const n = std.unicode.utf8Encode(cp, &utf8_buf) catch {
                            return error.InvalidJsonEscape;
                        };
                        try out.appendSlice(alloc, utf8_buf[0..n]);
                        i += 4;
                    },
                    else => return error.InvalidJsonEscape,
                }
                i += 1;
            } else {
                try out.append(alloc, c);
                i += 1;
            }
        }
        return ByteString.tryFromSlice(out.items);
    }
}
