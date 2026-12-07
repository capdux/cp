// InlineString (24-byte stack SSO) and BoxedString (heap-backed UTF-8 buffer)
// for smartstring (crates.io/smartstring@2.0.0).
// Mirrors upstream src/inline.rs and src/boxed.rs.

const std = @import("std");
import {
    MAX_INLINE,
    Marker,
    SmartStringError,
    isCharBoundary,
    decodeUtf8At,
    prevCharBoundary,
    encodeUtf8Char,
} from "./marker";

/// 24-byte stack-stored UTF-8 string (1-byte `Marker` + 23-byte payload).
/// Zero heap allocations as long as byte length <= `MAX_INLINE` (23).
pub struct InlineString {
    marker: Marker = Marker.empty(),
    data: [MAX_INLINE]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],

    /// Creates an empty `InlineString`.
    pub static fn init(): InlineString {
        return InlineString{};
    }

    /// Creates an `InlineString` from `s` if `s.len <= MAX_INLINE`.
    pub static fn fromSlice(s: []const u8): SmartStringError!InlineString {
        if (s.len > MAX_INLINE) return SmartStringError.InlineCapacityExceeded;
        let out = InlineString.init();
        out.marker = Marker.newInline(@intCast(s.len));
        if (s.len > 0) {
            @memcpy(out.data[0..s.len], s);
        }
        return out;
    }

    /// Returns the current byte length (`0..=MAX_INLINE`).
    pub fn len(): usize {
        return @as(usize, _.marker.data());
    }

    /// Returns true if length is 0.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns the fixed inline capacity (`MAX_INLINE == 23`).
    pub fn capacity(): usize {
        return MAX_INLINE;
    }

    /// Returns remaining free inline bytes.
    pub fn spareCapacity(): usize {
        return MAX_INLINE - _.len();
    }

    /// Returns a read-only UTF-8 slice of the inline string.
    pub fn asStr(*_): []const u8 {
        return _.data[0.._.len()];
    }

    /// Returns a mutable byte slice of the active inline string contents.
    pub fn asMutBytes(*_): []u8 {
        return _.data[0.._.len()];
    }

    /// Sets the active byte length directly (caller guarantees valid UTF-8 up to `new_len`).
    pub fn setLen(*_, new_len: usize) {
        _.marker.setData(@intCast(new_len));
    }

    /// Appends a single byte if inline capacity permits.
    pub fn pushByte(*_, b: u8): SmartStringError!void {
        const cur = _.len();
        if (cur + 1 > MAX_INLINE) return SmartStringError.InlineCapacityExceeded;
        _.data[cur] = b;
        _.setLen(cur + 1);
    }

    /// Appends a UTF-8 codepoint if inline capacity permits.
    pub fn pushChar(*_, cp: u21): SmartStringError!void {
        let enc: [4]u8 = undefined;
        const n = try encodeUtf8Char(cp, &enc);
        try _.pushStr(enc[0..n]);
    }

    /// Appends a UTF-8 slice if inline capacity permits.
    pub fn pushStr(*_, s: []const u8): SmartStringError!void {
        const cur = _.len();
        if (cur + s.len > MAX_INLINE) return SmartStringError.InlineCapacityExceeded;
        if (s.len > 0) {
            @memcpy(_.data[cur .. cur + s.len], s);
            _.setLen(cur + s.len);
        }
    }

    /// Pops and returns the last Unicode scalar codepoint, or `null` if empty.
    pub fn pop(*_): u21? {
        const cur = _.len();
        if (cur == 0) return null;
        const start = prevCharBoundary(_.data[0..cur], cur) orelse return null;
        const decoded = decodeUtf8At(_.data[0..cur], start) catch return null;
        _.setLen(start);
        return decoded.codepoint;
    }

    /// Truncates the inline string to `new_len` bytes (must be a UTF-8 char boundary).
    pub fn truncate(*_, new_len: usize): SmartStringError!void {
        const cur = _.len();
        if (new_len >= cur) return;
        if (!isCharBoundary(_.data[0..cur], new_len)) {
            return SmartStringError.InvalidCharBoundary;
        }
        _.setLen(new_len);
    }

    /// Clears the inline string to length 0.
    pub fn clear(*_) {
        _.setLen(0);
    }

    /// Inserts a UTF-8 slice at byte offset `idx`.
    pub fn insertStr(*_, idx: usize, s: []const u8): SmartStringError!void {
        const cur = _.len();
        if (idx > cur) return SmartStringError.IndexOutOfBounds;
        if (!isCharBoundary(_.data[0..cur], idx)) return SmartStringError.InvalidCharBoundary;
        if (cur + s.len > MAX_INLINE) return SmartStringError.InlineCapacityExceeded;
        if (s.len == 0) return;
        // Shift tail right (back-to-front to avoid overlap corruption)
        let tail_i: usize = cur;
        while (tail_i > idx) {
            tail_i -= 1;
            _.data[tail_i + s.len] = _.data[tail_i];
        }
        @memcpy(_.data[idx .. idx + s.len], s);
        _.setLen(cur + s.len);
    }

    /// Inserts a single Unicode scalar codepoint at byte offset `idx`.
    pub fn insertChar(*_, idx: usize, cp: u21): SmartStringError!void {
        let enc: [4]u8 = undefined;
        const n = try encodeUtf8Char(cp, &enc);
        try _.insertStr(idx, enc[0..n]);
    }

    /// Removes and returns the Unicode scalar codepoint at byte offset `idx`.
    pub fn removeChar(*_, idx: usize): SmartStringError!u21 {
        const cur = _.len();
        if (idx >= cur) return SmartStringError.IndexOutOfBounds;
        if (!isCharBoundary(_.data[0..cur], idx)) return SmartStringError.InvalidCharBoundary;
        const decoded = try decodeUtf8At(_.data[0..cur], idx);
        const tail_start = idx + decoded.byte_len;
        const tail_len = cur - tail_start;
        for (i of 0..tail_len) {
            _.data[idx + i] = _.data[tail_start + i];
        }
        _.setLen(cur - decoded.byte_len);
        return decoded.codepoint;
    }

    /// Replaces the byte range `[start..end]` with `replacement`.
    pub fn replaceRange(*_, start: usize, end: usize, replacement: []const u8): SmartStringError!void {
        const cur = _.len();
        if (start > end || end > cur) return SmartStringError.IndexOutOfBounds;
        if (!isCharBoundary(_.data[0..cur], start) || !isCharBoundary(_.data[0..cur], end)) {
            return SmartStringError.InvalidCharBoundary;
        }
        const removed_len = end - start;
        const new_len = cur - removed_len + replacement.len;
        if (new_len > MAX_INLINE) return SmartStringError.InlineCapacityExceeded;

        const tail_len = cur - end;
        if (replacement.len > removed_len) {
            // Shift tail right
            const delta = replacement.len - removed_len;
            let k: usize = tail_len;
            while (k > 0) {
                k -= 1;
                _.data[end + k + delta] = _.data[end + k];
            }
        } else if (replacement.len < removed_len) {
            // Shift tail left
            for (k of 0..tail_len) {
                _.data[start + replacement.len + k] = _.data[end + k];
            }
        }
        if (replacement.len > 0) {
            @memcpy(_.data[start .. start + replacement.len], replacement);
        }
        _.setLen(new_len);
    }

    /// Splits the string at `at`, leaving `[0..at]` in `self` and returning `[at..len]`.
    pub fn splitOff(*_, at: usize): SmartStringError!InlineString {
        const cur = _.len();
        if (at > cur) return SmartStringError.IndexOutOfBounds;
        if (!isCharBoundary(_.data[0..cur], at)) return SmartStringError.InvalidCharBoundary;
        const tail = try InlineString.fromSlice(_.data[at..cur]);
        _.setLen(at);
        return tail;
    }

    /// Retains only UTF-8 codepoints for which `predicate(cp)` returns true.
    pub fn retain(*_, predicate: *const fn (u21) bool) {
        const cur = _.len();
        let read_pos: usize = 0;
        let write_pos: usize = 0;
        while (read_pos < cur) {
            const decoded = decodeUtf8At(_.data[0..cur], read_pos) catch break;
            if (predicate(decoded.codepoint)) {
                if (write_pos != read_pos) {
                    for (k of 0..decoded.byte_len) {
                        _.data[write_pos + k] = _.data[read_pos + k];
                    }
                }
                write_pos += decoded.byte_len;
            }
            read_pos += decoded.byte_len;
        }
        _.setLen(write_pos);
    }

    /// Converts ASCII uppercase letters to lowercase in-place.
    pub fn makeAsciiLowercase(*_) {
        const cur = _.len();
        for (i of 0..cur) {
            if (_.data[i] >= 'A' && _.data[i] <= 'Z') {
                _.data[i] += 32;
            }
        }
    }

    /// Converts ASCII lowercase letters to uppercase in-place.
    pub fn makeAsciiUppercase(*_) {
        const cur = _.len();
        for (i of 0..cur) {
            if (_.data[i] >= 'a' && _.data[i] <= 'z') {
                _.data[i] -= 32;
            }
        }
    }
}

/// Heap-allocated UTF-8 string backing the `Boxed` state of `SmartString`.
/// Mirrors upstream `src/boxed.rs::BoxedString`.
pub struct BoxedString {
    buf: std.ArrayList(u8) = std.ArrayList(u8).empty,

    /// Creates an empty `BoxedString`.
    pub static fn init(): BoxedString {
        return BoxedString{
            buf: std.ArrayList(u8).empty,
        };
    }

    /// Creates a `BoxedString` pre-allocated with at least `cap` bytes.
    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): SmartStringError!BoxedString {
        let list = std.ArrayList(u8).empty;
        list.ensureTotalCapacity(alloc, cap) catch return SmartStringError.OutOfMemory;
        return BoxedString{ buf: list };
    }

    /// Creates a `BoxedString` initialized with a copy of `s`.
    pub static fn fromSlice(alloc: std.mem.Allocator, s: []const u8): SmartStringError!BoxedString {
        let list = std.ArrayList(u8).empty;
        list.appendSlice(alloc, s) catch return SmartStringError.OutOfMemory;
        return BoxedString{ buf: list };
    }

    /// Creates a `BoxedString` from an `InlineString` with optional extra capacity.
    pub static fn fromInline(
        alloc: std.mem.Allocator,
        inl: *InlineString,
        extra_cap: usize,
    ): SmartStringError!BoxedString {
        const src = inl.asStr();
        let list = std.ArrayList(u8).empty;
        list.ensureTotalCapacity(alloc, src.len + extra_cap) catch return SmartStringError.OutOfMemory;
        list.appendSlice(alloc, src) catch {
            list.deinit(alloc);
            return SmartStringError.OutOfMemory;
        };
        return BoxedString{ buf: list };
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn isEmpty(): bool {
        return _.buf.items.len == 0;
    }

    pub fn capacity(): usize {
        return _.buf.capacity;
    }

    pub fn asStr(): []const u8 {
        return _.buf.items;
    }

    pub fn asMutBytes(): []u8 {
        return _.buf.items;
    }

    /// Reserves capacity for at least `additional` more bytes (amortized growth).
    pub fn reserve(*_, alloc: std.mem.Allocator, additional: usize): SmartStringError!void {
        const needed = std.math.add(usize, _.buf.items.len, additional) catch {
            return SmartStringError.CapacityOverflow;
        };
        _.buf.ensureTotalCapacity(alloc, needed) catch return SmartStringError.OutOfMemory;
    }

    /// Reserves capacity for at least `additional` more bytes with minimal over-allocation.
    pub fn reserveExact(*_, alloc: std.mem.Allocator, additional: usize): SmartStringError!void {
        const needed = std.math.add(usize, _.buf.items.len, additional) catch {
            return SmartStringError.CapacityOverflow;
        };
        _.buf.ensureTotalCapacityPrecise(alloc, needed) catch return SmartStringError.OutOfMemory;
    }

    /// Shrinks capacity down to match `len()`.
    pub fn shrinkToFit(*_, alloc: std.mem.Allocator) {
        _.buf.shrinkAndFree(alloc, _.buf.items.len);
    }

    /// Shrinks capacity to `max(len(), min_capacity)`.
    pub fn shrinkTo(*_, alloc: std.mem.Allocator, min_capacity: usize) {
        const target = @max(_.buf.items.len, min_capacity);
        if (target < _.buf.capacity) {
            _.buf.shrinkAndFree(alloc, target);
        }
    }

    pub fn pushByte(*_, alloc: std.mem.Allocator, b: u8): SmartStringError!void {
        _.buf.append(alloc, b) catch return SmartStringError.OutOfMemory;
    }

    pub fn pushChar(*_, alloc: std.mem.Allocator, cp: u21): SmartStringError!void {
        let enc: [4]u8 = undefined;
        const n = try encodeUtf8Char(cp, &enc);
        _.buf.appendSlice(alloc, enc[0..n]) catch return SmartStringError.OutOfMemory;
    }

    pub fn pushStr(*_, alloc: std.mem.Allocator, s: []const u8): SmartStringError!void {
        _.buf.appendSlice(alloc, s) catch return SmartStringError.OutOfMemory;
    }

    pub fn pop(*_): u21? {
        const cur = _.buf.items.len;
        if (cur == 0) return null;
        const start = prevCharBoundary(_.buf.items, cur) orelse return null;
        const decoded = decodeUtf8At(_.buf.items, start) catch return null;
        _.buf.items.len = start;
        return decoded.codepoint;
    }

    pub fn truncate(*_, new_len: usize): SmartStringError!void {
        if (new_len >= _.buf.items.len) return;
        if (!isCharBoundary(_.buf.items, new_len)) {
            return SmartStringError.InvalidCharBoundary;
        }
        _.buf.items.len = new_len;
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    pub fn insertStr(*_, alloc: std.mem.Allocator, idx: usize, s: []const u8): SmartStringError!void {
        if (idx > _.buf.items.len) return SmartStringError.IndexOutOfBounds;
        if (!isCharBoundary(_.buf.items, idx)) return SmartStringError.InvalidCharBoundary;
        _.buf.insertSlice(alloc, idx, s) catch return SmartStringError.OutOfMemory;
    }

    pub fn insertChar(*_, alloc: std.mem.Allocator, idx: usize, cp: u21): SmartStringError!void {
        let enc: [4]u8 = undefined;
        const n = try encodeUtf8Char(cp, &enc);
        try _.insertStr(alloc, idx, enc[0..n]);
    }

    pub fn removeChar(*_, idx: usize): SmartStringError!u21 {
        const cur = _.buf.items.len;
        if (idx >= cur) return SmartStringError.IndexOutOfBounds;
        if (!isCharBoundary(_.buf.items, idx)) return SmartStringError.InvalidCharBoundary;
        const decoded = try decodeUtf8At(_.buf.items, idx);
        const tail_start = idx + decoded.byte_len;
        const tail_len = cur - tail_start;
        for (i of 0..tail_len) {
            _.buf.items[idx + i] = _.buf.items[tail_start + i];
        }
        _.buf.items.len = cur - decoded.byte_len;
        return decoded.codepoint;
    }

    pub fn replaceRange(
        *_,
        alloc: std.mem.Allocator,
        start: usize,
        end: usize,
        replacement: []const u8,
    ): SmartStringError!void {
        const cur = _.buf.items.len;
        if (start > end || end > cur) return SmartStringError.IndexOutOfBounds;
        if (!isCharBoundary(_.buf.items, start) || !isCharBoundary(_.buf.items, end)) {
            return SmartStringError.InvalidCharBoundary;
        }
        _.buf.replaceRange(alloc, start, end - start, replacement) catch {
            return SmartStringError.OutOfMemory;
        };
    }

    pub fn retain(*_, predicate: *const fn (u21) bool) {
        const cur = _.buf.items.len;
        let read_pos: usize = 0;
        let write_pos: usize = 0;
        while (read_pos < cur) {
            const decoded = decodeUtf8At(_.buf.items, read_pos) catch break;
            if (predicate(decoded.codepoint)) {
                if (write_pos != read_pos) {
                    for (k of 0..decoded.byte_len) {
                        _.buf.items[write_pos + k] = _.buf.items[read_pos + k];
                    }
                }
                write_pos += decoded.byte_len;
            }
            read_pos += decoded.byte_len;
        }
        _.buf.items.len = write_pos;
    }

    pub fn makeAsciiLowercase(*_) {
        for (i of 0.._.buf.items.len) {
            if (_.buf.items[i] >= 'A' && _.buf.items[i] <= 'Z') {
                _.buf.items[i] += 32;
            }
        }
    }

    pub fn makeAsciiUppercase(*_) {
        for (i of 0.._.buf.items.len) {
            if (_.buf.items[i] >= 'a' && _.buf.items[i] <= 'z') {
                _.buf.items[i] -= 32;
            }
        }
    }

    pub fn toOwnedSlice(*_, alloc: std.mem.Allocator): SmartStringError![]u8 {
        return _.buf.toOwnedSlice(alloc) catch return SmartStringError.OutOfMemory;
    }

    pub fn clone(alloc: std.mem.Allocator): SmartStringError!BoxedString {
        return BoxedString.fromSlice(alloc, _.buf.items);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }
}
