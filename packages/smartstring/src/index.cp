// Source: crates.io/smartstring@2.0.0 (https://github.com/bodil/smartstring, MPL-2.0+) | Upstream LOC: 2098 -> CP LOC: 1758 (83.8%)
// Compact inline-optimized UTF-8 string with Small String Optimization (SSO).
//
// Strings up to MAX_INLINE (23 bytes on 64-bit) are stored inline on the stack with
// zero heap allocation. Exceeding 23 bytes transparently promotes to heap-backed BoxedString.
// - `SmartString(.Compact)` (`CompactString`): re-inlines automatically when shrinking <= 23 bytes.
// - `SmartString(.LazyCompact)` (`LazyCompactString`): stays boxed once heap-allocated.

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    MAX_INLINE,
    SmartStringMode,
    Discriminant,
    Marker,
    SmartStringError,
    DecodedChar,
    isCharBoundary,
    utf8CharLen,
    decodeUtf8At,
    prevCharBoundary,
    nextCharBoundary,
    validateUtf8,
    encodeUtf8Char,
} from "./marker";
import { InlineString, BoxedString } from "./storage";
import {
    StrOrder,
    CharIndex,
    CharsIter,
    CharIndicesIter,
    SplitByteIter,
    LinesIter,
    strCmp,
    strEql,
    eqIgnoreAsciiCase,
    strStartsWith,
    strEndsWith,
    strFind,
    strRfind,
    strContains,
    isAsciiWhitespace,
    strTrimStart,
    strTrimEnd,
    strTrim,
    countChars,
    hashFnv1a64,
    SplitPair,
    strStripPrefix,
    strStripSuffix,
    strSplitOnce,
    strRsplitOnce,
    strCountMatches,
    isAscii,
    strReplaceAlloc,
    strJoinAlloc,
} from "./ops";

export {
    MAX_INLINE,
    SmartStringMode,
    Discriminant,
    Marker,
    SmartStringError,
    DecodedChar,
    isCharBoundary,
    utf8CharLen,
    decodeUtf8At,
    prevCharBoundary,
    nextCharBoundary,
    validateUtf8,
    encodeUtf8Char,
    InlineString,
    BoxedString,
    StrOrder,
    CharIndex,
    CharsIter,
    CharIndicesIter,
    SplitByteIter,
    LinesIter,
    strCmp,
    strEql,
    eqIgnoreAsciiCase,
    strStartsWith,
    strEndsWith,
    strFind,
    strRfind,
    strContains,
    isAsciiWhitespace,
    strTrimStart,
    strTrimEnd,
    strTrim,
    countChars,
    hashFnv1a64,
    SplitPair,
    strStripPrefix,
    strStripSuffix,
    strSplitOnce,
    strRsplitOnce,
    strCountMatches,
    isAscii,
    strReplaceAlloc,
    strJoinAlloc,
};

/// Internal storage union of `SmartString`.
pub union(enum) SmartStorage {
    Inline: InlineString,
    Boxed: BoxedString,
}

/// Compact inline-optimized UTF-8 string parameterized by `mode` (`.Compact` or `.LazyCompact`).
/// Mirrors upstream `smartstring::SmartString<Mode>`.
pub fn SmartString(comptime mode_val: SmartStringMode): type {
    return struct {
        const Self = @This();
        pub const MODE: SmartStringMode = mode_val;
        pub const DEALLOC: bool = mode_val.shouldDealloc();

        alloc: std.mem.Allocator,
        storage: SmartStorage = SmartStorage{ .Inline = InlineString.init() },

        /// Creates an empty inline `SmartString` (zero heap allocation).
        pub static fn init(alloc: std.mem.Allocator): Self {
            return Self{
                alloc: alloc,
                storage: SmartStorage{ .Inline = InlineString.init() },
            };
        }

        /// Alias for `init` matching Rust `SmartString::new`.
        pub static fn new(alloc: std.mem.Allocator): Self {
            return Self.init(alloc);
        }

        /// Creates an empty `SmartString` with at least `cap` bytes of capacity.
        /// Stays inline if `cap <= MAX_INLINE`; otherwise allocates a `BoxedString`.
        pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): SmartStringError!Self {
            if (cap <= MAX_INLINE) {
                return Self.init(alloc);
            }
            const boxed = try BoxedString.withCapacity(alloc, cap);
            return Self{
                alloc: alloc,
                storage: SmartStorage{ .Boxed = boxed },
            };
        }

        /// Creates a `SmartString` from a UTF-8 slice (inline if `s.len <= MAX_INLINE`).
        pub static fn fromSlice(alloc: std.mem.Allocator, s: []const u8): SmartStringError!Self {
            if (s.len <= MAX_INLINE) {
                const inl = try InlineString.fromSlice(s);
                return Self{
                    alloc: alloc,
                    storage: SmartStorage{ .Inline = inl },
                };
            }
            const boxed = try BoxedString.fromSlice(alloc, s);
            return Self{
                alloc: alloc,
                storage: SmartStorage{ .Boxed = boxed },
            };
        }

        /// Creates a `SmartString` from raw bytes after validating UTF-8.
        pub static fn fromUtf8(alloc: std.mem.Allocator, bytes: []const u8): SmartStringError!Self {
            if (!validateUtf8(bytes)) return SmartStringError.InvalidUtf8;
            return Self.fromSlice(alloc, bytes);
        }

        /// Creates a `SmartString` from raw bytes, replacing invalid UTF-8 sequences with U+FFFD.
        pub static fn fromUtf8Lossy(alloc: std.mem.Allocator, bytes: []const u8): SmartStringError!Self {
            if (validateUtf8(bytes)) {
                return Self.fromSlice(alloc, bytes);
            }
            let out = Self.init(alloc);
            errdefer out.deinit();
            let i: usize = 0;
            while (i < bytes.len) {
                const decoded = decodeUtf8At(bytes, i) catch {
                    try out.pushChar(0xFFFD);
                    i += 1;
                    continue;
                };
                try out.pushStr(bytes[i .. i + decoded.byte_len]);
                i += decoded.byte_len;
            }
            return out;
        }

        /// Creates a `SmartString` containing a single Unicode scalar codepoint.
        pub static fn fromChar(alloc: std.mem.Allocator, cp: u21): SmartStringError!Self {
            let enc: [4]u8 = undefined;
            const n = try encodeUtf8Char(cp, &enc);
            return Self.fromSlice(alloc, enc[0..n]);
        }

        /// Creates a `SmartString` by repeating `s` `count` times.
        pub static fn fromRepeated(
            alloc: std.mem.Allocator,
            s: []const u8,
            count: usize,
        ): SmartStringError!Self {
            const total = std.math.mul(usize, s.len, count) catch {
                return SmartStringError.CapacityOverflow;
            };
            let out = try Self.withCapacity(alloc, total);
            errdefer out.deinit();
            for (i of 0..count) {
                * = i;
                try out.pushStr(s);
            }
            return out;
        }

        /// Deserializes a `SmartString` from a `cap:json` `JsonValue` (mirrors `src/serde.rs`).
        pub static fn fromJsonValue(alloc: std.mem.Allocator, val: JsonValue): SmartStringError!Self {
            if (val.tag != .String) return SmartStringError.InvalidJsonValue;
            return Self.fromSlice(alloc, val.str_val);
        }

        /// Serializes this `SmartString` as a borrowed `cap:json` `JsonValue` string.
        pub fn toJsonValue(*_): JsonValue {
            return JsonValue{
                tag: .String,
                str_val: _.asStr(),
            };
        }

        /// Returns true if this string is currently stored inline (zero heap allocation).
        pub fn isInline(): bool {
            return switch (_.storage) {
                .Inline => true,
                .Boxed => false,
            };
        }

        /// Returns true if this string is currently heap-allocated.
        pub fn isBoxed(): bool {
            return !_.isInline();
        }

        /// Returns the byte length of this string.
        pub fn len(): usize {
            return switch (_.storage) {
                .Inline => |inl| inl.len(),
                .Boxed => |b| b.len(),
            };
        }

        /// Returns true if byte length is 0.
        pub fn isEmpty(): bool {
            return _.len() == 0;
        }

        /// Returns the current byte capacity (at least `MAX_INLINE` when inline).
        pub fn capacity(): usize {
            return switch (_.storage) {
                .Inline => |inl| inl.capacity(),
                .Boxed => |b| b.capacity(),
            };
        }

        /// Returns the number of Unicode scalar codepoints in this string.
        pub fn charCount(*_): usize {
            return countChars(_.asStr());
        }

        /// Returns a read-only UTF-8 slice of this string.
        pub fn asStr(*_): []const u8 {
            return switch (_.storage) {
                .Inline => |*inl| inl.asStr(),
                .Boxed => |b| b.asStr(),
            };
        }

        /// Returns a read-only byte slice of this string.
        pub fn asBytes(*_): []const u8 {
            return _.asStr();
        }

        /// Returns a mutable byte slice of this string.
        pub fn asMutBytes(*_): []u8 {
            return switch (_.storage) {
                .Inline => |*inl| inl.asMutBytes(),
                .Boxed => |*b| b.asMutBytes(),
            };
        }

        /// Promotes an inline string to heap-backed `BoxedString` with `extra_cap` spare bytes.
        pub fn promoteToBoxed(*_, extra_cap: usize): SmartStringError!void {
            switch (_.storage) {
                .Boxed => { return; },
                .Inline => |*inl| {
                    const boxed = try BoxedString.fromInline(_.alloc, inl, extra_cap);
                    _.storage = SmartStorage{ .Boxed = boxed };
                },
            }
        }

        /// Demotes a `BoxedString` back to `InlineString` if `len() <= MAX_INLINE` and
        /// `DEALLOC` is enabled (or `force` is true).
        pub fn tryDemoteToInline(*_, force: bool) {
            if (!force && !DEALLOC) return;
            switch (_.storage) {
                .Inline => { return; },
                .Boxed => |*b| {
                    if (b.len() <= MAX_INLINE) {
                        const inl = InlineString.fromSlice(b.asStr()) catch return;
                        b.deinit(_.alloc);
                        _.storage = SmartStorage{ .Inline = inl };
                    }
                },
            }
        }

        /// Reserves capacity for at least `additional` more bytes.
        pub fn reserve(*_, additional: usize): SmartStringError!void {
            const cur = _.len();
            const needed = std.math.add(usize, cur, additional) catch {
                return SmartStringError.CapacityOverflow;
            };
            switch (_.storage) {
                .Inline => {
                    if (needed <= MAX_INLINE) return;
                    try _.promoteToBoxed(additional);
                },
                .Boxed => |*b| {
                    try b.reserve(_.alloc, additional);
                },
            }
        }

        /// Reserves exact capacity for at least `additional` more bytes.
        pub fn reserveExact(*_, additional: usize): SmartStringError!void {
            const cur = _.len();
            const needed = std.math.add(usize, cur, additional) catch {
                return SmartStringError.CapacityOverflow;
            };
            switch (_.storage) {
                .Inline => {
                    if (needed <= MAX_INLINE) return;
                    try _.promoteToBoxed(additional);
                },
                .Boxed => |*b| {
                    try b.reserveExact(_.alloc, additional);
                },
            }
        }

        /// Shrinks capacity to fit current length; re-inlines if `len() <= MAX_INLINE`.
        pub fn shrinkToFit(*_) {
            switch (_.storage) {
                .Inline => { return; },
                .Boxed => |*b| {
                    if (b.len() <= MAX_INLINE) {
                        _.tryDemoteToInline(true);
                    } else {
                        b.shrinkToFit(_.alloc);
                    }
                },
            }
        }

        /// Shrinks capacity to `max(len(), min_capacity)`, re-inlining if possible.
        pub fn shrinkTo(*_, min_capacity: usize) {
            switch (_.storage) {
                .Inline => { return; },
                .Boxed => |*b| {
                    if (b.len() <= MAX_INLINE && min_capacity <= MAX_INLINE) {
                        _.tryDemoteToInline(true);
                    } else {
                        b.shrinkTo(_.alloc, min_capacity);
                    }
                },
            }
        }

        /// Appends a single byte, promoting to heap if inline capacity is exceeded.
        pub fn pushByte(*_, byte_val: u8): SmartStringError!void {
            switch (_.storage) {
                .Inline => |*inl| {
                    if (inl.len() + 1 <= MAX_INLINE) {
                        try inl.pushByte(byte_val);
                        return;
                    }
                    try _.promoteToBoxed(1);
                },
                .Boxed => {},
            }
            switch (_.storage) {
                .Boxed => |*b| try b.pushByte(_.alloc, byte_val),
                .Inline => {},
            }
        }

        /// Appends a single Unicode scalar codepoint (`char`).
        pub fn pushChar(*_, cp: u21): SmartStringError!void {
            let enc: [4]u8 = undefined;
            const n = try encodeUtf8Char(cp, &enc);
            try _.pushStr(enc[0..n]);
        }

        /// Alias for `pushChar` matching Rust `SmartString::push`.
        pub fn push(*_, cp: u21): SmartStringError!void {
            try _.pushChar(cp);
        }

        /// Appends a UTF-8 string slice, promoting to heap only if needed.
        pub fn pushStr(*_, s: []const u8): SmartStringError!void {
            if (s.len == 0) return;
            switch (_.storage) {
                .Inline => |*inl| {
                    if (inl.len() + s.len <= MAX_INLINE) {
                        try inl.pushStr(s);
                        return;
                    }
                    try _.promoteToBoxed(s.len);
                },
                .Boxed => {},
            }
            switch (_.storage) {
                .Boxed => |*b| try b.pushStr(_.alloc, s),
                .Inline => {},
            }
        }

        /// Pops the last Unicode scalar codepoint, demoting back to inline in `Compact` mode.
        pub fn pop(*_): u21? {
            const res = switch (_.storage) {
                .Inline => |*inl| inl.pop(),
                .Boxed => |*b| b.pop(),
            };
            _.tryDemoteToInline(false);
            return res;
        }

        /// Truncates the string to `new_len` bytes, demoting back to inline in `Compact` mode.
        pub fn truncate(*_, new_len: usize): SmartStringError!void {
            switch (_.storage) {
                .Inline => |*inl| try inl.truncate(new_len),
                .Boxed => |*b| try b.truncate(new_len),
            }
            _.tryDemoteToInline(false);
        }

        /// Clears the string to length 0, demoting back to inline in `Compact` mode.
        pub fn clear(*_) {
            switch (_.storage) {
                .Inline => |*inl| inl.clear(),
                .Boxed => |*b| b.clear(),
            }
            _.tryDemoteToInline(false);
        }

        /// Inserts a UTF-8 slice at byte offset `idx`.
        pub fn insertStr(*_, idx: usize, s: []const u8): SmartStringError!void {
            switch (_.storage) {
                .Inline => |*inl| {
                    if (inl.len() + s.len <= MAX_INLINE) {
                        try inl.insertStr(idx, s);
                        return;
                    }
                    try _.promoteToBoxed(s.len);
                },
                .Boxed => {},
            }
            switch (_.storage) {
                .Boxed => |*b| try b.insertStr(_.alloc, idx, s),
                .Inline => {},
            }
        }

        /// Inserts a single Unicode scalar codepoint at byte offset `idx`.
        pub fn insert(*_, idx: usize, cp: u21): SmartStringError!void {
            let enc: [4]u8 = undefined;
            const n = try encodeUtf8Char(cp, &enc);
            try _.insertStr(idx, enc[0..n]);
        }

        /// Removes and returns the Unicode scalar codepoint at byte offset `idx`.
        pub fn remove(*_, idx: usize): SmartStringError!u21 {
            const cp = switch (_.storage) {
                .Inline => |*inl| try inl.removeChar(idx),
                .Boxed => |*b| try b.removeChar(idx),
            };
            _.tryDemoteToInline(false);
            return cp;
        }

        /// Replaces byte range `[start..end]` with `replacement`.
        pub fn replaceRange(
            *_,
            start: usize,
            end: usize,
            replacement: []const u8,
        ): SmartStringError!void {
            const cur = _.len();
            if (start > end || end > cur) return SmartStringError.IndexOutOfBounds;
            const new_len = cur - (end - start) + replacement.len;
            switch (_.storage) {
                .Inline => |*inl| {
                    if (new_len <= MAX_INLINE) {
                        try inl.replaceRange(start, end, replacement);
                        return;
                    }
                    try _.promoteToBoxed(new_len - cur);
                },
                .Boxed => {},
            }
            switch (_.storage) {
                .Boxed => |*b| try b.replaceRange(_.alloc, start, end, replacement),
                .Inline => {},
            }
            _.tryDemoteToInline(false);
        }

        /// Retains only UTF-8 codepoints satisfying `predicate`.
        pub fn retain(*_, predicate: *const fn (u21) bool) {
            switch (_.storage) {
                .Inline => |*inl| inl.retain(predicate),
                .Boxed => |*b| b.retain(predicate),
            }
            _.tryDemoteToInline(false);
        }

        /// Splits the string at byte offset `at`, keeping `[0..at]` and returning `[at..len]`.
        pub fn splitOff(*_, at: usize): SmartStringError!Self {
            const s = _.asStr();
            if (at > s.len) return SmartStringError.IndexOutOfBounds;
            if (!isCharBoundary(s, at)) return SmartStringError.InvalidCharBoundary;
            const tail = try Self.fromSlice(_.alloc, s[at..s.len]);
            try _.truncate(at);
            return tail;
        }

        /// Converts ASCII uppercase letters to lowercase in-place.
        pub fn makeAsciiLowercase(*_) {
            switch (_.storage) {
                .Inline => |*inl| inl.makeAsciiLowercase(),
                .Boxed => |*b| b.makeAsciiLowercase(),
            }
        }

        /// Converts ASCII lowercase letters to uppercase in-place.
        pub fn makeAsciiUppercase(*_) {
            switch (_.storage) {
                .Inline => |*inl| inl.makeAsciiUppercase(),
                .Boxed => |*b| b.makeAsciiUppercase(),
            }
        }

        /// Returns a UTF-8 codepoint iterator over this string.
        pub fn chars(*_): CharsIter {
            return CharsIter.init(_.asStr());
        }

        /// Returns a `(byte_index, codepoint)` iterator over this string.
        pub fn charIndices(*_): CharIndicesIter {
            return CharIndicesIter.init(_.asStr());
        }

        /// Returns an iterator splitting this string on ASCII byte `delim`.
        pub fn splitByte(*_, delim: u8): SplitByteIter {
            return SplitByteIter.init(_.asStr(), delim);
        }

        /// Returns a line iterator over this string.
        pub fn lines(*_): LinesIter {
            return LinesIter.init(_.asStr());
        }

        /// Returns true if this string starts with `prefix`.
        pub fn startsWith(*_, prefix: []const u8): bool {
            return strStartsWith(_.asStr(), prefix);
        }

        /// Returns true if this string ends with `suffix`.
        pub fn endsWith(*_, suffix: []const u8): bool {
            return strEndsWith(_.asStr(), suffix);
        }

        /// Returns true if this string contains `needle`.
        pub fn contains(*_, needle: []const u8): bool {
            return strContains(_.asStr(), needle);
        }

        /// Returns the first byte index of `needle`, or `null`.
        pub fn find(*_, needle: []const u8): usize? {
            return strFind(_.asStr(), needle);
        }

        /// Returns the last byte index of `needle`, or `null`.
        pub fn rfind(*_, needle: []const u8): usize? {
            return strRfind(_.asStr(), needle);
        }

        /// Returns a trimmed view (ASCII whitespace removed from both ends).
        pub fn trim(*_): []const u8 {
            return strTrim(_.asStr());
        }

        /// Returns a view with leading ASCII whitespace removed.
        pub fn trimStart(*_): []const u8 {
            return strTrimStart(_.asStr());
        }

        /// Returns a view with trailing ASCII whitespace removed.
        pub fn trimEnd(*_): []const u8 {
            return strTrimEnd(_.asStr());
        }

        /// Returns an exact deep clone of this `SmartString`.
        pub fn clone(*_): SmartStringError!Self {
            return Self.fromSlice(_.alloc, _.asStr());
        }

        /// Compares equality against another `SmartString` of the same mode.
        pub fn eql(*_, other: *Self): bool {
            return strEql(_.asStr(), other.asStr());
        }

        /// Compares equality against a raw UTF-8 slice.
        pub fn eqlStr(*_, other: []const u8): bool {
            return strEql(_.asStr(), other);
        }

        /// Compares ASCII case-insensitive equality against a UTF-8 slice.
        pub fn eqlIgnoreAsciiCase(*_, other: []const u8): bool {
            return eqIgnoreAsciiCase(_.asStr(), other);
        }

        /// Lexicographically compares against another `SmartString`.
        pub fn cmp(*_, other: *Self): StrOrder {
            return strCmp(_.asStr(), other.asStr());
        }

        /// Lexicographically compares against a raw UTF-8 slice.
        pub fn cmpStr(*_, other: []const u8): StrOrder {
            return strCmp(_.asStr(), other);
        }

        /// Computes deterministic 64-bit FNV-1a hash (independent of inline vs boxed state).
        pub fn hash(*_): u64 {
            return hashFnv1a64(_.asStr());
        }

        /// Consumes this `SmartString` and returns a heap-allocated `[]u8` slice owned by caller.
        pub fn intoOwnedSlice(*_): SmartStringError![]u8 {
            switch (_.storage) {
                .Inline => |*inl| {
                    const duped = unsafe { _.alloc.dupe(u8, inl.asStr()) } catch return SmartStringError.OutOfMemory;
                    inl.clear();
                    return duped;
                },
                .Boxed => |*b| {
                    const owned = try b.toOwnedSlice(_.alloc);
                    _.storage = SmartStorage{ .Inline = InlineString.init() };
                    return owned;
                },
            }
        }

        /// Releases any heap memory if boxed and resets to an empty inline string.
        pub fn deinit(*_) {
            switch (_.storage) {
                .Inline => {},
                .Boxed => |*b| {
                    b.deinit(_.alloc);
                    _.storage = SmartStorage{ .Inline = InlineString.init() };
                },
            }
        }
    };
}

/// Default compact SmartString (`DEALLOC = true`, re-inlines on shrink <= 23 bytes).
pub type CompactString = SmartString(.Compact);

/// Lazy compact SmartString (`DEALLOC = false`, stays boxed once heap-allocated).
pub type LazyCompactString = SmartString(.LazyCompact);

/// Draining iterator over a byte range `[start..end]` of a `SmartString`,
/// removing the drained range on `deinit()` (mirrors upstream `src/iter.rs::Drain`).
pub fn Drain(comptime mode_val: SmartStringMode): type {
    return struct {
        const Self = @This();
        const Target = SmartString(mode_val);

        target: *Target,
        range_start: usize,
        range_end: usize,
        cursor: usize,
        finished: bool = false,

        pub static fn init(
            str_ptr: *Target,
            start: usize,
            end: usize,
        ): SmartStringError!Self {
            const s = str_ptr.asStr();
            if (start > end || end > s.len) return SmartStringError.IndexOutOfBounds;
            if (!isCharBoundary(s, start) || !isCharBoundary(s, end)) {
                return SmartStringError.InvalidCharBoundary;
            }
            return Self{
                target: str_ptr,
                range_start: start,
                range_end: end,
                cursor: start,
                finished: false,
            };
        }

        /// Yields the next Unicode scalar codepoint from the drained range.
        pub fn next(*_): u21? {
            if (_.finished || _.cursor >= _.range_end) return null;
            const s = _.target.asStr();
            const decoded = decodeUtf8At(s[0.._.range_end], _.cursor) catch return null;
            _.cursor += decoded.byte_len;
            return decoded.codepoint;
        }

        /// Returns the remaining unyielded slice within the drain range.
        pub fn asStr(*_): []const u8 {
            if (_.finished) return "";
            const s = _.target.asStr();
            return s[_.cursor.._.range_end];
        }

        /// Removes the drained byte range `[range_start..range_end]` from the target string.
        pub fn deinit(*_) {
            if (!_.finished) {
                _.finished = true;
                _.target.replaceRange(_.range_start, _.range_end, "") catch {};
            }
        }
    };
}
