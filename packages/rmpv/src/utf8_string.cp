// Owned (`Utf8String`) and borrowed (`Utf8StringRef`) MessagePack string wrappers
// that preserve raw bytes even when payload bytes are not valid UTF-8.
// Reuses `cap:utf8` (SIMD RFC 3629 UTF-8 validation) and `cap:bin` (`bytesEq`).

const std = @import("std");
import { isValidUtf8, decodeCodepoint } from "cap:utf8";
import { bytesEq } from "cap:bin";

/// Details about a UTF-8 validation failure inside a MessagePack string payload.
pub struct Utf8ErrorInfo {
    /// Byte index up to which the input was valid UTF-8.
    valid_up_to: usize,
    /// Length of the invalid byte sequence, or `null` if truncated at EOF.
    error_len: usize?,

    pub fn validUpTo(): usize {
        return _.valid_up_to;
    }

    pub fn errorLen(): usize? {
        return _.error_len;
    }
}

/// Compute the exact first invalid UTF-8 byte offset using `cap:utf8`.
pub fn findUtf8Error(data: []const u8): Utf8ErrorInfo? {
    if (isValidUtf8(data)) {
        return null;
    }
    let i: usize = 0;
    while (i < data.len) {
        if ((data[i] & 0x80) == 0) {
            i += 1;
            continue;
        }
        const d = decodeCodepoint(data, i);
        if (!d.valid) {
            const remaining = data.len - i;
            const err_len: usize? = if (d.len > 0 && d.len <= remaining) d.len else null;
            return Utf8ErrorInfo{
                .valid_up_to = i,
                .error_len = err_len,
            };
        }
        i += d.len;
    }
    return null;
}

/// Owned MessagePack string that is either valid UTF-8 or raw bytes with a recorded UTF-8 error.
/// Mirrors `rmpv::Utf8String` (`pub struct Utf8String { pub s: Result<String, (Vec<u8>, Utf8Error)> }`).
pub struct Utf8String {
    /// Owned heap buffer holding the string bytes.
    data: []u8,
    /// Whether `data` passed RFC 3629 UTF-8 validation.
    valid_utf8: bool,
    /// If `!valid_utf8`, holds the first UTF-8 error offset and length.
    utf8_err: Utf8ErrorInfo?,

    /// Create an empty valid `Utf8String` (zero allocation).
    pub static fn empty(): Utf8String {
        return Utf8String{
            .data = @as([]u8, &.{}),
            .valid_utf8 = true,
            .utf8_err = null,
        };
    }

    /// Create an owned `Utf8String` by copying a known-valid UTF-8 slice.
    pub static fn fromStr(alloc: std.mem.Allocator, s: []const u8): !Utf8String {
        if (s.len == 0) {
            return Utf8String.empty();
        }
        const copy = try unsafe { alloc.dupe(u8, s) };
        const err_info = findUtf8Error(copy);
        return Utf8String{
            .data = copy,
            .valid_utf8 = err_info == null,
            .utf8_err = err_info,
        };
    }

    /// Create an owned `Utf8String` by copying arbitrary bytes and validating UTF-8.
    pub static fn fromBytes(alloc: std.mem.Allocator, raw: []const u8): !Utf8String {
        if (raw.len == 0) {
            return Utf8String.empty();
        }
        const copy = try unsafe { alloc.dupe(u8, raw) };
        const err_info = findUtf8Error(copy);
        return Utf8String{
            .data = copy,
            .valid_utf8 = err_info == null,
            .utf8_err = err_info,
        };
    }

    /// Take ownership of an already-allocated byte slice without copying.
    pub static fn fromOwnedBytes(raw: []u8): Utf8String {
        const err_info = findUtf8Error(raw);
        return Utf8String{
            .data = raw,
            .valid_utf8 = err_info == null,
            .utf8_err = err_info,
        };
    }

    /// Release the underlying heap allocation.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) {
            unsafe { alloc.free(_.data); }
        }
        _.data = @as([]u8, &.{});
        _.valid_utf8 = true;
        _.utf8_err = null;
    }

    /// Deep-clone this `Utf8String` using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): !Utf8String {
        if (_.data.len == 0) {
            return Utf8String.empty();
        }
        const copy = try unsafe { alloc.dupe(u8, _.data) };
        return Utf8String{
            .data = copy,
            .valid_utf8 = _.valid_utf8,
            .utf8_err = _.utf8_err,
        };
    }

    /// Returns `true` if the underlying bytes are valid UTF-8.
    pub fn isStr(): bool {
        return _.valid_utf8;
    }

    /// Returns `true` if the underlying bytes are NOT valid UTF-8.
    pub fn isErr(): bool {
        return !_.valid_utf8;
    }

    /// Returns the UTF-8 error metadata if invalid, or `null` if valid UTF-8.
    pub fn utf8Error(): Utf8ErrorInfo? {
        return _.utf8_err;
    }

    /// Returns the string slice if valid UTF-8, otherwise `null`.
    pub fn asStr(): ([]const u8)? {
        if (!_.valid_utf8) {
            return null;
        }
        return _.data;
    }

    /// Returns the raw byte slice regardless of UTF-8 validity.
    pub fn asBytes(): []const u8 {
        return _.data;
    }

    /// Returns the length in bytes.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Returns `true` if length is 0.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Borrow as a zero-copy `Utf8StringRef`.
    pub fn asRef(): Utf8StringRef {
        return Utf8StringRef{
            .data = _.data,
            .valid_utf8 = _.valid_utf8,
            .utf8_err = _.utf8_err,
        };
    }

    /// Byte-wise equality comparison with another `Utf8String` (reusing SIMD `cap:bin.bytesEq`).
    pub fn eql(other: Utf8String): bool {
        return _.valid_utf8 == other.valid_utf8 && bytesEq(_.data, other.data);
    }

    /// Compare with a plain UTF-8 byte slice.
    pub fn eqlStr(s: []const u8): bool {
        if (!_.valid_utf8) {
            return false;
        }
        return bytesEq(_.data, s);
    }

    /// Compute a 64-bit FNV-1a hash of the string bytes.
    pub fn hash64(): u64 {
        const prime: u64 = 1099511628211;
        let h: u64 = 14695981039346656037;
        for (i of 0.._.data.len) {
            h = (h ^ (_.data[i] as u64)) *% prime;
        }
        return h;
    }
}

/// Borrowed zero-copy MessagePack string view.
/// Mirrors `rmpv::Utf8StringRef<'a>`.
pub struct Utf8StringRef {
    /// Borrowed slice pointing into the source buffer or an owned `Utf8String`.
    data: []const u8,
    /// Whether `data` passed RFC 3629 UTF-8 validation.
    valid_utf8: bool,
    /// If `!valid_utf8`, holds the first UTF-8 error offset and length.
    utf8_err: Utf8ErrorInfo?,

    /// Create an empty `Utf8StringRef`.
    pub static fn empty(): Utf8StringRef {
        return Utf8StringRef{
            .data = @as([]u8, &.{}),
            .valid_utf8 = true,
            .utf8_err = null,
        };
    }

    /// Construct a `Utf8StringRef` from a borrowed byte slice, validating UTF-8 via `cap:utf8`.
    pub static fn fromBytes(raw: []const u8): Utf8StringRef {
        const err_info = findUtf8Error(raw);
        return Utf8StringRef{
            .data = raw,
            .valid_utf8 = err_info == null,
            .utf8_err = err_info,
        };
    }

    /// Construct a `Utf8StringRef` from a borrowed UTF-8 string slice.
    pub static fn fromStr(s: []const u8): Utf8StringRef {
        return Utf8StringRef.fromBytes(s);
    }

    /// Returns `true` if the referenced bytes are valid UTF-8.
    pub fn isStr(): bool {
        return _.valid_utf8;
    }

    /// Returns `true` if the referenced bytes are NOT valid UTF-8.
    pub fn isErr(): bool {
        return !_.valid_utf8;
    }

    /// Returns the UTF-8 error metadata if invalid, or `null` if valid UTF-8.
    pub fn utf8Error(): Utf8ErrorInfo? {
        return _.utf8_err;
    }

    /// Returns the string slice if valid UTF-8, otherwise `null`.
    pub fn asStr(): ([]const u8)? {
        if (!_.valid_utf8) {
            return null;
        }
        return _.data;
    }

    /// Returns the raw byte slice regardless of UTF-8 validity.
    pub fn asBytes(): []const u8 {
        return _.data;
    }

    /// Returns the length in bytes.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Returns `true` if length is 0.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Promote this borrowed view into an owned `Utf8String` using `alloc`.
    pub fn toOwned(alloc: std.mem.Allocator): !Utf8String {
        if (_.data.len == 0) {
            return Utf8String.empty();
        }
        const copy = try unsafe { alloc.dupe(u8, _.data) };
        return Utf8String{
            .data = copy,
            .valid_utf8 = _.valid_utf8,
            .utf8_err = _.utf8_err,
        };
    }

    /// Equality comparison with another `Utf8StringRef`.
    pub fn eql(other: Utf8StringRef): bool {
        return _.valid_utf8 == other.valid_utf8 && bytesEq(_.data, other.data);
    }

    /// Compare with a plain UTF-8 string slice.
    pub fn eqlStr(s: []const u8): bool {
        if (!_.valid_utf8) {
            return false;
        }
        return bytesEq(_.data, s);
    }
}
