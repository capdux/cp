// Source: crates.io/inlinable_string@0.1.15 (https://github.com/fitzgen/inlinable_string, Apache-2.0/MIT) | Upstream LOC: 1986 -> CP LOC: 1716 (86.4%)
//
// Provides `InlinableString` (small-string-optimized UTF-8 string storing up to
// `INLINE_STRING_CAPACITY` bytes inline on the stack and promoting transparently to
// heap-allocated `OwnedString` on overflow), `InlineString`, and `OwnedString` (`StringExt`).

const std = @import("std");

export {
    INLINE_STRING_CAPACITY,
    InlineStringError,
    InlineString,
    isUtf8CharBoundary,
    decodeCodepointAt,
    lastCodepointStart,
    hashStrBytes,
} from "./inline_string.cp";

export {
    StringExtError,
    OwnedString,
    decodeUtf8Lossy,
    decodeUtf16Strict,
    decodeUtf16Lossy,
} from "./string_ext.cp";

export {
    SerdeStringError,
    serializeJsonStr,
    deserializeJsonStr,
} from "./serde_impl.cp";

import {
    INLINE_STRING_CAPACITY,
    InlineString,
    hashStrBytes,
    isUtf8CharBoundary,
} from "./inline_string.cp";
import {
    OwnedString,
    StringExtError,
    decodeUtf16Lossy,
    decodeUtf16Strict,
    decodeUtf8Lossy,
} from "./string_ext.cp";
import {
    SerdeStringError,
    deserializeJsonStr,
    serializeJsonStr,
} from "./serde_impl.cp";

/// Storage representation tag for `InlinableString`.
pub enum StorageKind {
    Inline,
    Heap,
}

/// A small-string-optimized UTF-8 string.
/// Stores strings of up to `INLINE_STRING_CAPACITY` bytes (30 bytes on 64-bit, 14 bytes on 32-bit)
/// inline without any heap allocation, spilling automatically to a heap-allocated `OwnedString`
/// when growth exceeds the inline capacity.
pub struct InlinableString {
    alloc: std.mem.Allocator,
    kind: StorageKind,
    inline_buf: InlineString,
    heap_buf: OwnedString,

    /// Creates a new empty `InlinableString` stored inline (no heap allocation).
    pub static fn new(alloc: std.mem.Allocator): InlinableString {
        return InlinableString{
            alloc: alloc,
            kind: .Inline,
            inline_buf: InlineString.new(),
            heap_buf: OwnedString.new(alloc),
        };
    }

    /// Creates a new empty `InlinableString` (Default trait equivalent).
    pub static fn default(alloc: std.mem.Allocator): InlinableString {
        return InlinableString.new(alloc);
    }

    /// Creates a new empty `InlinableString` with capacity for at least `cap` bytes.
    /// Remains inline if `cap <= INLINE_STRING_CAPACITY`; otherwise pre-allocates on the heap.
    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): !InlinableString {
        if (cap <= INLINE_STRING_CAPACITY) {
            return InlinableString.new(alloc);
        }
        return InlinableString{
            alloc: alloc,
            kind: .Heap,
            inline_buf: InlineString.new(),
            heap_buf: try OwnedString.withCapacity(alloc, cap),
        };
    }

    /// Creates an `InlinableString` from a valid UTF-8 string slice.
    /// Stores inline if `s.len <= INLINE_STRING_CAPACITY`, otherwise allocates on the heap.
    pub static fn fromStr(alloc: std.mem.Allocator, s: []const u8): StringExtError!InlinableString {
        if (!std.unicode.utf8ValidateSlice(s)) {
            return StringExtError.InvalidUtf8;
        }
        if (s.len <= INLINE_STRING_CAPACITY) {
            const inl = InlineString.fromStr(s) catch {
                return StringExtError.InvalidUtf8;
            };
            return InlinableString{
                alloc: alloc,
                kind: .Inline,
                inline_buf: inl,
                heap_buf: OwnedString.new(alloc),
            };
        }
        const owned = try OwnedString.fromStr(alloc, s);
        return InlinableString{
            alloc: alloc,
            kind: .Heap,
            inline_buf: InlineString.new(),
            heap_buf: owned,
        };
    }

    /// Wraps an existing `InlineString` without heap allocation.
    pub static fn fromInline(alloc: std.mem.Allocator, inl: InlineString): InlinableString {
        return InlinableString{
            alloc: alloc,
            kind: .Inline,
            inline_buf: inl,
            heap_buf: OwnedString.new(alloc),
        };
    }

    /// Wraps an existing heap-allocated `OwnedString`.
    pub static fn fromOwned(alloc: std.mem.Allocator, owned: OwnedString): InlinableString {
        return InlinableString{
            alloc: alloc,
            kind: .Heap,
            inline_buf: InlineString.new(),
            heap_buf: owned,
        };
    }

    /// Creates an `InlinableString` from raw UTF-8 bytes after validation.
    pub static fn fromUtf8(alloc: std.mem.Allocator, raw: []const u8): StringExtError!InlinableString {
        return InlinableString.fromStr(alloc, raw);
    }

    /// Creates an `InlinableString` from raw bytes, replacing invalid UTF-8 with U+FFFD.
    pub static fn fromUtf8Lossy(alloc: std.mem.Allocator, raw: []const u8): !InlinableString {
        const decoded = try decodeUtf8Lossy(alloc, raw);
        if (decoded.len <= INLINE_STRING_CAPACITY) {
            defer { unsafe { alloc.free(decoded); } }
            return InlinableString.fromStr(alloc, decoded) catch unreachable;
        }
        return InlinableString{
            alloc: alloc,
            kind: .Heap,
            inline_buf: InlineString.new(),
            heap_buf: OwnedString{
                alloc: alloc,
                buf: std.ArrayListUnmanaged(u8).fromOwnedSlice(decoded),
            },
        };
    }

    /// Creates an `InlinableString` from UTF-16 code units, failing on unpaired surrogates.
    pub static fn fromUtf16(alloc: std.mem.Allocator, units: []const u16): StringExtError!InlinableString {
        const decoded = try decodeUtf16Strict(alloc, units);
        if (decoded.len <= INLINE_STRING_CAPACITY) {
            defer { unsafe { alloc.free(decoded); } }
            return InlinableString.fromStr(alloc, decoded);
        }
        return InlinableString{
            alloc: alloc,
            kind: .Heap,
            inline_buf: InlineString.new(),
            heap_buf: OwnedString{
                alloc: alloc,
                buf: std.ArrayListUnmanaged(u8).fromOwnedSlice(decoded),
            },
        };
    }

    /// Creates an `InlinableString` from UTF-16 code units, replacing unpaired surrogates with U+FFFD.
    pub static fn fromUtf16Lossy(alloc: std.mem.Allocator, units: []const u16): !InlinableString {
        const decoded = try decodeUtf16Lossy(alloc, units);
        if (decoded.len <= INLINE_STRING_CAPACITY) {
            defer { unsafe { alloc.free(decoded); } }
            return InlinableString.fromStr(alloc, decoded) catch unreachable;
        }
        return InlinableString{
            alloc: alloc,
            kind: .Heap,
            inline_buf: InlineString.new(),
            heap_buf: OwnedString{
                alloc: alloc,
                buf: std.ArrayListUnmanaged(u8).fromOwnedSlice(decoded),
            },
        };
    }

    /// Collects a slice of Unicode scalar values into an `InlinableString` (`FromIterator<char>`).
    pub static fn fromChars(alloc: std.mem.Allocator, chars: []const u21): StringExtError!InlinableString {
        let out = InlinableString.new(alloc);
        errdefer out.deinit();
        for (ch of chars) {
            try out.push(ch);
        }
        return out;
    }

    /// Concatenates a slice of string slices into an `InlinableString` (`FromIterator<&str>`).
    pub static fn fromSlices(alloc: std.mem.Allocator, slices: []const []const u8): StringExtError!InlinableString {
        let total: usize = 0;
        for (s of slices) {
            total += s.len;
        }
        let out = InlinableString.withCapacity(alloc, total) catch {
            return StringExtError.OutOfMemory;
        };
        errdefer out.deinit();
        for (s of slices) {
            try out.pushStr(s);
        }
        return out;
    }

    /// Deserializes a JSON string literal (`"..."`) into an `InlinableString`.
    pub static fn fromJson(alloc: std.mem.Allocator, json: []const u8): SerdeStringError!InlinableString {
        const raw = try deserializeJsonStr(alloc, json);
        if (raw.len <= INLINE_STRING_CAPACITY) {
            defer { unsafe { alloc.free(raw); } }
            return InlinableString.fromStr(alloc, raw) catch {
                return SerdeStringError.InvalidUnicodeEscape;
            };
        }
        return InlinableString{
            alloc: alloc,
            kind: .Heap,
            inline_buf: InlineString.new(),
            heap_buf: OwnedString{
                alloc: alloc,
                buf: std.ArrayListUnmanaged(u8).fromOwnedSlice(raw),
            },
        };
    }

    /// Releases any heap memory owned by this `InlinableString`.
    pub fn deinit(*_) {
        if (_.kind == .Heap) {
            _.heap_buf.deinit();
            _.kind = .Inline;
        }
        _.inline_buf.clear();
    }

    /// Creates a deep copy of this `InlinableString`.
    pub fn clone(alloc: std.mem.Allocator): !InlinableString {
        if (_.kind == .Inline) {
            return InlinableString{
                alloc: alloc,
                kind: .Inline,
                inline_buf: _.inline_buf.clone(),
                heap_buf: OwnedString.new(alloc),
            };
        }
        return InlinableString{
            alloc: alloc,
            kind: .Heap,
            inline_buf: InlineString.new(),
            heap_buf: try _.heap_buf.clone(alloc),
        };
    }

    /// Converts this `InlinableString` into a heap-owned byte slice and resets it to empty inline.
    pub fn intoBytes(*_): ![]u8 {
        if (_.kind == .Heap) {
            _.kind = .Inline;
            return try _.heap_buf.intoBytes();
        }
        const s = _.inline_buf.asStr();
        const copy = try unsafe { _.alloc.dupe(u8, s) };
        _.inline_buf.clear();
        return copy;
    }

    /// Returns `true` if the string is currently stored inline without heap allocation.
    pub fn isInline(): bool {
        return _.kind == .Inline;
    }

    /// Returns `true` if the string is currently stored on the heap.
    pub fn isHeap(): bool {
        return _.kind == .Heap;
    }

    /// Returns the UTF-8 string slice.
    pub fn asStr(): []const u8 {
        return switch (_.kind) {
            .Inline => _.inline_buf.asStr(),
            .Heap => _.heap_buf.asStr(),
        };
    }

    /// Returns the byte slice.
    pub fn asBytes(): []const u8 {
        return _.asStr();
    }

    /// Returns a mutable byte slice over the active contents.
    pub fn asMutBytes(*_): []u8 {
        return switch (_.kind) {
            .Inline => _.inline_buf.asMutBytes(),
            .Heap => _.heap_buf.asMutSlice(),
        };
    }

    /// Returns the byte length of the string.
    pub fn len(): usize {
        return switch (_.kind) {
            .Inline => _.inline_buf.len(),
            .Heap => _.heap_buf.len(),
        };
    }

    /// Returns `true` if the string has byte length 0.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns the current capacity in bytes (`INLINE_STRING_CAPACITY` when inline).
    pub fn capacity(): usize {
        return switch (_.kind) {
            .Inline => INLINE_STRING_CAPACITY,
            .Heap => _.heap_buf.capacity(),
        };
    }

    /// Clears the string to length 0, retaining its current storage kind and capacity.
    pub fn clear(*_) {
        switch (_.kind) {
            .Inline => _.inline_buf.clear(),
            .Heap => _.heap_buf.clear(),
        }
    }

    /// Promotes inline storage to heap storage with at least `min_cap` bytes of capacity.
    fn promoteToHeap(*_, min_cap: usize): StringExtError!void {
        if (_.kind == .Heap) {
            return;
        }
        const cur = _.inline_buf.asStr();
        const target = @max(min_cap, cur.len);
        let owned = OwnedString.withCapacity(_.alloc, target) catch {
            return StringExtError.OutOfMemory;
        };
        owned.pushStr(cur) catch |e| {
            owned.deinit();
            return e;
        };
        _.heap_buf = owned;
        _.inline_buf.clear();
        _.kind = .Heap;
    }

    /// Reserves capacity for at least `additional` more bytes, promoting to heap if needed.
    pub fn reserve(*_, additional: usize): StringExtError!void {
        const needed = _.len() + additional;
        if (_.kind == .Inline) {
            if (needed <= INLINE_STRING_CAPACITY) {
                return;
            }
            try _.promoteToHeap(needed);
            return;
        }
        _.heap_buf.reserve(additional) catch {
            return StringExtError.OutOfMemory;
        };
    }

    /// Reserves exact capacity for `additional` more bytes, promoting to heap if needed.
    pub fn reserveExact(*_, additional: usize): StringExtError!void {
        const needed = _.len() + additional;
        if (_.kind == .Inline) {
            if (needed <= INLINE_STRING_CAPACITY) {
                return;
            }
            try _.promoteToHeap(needed);
            return;
        }
        _.heap_buf.reserveExact(additional) catch {
            return StringExtError.OutOfMemory;
        };
    }

    /// Shrinks capacity to fit the current length.
    /// If currently heap-allocated and `len() <= INLINE_STRING_CAPACITY`, demotes back to inline!
    pub fn shrinkToFit(*_) {
        if (_.kind == .Inline) {
            return;
        }
        const s = _.heap_buf.asStr();
        if (s.len <= INLINE_STRING_CAPACITY) {
            const maybe_inl: InlineString? = InlineString.fromStr(s) catch null;
            if (inl := maybe_inl) {
                _.inline_buf = inl;
                _.heap_buf.deinit();
                _.heap_buf = OwnedString.new(_.alloc);
                _.kind = .Inline;
                return;
            }
        }
        _.heap_buf.shrinkToFit();
    }

    /// Appends a UTF-8 string slice, spilling transparently from inline to heap if needed.
    pub fn pushStr(*_, s: []const u8): StringExtError!void {
        if (!std.unicode.utf8ValidateSlice(s)) {
            return StringExtError.InvalidUtf8;
        }
        if (_.kind == .Inline) {
            if (_.inline_buf.len() + s.len <= INLINE_STRING_CAPACITY) {
                _.inline_buf.pushStr(s) catch return StringExtError.InvalidUtf8;
                return;
            }
            try _.promoteToHeap(_.inline_buf.len() + s.len);
        }
        try _.heap_buf.pushStr(s);
    }

    /// Appends a single Unicode scalar value, spilling to heap if needed.
    pub fn push(*_, ch: u21): StringExtError!void {
        let enc: [4]u8 = undefined;
        const enc_len = std.unicode.utf8Encode(ch, &enc) catch {
            return StringExtError.InvalidCodepoint;
        };
        try _.pushStr(enc[0..enc_len]);
    }

    /// Extends the string with a slice of Unicode scalar values (`Extend<char>`).
    pub fn extendChars(*_, chars: []const u21): StringExtError!void {
        for (ch of chars) {
            try _.push(ch);
        }
    }

    /// Extends the string with multiple UTF-8 slices (`Extend<&str>`).
    pub fn extendSlices(*_, slices: []const []const u8): StringExtError!void {
        for (s of slices) {
            try _.pushStr(s);
        }
    }

    /// Shortens the string to `new_len` bytes if `new_len < len()`.
    pub fn truncate(*_, new_len: usize): StringExtError!void {
        switch (_.kind) {
            .Inline => {
                _.inline_buf.truncate(new_len) catch {
                    return StringExtError.InvalidUtf8Boundary;
                };
            },
            .Heap => try _.heap_buf.truncate(new_len),
        }
    }

    /// Removes and returns the last Unicode scalar value, or `null` if empty.
    pub fn pop(*_): u21? {
        return switch (_.kind) {
            .Inline => _.inline_buf.pop(),
            .Heap => _.heap_buf.pop(),
        };
    }

    /// Removes and returns the Unicode scalar value at byte index `idx`.
    pub fn remove(*_, idx: usize): StringExtError!u21 {
        switch (_.kind) {
            .Inline => {
                return _.inline_buf.remove(idx) catch |e| {
                    return switch (e) {
                        error.IndexOutOfBounds => StringExtError.IndexOutOfBounds,
                        error.InvalidUtf8Boundary => StringExtError.InvalidUtf8Boundary,
                        else => StringExtError.InvalidUtf8,
                    };
                };
            },
            .Heap => return try _.heap_buf.remove(idx),
        }
    }

    /// Inserts a Unicode scalar value at byte index `idx`, spilling to heap if needed.
    pub fn insert(*_, idx: usize, ch: u21): StringExtError!void {
        let enc: [4]u8 = undefined;
        const enc_len = std.unicode.utf8Encode(ch, &enc) catch {
            return StringExtError.InvalidCodepoint;
        };
        try _.insertStr(idx, enc[0..enc_len]);
    }

    /// Inserts a UTF-8 string slice at byte index `idx`, spilling to heap if needed.
    pub fn insertStr(*_, idx: usize, s: []const u8): StringExtError!void {
        const cur = _.len();
        if (idx > cur) {
            return StringExtError.IndexOutOfBounds;
        }
        if (!isUtf8CharBoundary(_.asStr(), idx)) {
            return StringExtError.InvalidUtf8Boundary;
        }
        if (!std.unicode.utf8ValidateSlice(s)) {
            return StringExtError.InvalidUtf8;
        }
        if (_.kind == .Inline) {
            if (cur + s.len <= INLINE_STRING_CAPACITY) {
                _.inline_buf.insertStr(idx, s) catch return StringExtError.InvalidUtf8;
                return;
            }
            try _.promoteToHeap(cur + s.len);
        }
        try _.heap_buf.insertStr(idx, s);
    }

    /// Retains only codepoints for which `predicate(cp)` returns `true`.
    pub fn retain(*_, predicate: fn(u21) bool) {
        switch (_.kind) {
            .Inline => _.inline_buf.retain(predicate),
            .Heap => _.heap_buf.retain(predicate),
        }
    }

    /// Returns subslice `[start..end]` after checking bounds and UTF-8 boundaries.
    pub fn sliceRange(start: usize, end: usize): StringExtError![]const u8 {
        const s = _.asStr();
        if (start > end || end > s.len) {
            return StringExtError.IndexOutOfBounds;
        }
        if (!isUtf8CharBoundary(s, start) || !isUtf8CharBoundary(s, end)) {
            return StringExtError.InvalidUtf8Boundary;
        }
        return s[start..end];
    }

    /// Returns subslice `[0..end]`.
    pub fn sliceTo(end: usize): StringExtError![]const u8 {
        return _.sliceRange(0, end);
    }

    /// Returns subslice `[start..len]`.
    pub fn sliceFrom(start: usize): StringExtError![]const u8 {
        return _.sliceRange(start, _.len());
    }

    /// Serializes this string as a JSON string literal (`"..."`).
    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        return serializeJsonStr(alloc, _.asStr());
    }

    /// Compares equality with another `InlinableString`.
    pub fn eql(other: InlinableString): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Compares equality with a UTF-8 string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographically orders this string against another `InlinableString`.
    pub fn order(other: InlinableString): std.math.Order {
        return std.mem.order(u8, _.asStr(), other.asStr());
    }

    /// Lexicographically orders this string against a UTF-8 slice.
    pub fn orderStr(other: []const u8): std.math.Order {
        return std.mem.order(u8, _.asStr(), other);
    }

    /// Returns the 64-bit hash of the string contents.
    pub fn hash(): u64 {
        return hashStrBytes(_.asStr());
    }

    /// Returns `true` if this string starts with `prefix`.
    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.asStr(), prefix);
    }

    /// Returns `true` if this string ends with `suffix`.
    pub fn endsWith(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.asStr(), suffix);
    }

    /// Returns `true` if `needle` occurs in this string.
    pub fn contains(needle: []const u8): bool {
        return std.mem.indexOf(u8, _.asStr(), needle) != null;
    }

    /// Returns the first byte index of `needle`, or `null`.
    pub fn find(needle: []const u8): usize? {
        return std.mem.indexOf(u8, _.asStr(), needle);
    }

    /// Returns the last byte index of `needle`, or `null`.
    pub fn rfind(needle: []const u8): usize? {
        return std.mem.lastIndexOf(u8, _.asStr(), needle);
    }

    /// Returns a slice with leading and trailing ASCII whitespace trimmed.
    pub fn trim(): []const u8 {
        return std.mem.trim(u8, _.asStr(), " \t\r\n");
    }

    /// `fmt::Write::write_str` equivalent.
    pub fn writeStr(*_, s: []const u8): StringExtError!void {
        return _.pushStr(s);
    }

    /// `fmt::Write::write_char` equivalent.
    pub fn writeChar(*_, ch: u21): StringExtError!void {
        return _.push(ch);
    }

    /// Concatenates `other` onto a fresh copy of this string (`Add<&str>` equivalent).
    pub fn concat(alloc: std.mem.Allocator, other: []const u8): StringExtError!InlinableString {
        let out = InlinableString.withCapacity(alloc, _.len() + other.len) catch {
            return StringExtError.OutOfMemory;
        };
        errdefer out.deinit();
        try out.pushStr(_.asStr());
        try out.pushStr(other);
        return out;
    }

    /// Splits the string into two at byte index `at`, returning the `[at..len]` tail as a new `InlinableString`.
    pub fn splitOff(*_, at: usize): StringExtError!InlinableString {
        const cur = _.len();
        if (at > cur) {
            return StringExtError.IndexOutOfBounds;
        }
        if (!isUtf8CharBoundary(_.asStr(), at)) {
            return StringExtError.InvalidUtf8Boundary;
        }
        const tail = try InlinableString.fromStr(_.alloc, _.asStr()[at..cur]);
        try _.truncate(at);
        return tail;
    }

    /// Removes the specified `[start..end]` byte range from the string and returns it as a new `InlinableString`.
    pub fn drainRange(*_, start: usize, end: usize): StringExtError!InlinableString {
        const cur = _.len();
        if (start > end || end > cur) {
            return StringExtError.IndexOutOfBounds;
        }
        const s = _.asStr();
        if (!isUtf8CharBoundary(s, start) || !isUtf8CharBoundary(s, end)) {
            return StringExtError.InvalidUtf8Boundary;
        }
        let removed = try InlinableString.fromStr(_.alloc, s[start..end]);
        errdefer removed.deinit();
        const tail_len = cur - end;
        if (tail_len > 0 && end > start) {
            let mut_bytes = _.asMutBytes();
            for (i of 0..tail_len) {
                mut_bytes[start + i] = mut_bytes[end + i];
            }
        }
        try _.truncate(cur - (end - start));
        return removed;
    }

    /// Returns a new `InlinableString` with this string repeated `n` times.
    pub fn repeat(alloc: std.mem.Allocator, n: usize): StringExtError!InlinableString {
        const cur = _.asStr();
        let out = InlinableString.withCapacity(alloc, cur.len * n) catch {
            return StringExtError.OutOfMemory;
        };
        errdefer out.deinit();
        for (_i of 0..n) {
            * = _i;
            try out.pushStr(cur);
        }
        return out;
    }

    /// Returns a new `InlinableString` with all occurrences of `needle` replaced by `replacement`.
    pub fn replace(
        alloc: std.mem.Allocator,
        needle: []const u8,
        replacement: []const u8,
    ): StringExtError!InlinableString {
        const cur = _.asStr();
        if (needle.len == 0) {
            return InlinableString.fromStr(alloc, cur);
        }
        let out = InlinableString.new(alloc);
        errdefer out.deinit();
        let pos: usize = 0;
        while (pos < cur.len) {
            if (found := std.mem.indexOfPos(u8, cur, pos, needle)) {
                try out.pushStr(cur[pos..found]);
                try out.pushStr(replacement);
                pos = found + needle.len;
            } else {
                try out.pushStr(cur[pos..]);
                break;
            }
        }
        return out;
    }

    /// Returns the number of Unicode scalar values in this string.
    pub fn charCount(): usize {
        const s = _.asStr();
        let count: usize = 0;
        let i: usize = 0;
        while (i < s.len) {
            const seq = std.unicode.utf8ByteSequenceLength(s[i]) catch 1;
            i = @min(i + seq, s.len);
            count += 1;
        }
        return count;
    }

    /// Converts this `InlinableString` into a heap-allocated `OwnedString`.
    pub fn intoOwnedString(*_): StringExtError!OwnedString {
        if (_.kind == .Heap) {
            const owned = _.heap_buf;
            _.heap_buf = OwnedString.new(_.alloc);
            _.kind = .Inline;
            return owned;
        }
        const owned = try OwnedString.fromStr(_.alloc, _.inline_buf.asStr());
        _.inline_buf.clear();
        return owned;
    }
}

/// Iterator over UTF-8 Unicode scalar values (`u21`) of a string slice.
pub struct CharsIter {
    bytes: []const u8,
    pos: usize,

    pub static fn init(s: []const u8): CharsIter {
        return CharsIter{ bytes: s, pos: 0 };
    }

    pub fn next(*_): u21? {
        if (_.pos >= _.bytes.len) return null;
        const seq_len = std.unicode.utf8ByteSequenceLength(_.bytes[_.pos]) catch 1;
        const end = @min(_.pos + seq_len, _.bytes.len);
        const cp = std.unicode.utf8Decode(_.bytes[_.pos..end]) catch 0xFFFD;
        _.pos = end;
        return cp;
    }
}
