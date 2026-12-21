// Core `ArcStr` and `Substr` reference-counted string implementations.
//
// `ArcStr` is an atomically reference-counted immutable UTF-8 string type
// similar to Rust's `Arc<str>`, with two key advantages:
//
// 1. **Zero-cost static literals**: `ArcStr.literal("...")` and `ArcStr.new()`
//    require zero heap allocations and perform zero atomic operations when
//    cloned or dropped.
// 2. **Single-allocation dynamic storage**: dynamically allocated `ArcStr`
//    values store their `ThinInner` header (length, atomic strong count,
//    allocator) and UTF-8 bytes in one contiguous heap allocation.
//
// `Substr` represents a reference-counted slice of a parent `ArcStr` stored as
// `(parent: ArcStr, start: u32, end: u32)`, avoiding re-allocation when slicing,
// trimming, stripping prefixes/suffixes, or splitting.

const std = @import("std");
import {
    ArcStrError,
    Range,
    Ordering,
    PackedFlagUint,
    ThinInner,
    isCharBoundary as checkCharBoundary,
    cmpBytes,
    hashBytes,
    subsliceRange,
} from "./packed.cp";
import * as ops from "./ops.cp";

/// Pair of `Substr` slices returned by `splitOnce` / `rsplitOnce` on `ArcStr` and `Substr`.
pub struct SubstrPair {
    pub left: Substr,
    pub right: Substr,

    /// Drops both `Substr` halves.
    pub fn deinit(*_) {
        _.left.deinit();
        _.right.deinit();
    }
}

/// A reference-counted immutable UTF-8 string with zero-cost static literals.
///
/// Mirrors `arcstr::ArcStr` from crates.io/arcstr@1.2.0.
pub struct ArcStr {
    /// Non-null pointer to `ThinInner` for heap-allocated strings; `null` for static strings.
    inner: (*ThinInner)?,
    /// Backing slice for static strings (empty when `inner != null`).
    static_data: []const u8,

    // ========================================================================
    // Constructors
    // ========================================================================

    /// Creates a new empty `ArcStr` with zero heap allocation and zero atomic overhead.
    pub static fn new(): ArcStr {
        return ArcStr {
            inner: null,
            static_data: "",
        };
    }

    /// Returns the default `ArcStr` (the empty static string `""`).
    pub static fn default(): ArcStr {
        return ArcStr.new();
    }

    /// Creates a zero-cost static `ArcStr` backed directly by a static UTF-8 slice.
    ///
    /// Cloning or dropping a static `ArcStr` performs no heap allocations and
    /// no atomic operations.
    pub static fn literal(s: []const u8): ArcStr {
        return ArcStr {
            inner: null,
            static_data: s,
        };
    }

    /// Creates a zero-cost static `ArcStr` after validating that `s` is valid UTF-8.
    pub static fn literalChecked(s: []const u8): ArcStrError!ArcStr {
        if (!ops.isValidUtf8(s)) {
            return ArcStrError.InvalidUtf8;
        }
        return ArcStr.literal(s);
    }

    /// Allocates a new heap-backed `ArcStr` copying the UTF-8 contents of `s`.
    ///
    /// If `s` is empty, returns the zero-cost static empty `ArcStr` without
    /// touching the allocator.
    pub static fn fromSlice(alloc: std.mem.Allocator, s: []const u8): ArcStrError!ArcStr {
        if (s.len == 0) {
            return ArcStr.new();
        }
        const ptr = try ThinInner.allocUninit(alloc, s.len);
        const dst = ThinInner.dataSliceMut(ptr);
        @memcpy(dst, s);
        return ArcStr {
            inner: ptr,
            static_data: "",
        };
    }

    /// Alias for `fromSlice` mirroring Rust's `ArcStr::try_alloc`.
    pub static fn tryAlloc(alloc: std.mem.Allocator, s: []const u8): ArcStrError!ArcStr {
        return ArcStr.fromSlice(alloc, s);
    }

    /// Validates that `bytes` is UTF-8 and allocates a new `ArcStr`.
    pub static fn fromUtf8(alloc: std.mem.Allocator, bytes: []const u8): ArcStrError!ArcStr {
        if (!ops.isValidUtf8(bytes)) {
            return ArcStrError.InvalidUtf8;
        }
        return ArcStr.fromSlice(alloc, bytes);
    }

    /// Decodes `bytes` as UTF-8, replacing invalid sequences with U+FFFD,
    /// and returns a new `ArcStr`.
    pub static fn fromUtf8Lossy(alloc: std.mem.Allocator, bytes: []const u8): ArcStrError!ArcStr {
        if (ops.isValidUtf8(bytes)) {
            return ArcStr.fromSlice(alloc, bytes);
        }
        const decoded = try ops.decodeUtf8Lossy(alloc, bytes);
        defer { unsafe { alloc.free(decoded); } }
        return ArcStr.fromSlice(alloc, decoded);
    }

    /// Allocates a new `ArcStr` containing `source` repeated `n` times in a single allocation.
    ///
    /// Mirrors `ArcStr::try_repeat`. Returns `ArcStr.new()` when `n == 0` or `source.len == 0`.
    pub static fn tryRepeat(alloc: std.mem.Allocator, source: []const u8, n: usize): ArcStrError!ArcStr {
        if (n == 0 || source.len == 0) {
            return ArcStr.new();
        }
        const total = std.math.mul(usize, source.len, n) catch return ArcStrError.LengthOverflow;
        const ptr = try ThinInner.allocUninit(alloc, total);
        const dst = ThinInner.dataSliceMut(ptr);

        // Copy first chunk, then double via memcpy for O(log n) copies.
        @memcpy(dst[0..source.len], source);
        let filled: usize = source.len;
        while (filled < total) {
            const copy_len = @min(filled, total - filled);
            @memcpy(dst[filled .. filled + copy_len], dst[0..copy_len]);
            filled += copy_len;
        }
        return ArcStr {
            inner: ptr,
            static_data: "",
        };
    }

    /// Alias for `tryRepeat` mirroring `ArcStr::repeat`.
    pub static fn repeat(alloc: std.mem.Allocator, source: []const u8, n: usize): ArcStrError!ArcStr {
        return ArcStr.tryRepeat(alloc, source, n);
    }

    /// Creates a new `ArcStr` by concatenating two string slices in a single allocation.
    pub static fn concatSlices(alloc: std.mem.Allocator, a: []const u8, b: []const u8): ArcStrError!ArcStr {
        if (a.len == 0 && b.len == 0) {
            return ArcStr.new();
        }
        const total = std.math.add(usize, a.len, b.len) catch return ArcStrError.LengthOverflow;
        const ptr = try ThinInner.allocUninit(alloc, total);
        const dst = ThinInner.dataSliceMut(ptr);
        @memcpy(dst[0..a.len], a);
        @memcpy(dst[a.len..total], b);
        return ArcStr {
            inner: ptr,
            static_data: "",
        };
    }

    /// Creates a new `ArcStr` by encoding a single Unicode scalar value `cp`.
    pub static fn fromChar(alloc: std.mem.Allocator, cp: u21): ArcStrError!ArcStr {
        let buf: [4]u8 = [0, 0, 0, 0];
        const n = std.unicode.utf8Encode(cp, &buf) catch return ArcStrError.InvalidUtf8;
        return ArcStr.fromSlice(alloc, buf[0..n]);
    }

    // ========================================================================
    // Reference Counting & Lifecycle
    // ========================================================================

    /// Clones this `ArcStr`.
    ///
    /// For static strings, this is a plain value copy with zero atomic operations.
    /// For dynamic strings, atomically increments the strong reference count.
    pub fn clone(): ArcStr {
        if (ptr := _.inner) {
            const prev = ptr.strong_count.fetchAdd(1, .monotonic);
            if (prev > PackedFlagUint.RC_MAX) {
                @panic("ArcStr reference count overflow");
            }
            return ArcStr {
                inner: ptr,
                static_data: "",
            };
        }
        return ArcStr {
            inner: null,
            static_data: _.static_data,
        };
    }

    /// Fallible clone that returns `ArcStrError.RefCountOverflow` instead of panicking.
    pub fn tryClone(): ArcStrError!ArcStr {
        if (ptr := _.inner) {
            const prev = ptr.strong_count.fetchAdd(1, .monotonic);
            if (prev > PackedFlagUint.RC_MAX) {
                * = ptr.strong_count.fetchSub(1, .monotonic);
                return ArcStrError.RefCountOverflow;
            }
            return ArcStr {
                inner: ptr,
                static_data: "",
            };
        }
        return ArcStr {
            inner: null,
            static_data: _.static_data,
        };
    }

    /// Releases this reference to the `ArcStr`.
    ///
    /// For static strings, this is a no-op. For dynamic strings, atomically
    /// decrements the strong count and frees the backing block when it reaches 0.
    pub fn deinit(*_) {
        if (ptr := _.inner) {
            _.inner = null;
            const prev = ptr.strong_count.fetchSub(1, .release);
            if (prev == 1) {
                * = ptr.strong_count.load(.acquire);
                ThinInner.dealloc(ptr);
            }
        }
        _.static_data = "";
    }

    /// Alias for `deinit` mirroring Rust's `Drop::drop`.
    pub fn drop(*_) {
        _.deinit();
    }

    // ========================================================================
    // Introspection & Static/Pointer Queries
    // ========================================================================

    /// Extracts the underlying UTF-8 string slice.
    pub fn asStr(): []const u8 {
        if (ptr := _.inner) {
            return ThinInner.dataSlice(ptr);
        }
        return _.static_data;
    }

    /// Alias for `asStr` returning the raw UTF-8 byte slice.
    pub fn asBytes(): []const u8 {
        return _.asStr();
    }

    /// Returns the length of the string in bytes.
    pub fn len(): usize {
        if (ptr := _.inner) {
            return ptr.byteLen();
        }
        return _.static_data.len;
    }

    /// Returns `true` if the string has a byte length of zero.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns the number of Unicode scalar values in this string.
    pub fn charLen(): usize {
        return ops.charCount(_.asStr());
    }

    /// Returns `true` if `this` is a zero-cost static `ArcStr` (no heap allocation).
    ///
    /// Mirrors `ArcStr::is_static`.
    pub fn isStatic(): bool {
        return _.inner == null;
    }

    /// If this `ArcStr` is static, returns its static slice; otherwise returns `null`.
    ///
    /// Mirrors `ArcStr::as_static`.
    pub fn asStatic(): ([]const u8)? {
        if (_.inner == null) {
            return _.static_data;
        }
        return null;
    }

    /// Returns the strong reference count for dynamically allocated `ArcStr`s,
    /// or `null` if this `ArcStr` is static.
    ///
    /// Mirrors `ArcStr::strong_count`.
    pub fn strongCount(): usize? {
        if (ptr := _.inner) {
            return ptr.strong_count.load(.acquire);
        }
        return null;
    }

    /// Returns `true` if this is a dynamically allocated `ArcStr` with a strong
    /// reference count of exactly 1.
    ///
    /// Mirrors `ArcStr::is_unique`.
    pub fn isUnique(): bool {
        if (ptr := _.inner) {
            return ptr.strong_count.load(.acquire) == 1;
        }
        return false;
    }

    /// Returns `true` if two `ArcStr`s point to the exact same backing allocation
    /// (or identical static memory address and length).
    ///
    /// Mirrors `ArcStr::ptr_eq`.
    pub static fn ptrEq(a: *const ArcStr, b: *const ArcStr): bool {
        if (pa := a.inner) {
            if (pb := b.inner) {
                return pa == pb;
            }
            return false;
        }
        if (b.inner != null) {
            return false;
        }
        return a.static_data.ptr == b.static_data.ptr && a.static_data.len == b.static_data.len;
    }

    /// Returns the raw byte pointer to the start of the string data.
    pub fn asPtr(): [*]const u8 {
        return _.asStr().ptr;
    }

    /// Leaks this `ArcStr` reference and returns its backing slice with indefinite lifetime.
    ///
    /// Mirrors `ArcStr::leak`. For static strings, no memory is actually leaked.
    /// For dynamic strings, increments the reference count so the backing buffer
    /// will never be freed.
    pub fn leak(): []const u8 {
        if (ptr := _.inner) {
            * = ptr.strong_count.fetchAdd(1, .monotonic);
            return ThinInner.dataSlice(ptr);
        }
        return _.static_data;
    }

    /// Allocates a mutable owned copy of the string bytes using `alloc`.
    pub fn toOwnedSlice(alloc: std.mem.Allocator): ArcStrError![]u8 {
        return unsafe { alloc.dupe(u8, _.asStr()) } catch return ArcStrError.OutOfMemory;
    }

    // ========================================================================
    // Comparison, Ordering & Hashing
    // ========================================================================

    /// Returns `true` if two `ArcStr`s have equal UTF-8 contents.
    ///
    /// Uses pointer equality as an O(1) fast path when both refer to the same buffer.
    pub fn eql(other: ArcStr): bool {
        if (ArcStr.ptrEq(&_, &other)) {
            return true;
        }
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Returns `true` if this `ArcStr` has the same UTF-8 contents as `slice`.
    pub fn eqlSlice(slice: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), slice);
    }

    /// Lexicographically compares this `ArcStr` with `other`.
    pub fn cmp(other: ArcStr): Ordering {
        if (ArcStr.ptrEq(&_, &other)) {
            return Ordering.Equal;
        }
        return cmpBytes(_.asStr(), other.asStr());
    }

    /// Lexicographically compares this `ArcStr` with a byte slice.
    pub fn cmpSlice(slice: []const u8): Ordering {
        return cmpBytes(_.asStr(), slice);
    }

    /// Returns `true` if this `ArcStr` equals `slice` ignoring ASCII letter case.
    pub fn eqIgnoreAsciiCase(slice: []const u8): bool {
        return ops.eqIgnoreAsciiCase(_.asStr(), slice);
    }

    /// Computes a 64-bit hash of the string contents.
    pub fn hash(): u64 {
        return hashBytes(_.asStr());
    }

    // ========================================================================
    // Substring Creation (Returns `Substr`)
    // ========================================================================

    /// Wraps this entire `ArcStr` into a full `Substr` (cloning the reference).
    pub fn fullSubstr(): Substr {
        return Substr.full(_.clone());
    }

    /// Creates a `Substr` covering byte range `[start, end)` of this `ArcStr`.
    ///
    /// Validates bounds and UTF-8 character boundaries, mirroring `ArcStr::substr`.
    pub fn substr(start: usize, end: usize): ArcStrError!Substr {
        const s = _.asStr();
        if (start > end) {
            return ArcStrError.InvalidRange;
        }
        if (end > s.len || end > std.math.maxInt(u32)) {
            return ArcStrError.IndexOutOfBounds;
        }
        if (!checkCharBoundary(s, start) || !checkCharBoundary(s, end)) {
            return ArcStrError.NotCharBoundary;
        }
        return Substr.fromPartsUnchecked(_.clone(), start, end);
    }

    /// Creates a `Substr` covering the given `Range`.
    pub fn substrRange(bounds: Range): ArcStrError!Substr {
        return _.substr(bounds.start, bounds.end);
    }

    /// Creates a `Substr` from a slice `sub` known to point inside this `ArcStr`.
    ///
    /// Returns `null` if `sub` does not lie within this `ArcStr`'s memory buffer
    /// or does not align on UTF-8 character boundaries. Mirrors `ArcStr::try_substr_from`.
    pub fn trySubstrFrom(sub: []const u8): Substr? {
        const s = _.asStr();
        const r = subsliceRange(s, sub) ?? return null;
        if (r.end > std.math.maxInt(u32)) {
            return null;
        }
        if (!checkCharBoundary(s, r.start) || !checkCharBoundary(s, r.end)) {
            return null;
        }
        return Substr.fromPartsUnchecked(_.clone(), r.start, r.end);
    }

    /// Fallible version of `trySubstrFrom` returning `ArcStrError.NotASubstring` on mismatch.
    ///
    /// Mirrors `ArcStr::substr_from`.
    pub fn substrFrom(sub: []const u8): ArcStrError!Substr {
        return _.trySubstrFrom(sub) ?? return ArcStrError.NotASubstring;
    }

    /// Computes a `Substr` by passing `this.asStr()` to `func` and validating that
    /// the returned slice lies inside this `ArcStr`.
    ///
    /// Mirrors `ArcStr::try_substr_using`.
    pub fn trySubstrUsing(func: fn ([]const u8): []const u8): Substr? {
        const out = func(_.asStr());
        return _.trySubstrFrom(out);
    }

    /// Computes a `Substr` via `func`, returning `ArcStrError.NotASubstring` if the
    /// returned slice is not a subslice of this `ArcStr`.
    ///
    /// Mirrors `ArcStr::substr_using`.
    pub fn substrUsing(func: fn ([]const u8): []const u8): ArcStrError!Substr {
        const out = func(_.asStr());
        return _.substrFrom(out);
    }

    // ========================================================================
    // Search, Trim, Strip, Split & Transformations
    // ========================================================================

    /// Returns `true` if the string begins with `prefix`.
    pub fn startsWith(prefix: []const u8): bool {
        return ops.startsWith(_.asStr(), prefix);
    }

    /// Returns `true` if the string ends with `suffix`.
    pub fn endsWith(suffix: []const u8): bool {
        return ops.endsWith(_.asStr(), suffix);
    }

    /// Returns `true` if the string contains `needle`.
    pub fn contains(needle: []const u8): bool {
        return ops.contains(_.asStr(), needle);
    }

    /// Finds the first byte offset of `needle`, or `null`.
    pub fn find(needle: []const u8): usize? {
        return ops.find(_.asStr(), needle);
    }

    /// Finds the last byte offset of `needle`, or `null`.
    pub fn rfind(needle: []const u8): usize? {
        return ops.rfind(_.asStr(), needle);
    }

    /// Finds the first byte offset of `b`, or `null`.
    pub fn findByte(b: u8): usize? {
        return ops.findByte(_.asStr(), b);
    }

    /// Finds the last byte offset of `b`, or `null`.
    pub fn rfindByte(b: u8): usize? {
        return ops.rfindByte(_.asStr(), b);
    }

    /// Counts non-overlapping occurrences of `needle`.
    pub fn countMatches(needle: []const u8): usize {
        return ops.countMatches(_.asStr(), needle);
    }

    /// Returns `true` if every byte is 7-bit ASCII.
    pub fn isAscii(): bool {
        return ops.isAscii(_.asStr());
    }

    /// Returns a `Substr` with leading and trailing ASCII whitespace removed.
    pub fn trim(): Substr {
        const r = ops.trimRange(_.asStr());
        return Substr.fromPartsUnchecked(_.clone(), r.start, r.end);
    }

    /// Returns a `Substr` with leading ASCII whitespace removed.
    pub fn trimStart(): Substr {
        const r = ops.trimStartRange(_.asStr());
        return Substr.fromPartsUnchecked(_.clone(), r.start, r.end);
    }

    /// Returns a `Substr` with trailing ASCII whitespace removed.
    pub fn trimEnd(): Substr {
        const r = ops.trimEndRange(_.asStr());
        return Substr.fromPartsUnchecked(_.clone(), r.start, r.end);
    }

    /// Returns a `Substr` with `prefix` removed, or `null` if not present.
    pub fn stripPrefix(prefix: []const u8): Substr? {
        const r = ops.stripPrefixRange(_.asStr(), prefix) ?? return null;
        return Substr.fromPartsUnchecked(_.clone(), r.start, r.end);
    }

    /// Returns a `Substr` with `suffix` removed, or `null` if not present.
    pub fn stripSuffix(suffix: []const u8): Substr? {
        const r = ops.stripSuffixRange(_.asStr(), suffix) ?? return null;
        return Substr.fromPartsUnchecked(_.clone(), r.start, r.end);
    }

    /// Splits this `ArcStr` on the first occurrence of `delim` into two `Substr`s.
    pub fn splitOnce(delim: []const u8): SubstrPair? {
        const pair = ops.splitOnceRanges(_.asStr(), delim) ?? return null;
        return SubstrPair {
            left: Substr.fromPartsUnchecked(_.clone(), pair.left.start, pair.left.end),
            right: Substr.fromPartsUnchecked(_.clone(), pair.right.start, pair.right.end),
        };
    }

    /// Splits this `ArcStr` on the last occurrence of `delim` into two `Substr`s.
    pub fn rsplitOnce(delim: []const u8): SubstrPair? {
        const pair = ops.rsplitOnceRanges(_.asStr(), delim) ?? return null;
        return SubstrPair {
            left: Substr.fromPartsUnchecked(_.clone(), pair.left.start, pair.left.end),
            right: Substr.fromPartsUnchecked(_.clone(), pair.right.start, pair.right.end),
        };
    }

    /// Allocates a new `ArcStr` with ASCII letters converted to lowercase.
    pub fn toAsciiLowercase(alloc: std.mem.Allocator): ArcStrError!ArcStr {
        const buf = try ops.toAsciiLowercase(alloc, _.asStr());
        defer { unsafe { alloc.free(buf); } }
        return ArcStr.fromSlice(alloc, buf);
    }

    /// Allocates a new `ArcStr` with ASCII letters converted to uppercase.
    pub fn toAsciiUppercase(alloc: std.mem.Allocator): ArcStrError!ArcStr {
        const buf = try ops.toAsciiUppercase(alloc, _.asStr());
        defer { unsafe { alloc.free(buf); } }
        return ArcStr.fromSlice(alloc, buf);
    }

    /// Allocates a new `ArcStr` concatenating `this` and `other`.
    pub fn concat(alloc: std.mem.Allocator, other: []const u8): ArcStrError!ArcStr {
        return ArcStr.concatSlices(alloc, _.asStr(), other);
    }

    /// Returns an iterator over `\n` / `\r\n` lines.
    pub fn lines(): ops.LineIter {
        return ops.LineIter.new(_.asStr());
    }

    /// Returns an iterator splitting on `delim`.
    pub fn split(delim: []const u8): ops.SplitIter {
        return ops.SplitIter.new(_.asStr(), delim);
    }

    /// Returns an iterator over UTF-8 Unicode scalar values.
    pub fn chars(): ops.CharIter {
        return ops.CharIter.new(_.asStr());
    }

    /// Returns the byte at `index`, or `null` if out of bounds.
    pub fn byteAt(index: usize): u8? {
        const s = _.asStr();
        if (index >= s.len) {
            return null;
        }
        return s[index];
    }

    /// Returns `true` if `index` is a UTF-8 character boundary.
    pub fn isCharBoundary(index: usize): bool {
        return checkCharBoundary(_.asStr(), index);
    }
}

/// A shared substring slice of a parent `ArcStr`.
///
/// Stores `(parent: ArcStr, start: u32, end: u32)`, matching `arcstr::Substr`
/// with compact 32-bit index bounds. Slicing, trimming, and splitting a `Substr`
/// never allocates a new string buffer — it simply clones the parent `ArcStr`
/// reference and narrows the `[start, end)` window.
pub struct Substr {
    owner: ArcStr,
    start_idx: u32,
    end_idx: u32,

    // ========================================================================
    // Constructors
    // ========================================================================

    /// Creates a new empty `Substr` backed by the static empty `ArcStr`.
    pub static fn new(): Substr {
        return Substr {
            owner: ArcStr.new(),
            start_idx: 0,
            end_idx: 0,
        };
    }

    /// Returns the default `Substr` (empty static string).
    pub static fn default(): Substr {
        return Substr.new();
    }

    /// Creates a zero-cost static `Substr` from a static string slice.
    pub static fn literal(s: []const u8): Substr {
        return Substr.fromPartsUnchecked(ArcStr.literal(s), 0, s.len);
    }

    /// Allocates a new parent `ArcStr` from `s` and wraps it as a full `Substr`.
    pub static fn fromSlice(alloc: std.mem.Allocator, s: []const u8): ArcStrError!Substr {
        const arc = try ArcStr.fromSlice(alloc, s);
        return Substr.full(arc);
    }

    /// Constructs a `Substr` covering the entirety of `arc` (takes ownership of `arc`).
    ///
    /// Mirrors `Substr::full`.
    pub static fn full(arc: ArcStr): Substr {
        const n = arc.len();
        if (n > std.math.maxInt(u32)) {
            @panic("Substr index overflow: parent ArcStr exceeds u32::MAX");
        }
        return Substr {
            owner: arc,
            start_idx: 0,
            end_idx: @intCast(n),
        };
    }

    /// Fallible version of `full` returning `ArcStrError.IndexOutOfBounds` if length > `u32::MAX`.
    pub static fn tryFull(arc: ArcStr): ArcStrError!Substr {
        const n = arc.len();
        if (n > std.math.maxInt(u32)) {
            return ArcStrError.IndexOutOfBounds;
        }
        return Substr {
            owner: arc,
            start_idx: 0,
            end_idx: @intCast(n),
        };
    }

    /// Constructs a `Substr` from `arc` and `[start, end)` with full bounds and UTF-8 checks.
    pub static fn fromParts(arc: ArcStr, start: usize, end: usize): ArcStrError!Substr {
        const s = arc.asStr();
        if (start > end) {
            return ArcStrError.InvalidRange;
        }
        if (end > s.len || end > std.math.maxInt(u32)) {
            return ArcStrError.IndexOutOfBounds;
        }
        if (!checkCharBoundary(s, start) || !checkCharBoundary(s, end)) {
            return ArcStrError.NotCharBoundary;
        }
        return Substr.fromPartsUnchecked(arc, start, end);
    }

    /// Constructs a `Substr` from `arc` and `[start, end)` without re-validating UTF-8 boundaries.
    ///
    /// Mirrors `Substr::from_parts_unchecked`. Caller must guarantee
    /// `start <= end <= arc.len() <= u32::MAX` and UTF-8 boundary alignment.
    pub static fn fromPartsUnchecked(arc: ArcStr, start: usize, end: usize): Substr {
        return Substr {
            owner: arc,
            start_idx: @intCast(start),
            end_idx: @intCast(end),
        };
    }

    // ========================================================================
    // Lifecycle
    // ========================================================================

    /// Clones this `Substr` by cloning its parent `ArcStr` reference and copying indices.
    pub fn clone(): Substr {
        return Substr {
            owner: _.owner.clone(),
            start_idx: _.start_idx,
            end_idx: _.end_idx,
        };
    }

    /// Releases the reference to the parent `ArcStr`.
    pub fn deinit(*_) {
        _.owner.deinit();
        _.start_idx = 0;
        _.end_idx = 0;
    }

    /// Alias for `deinit`.
    pub fn drop(*_) {
        _.deinit();
    }

    // ========================================================================
    // Accessors & Introspection
    // ========================================================================

    /// Extracts the underlying UTF-8 string slice of this `Substr`.
    pub fn asStr(): []const u8 {
        const full_str = _.owner.asStr();
        return full_str[@as(usize, _.start_idx)..@as(usize, _.end_idx)];
    }

    /// Returns the raw UTF-8 byte slice of this `Substr`.
    pub fn asBytes(): []const u8 {
        return _.asStr();
    }

    /// Returns the byte length of this `Substr`.
    pub fn len(): usize {
        return @as(usize, _.end_idx) - @as(usize, _.start_idx);
    }

    /// Returns `true` if this `Substr` has zero length.
    pub fn isEmpty(): bool {
        return _.start_idx == _.end_idx;
    }

    /// Returns the number of Unicode scalar values in this `Substr`.
    pub fn charLen(): usize {
        return ops.charCount(_.asStr());
    }

    /// Returns a const pointer to the parent `ArcStr`.
    ///
    /// Mirrors `Substr::parent`.
    pub fn parent(*_): *const ArcStr {
        return &_.owner;
    }

    /// Returns the `[start, end)` byte range of this `Substr` within its parent `ArcStr`.
    ///
    /// Mirrors `Substr::range`.
    pub fn range(): Range {
        return Range.new(@as(usize, _.start_idx), @as(usize, _.end_idx));
    }

    /// Returns `true` if `a` and `b` share the exact same parent `ArcStr` pointer
    /// and identical `[start, end)` range.
    ///
    /// Mirrors `Substr::shallow_eq`.
    pub static fn shallowEq(a: *const Substr, b: *const Substr): bool {
        return ArcStr.ptrEq(&a.owner, &b.owner) && a.start_idx == b.start_idx && a.end_idx == b.end_idx;
    }

    /// Returns `true` if the parent `ArcStr` is a zero-cost static literal.
    pub fn isStatic(): bool {
        return _.owner.isStatic();
    }

    /// If the parent `ArcStr` is static, returns this slice as a static `[]const u8`.
    pub fn asStatic(): ([]const u8)? {
        if (full_static := _.owner.asStatic()) {
            return full_static[@as(usize, _.start_idx)..@as(usize, _.end_idx)];
        }
        return null;
    }

    /// Converts this `Substr` into an owned `ArcStr`.
    ///
    /// If this `Substr` covers the entire parent `ArcStr`, clones the parent with
    /// zero new heap allocation; otherwise allocates a trimmed `ArcStr`.
    pub fn toArcStr(alloc: std.mem.Allocator): ArcStrError!ArcStr {
        if (_.start_idx == 0 && @as(usize, _.end_idx) == _.owner.len()) {
            return _.owner.clone();
        }
        return ArcStr.fromSlice(alloc, _.asStr());
    }

    /// Allocates a mutable owned byte copy of this `Substr`.
    pub fn toOwnedSlice(alloc: std.mem.Allocator): ArcStrError![]u8 {
        return unsafe { alloc.dupe(u8, _.asStr()) } catch return ArcStrError.OutOfMemory;
    }

    // ========================================================================
    // Nested Slicing
    // ========================================================================

    /// Creates a nested `Substr` covering relative byte range `[start, end)` within `this`.
    ///
    /// Mirrors `Substr::substr`.
    pub fn substr(start: usize, end: usize): ArcStrError!Substr {
        const s = _.asStr();
        if (start > end) {
            return ArcStrError.InvalidRange;
        }
        if (end > s.len) {
            return ArcStrError.IndexOutOfBounds;
        }
        if (!checkCharBoundary(s, start) || !checkCharBoundary(s, end)) {
            return ArcStrError.NotCharBoundary;
        }
        const abs_start = @as(usize, _.start_idx) + start;
        const abs_end = @as(usize, _.start_idx) + end;
        return Substr.fromPartsUnchecked(_.owner.clone(), abs_start, abs_end);
    }

    /// Creates a nested `Substr` covering relative `Range`.
    pub fn substrRange(bounds: Range): ArcStrError!Substr {
        return _.substr(bounds.start, bounds.end);
    }

    /// Creates a nested `Substr` from a slice `sub` known to point inside `this.asStr()`.
    ///
    /// Mirrors `Substr::try_substr_from`.
    pub fn trySubstrFrom(sub: []const u8): Substr? {
        const s = _.asStr();
        const r = subsliceRange(s, sub) ?? return null;
        if (!checkCharBoundary(s, r.start) || !checkCharBoundary(s, r.end)) {
            return null;
        }
        const abs_start = @as(usize, _.start_idx) + r.start;
        const abs_end = @as(usize, _.start_idx) + r.end;
        return Substr.fromPartsUnchecked(_.owner.clone(), abs_start, abs_end);
    }

    /// Fallible version of `trySubstrFrom` returning `ArcStrError.NotASubstring` on mismatch.
    ///
    /// Mirrors `Substr::substr_from`.
    pub fn substrFrom(sub: []const u8): ArcStrError!Substr {
        return _.trySubstrFrom(sub) ?? return ArcStrError.NotASubstring;
    }

    /// Computes a nested `Substr` by applying `func` to `this.asStr()`.
    ///
    /// Mirrors `Substr::try_substr_using`.
    pub fn trySubstrUsing(func: fn ([]const u8): []const u8): Substr? {
        const out = func(_.asStr());
        return _.trySubstrFrom(out);
    }

    /// Fallible version of `trySubstrUsing`.
    ///
    /// Mirrors `Substr::substr_using`.
    pub fn substrUsing(func: fn ([]const u8): []const u8): ArcStrError!Substr {
        const out = func(_.asStr());
        return _.substrFrom(out);
    }

    // ========================================================================
    // Comparison, Ordering & Hashing
    // ========================================================================

    /// Returns `true` if two `Substr`s have equal UTF-8 contents.
    pub fn eql(other: Substr): bool {
        if (Substr.shallowEq(&_, &other)) {
            return true;
        }
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Returns `true` if this `Substr` equals an `ArcStr`.
    pub fn eqlArcStr(other: ArcStr): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Returns `true` if this `Substr` equals a byte slice.
    pub fn eqlSlice(slice: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), slice);
    }

    /// Lexicographically compares two `Substr`s.
    pub fn cmp(other: Substr): Ordering {
        if (Substr.shallowEq(&_, &other)) {
            return Ordering.Equal;
        }
        return cmpBytes(_.asStr(), other.asStr());
    }

    /// Lexicographically compares this `Substr` with a byte slice.
    pub fn cmpSlice(slice: []const u8): Ordering {
        return cmpBytes(_.asStr(), slice);
    }

    /// Computes a 64-bit hash of the substring contents.
    pub fn hash(): u64 {
        return hashBytes(_.asStr());
    }

    // ========================================================================
    // Search, Trim, Strip & Split
    // ========================================================================

    /// Returns `true` if this `Substr` starts with `prefix`.
    pub fn startsWith(prefix: []const u8): bool {
        return ops.startsWith(_.asStr(), prefix);
    }

    /// Returns `true` if this `Substr` ends with `suffix`.
    pub fn endsWith(suffix: []const u8): bool {
        return ops.endsWith(_.asStr(), suffix);
    }

    /// Returns `true` if this `Substr` contains `needle`.
    pub fn contains(needle: []const u8): bool {
        return ops.contains(_.asStr(), needle);
    }

    /// Finds the first relative byte offset of `needle`, or `null`.
    pub fn find(needle: []const u8): usize? {
        return ops.find(_.asStr(), needle);
    }

    /// Finds the last relative byte offset of `needle`, or `null`.
    pub fn rfind(needle: []const u8): usize? {
        return ops.rfind(_.asStr(), needle);
    }

    /// Returns a trimmed `Substr` with leading and trailing ASCII whitespace removed.
    pub fn trim(): Substr {
        const r = ops.trimRange(_.asStr());
        const base = @as(usize, _.start_idx);
        return Substr.fromPartsUnchecked(_.owner.clone(), base + r.start, base + r.end);
    }

    /// Returns a `Substr` with leading ASCII whitespace removed.
    pub fn trimStart(): Substr {
        const r = ops.trimStartRange(_.asStr());
        const base = @as(usize, _.start_idx);
        return Substr.fromPartsUnchecked(_.owner.clone(), base + r.start, base + r.end);
    }

    /// Returns a `Substr` with trailing ASCII whitespace removed.
    pub fn trimEnd(): Substr {
        const r = ops.trimEndRange(_.asStr());
        const base = @as(usize, _.start_idx);
        return Substr.fromPartsUnchecked(_.owner.clone(), base + r.start, base + r.end);
    }

    /// Returns a `Substr` with `prefix` removed, or `null`.
    pub fn stripPrefix(prefix: []const u8): Substr? {
        const r = ops.stripPrefixRange(_.asStr(), prefix) ?? return null;
        const base = @as(usize, _.start_idx);
        return Substr.fromPartsUnchecked(_.owner.clone(), base + r.start, base + r.end);
    }

    /// Returns a `Substr` with `suffix` removed, or `null`.
    pub fn stripSuffix(suffix: []const u8): Substr? {
        const r = ops.stripSuffixRange(_.asStr(), suffix) ?? return null;
        const base = @as(usize, _.start_idx);
        return Substr.fromPartsUnchecked(_.owner.clone(), base + r.start, base + r.end);
    }

    /// Splits this `Substr` on the first occurrence of `delim` into two child `Substr`s.
    pub fn splitOnce(delim: []const u8): SubstrPair? {
        const pair = ops.splitOnceRanges(_.asStr(), delim) ?? return null;
        const base = @as(usize, _.start_idx);
        return SubstrPair {
            left: Substr.fromPartsUnchecked(_.owner.clone(), base + pair.left.start, base + pair.left.end),
            right: Substr.fromPartsUnchecked(_.owner.clone(), base + pair.right.start, base + pair.right.end),
        };
    }

    /// Splits this `Substr` on the last occurrence of `delim` into two child `Substr`s.
    pub fn rsplitOnce(delim: []const u8): SubstrPair? {
        const pair = ops.rsplitOnceRanges(_.asStr(), delim) ?? return null;
        const base = @as(usize, _.start_idx);
        return SubstrPair {
            left: Substr.fromPartsUnchecked(_.owner.clone(), base + pair.left.start, base + pair.left.end),
            right: Substr.fromPartsUnchecked(_.owner.clone(), base + pair.right.start, base + pair.right.end),
        };
    }

    /// Returns an iterator over lines in this `Substr`.
    pub fn lines(): ops.LineIter {
        return ops.LineIter.new(_.asStr());
    }

    /// Returns an iterator splitting this `Substr` on `delim`.
    pub fn split(delim: []const u8): ops.SplitIter {
        return ops.SplitIter.new(_.asStr(), delim);
    }

    /// Returns an iterator over UTF-8 scalar values in this `Substr`.
    pub fn chars(): ops.CharIter {
        return ops.CharIter.new(_.asStr());
    }
}
