// Fixed-size stack-allocated UTF-8 strings (`StackString`).
// 1:1 port of `kstring/src/stack.rs`.
//
// In Rust, `StackString<const CAPACITY: usize>` is const-generic over CAPACITY <= 255.
// In CP, we provide concrete fixed-capacity variants covering all standard kstring
// inline capacities:
//   - `StackString15` (default aligned inline capacity: 15 bytes)
//   - `StackString22` (`max_inline` capacity: 22 bytes)
//   - `StackString64` (extended 64-byte stack string)
//   - `StackString255` (maximum `Len = u8` capacity: 255 bytes)
// And `StackString` aliases `StackString15` (the default `kstring` inline buffer).

const std = @import("std");
import { CpVec } from "cap:col";
import { Ordering, compareBytes, hashBytes, appendBytes, formatDebugStr } from "./backend.cp";

/// Maximum representable capacity for a `StackString` (`u8::MAX`).
pub const STACK_MAX_CAPACITY: usize = 255;

/// Default aligned inline capacity matching `size_of::<DefaultStr>() - size_of::<u8>()`.
pub const ALIGNED_INLINE_CAPACITY: usize = 15;

/// Maximum inline capacity (`max_inline` feature) matching `size_of::<String>() - 2`.
pub const MAX_INLINE_CAPACITY: usize = 22;

/// Checks whether `index` lies on a valid UTF-8 character boundary in `bytes`.
/// Mirrors `str::is_char_boundary`.
pub fn isCharBoundary(bytes: []const u8, index: usize): bool {
    if (index == 0 || index == bytes.len) {
        return true;
    }
    if (index > bytes.len) {
        return false;
    }
    // Continuation bytes have top two bits 10xxxxxx (0x80..=0xBF).
    return (bytes[index] & 0xC0) != 0x80;
}

/// Validates that `bytes` is well-formed UTF-8.
pub fn isValidUtf8(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) {
        const b0 = bytes[i];
        if (b0 < 0x80) {
            i += 1;
        } else if ((b0 & 0xE0) == 0xC0) {
            if (i + 1 >= bytes.len) return false;
            if ((bytes[i + 1] & 0xC0) != 0x80) return false;
            if (b0 < 0xC2) return false; // overlong
            i += 2;
        } else if ((b0 & 0xF0) == 0xE0) {
            if (i + 2 >= bytes.len) return false;
            if ((bytes[i + 1] & 0xC0) != 0x80 || (bytes[i + 2] & 0xC0) != 0x80) return false;
            i += 3;
        } else if ((b0 & 0xF8) == 0xF0) {
            if (i + 3 >= bytes.len) return false;
            if ((bytes[i + 1] & 0xC0) != 0x80 || (bytes[i + 2] & 0xC0) != 0x80 || (bytes[i + 3] & 0xC0) != 0x80) return false;
            if (b0 > 0xF4) return false;
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

/// Fixed-size stack-allocated string with capacity 15 bytes (default `kstring` inline size).
/// Mirrors `kstring::StackString<15>`.
pub struct StackString15 {
    pub len_byte: u8 = 0;
    pub buf: [15]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];

    /// Creates an empty `StackString15`.
    pub static fn empty(): StackString15 {
        return StackString15 {};
    }

    /// Creates a `StackString15` from `s` if `s.len <= 15`, otherwise returns `null`.
    pub static fn tryNew(s: []const u8): StackString15? {
        if (s.len > ALIGNED_INLINE_CAPACITY) {
            return null;
        }
        let out = StackString15 {};
        let i: usize = 0;
        while (i < s.len) {
            out.buf[i] = s[i];
            i += 1;
        }
        out.len_byte = @as(u8, @intCast(s.len));
        return out;
    }

    /// Creates a `StackString15` from `s`, clamping to capacity if exceeded.
    pub static fn new(s: []const u8): StackString15 {
        const n = if (s.len <= ALIGNED_INLINE_CAPACITY) s.len else ALIGNED_INLINE_CAPACITY;
        let out = StackString15 {};
        let i: usize = 0;
        while (i < n) {
            out.buf[i] = s[i];
            i += 1;
        }
        out.len_byte = @as(u8, @intCast(n));
        return out;
    }

    /// Returns the fixed capacity (15).
    pub fn capacity(): usize {
        return ALIGNED_INLINE_CAPACITY;
    }

    /// Extracts a string slice containing the entire `StackString15`.
    pub fn asStr(): []const u8 {
        return _.buf[0..(@as(usize, @intCast(_.len_byte)))];
    }

    /// Extracts a byte slice containing the entire `StackString15`.
    pub fn asBytes(): []const u8 {
        return _.buf[0..(@as(usize, @intCast(_.len_byte)))];
    }

    /// Extracts a mutable byte slice over the active bytes.
    pub fn asMutBytes(*_): []u8 {
        return _.buf[0..(@as(usize, @intCast(_.len_byte)))];
    }

    /// Returns the byte length.
    pub fn len(): usize {
        return @as(usize, @intCast(_.len_byte));
    }

    /// Returns `true` if this string has length zero.
    pub fn isEmpty(): bool {
        return _.len_byte == 0;
    }

    /// Truncates this string, removing all contents.
    pub fn clear(*_) {
        _.len_byte = 0;
    }

    /// Shortens this string to `new_len` bytes if `new_len <= len()` and
    /// `new_len` is on a UTF-8 character boundary. Returns `true` if truncated.
    pub fn truncate(*_, new_len: usize): bool {
        const cur = @as(usize, @intCast(_.len_byte));
        if (new_len > cur) {
            return true;
        }
        if (!isCharBoundary(_.buf[0..cur], new_len)) {
            return false;
        }
        _.len_byte = @as(u8, @intCast(new_len));
        return true;
    }

    /// Converts ASCII letters to uppercase in-place.
    pub fn makeAsciiUppercase(*_) {
        const cur = @as(usize, @intCast(_.len_byte));
        let i: usize = 0;
        while (i < cur) {
            if (_.buf[i] >= 'a' && _.buf[i] <= 'z') {
                _.buf[i] -= 32;
            }
            i += 1;
        }
    }

    /// Converts ASCII letters to lowercase in-place.
    pub fn makeAsciiLowercase(*_) {
        const cur = @as(usize, @intCast(_.len_byte));
        let i: usize = 0;
        while (i < cur) {
            if (_.buf[i] >= 'A' && _.buf[i] <= 'Z') {
                _.buf[i] += 32;
            }
            i += 1;
        }
    }

    /// Equality against another `StackString15`.
    pub fn eql(other: StackString15): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison against another `StackString15`.
    pub fn cmp(other: StackString15): Ordering {
        return compareBytes(_.asStr(), other.asStr());
    }

    /// Lexicographical comparison against a string slice.
    pub fn cmpStr(other: []const u8): Ordering {
        return compareBytes(_.asStr(), other);
    }

    /// Computes FNV-1a hash.
    pub fn hash(): u64 {
        return hashBytes(_.asStr());
    }

    /// Writes Debug representation to `out`.
    pub fn formatDebug(out: *CpVec<u8>) {
        formatDebugStr(out, _.asStr());
    }

    /// Writes Display representation to `out`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        appendBytes(out, _.asStr());
    }
}

/// Fixed-size stack-allocated string with capacity 22 bytes (`max_inline` capacity).
/// Mirrors `kstring::StackString<22>`.
pub struct StackString22 {
    pub len_byte: u8 = 0;
    pub buf: [22]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];

    /// Creates an empty `StackString22`.
    pub static fn empty(): StackString22 {
        return StackString22 {};
    }

    /// Creates a `StackString22` from `s` if `s.len <= 22`, otherwise returns `null`.
    pub static fn tryNew(s: []const u8): StackString22? {
        if (s.len > MAX_INLINE_CAPACITY) {
            return null;
        }
        let out = StackString22 {};
        let i: usize = 0;
        while (i < s.len) {
            out.buf[i] = s[i];
            i += 1;
        }
        out.len_byte = @as(u8, @intCast(s.len));
        return out;
    }

    /// Creates a `StackString22` from `s`, clamping to capacity if exceeded.
    pub static fn new(s: []const u8): StackString22 {
        const n = if (s.len <= MAX_INLINE_CAPACITY) s.len else MAX_INLINE_CAPACITY;
        let out = StackString22 {};
        let i: usize = 0;
        while (i < n) {
            out.buf[i] = s[i];
            i += 1;
        }
        out.len_byte = @as(u8, @intCast(n));
        return out;
    }

    /// Returns the fixed capacity (22).
    pub fn capacity(): usize {
        return MAX_INLINE_CAPACITY;
    }

    /// Extracts a string slice containing the entire `StackString22`.
    pub fn asStr(): []const u8 {
        return _.buf[0..(@as(usize, @intCast(_.len_byte)))];
    }

    /// Extracts a byte slice containing the entire `StackString22`.
    pub fn asBytes(): []const u8 {
        return _.buf[0..(@as(usize, @intCast(_.len_byte)))];
    }

    /// Extracts a mutable byte slice over the active bytes.
    pub fn asMutBytes(*_): []u8 {
        return _.buf[0..(@as(usize, @intCast(_.len_byte)))];
    }

    /// Returns the byte length.
    pub fn len(): usize {
        return @as(usize, @intCast(_.len_byte));
    }

    /// Returns `true` if this string has length zero.
    pub fn isEmpty(): bool {
        return _.len_byte == 0;
    }

    /// Truncates this string, removing all contents.
    pub fn clear(*_) {
        _.len_byte = 0;
    }

    /// Shortens this string to `new_len` bytes if on a valid UTF-8 boundary.
    pub fn truncate(*_, new_len: usize): bool {
        const cur = @as(usize, @intCast(_.len_byte));
        if (new_len > cur) {
            return true;
        }
        if (!isCharBoundary(_.buf[0..cur], new_len)) {
            return false;
        }
        _.len_byte = @as(u8, @intCast(new_len));
        return true;
    }

    /// Converts ASCII letters to uppercase in-place.
    pub fn makeAsciiUppercase(*_) {
        const cur = @as(usize, @intCast(_.len_byte));
        let i: usize = 0;
        while (i < cur) {
            if (_.buf[i] >= 'a' && _.buf[i] <= 'z') {
                _.buf[i] -= 32;
            }
            i += 1;
        }
    }

    /// Converts ASCII letters to lowercase in-place.
    pub fn makeAsciiLowercase(*_) {
        const cur = @as(usize, @intCast(_.len_byte));
        let i: usize = 0;
        while (i < cur) {
            if (_.buf[i] >= 'A' && _.buf[i] <= 'Z') {
                _.buf[i] += 32;
            }
            i += 1;
        }
    }

    /// Equality against another `StackString22`.
    pub fn eql(other: StackString22): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison.
    pub fn cmp(other: StackString22): Ordering {
        return compareBytes(_.asStr(), other.asStr());
    }

    /// Lexicographical comparison against a string slice.
    pub fn cmpStr(other: []const u8): Ordering {
        return compareBytes(_.asStr(), other);
    }

    /// Computes FNV-1a hash.
    pub fn hash(): u64 {
        return hashBytes(_.asStr());
    }

    /// Writes Debug representation to `out`.
    pub fn formatDebug(out: *CpVec<u8>) {
        formatDebugStr(out, _.asStr());
    }

    /// Writes Display representation to `out`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        appendBytes(out, _.asStr());
    }
}

/// Fixed-size stack-allocated string with capacity 64 bytes.
/// Mirrors `kstring::StackString<64>`.
pub struct StackString64 {
    pub len_byte: u8 = 0;
    pub buf: [64]u8 = [0; 64];

    /// Creates an empty `StackString64`.
    pub static fn empty(): StackString64 {
        return StackString64 {};
    }

    /// Creates a `StackString64` from `s` if `s.len <= 64`, otherwise returns `null`.
    pub static fn tryNew(s: []const u8): StackString64? {
        if (s.len > 64) {
            return null;
        }
        let out = StackString64 {};
        let i: usize = 0;
        while (i < s.len) {
            out.buf[i] = s[i];
            i += 1;
        }
        out.len_byte = @as(u8, @intCast(s.len));
        return out;
    }

    /// Creates a `StackString64` from `s`, clamping to capacity if exceeded.
    pub static fn new(s: []const u8): StackString64 {
        const n = if (s.len <= 64) s.len else 64;
        let out = StackString64 {};
        let i: usize = 0;
        while (i < n) {
            out.buf[i] = s[i];
            i += 1;
        }
        out.len_byte = @as(u8, @intCast(n));
        return out;
    }

    /// Returns the fixed capacity (64).
    pub fn capacity(): usize {
        return 64;
    }

    /// Extracts a string slice containing the entire `StackString64`.
    pub fn asStr(): []const u8 {
        return _.buf[0..(@as(usize, @intCast(_.len_byte)))];
    }

    /// Extracts a byte slice.
    pub fn asBytes(): []const u8 {
        return _.buf[0..(@as(usize, @intCast(_.len_byte)))];
    }

    /// Returns the byte length.
    pub fn len(): usize {
        return @as(usize, @intCast(_.len_byte));
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.len_byte == 0;
    }

    /// Clears all contents.
    pub fn clear(*_) {
        _.len_byte = 0;
    }

    /// Shortens this string to `new_len` bytes if on a valid UTF-8 boundary.
    pub fn truncate(*_, new_len: usize): bool {
        const cur = @as(usize, @intCast(_.len_byte));
        if (new_len > cur) return true;
        if (!isCharBoundary(_.buf[0..cur], new_len)) return false;
        _.len_byte = @as(u8, @intCast(new_len));
        return true;
    }

    /// Equality against another `StackString64`.
    pub fn eql(other: StackString64): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison.
    pub fn cmp(other: StackString64): Ordering {
        return compareBytes(_.asStr(), other.asStr());
    }

    /// Computes FNV-1a hash.
    pub fn hash(): u64 {
        return hashBytes(_.asStr());
    }

    /// Writes Debug representation to `out`.
    pub fn formatDebug(out: *CpVec<u8>) {
        formatDebugStr(out, _.asStr());
    }

    /// Writes Display representation to `out`.
    pub fn formatDisplay(out: *CpVec<u8>) {
        appendBytes(out, _.asStr());
    }
}

/// Fixed-size stack-allocated string with maximum `u8` capacity (255 bytes).
/// Mirrors `kstring::StackString<255>`.
pub struct StackString255 {
    pub len_byte: u8 = 0;
    pub buf: [255]u8 = [0; 255];

    /// Creates an empty `StackString255`.
    pub static fn empty(): StackString255 {
        return StackString255 {};
    }

    /// Creates a `StackString255` from `s` if `s.len <= 255`, otherwise returns `null`.
    pub static fn tryNew(s: []const u8): StackString255? {
        if (s.len > STACK_MAX_CAPACITY) {
            return null;
        }
        let out = StackString255 {};
        let i: usize = 0;
        while (i < s.len) {
            out.buf[i] = s[i];
            i += 1;
        }
        out.len_byte = @as(u8, @intCast(s.len));
        return out;
    }

    /// Creates a `StackString255` from `s`, clamping to capacity if exceeded.
    pub static fn new(s: []const u8): StackString255 {
        const n = if (s.len <= STACK_MAX_CAPACITY) s.len else STACK_MAX_CAPACITY;
        let out = StackString255 {};
        let i: usize = 0;
        while (i < n) {
            out.buf[i] = s[i];
            i += 1;
        }
        out.len_byte = @as(u8, @intCast(n));
        return out;
    }

    /// Returns the fixed capacity (255).
    pub fn capacity(): usize {
        return STACK_MAX_CAPACITY;
    }

    /// Extracts a string slice containing the entire `StackString255`.
    pub fn asStr(): []const u8 {
        return _.buf[0..(@as(usize, @intCast(_.len_byte)))];
    }

    /// Returns the byte length.
    pub fn len(): usize {
        return @as(usize, @intCast(_.len_byte));
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.len_byte == 0;
    }

    /// Clears all contents.
    pub fn clear(*_) {
        _.len_byte = 0;
    }

    /// Shortens this string to `new_len` bytes if on a valid UTF-8 boundary.
    pub fn truncate(*_, new_len: usize): bool {
        const cur = @as(usize, @intCast(_.len_byte));
        if (new_len > cur) return true;
        if (!isCharBoundary(_.buf[0..cur], new_len)) return false;
        _.len_byte = @as(u8, @intCast(new_len));
        return true;
    }

    /// Equality against another `StackString255`.
    pub fn eql(other: StackString255): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Equality against a string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographical comparison.
    pub fn cmp(other: StackString255): Ordering {
        return compareBytes(_.asStr(), other.asStr());
    }

    /// Computes FNV-1a hash.
    pub fn hash(): u64 {
        return hashBytes(_.asStr());
    }
}

/// Default `StackString` alias (15-byte aligned inline capacity).
pub type StackString = StackString15;

/// Max-inline `StackString` alias (22-byte capacity).
pub type MaxStackString = StackString22;
