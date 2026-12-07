// Heap-allocated `OwnedString` and UTF-8 / UTF-16 decoding utilities (`StringExt` contract).
// Ported 1:1 from Rust `inlinable_string` 0.1.15 (`src/string_ext.rs`).

const std = @import("std");
import {
    decodeCodepointAt,
    hashStrBytes,
    isUtf8CharBoundary,
    lastCodepointStart,
} from "./inline_string.cp";

/// Errors returned by `StringExt` / `OwnedString` operations.
pub error StringExtError {
    InvalidUtf8,
    InvalidUtf16,
    InvalidUtf8Boundary,
    IndexOutOfBounds,
    InvalidCodepoint,
    OutOfMemory,
}

/// Decodes `raw` bytes into a valid UTF-8 owned slice, replacing invalid byte sequences
/// with the Unicode replacement character U+FFFD (`\xEF\xBF\xBD`).
pub fn decodeUtf8Lossy(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, raw.len);

    let i: usize = 0;
    while (i < raw.len) {
        const b = raw[i];
        if (b < 0x80) {
            try out.append(alloc, b);
            i += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(b) catch {
            try out.appendSlice(alloc, "\xEF\xBF\xBD");
            i += 1;
            continue;
        };
        if (i + seq_len <= raw.len) {
            if (std.unicode.utf8Decode(raw[i .. i + seq_len]) catch null != null) {
                try out.appendSlice(alloc, raw[i .. i + seq_len]);
                i += seq_len;
                continue;
            }
        }
        try out.appendSlice(alloc, "\xEF\xBF\xBD");
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

/// Decodes a UTF-16 code unit slice into a valid UTF-8 owned slice.
/// Returns `StringExtError.InvalidUtf16` if any unpaired surrogate is encountered.
pub fn decodeUtf16Strict(alloc: std.mem.Allocator, units: []const u16): StringExtError![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < units.len) {
        const u = units[i];
        let cp: u21 = 0;
        if (u >= 0xD800 && u <= 0xDBFF) {
            if (i + 1 >= units.len) {
                return StringExtError.InvalidUtf16;
            }
            const low = units[i + 1];
            if (low < 0xDC00 || low > 0xDFFF) {
                return StringExtError.InvalidUtf16;
            }
            const hi_bits: u21 = @intCast(u - 0xD800);
            const lo_bits: u21 = @intCast(low - 0xDC00);
            cp = 0x10000 + (hi_bits << 10) + lo_bits;
            i += 2;
        } else if (u >= 0xDC00 && u <= 0xDFFF) {
            return StringExtError.InvalidUtf16;
        } else {
            cp = @intCast(u);
            i += 1;
        }

        let enc: [4]u8 = undefined;
        const enc_len = std.unicode.utf8Encode(cp, &enc) catch {
            return StringExtError.InvalidUtf16;
        };
        out.appendSlice(alloc, enc[0..enc_len]) catch {
            return StringExtError.OutOfMemory;
        };
    }

    return out.toOwnedSlice(alloc) catch {
        return StringExtError.OutOfMemory;
    };
}

/// Decodes a UTF-16 code unit slice into a valid UTF-8 owned slice, replacing
/// unpaired surrogates with U+FFFD.
pub fn decodeUtf16Lossy(alloc: std.mem.Allocator, units: []const u16): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < units.len) {
        const u = units[i];
        let cp: u21 = 0xFFFD;
        if (u >= 0xD800 && u <= 0xDBFF) {
            if (i + 1 < units.len && units[i + 1] >= 0xDC00 && units[i + 1] <= 0xDFFF) {
                const hi_bits: u21 = @intCast(u - 0xD800);
                const lo_bits: u21 = @intCast(units[i + 1] - 0xDC00);
                cp = 0x10000 + (hi_bits << 10) + lo_bits;
                i += 2;
            } else {
                cp = 0xFFFD;
                i += 1;
            }
        } else if (u >= 0xDC00 && u <= 0xDFFF) {
            cp = 0xFFFD;
            i += 1;
        } else {
            cp = @intCast(u);
            i += 1;
        }

        let enc: [4]u8 = undefined;
        const enc_len = std.unicode.utf8Encode(cp, &enc) catch 0;
        try out.appendSlice(alloc, enc[0..enc_len]);
    }
    return try out.toOwnedSlice(alloc);
}

/// Heap-backed growable UTF-8 string implementing the full `StringExt` API.
/// Mirrors `impl StringExt for std::string::String` from upstream `src/string_ext.rs`.
pub struct OwnedString {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),

    /// Creates a new empty `OwnedString`.
    pub static fn new(alloc: std.mem.Allocator): OwnedString {
        return OwnedString{
            alloc: alloc,
            buf: .empty,
        };
    }

    /// Creates a new empty `OwnedString` with at least `cap` bytes pre-allocated.
    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): !OwnedString {
        let out = OwnedString.new(alloc);
        if (cap > 0) {
            try out.buf.ensureTotalCapacity(alloc, cap);
        }
        return out;
    }

    /// Creates an `OwnedString` by copying a valid UTF-8 slice.
    pub static fn fromStr(alloc: std.mem.Allocator, s: []const u8): StringExtError!OwnedString {
        if (!std.unicode.utf8ValidateSlice(s)) {
            return StringExtError.InvalidUtf8;
        }
        let out = OwnedString.new(alloc);
        out.buf.appendSlice(alloc, s) catch {
            return StringExtError.OutOfMemory;
        };
        return out;
    }

    /// Creates an `OwnedString` from raw UTF-8 bytes after validation.
    pub static fn fromUtf8(alloc: std.mem.Allocator, raw: []const u8): StringExtError!OwnedString {
        return OwnedString.fromStr(alloc, raw);
    }

    /// Creates an `OwnedString` from raw bytes, replacing invalid UTF-8 sequences with U+FFFD.
    pub static fn fromUtf8Lossy(alloc: std.mem.Allocator, raw: []const u8): !OwnedString {
        const decoded = try decodeUtf8Lossy(alloc, raw);
        return OwnedString{
            alloc: alloc,
            buf: std.ArrayListUnmanaged(u8).fromOwnedSlice(decoded),
        };
    }

    /// Creates an `OwnedString` from UTF-16 code units, failing on unpaired surrogates.
    pub static fn fromUtf16(alloc: std.mem.Allocator, units: []const u16): StringExtError!OwnedString {
        const decoded = try decodeUtf16Strict(alloc, units);
        return OwnedString{
            alloc: alloc,
            buf: std.ArrayListUnmanaged(u8).fromOwnedSlice(decoded),
        };
    }

    /// Creates an `OwnedString` from UTF-16 code units, replacing unpaired surrogates with U+FFFD.
    pub static fn fromUtf16Lossy(alloc: std.mem.Allocator, units: []const u16): !OwnedString {
        const decoded = try decodeUtf16Lossy(alloc, units);
        return OwnedString{
            alloc: alloc,
            buf: std.ArrayListUnmanaged(u8).fromOwnedSlice(decoded),
        };
    }

    /// Creates an `OwnedString` from bytes without UTF-8 validation.
    pub static fn fromUtf8Unchecked(alloc: std.mem.Allocator, raw: []const u8): !OwnedString {
        let out = OwnedString.new(alloc);
        try out.buf.appendSlice(alloc, raw);
        return out;
    }

    /// Releases the underlying heap buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    /// Creates a deep copy of this `OwnedString` using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): !OwnedString {
        let copy = OwnedString.new(alloc);
        try copy.buf.appendSlice(alloc, _.buf.items);
        return copy;
    }

    /// Transfers ownership of the underlying byte slice to the caller and resets this string.
    pub fn intoBytes(*_): ![]u8 {
        return try _.buf.toOwnedSlice(_.alloc);
    }

    /// Returns the UTF-8 string slice.
    pub fn asStr(): []const u8 {
        return _.buf.items;
    }

    /// Returns the underlying byte slice.
    pub fn asBytes(): []const u8 {
        return _.buf.items;
    }

    /// Returns a mutable byte slice over the active contents.
    pub fn asMutSlice(*_): []u8 {
        return _.buf.items;
    }

    /// Returns the byte length.
    pub fn len(): usize {
        return _.buf.items.len;
    }

    /// Returns `true` if length is 0.
    pub fn isEmpty(): bool {
        return _.buf.items.len == 0;
    }

    /// Returns the allocated capacity in bytes.
    pub fn capacity(): usize {
        return _.buf.capacity;
    }

    /// Clears the string without releasing capacity.
    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    /// Reserves capacity for at least `additional` more bytes.
    pub fn reserve(*_, additional: usize): !void {
        try _.buf.ensureUnusedCapacity(_.alloc, additional);
    }

    /// Reserves capacity for at least `additional` more bytes (exact target).
    pub fn reserveExact(*_, additional: usize): !void {
        try _.buf.ensureTotalCapacityPrecise(_.alloc, _.buf.items.len + additional);
    }

    /// Shrinks the heap allocation to match the current byte length.
    pub fn shrinkToFit(*_) {
        _.buf.shrinkAndFree(_.alloc, _.buf.items.len);
    }

    /// Appends a UTF-8 string slice onto the end of this string.
    pub fn pushStr(*_, s: []const u8): StringExtError!void {
        if (!std.unicode.utf8ValidateSlice(s)) {
            return StringExtError.InvalidUtf8;
        }
        _.buf.appendSlice(_.alloc, s) catch {
            return StringExtError.OutOfMemory;
        };
    }

    /// Appends a single Unicode scalar value onto the end of this string.
    pub fn push(*_, ch: u21): StringExtError!void {
        let enc: [4]u8 = undefined;
        const enc_len = std.unicode.utf8Encode(ch, &enc) catch {
            return StringExtError.InvalidCodepoint;
        };
        _.buf.appendSlice(_.alloc, enc[0..enc_len]) catch {
            return StringExtError.OutOfMemory;
        };
    }

    /// Shortens the string to `new_len` bytes if `new_len < len()`.
    pub fn truncate(*_, new_len: usize): StringExtError!void {
        if (new_len >= _.buf.items.len) {
            return;
        }
        if (!isUtf8CharBoundary(_.buf.items, new_len)) {
            return StringExtError.InvalidUtf8Boundary;
        }
        _.buf.items.len = new_len;
    }

    /// Removes and returns the last Unicode scalar value, or `null` if empty.
    pub fn pop(*_): u21? {
        if (_.buf.items.len == 0) {
            return null;
        }
        const start = lastCodepointStart(_.buf.items) ?? return null;
        const cp = std.unicode.utf8Decode(_.buf.items[start..]) catch return null;
        _.buf.items.len = start;
        return cp;
    }

    /// Removes and returns the Unicode scalar value at byte index `idx`.
    pub fn remove(*_, idx: usize): StringExtError!u21 {
        const decoded = decodeCodepointAt(_.buf.items, idx) catch |e| {
            return switch (e) {
                error.IndexOutOfBounds => StringExtError.IndexOutOfBounds,
                error.InvalidUtf8Boundary => StringExtError.InvalidUtf8Boundary,
                else => StringExtError.InvalidUtf8,
            };
        };
        const after = idx + decoded.len;
        const tail_len = _.buf.items.len - after;
        for (i of 0..tail_len) {
            _.buf.items[idx + i] = _.buf.items[after + i];
        }
        _.buf.items.len -= decoded.len;
        return decoded.cp;
    }

    /// Inserts a Unicode scalar value at byte index `idx`.
    pub fn insert(*_, idx: usize, ch: u21): StringExtError!void {
        let enc: [4]u8 = undefined;
        const enc_len = std.unicode.utf8Encode(ch, &enc) catch {
            return StringExtError.InvalidCodepoint;
        };
        try _.insertStr(idx, enc[0..enc_len]);
    }

    /// Inserts a UTF-8 string slice at byte index `idx`.
    pub fn insertStr(*_, idx: usize, s: []const u8): StringExtError!void {
        if (idx > _.buf.items.len) {
            return StringExtError.IndexOutOfBounds;
        }
        if (!isUtf8CharBoundary(_.buf.items, idx)) {
            return StringExtError.InvalidUtf8Boundary;
        }
        if (!std.unicode.utf8ValidateSlice(s)) {
            return StringExtError.InvalidUtf8;
        }
        _.buf.insertSlice(_.alloc, idx, s) catch {
            return StringExtError.OutOfMemory;
        };
    }

    /// Retains only codepoints for which `predicate(cp)` returns `true`.
    pub fn retain(*_, predicate: fn(u21) bool) {
        const cur = _.buf.items.len;
        let read_pos: usize = 0;
        let write_pos: usize = 0;
        while (read_pos < cur) {
            const seq_len = std.unicode.utf8ByteSequenceLength(_.buf.items[read_pos]) catch 1;
            const end_pos = @min(read_pos + seq_len, cur);
            const cp = std.unicode.utf8Decode(_.buf.items[read_pos..end_pos]) catch 0xFFFD;
            if (predicate(cp)) {
                if (write_pos != read_pos) {
                    for (j of 0..(end_pos - read_pos)) {
                        _.buf.items[write_pos + j] = _.buf.items[read_pos + j];
                    }
                }
                write_pos += (end_pos - read_pos);
            }
            read_pos = end_pos;
        }
        _.buf.items.len = write_pos;
    }

    /// Compares equality with another `OwnedString`.
    pub fn eql(other: OwnedString): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Compares equality with a UTF-8 string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographically orders this string against another `OwnedString`.
    pub fn order(other: OwnedString): std.math.Order {
        return std.mem.order(u8, _.asStr(), other.asStr());
    }

    /// Returns the 64-bit hash of the string contents.
    pub fn hash(): u64 {
        return hashStrBytes(_.asStr());
    }
}
