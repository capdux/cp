// Case-insensitive string types (`UncasedStr` and `Uncased`) used by Figment
// for Profile names and Environment variable key matching.
// Reuses `cap:ascii` for SIMD-accelerated ASCII case-insensitive comparison.

const std = @import("std");
import { eqIgnoreCase, toLowerByte, toUpperByte, trim } from "cap:ascii";

/// Ordering result for case-insensitive comparisons.
pub enum CaseOrder {
    Less,
    Equal,
    Greater,
}

/// Returns `true` if `a` and `b` are ASCII case-insensitively equal.
pub fn uncasedEq(a: []const u8, b: []const u8): bool {
    return eqIgnoreCase(a, b);
}

/// Compares `a` and `b` lexicographically ignoring ASCII case.
pub fn uncasedCmp(a: []const u8, b: []const u8): CaseOrder {
    const min_len: usize = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        const ca: u8 = toLowerByte(a[i]);
        const cb: u8 = toLowerByte(b[i]);
        if (ca < cb) return .Less;
        if (ca > cb) return .Greater;
    }
    if (a.len < b.len) return .Less;
    if (a.len > b.len) return .Greater;
    return .Equal;
}

/// Returns `true` if `haystack` ASCII case-insensitively starts with `prefix`.
pub fn uncasedStartsWith(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) return false;
    return eqIgnoreCase(haystack[0..prefix.len], prefix);
}

/// Returns `true` if `haystack` ASCII case-insensitively ends with `suffix`.
pub fn uncasedEndsWith(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len > haystack.len) return false;
    return eqIgnoreCase(haystack[haystack.len - suffix.len .. haystack.len], suffix);
}

/// Computes a 64-bit FNV-1a hash of `s` after ASCII lowercasing each byte.
pub fn uncasedHash(s: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of s) {
        h ^= u64(toLowerByte(b));
        h *%= 0x100000001b3;
    }
    return h;
}

/// Allocates a new ASCII-lowercased copy of `s`.
pub fn toLowerAlloc(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let buf = unsafe { alloc.alloc(u8, s.len) }?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        buf[i] = toLowerByte(s[i]);
    }
    return buf;
}

/// Allocates a new ASCII-uppercased copy of `s`.
pub fn toUpperAlloc(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let buf = unsafe { alloc.alloc(u8, s.len) }?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        buf[i] = toUpperByte(s[i]);
    }
    return buf;
}

/// A borrowed case-preserving, ASCII case-insensitive string slice.
pub struct UncasedStr {
    inner: []const u8 = "",

    /// Creates a new `UncasedStr` wrapping `s`.
    static fn new(s: []const u8): UncasedStr {
        return UncasedStr{ inner: s };
    }

    /// Returns the underlying case-preserved string slice.
    fn asStr(): []const u8 {
        return _.inner;
    }

    /// Returns the byte length of the string.
    fn len(): usize {
        return _.inner.len;
    }

    /// Returns `true` if the string has length 0.
    fn isEmpty(): bool {
        return _.inner.len == 0;
    }

    /// Case-insensitive equality with another `UncasedStr`.
    fn eq(other: UncasedStr): bool {
        return eqIgnoreCase(_.inner, other.inner);
    }

    /// Case-insensitive equality with a raw string slice.
    fn eqStr(other: []const u8): bool {
        return eqIgnoreCase(_.inner, other);
    }

    /// Case-insensitive lexicographical comparison.
    fn cmp(other: UncasedStr): CaseOrder {
        return uncasedCmp(_.inner, other.inner);
    }

    /// Case-insensitive prefix check.
    fn hasPrefix(prefix: []const u8): bool {
        return uncasedStartsWith(_.inner, prefix);
    }

    /// Case-insensitive suffix check.
    fn hasSuffix(suffix: []const u8): bool {
        return uncasedEndsWith(_.inner, suffix);
    }

    /// Returns a trimmed `UncasedStr` (ASCII whitespace stripped from both ends).
    fn trimmed(): UncasedStr {
        return UncasedStr{ inner: trim(_.inner) };
    }

    /// Slices the underlying string from `start` to `end`.
    fn slice(start: usize, end: usize): UncasedStr {
        const clamped_start = if (start > _.inner.len) _.inner.len else start;
        const clamped_end = if (end > _.inner.len) _.inner.len else if (end < clamped_start) clamped_start else end;
        return UncasedStr{ inner: _.inner[clamped_start..clamped_end] };
    }

    /// Slices from `start` to the end of the string.
    fn sliceFrom(start: usize): UncasedStr {
        const clamped = if (start > _.inner.len) _.inner.len else start;
        return UncasedStr{ inner: _.inner[clamped.._.inner.len] };
    }

    /// Returns the case-insensitive 64-bit hash.
    fn hash(): u64 {
        return uncasedHash(_.inner);
    }

    /// Converts into an owned `Uncased` string allocated with `alloc`.
    fn toOwned(alloc: std.mem.Allocator): Uncased! {
        return Uncased.fromOwned(alloc, _.inner);
    }

    /// Converts into a borrowed `Uncased` string without allocation.
    fn toBorrowed(): Uncased {
        return Uncased.fromBorrowed(_.inner);
    }
}

/// A copy-on-write case-preserving, ASCII case-insensitive string.
/// Mirrors Rust's `uncased::Uncased<'static>`.
pub struct Uncased {
    inner: []const u8 = "",
    owned: bool = false,

    /// Creates a borrowed `Uncased` string (no heap allocation).
    static fn fromBorrowed(s: []const u8): Uncased {
        return Uncased{ inner: s, owned: false };
    }

    /// Creates an owned `Uncased` string by duplicating `s` on `alloc`.
    static fn fromOwned(alloc: std.mem.Allocator, s: []const u8): Uncased! {
        const dup = unsafe { alloc.dupe(u8, s) }?;
        return Uncased{ inner: dup, owned: true };
    }

    /// Takes ownership of an already heap-allocated slice `buf`.
    static fn adopt(buf: []const u8): Uncased {
        return Uncased{ inner: buf, owned: true };
    }

    /// Creates an empty borrowed `Uncased`.
    static fn empty(): Uncased {
        return Uncased{ inner: "", owned: false };
    }

    /// Returns the underlying case-preserved string slice.
    fn asStr(): []const u8 {
        return _.inner;
    }

    /// Returns a borrowed `UncasedStr` view.
    fn asUncasedStr(): UncasedStr {
        return UncasedStr{ inner: _.inner };
    }

    /// Returns the byte length.
    fn len(): usize {
        return _.inner.len;
    }

    /// Returns `true` if empty.
    fn isEmpty(): bool {
        return _.inner.len == 0;
    }

    /// Returns `true` if this string owns its heap allocation.
    fn isOwned(): bool {
        return _.owned;
    }

    /// Case-insensitive equality with another `Uncased`.
    fn eq(other: Uncased): bool {
        return eqIgnoreCase(_.inner, other.inner);
    }

    /// Case-insensitive equality with a raw string slice.
    fn eqStr(other: []const u8): bool {
        return eqIgnoreCase(_.inner, other);
    }

    /// Case-insensitive lexicographical comparison.
    fn cmp(other: Uncased): CaseOrder {
        return uncasedCmp(_.inner, other.inner);
    }

    /// Case-insensitive prefix check.
    fn hasPrefix(prefix: []const u8): bool {
        return uncasedStartsWith(_.inner, prefix);
    }

    /// Case-insensitive suffix check.
    fn hasSuffix(suffix: []const u8): bool {
        return uncasedEndsWith(_.inner, suffix);
    }

    /// Returns the case-insensitive 64-bit FNV-1a hash.
    fn hash(): u64 {
        return uncasedHash(_.inner);
    }

    /// Clones this `Uncased`. If owned, allocates a fresh copy; if borrowed, copies the slice.
    fn clone(alloc: std.mem.Allocator): Uncased! {
        if (_.owned) {
            return Uncased.fromOwned(alloc, _.inner);
        }
        return Uncased{ inner: _.inner, owned: false };
    }

    /// Releases the owned buffer if `owned` is true.
    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.inner.len > 0) {
            unsafe { alloc.free(_.inner); }
        }
        _.inner = "";
        _.owned = false;
    }
}
