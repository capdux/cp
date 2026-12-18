// Fixed-capacity stack-allocated UTF-8 string (`InlineString`).
// Ported 1:1 from Rust `inlinable_string` 0.1.15 (`src/inline_string.rs`).

const std = @import("std");

/// Maximum UTF-8 byte capacity stored inline without heap allocation:
/// 30 bytes on 64-bit targets, 14 bytes on 32-bit targets.
pub const INLINE_STRING_CAPACITY: usize = if (@sizeOf(usize) == 8) 30 else 14;

/// Errors returned by `InlineString` operations.
pub error InlineStringError {
    NotEnoughSpace,
    InvalidUtf8Boundary,
    IndexOutOfBounds,
    InvalidUtf8,
    InvalidCodepoint,
}

/// Returns `true` if `idx` is a valid UTF-8 codepoint boundary in `bytes`.
pub fn isUtf8CharBoundary(bytes: []const u8, idx: usize): bool {
    if (idx == 0 || idx == bytes.len) {
        return true;
    }
    if (idx > bytes.len) {
        return false;
    }
    // Continuation bytes have top two bits `10xxxxxx` (0x80..0xBF).
    return (bytes[idx] & 0xC0) != 0x80;
}

/// Decodes the UTF-8 codepoint starting at `bytes[idx]`.
pub fn decodeCodepointAt(bytes: []const u8, idx: usize): InlineStringError!struct { cp: u21, len: usize } {
    if (idx >= bytes.len) {
        return InlineStringError.IndexOutOfBounds;
    }
    if (!isUtf8CharBoundary(bytes, idx)) {
        return InlineStringError.InvalidUtf8Boundary;
    }
    const seq_len = std.unicode.utf8ByteSequenceLength(bytes[idx]) catch {
        return InlineStringError.InvalidUtf8;
    };
    if (idx + seq_len > bytes.len) {
        return InlineStringError.InvalidUtf8;
    }
    const cp = std.unicode.utf8Decode(bytes[idx .. idx + seq_len]) catch {
        return InlineStringError.InvalidUtf8;
    };
    return .{ .cp = cp, .len = seq_len };
}

/// Finds the start byte offset of the last UTF-8 codepoint in `bytes`.
pub fn lastCodepointStart(bytes: []const u8): usize? {
    if (bytes.len == 0) {
        return null;
    }
    let idx = bytes.len - 1;
    while (idx > 0 && (bytes[idx] & 0xC0) == 0x80) {
        idx -= 1;
    }
    return idx;
}

/// Computes a deterministic 64-bit FNV-1a hash over UTF-8 bytes.
pub fn hashStrBytes(bytes: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of bytes) {
        h ^= @as(u64, b);
        h = h *% 0x100000001b3;
    }
    return h;
}

/// Fixed-capacity UTF-8 string stored entirely inline on the stack (no heap allocation).
/// Mirrors Rust `inlinable_string::InlineString`.
pub struct InlineString {
    len_byte: u8,
    bytes: [INLINE_STRING_CAPACITY]u8,

    /// Creates a new empty `InlineString`.
    pub static fn new(): InlineString {
        return InlineString{
            len_byte: 0,
            bytes: [0; INLINE_STRING_CAPACITY],
        };
    }

    /// Creates a new empty `InlineString` (Default trait equivalent).
    pub static fn default(): InlineString {
        return InlineString.new();
    }

    /// Creates an `InlineString` from a valid UTF-8 slice, returning `NotEnoughSpace`
    /// if `s.len > INLINE_STRING_CAPACITY`.
    pub static fn fromStr(s: []const u8): InlineStringError!InlineString {
        if (s.len > INLINE_STRING_CAPACITY) {
            return InlineStringError.NotEnoughSpace;
        }
        if (!std.unicode.utf8ValidateSlice(s)) {
            return InlineStringError.InvalidUtf8;
        }
        let out = InlineString.new();
        for (i of 0..s.len) {
            out.bytes[i] = s[i];
        }
        out.len_byte = @intCast(s.len);
        return out;
    }

    /// Creates an `InlineString` from raw bytes after validating UTF-8 and capacity.
    pub static fn fromUtf8(raw: []const u8): InlineStringError!InlineString {
        return InlineString.fromStr(raw);
    }

    /// Creates an `InlineString` from a single Unicode scalar value.
    pub static fn fromChar(ch: u21): InlineStringError!InlineString {
        let out = InlineString.new();
        try out.push(ch);
        return out;
    }

    /// Returns a value copy of this `InlineString`.
    pub fn clone(): InlineString {
        return _;
    }

    /// Returns the underlying fixed-size byte buffer, zero-padded past `len()`.
    pub fn intoBytes(): [INLINE_STRING_CAPACITY]u8 {
        let out = _.bytes;
        const n: usize = @intCast(_.len_byte);
        for (i of n..INLINE_STRING_CAPACITY) {
            out[i] = 0;
        }
        return out;
    }

    /// Returns the byte length of the string.
    pub fn len(): usize {
        return @intCast(_.len_byte);
    }

    /// Returns the maximum inline capacity in bytes.
    pub fn capacity(): usize {
        * = _;
        return INLINE_STRING_CAPACITY;
    }

    /// Returns how many additional bytes can still be pushed inline.
    pub fn remainingCapacity(): usize {
        return INLINE_STRING_CAPACITY - @as(usize, @intCast(_.len_byte));
    }

    /// Returns `true` if the string has length 0.
    pub fn isEmpty(): bool {
        return _.len_byte == 0;
    }

    /// Truncates the string to length 0.
    pub fn clear(*_) {
        _.len_byte = 0;
    }

    /// Returns the valid UTF-8 byte slice of this string.
    pub fn asStr(): []const u8 {
        const n: usize = @intCast(_.len_byte);
        return _.bytes[0..n];
    }

    /// Returns the byte slice of this string.
    pub fn asBytes(): []const u8 {
        return _.asStr();
    }

    /// Returns a mutable byte slice over the active bytes.
    pub fn asMutBytes(*_): []u8 {
        const n: usize = @intCast(_.len_byte);
        return _.bytes[0..n];
    }

    /// Returns `true` if `idx` lies on a UTF-8 character boundary.
    pub fn isCharBoundary(idx: usize): bool {
        return isUtf8CharBoundary(_.asStr(), idx);
    }

    /// Returns the subslice `[start..end]` after checking bounds and UTF-8 boundaries.
    pub fn sliceRange(start: usize, end: usize): InlineStringError![]const u8 {
        const n = _.len();
        if (start > end || end > n) {
            return InlineStringError.IndexOutOfBounds;
        }
        const s = _.asStr();
        if (!isUtf8CharBoundary(s, start) || !isUtf8CharBoundary(s, end)) {
            return InlineStringError.InvalidUtf8Boundary;
        }
        return s[start..end];
    }

    /// Returns the subslice `[0..end]`.
    pub fn sliceTo(end: usize): InlineStringError![]const u8 {
        return _.sliceRange(0, end);
    }

    /// Returns the subslice `[start..len]`.
    pub fn sliceFrom(start: usize): InlineStringError![]const u8 {
        return _.sliceRange(start, _.len());
    }

    /// Returns the full string slice `[0..len]`.
    pub fn sliceFull(): []const u8 {
        return _.asStr();
    }

    /// Returns a mutable subslice `[start..end]` after checking bounds and UTF-8 boundaries.
    pub fn sliceMutRange(*_, start: usize, end: usize): InlineStringError![]u8 {
        const n = _.len();
        if (start > end || end > n) {
            return InlineStringError.IndexOutOfBounds;
        }
        const s = _.bytes[0..n];
        if (!isUtf8CharBoundary(s, start) || !isUtf8CharBoundary(s, end)) {
            return InlineStringError.InvalidUtf8Boundary;
        }
        return _.bytes[start..end];
    }

    /// Appends a UTF-8 string slice onto the end of this `InlineString`.
    pub fn pushStr(*_, s: []const u8): InlineStringError!void {
        const cur = _.len();
        if (cur + s.len > INLINE_STRING_CAPACITY) {
            return InlineStringError.NotEnoughSpace;
        }
        if (!std.unicode.utf8ValidateSlice(s)) {
            return InlineStringError.InvalidUtf8;
        }
        for (i of 0..s.len) {
            _.bytes[cur + i] = s[i];
        }
        _.len_byte = @intCast(cur + s.len);
    }

    /// Appends a single Unicode scalar value onto the end of this `InlineString`.
    pub fn push(*_, ch: u21): InlineStringError!void {
        let encoded: [4]u8 = undefined;
        const enc_len = std.unicode.utf8Encode(ch, &encoded) catch {
            return InlineStringError.InvalidCodepoint;
        };
        const cur = _.len();
        if (cur + enc_len > INLINE_STRING_CAPACITY) {
            return InlineStringError.NotEnoughSpace;
        }
        let i: usize = 0;
        while (i < enc_len) : (i += 1) {
            _.bytes[cur + i] = encoded[i];
        }
        _.len_byte = @intCast(cur + enc_len);
    }

    /// Appends a single ASCII byte (`0x00..0x7F`).
    pub fn pushAscii(*_, b: u8): InlineStringError!void {
        if (b >= 0x80) {
            return InlineStringError.InvalidUtf8;
        }
        const cur = _.len();
        if (cur + 1 > INLINE_STRING_CAPACITY) {
            return InlineStringError.NotEnoughSpace;
        }
        _.bytes[cur] = b;
        _.len_byte = @intCast(cur + 1);
    }

    /// Shortens this `InlineString` to `new_len` bytes if `new_len < len()`.
    /// Returns `InvalidUtf8Boundary` if `new_len` does not fall on a UTF-8 boundary.
    pub fn truncate(*_, new_len: usize): InlineStringError!void {
        const cur = _.len();
        if (new_len >= cur) {
            return;
        }
        if (!isUtf8CharBoundary(_.bytes[0..cur], new_len)) {
            return InlineStringError.InvalidUtf8Boundary;
        }
        _.len_byte = @intCast(new_len);
    }

    /// Removes and returns the last Unicode scalar value, or `null` if empty.
    pub fn pop(*_): u21? {
        const cur = _.len();
        if (cur == 0) {
            return null;
        }
        const start = lastCodepointStart(_.bytes[0..cur]) ?? return null;
        const cp = std.unicode.utf8Decode(_.bytes[start..cur]) catch return null;
        _.len_byte = @intCast(start);
        return cp;
    }

    /// Removes and returns the Unicode scalar value at byte index `idx`.
    /// Shifts subsequent bytes left to close the gap.
    pub fn remove(*_, idx: usize): InlineStringError!u21 {
        const cur = _.len();
        const decoded = try decodeCodepointAt(_.bytes[0..cur], idx);
        const after = idx + decoded.len;
        const tail_len = cur - after;
        for (i of 0..tail_len) {
            _.bytes[idx + i] = _.bytes[after + i];
        }
        _.len_byte = @intCast(cur - decoded.len);
        return decoded.cp;
    }

    /// Inserts a Unicode scalar value at byte index `idx`.
    pub fn insert(*_, idx: usize, ch: u21): InlineStringError!void {
        let encoded: [4]u8 = undefined;
        const enc_len = std.unicode.utf8Encode(ch, &encoded) catch {
            return InlineStringError.InvalidCodepoint;
        };
        try _.insertStr(idx, encoded[0..enc_len]);
    }

    /// Inserts a UTF-8 string slice at byte index `idx`, shifting trailing bytes right.
    pub fn insertStr(*_, idx: usize, s: []const u8): InlineStringError!void {
        const cur = _.len();
        if (idx > cur) {
            return InlineStringError.IndexOutOfBounds;
        }
        if (!isUtf8CharBoundary(_.bytes[0..cur], idx)) {
            return InlineStringError.InvalidUtf8Boundary;
        }
        if (cur + s.len > INLINE_STRING_CAPACITY) {
            return InlineStringError.NotEnoughSpace;
        }
        if (!std.unicode.utf8ValidateSlice(s)) {
            return InlineStringError.InvalidUtf8;
        }
        const tail_len = cur - idx;
        if (tail_len > 0 && s.len > 0) {
            let k = tail_len;
            while (k > 0) {
                k -= 1;
                _.bytes[idx + s.len + k] = _.bytes[idx + k];
            }
        }
        for (i of 0..s.len) {
            _.bytes[idx + i] = s[i];
        }
        _.len_byte = @intCast(cur + s.len);
    }

    /// Retains only codepoints for which `predicate(cp)` returns `true`.
    pub fn retain(*_, predicate: fn(u21) bool) {
        const cur = _.len();
        let read_pos: usize = 0;
        let write_pos: usize = 0;
        while (read_pos < cur) {
            const seq_len = std.unicode.utf8ByteSequenceLength(_.bytes[read_pos]) catch 1;
            const end_pos = @min(read_pos + seq_len, cur);
            const cp = std.unicode.utf8Decode(_.bytes[read_pos..end_pos]) catch 0xFFFD;
            if (predicate(cp)) {
                if (write_pos != read_pos) {
                    for (j of 0..(end_pos - read_pos)) {
                        _.bytes[write_pos + j] = _.bytes[read_pos + j];
                    }
                }
                write_pos += (end_pos - read_pos);
            }
            read_pos = end_pos;
        }
        _.len_byte = @intCast(write_pos);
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

    /// Compares equality with another `InlineString`.
    pub fn eql(other: InlineString): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    /// Compares equality with a UTF-8 string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), other);
    }

    /// Lexicographically orders this string against another `InlineString`.
    pub fn order(other: InlineString): std.math.Order {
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

    /// Returns `true` if `needle` occurs within this string.
    pub fn contains(needle: []const u8): bool {
        return std.mem.indexOf(u8, _.asStr(), needle) != null;
    }

    /// Finds the first byte index of `needle`, or `null`.
    pub fn find(needle: []const u8): usize? {
        return std.mem.indexOf(u8, _.asStr(), needle);
    }

    /// Finds the last byte index of `needle`, or `null`.
    pub fn rfind(needle: []const u8): usize? {
        return std.mem.lastIndexOf(u8, _.asStr(), needle);
    }

    /// Returns a slice with leading and trailing ASCII whitespace trimmed.
    pub fn trim(): []const u8 {
        return std.mem.trim(u8, _.asStr(), " \t\r\n");
    }

    /// Returns a slice with leading ASCII whitespace trimmed.
    pub fn trimStart(): []const u8 {
        return std.mem.trimStart(u8, _.asStr(), " \t\r\n");
    }

    /// Returns a slice with trailing ASCII whitespace trimmed.
    pub fn trimEnd(): []const u8 {
        return std.mem.trimEnd(u8, _.asStr(), " \t\r\n");
    }

    /// `fmt::Write::write_str` equivalent.
    pub fn writeStr(*_, s: []const u8): InlineStringError!void {
        return _.pushStr(s);
    }

    /// `fmt::Write::write_char` equivalent.
    pub fn writeChar(*_, ch: u21): InlineStringError!void {
        return _.push(ch);
    }
}
