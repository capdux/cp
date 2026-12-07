// WTF-8 types: CodePoint, Wtf8, Wtf8Buf, Wtf8CodePoints, IllFormedUtf16CodeUnits
// Mirrors hstr/src/wtf8/mod.rs.
const std = @import("std");
import {
    MAX_CODE_POINT,
    LEAD_SURROGATE_MIN,
    LEAD_SURROGATE_MAX,
    TRAIL_SURROGATE_MIN,
    TRAIL_SURROGATE_MAX,
    codePointLenUtf8,
    codePointLenUtf16,
    encodeUtf8Raw,
    encodeUtf16Raw,
    isCodePointBoundaryBytes,
    nextCodePointAt,
    decodeSurrogate,
    decodeSurrogatePair,
    validateWtf8,
    validateUtf8,
    decodeUtf16,
} from "./wtf8_codec.cp";

pub error Wtf8Error {
    InvalidWtf8,
    InvalidUtf8,
    InvalidSliceBounds,
    OutOfMemory,
}

/// A Unicode code point: any value in 0x0000..=0x10FFFF, including surrogates (0xD800..=0xDFFF).
pub struct CodePoint {
    pub value: u32,

    pub static fn fromU32(value: u32): CodePoint? {
        if (value > MAX_CODE_POINT) return null;
        return CodePoint { value: value };
    }

    pub static fn fromU32Unchecked(value: u32): CodePoint {
        return CodePoint { value: value };
    }

    pub static fn fromChar(c: u21): CodePoint {
        return CodePoint { value: @as(u32, c) };
    }

    pub fn toU32(): u32 {
        return _.value;
    }

    pub fn isSurrogate(): bool {
        return _.value >= LEAD_SURROGATE_MIN && _.value <= TRAIL_SURROGATE_MAX;
    }

    pub fn isLeadSurrogate(): bool {
        return _.value >= LEAD_SURROGATE_MIN && _.value <= LEAD_SURROGATE_MAX;
    }

    pub fn isTrailSurrogate(): bool {
        return _.value >= TRAIL_SURROGATE_MIN && _.value <= TRAIL_SURROGATE_MAX;
    }

    /// Returns the Unicode scalar value if not a surrogate, otherwise null.
    pub fn toChar(): u21? {
        if (_.isSurrogate() || _.value > MAX_CODE_POINT) return null;
        return @intCast(_.value);
    }

    /// Returns the Unicode scalar value, replacing surrogates with U+FFFD.
    pub fn toCharLossy(): u21 {
        return _.toChar() orelse 0xFFFD;
    }

    pub fn toLeadSurrogate(): u16? {
        if (_.isLeadSurrogate()) return @intCast(_.value);
        return null;
    }

    pub fn toTrailSurrogate(): u16? {
        if (_.isTrailSurrogate()) return @intCast(_.value);
        return null;
    }

    pub fn lenUtf8(): usize {
        return codePointLenUtf8(_.value);
    }

    pub fn lenUtf16(): usize {
        return codePointLenUtf16(_.value);
    }

    pub fn encodeUtf8(dst: []u8): usize? {
        return encodeUtf8Raw(_.value, dst);
    }

    pub fn encodeUtf16(dst: []u16): usize? {
        return encodeUtf16Raw(_.value, dst);
    }

    pub fn eql(other: CodePoint): bool {
        return _.value == other.value;
    }

    pub fn cmp(other: CodePoint): std.math.Order {
        return std.math.order(_.value, other.value);
    }
}

/// Iterator over the WTF-8 code points in a `Wtf8` slice.
pub struct Wtf8CodePoints {
    pub bytes: []const u8,
    pub pos: usize,

    pub static fn init(bytes: []const u8): Wtf8CodePoints {
        return Wtf8CodePoints { bytes: bytes, pos: 0 };
    }

    pub fn next(*_): CodePoint? {
        const decoded = nextCodePointAt(_.bytes, _.pos) orelse return null;
        _.pos += decoded.len;
        return CodePoint { value: decoded.code };
    }
}

/// Iterator over potentially ill-formed UTF-16 code units encoded from a `Wtf8` slice.
pub struct IllFormedUtf16CodeUnits {
    pub code_points: Wtf8CodePoints,
    pub pending_trail: u16?,

    pub static fn init(bytes: []const u8): IllFormedUtf16CodeUnits {
        return IllFormedUtf16CodeUnits {
            code_points: Wtf8CodePoints.init(bytes),
            pending_trail: null,
        };
    }

    pub fn next(*_): u16? {
        if (trail := _.pending_trail) {
            _.pending_trail = null;
            return trail;
        }
        const cp = _.code_points.next() orelse return null;
        let buf: [2]u16 = [ 0, 0 ];
        const n = encodeUtf16Raw(cp.value, &buf) orelse return null;
        if (n == 2) {
            _.pending_trail = buf[1];
        }
        return buf[0];
    }
}

/// A borrowed slice of well-formed WTF-8 bytes.
pub struct Wtf8 {
    pub bytes: []const u8,

    pub static fn fromStr(s: []const u8): Wtf8 {
        return Wtf8 { bytes: s };
    }

    pub static fn fromBytesUnchecked(b: []const u8): Wtf8 {
        return Wtf8 { bytes: b };
    }

    pub static fn fromBytes(b: []const u8): Wtf8Error!Wtf8 {
        if (!validateWtf8(b)) return Wtf8Error.InvalidWtf8;
        return Wtf8 { bytes: b };
    }

    pub fn asBytes(): []const u8 {
        return _.bytes;
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    pub fn isCodePointBoundary(index: usize): bool {
        return isCodePointBoundaryBytes(_.bytes, index);
    }

    /// Returns the underlying UTF-8 string if it contains no unpaired surrogates.
    pub fn asStr(): ([]const u8)? {
        if (validateUtf8(_.bytes)) return _.bytes;
        return null;
    }

    pub fn slice(begin: usize, end: usize): Wtf8Error!Wtf8 {
        if (begin > end || end > _.bytes.len) return Wtf8Error.InvalidSliceBounds;
        if (!_.isCodePointBoundary(begin) || !_.isCodePointBoundary(end)) {
            return Wtf8Error.InvalidSliceBounds;
        }
        return Wtf8 { bytes: _.bytes[begin..end] };
    }

    pub fn sliceFrom(begin: usize): Wtf8Error!Wtf8 {
        return _.slice(begin, _.bytes.len);
    }

    pub fn sliceTo(end: usize): Wtf8Error!Wtf8 {
        return _.slice(0, end);
    }

    pub fn codePoints(): Wtf8CodePoints {
        return Wtf8CodePoints.init(_.bytes);
    }

    pub fn encodeWide(): IllFormedUtf16CodeUnits {
        return IllFormedUtf16CodeUnits.init(_.bytes);
    }

    /// Converts to an owned valid UTF-8 string, replacing unpaired surrogates with U+FFFD.
    pub fn toStringLossy(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        let it = _.codePoints();
        let buf: [4]u8 = undefined;
        while (cp := it.next()) {
            const scalar = cp.toCharLossy();
            const n = encodeUtf8Raw(@as(u32, scalar), &buf).?;
            try out.appendSlice(alloc, buf[0..n]);
        }
        return out.toOwnedSlice(alloc);
    }

    pub fn toOwned(alloc: std.mem.Allocator): !Wtf8Buf {
        let b = Wtf8Buf.init(alloc);
        errdefer b.deinit();
        try b.bytes.appendSlice(alloc, _.bytes);
        return b;
    }

    /// Returns the trailing lead surrogate if `_.bytes` ends with one.
    pub fn finalLeadSurrogate(): u16? {
        const n = _.bytes.len;
        if (n < 3) return null;
        if (_.bytes[n - 3] == 0xED && _.bytes[n - 2] >= 0xA0 && _.bytes[n - 2] <= 0xAF) {
            return decodeSurrogate(_.bytes[n - 2], _.bytes[n - 1]);
        }
        return null;
    }

    /// Returns the leading trail surrogate if `_.bytes` starts with one.
    pub fn initialTrailSurrogate(): u16? {
        if (_.bytes.len < 3) return null;
        if (_.bytes[0] == 0xED && _.bytes[1] >= 0xB0 && _.bytes[1] <= 0xBF) {
            return decodeSurrogate(_.bytes[1], _.bytes[2]);
        }
        return null;
    }

    pub fn eql(other: Wtf8): bool {
        return std.mem.eql(u8, _.bytes, other.bytes);
    }

    pub fn cmp(other: Wtf8): std.math.Order {
        return std.mem.order(u8, _.bytes, other.bytes);
    }

    pub fn startsWith(prefix: Wtf8): bool {
        return std.mem.startsWith(u8, _.bytes, prefix.bytes);
    }

    pub fn endsWith(suffix: Wtf8): bool {
        return std.mem.endsWith(u8, _.bytes, suffix.bytes);
    }

    pub fn contains(needle: Wtf8): bool {
        return std.mem.indexOf(u8, _.bytes, needle.bytes) != null;
    }

    pub fn hashVal(): u64 {
        return std.hash.Wyhash.hash(0, _.bytes);
    }
}

/// An owned, growable WTF-8 string buffer that preserves the WTF-8 invariant
/// (automatically merging adjacent lead + trail surrogates into a 4-byte UTF-8 scalar).
pub struct Wtf8Buf {
    pub alloc: std.mem.Allocator,
    pub bytes: std.ArrayListUnmanaged(u8),

    pub static fn init(alloc: std.mem.Allocator): Wtf8Buf {
        return Wtf8Buf {
            alloc: alloc,
            bytes: .empty,
        };
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): !Wtf8Buf {
        let list = try std.ArrayListUnmanaged(u8).initCapacity(alloc, cap);
        return Wtf8Buf { alloc: alloc, bytes: list };
    }

    pub static fn fromStr(alloc: std.mem.Allocator, s: []const u8): !Wtf8Buf {
        let buf = try Wtf8Buf.withCapacity(alloc, s.len);
        errdefer buf.deinit();
        try buf.bytes.appendSlice(alloc, s);
        return buf;
    }

    /// Construct a `Wtf8Buf` from potentially ill-formed UTF-16 code units.
    pub static fn fromWide(alloc: std.mem.Allocator, units: []const u16): !Wtf8Buf {
        let buf = try Wtf8Buf.withCapacity(alloc, units.len);
        errdefer buf.deinit();
        let it = decodeUtf16(units);
        while (item := it.next()) {
            try buf.push(CodePoint.fromU32Unchecked(item.value));
        }
        return buf;
    }

    pub fn deinit(*_) {
        _.bytes.deinit(_.alloc);
    }

    pub fn asWtf8(): Wtf8 {
        return Wtf8 { bytes: _.bytes.items };
    }

    pub fn asBytes(): []const u8 {
        return _.bytes.items;
    }

    pub fn asStr(): ([]const u8)? {
        return _.asWtf8().asStr();
    }

    pub fn len(): usize {
        return _.bytes.items.len;
    }

    pub fn capacity(): usize {
        return _.bytes.capacity;
    }

    pub fn isEmpty(): bool {
        return _.bytes.items.len == 0;
    }

    pub fn reserve(*_, additional: usize): !void {
        try _.bytes.ensureUnusedCapacity(_.alloc, additional);
    }

    pub fn clear(*_) {
        _.bytes.clearRetainingCapacity();
    }

    pub fn truncate(*_, new_len: usize): Wtf8Error!void {
        if (new_len > _.bytes.items.len || !isCodePointBoundaryBytes(_.bytes.items, new_len)) {
            return Wtf8Error.InvalidSliceBounds;
        }
        _.bytes.items.len = new_len;
    }

    /// Push a Unicode scalar value onto the buffer.
    pub fn pushChar(*_, c: u21): !void {
        try _.push(CodePoint.fromChar(c));
    }

    /// Push a WTF-8 `CodePoint`, merging with a trailing lead surrogate if `cp` is a trail surrogate.
    pub fn push(*_, cp: CodePoint): !void {
        if (trail := cp.toTrailSurrogate()) {
            if (lead := _.asWtf8().finalLeadSurrogate()) {
                // Replace the 3-byte lead surrogate with the combined 4-byte supplementary scalar.
                _.bytes.items.len -= 3;
                const combined = decodeSurrogatePair(lead, trail);
                let enc: [4]u8 = undefined;
                const n = encodeUtf8Raw(combined, &enc).?;
                try _.bytes.appendSlice(_.alloc, enc[0..n]);
                return;
            }
        }
        let enc: [4]u8 = undefined;
        const n = encodeUtf8Raw(cp.value, &enc).?;
        try _.bytes.appendSlice(_.alloc, enc[0..n]);
    }

    /// Push a UTF-8 string slice onto the buffer.
    pub fn pushStr(*_, s: []const u8): !void {
        try _.bytes.appendSlice(_.alloc, s);
    }

    /// Push another `Wtf8` slice, merging boundary surrogates if needed.
    pub fn pushWtf8(*_, other: Wtf8): !void {
        if (other.isEmpty()) return;
        if (lead := _.asWtf8().finalLeadSurrogate()) {
            if (trail := other.initialTrailSurrogate()) {
                _.bytes.items.len -= 3;
                const combined = decodeSurrogatePair(lead, trail);
                let enc: [4]u8 = undefined;
                const n = encodeUtf8Raw(combined, &enc).?;
                try _.bytes.appendSlice(_.alloc, enc[0..n]);
                try _.bytes.appendSlice(_.alloc, other.bytes[3..]);
                return;
            }
        }
        try _.bytes.appendSlice(_.alloc, other.bytes);
    }

    /// Pop the last code point from the buffer.
    pub fn pop(*_): CodePoint? {
        if (_.bytes.items.len == 0) return null;
        let idx = _.bytes.items.len - 1;
        while (idx > 0 && !isCodePointBoundaryBytes(_.bytes.items, idx)) {
            idx -= 1;
        }
        const decoded = nextCodePointAt(_.bytes.items, idx) orelse return null;
        _.bytes.items.len = idx;
        return CodePoint { value: decoded.code };
    }

    pub fn toStringLossy(alloc: std.mem.Allocator): ![]u8 {
        return _.asWtf8().toStringLossy(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Wtf8Buf {
        return _.asWtf8().toOwned(alloc);
    }

    pub fn eql(other: Wtf8Buf): bool {
        return _.asWtf8().eql(other.asWtf8());
    }

    pub fn cmp(other: Wtf8Buf): std.math.Order {
        return _.asWtf8().cmp(other.asWtf8());
    }
}
