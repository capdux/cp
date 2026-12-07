// Interned token sequences, hash-based string/byte interner, and line tokenizers
// ported from imara-diff (src/intern.rs & src/sources.rs).

const std = @import("std");

/// A token represented as an interned 32-bit integer ID.
///
/// All diff algorithms operate on interned `Token` slices instead of comparing
/// raw strings or byte slices directly, amortizing hashing and equality costs.
pub struct Token {
    pub id: u32,

    pub static fn fromU32(val: u32): Token {
        return Token { id: val };
    }

    pub fn toU32(): u32 {
        return _.id;
    }

    pub fn eql(other: Token): bool {
        return _.id == other.id;
    }
}

/// Half-open `u32` range `[start, end)`.
pub struct RangeU32 {
    pub start: u32,
    pub end: u32,

    pub static fn init(start: u32, end: u32): RangeU32 {
        return RangeU32 { start: start, end: end };
    }

    pub static fn empty(pos: u32): RangeU32 {
        return RangeU32 { start: pos, end: pos };
    }

    pub fn len(): u32 {
        if (_.end >= _.start) {
            return _.end - _.start;
        }
        return 0;
    }

    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }

    pub fn contains(val: u32): bool {
        return val >= _.start and val < _.end;
    }

    pub fn eql(other: RangeU32): bool {
        return _.start == other.start and _.end == other.end;
    }
}

/// Iterator that yields lines of a byte slice as tokens, preserving line endings
/// (`\n` or `\r\n`) so newline differences are faithfully detected.
pub struct ByteLines {
    data: []const u8,

    pub static fn init(data: []const u8): ByteLines {
        return ByteLines { data: data };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.data.len == 0) {
            return null;
        }
        const nl = std.mem.indexOfScalar(u8, _.data, '\n');
        let line_len: usize = _.data.len;
        if (idx := nl) {
            line_len = idx + 1;
        }
        const line = _.data[0..line_len];
        _.data = _.data[line_len..];
        return line;
    }

    /// Estimate the total number of lines by sampling up to the first 20 lines.
    pub fn estimateTokens(): u32 {
        let probe = ByteLines { data: _.data };
        let sampled_bytes: usize = 0;
        let sampled_lines: usize = 0;
        while (sampled_lines < 20) {
            if (line := probe.next()) {
                sampled_bytes += line.len;
                sampled_lines += 1;
            } else {
                break;
            }
        }
        if (sampled_bytes == 0) {
            return 100;
        }
        const est = (_.data.len * 20) / sampled_bytes;
        if (est > std.math.maxInt(u32)) {
            return std.math.maxInt(u32);
        }
        return @intCast(est);
    }
}

/// Convenience helper returning a `ByteLines` tokenizer over a byte slice.
pub fn byteLines(data: []const u8): ByteLines {
    return ByteLines.init(data);
}

/// Convenience helper returning a `ByteLines` tokenizer over UTF-8 text.
pub fn lines(data: []const u8): ByteLines {
    return ByteLines.init(data);
}

/// Hash-based string/byte-slice interner mapping distinct byte slices to
/// dense sequential `Token` IDs (`0, 1, 2, ...`).
pub struct Interner {
    alloc: std.mem.Allocator,
    tokens: std.ArrayList([]const u8),
    map: std.StringHashMapUnmanaged(u32),

    pub static fn init(alloc: std.mem.Allocator): Interner {
        return Interner {
            alloc: alloc,
            tokens: .empty,
            map: .empty,
        };
    }

    pub static fn initCapacity(alloc: std.mem.Allocator, capacity: usize): !Interner {
        let res = Interner.init(alloc);
        try res.reserve(capacity);
        return res;
    }

    pub fn deinit(*_) {
        _.tokens.deinit(_.alloc);
        _.map.deinit(_.alloc);
    }

    pub fn clear(*_) {
        _.tokens.clearRetainingCapacity();
        _.map.clearRetainingCapacity();
    }

    pub fn reserve(*_, capacity: usize): !void {
        try _.tokens.ensureTotalCapacity(_.alloc, capacity);
        const cap_u32: u32 = if (capacity > std.math.maxInt(u32)) std.math.maxInt(u32) else @intCast(capacity);
        try _.map.ensureTotalCapacity(_.alloc, cap_u32);
    }

    /// Returns the total number of distinct tokens currently interned.
    pub fn numTokens(): u32 {
        return @intCast(_.tokens.items.len);
    }

    /// Intern `slice` and return its canonical `Token` ID.
    pub fn intern(*_, slice: []const u8): !Token {
        if (existing := _.map.get(slice)) {
            return Token.fromU32(existing);
        }
        const id: u32 = @intCast(_.tokens.items.len);
        try _.tokens.append(_.alloc, slice);
        try _.map.put(_.alloc, slice, id);
        return Token.fromU32(id);
    }

    /// Resolve a `Token` back to its original byte slice.
    pub fn resolve(token: Token): []const u8 {
        return _.tokens.items[@as(usize, token.id)];
    }

    /// Erase `first_erased` and all tokens interned after it.
    pub fn eraseTokensAfter(*_, first_erased: Token): !void {
        const retained: usize = @as(usize, first_erased.id);
        if (retained >= _.tokens.items.len) {
            return;
        }
        const erased = _.tokens.items.len - retained;
        if (retained <= erased) {
            _.map.clearRetainingCapacity();
            for (i of 0..retained) {
                try _.map.put(_.alloc, _.tokens.items[i], @intCast(i));
            }
        } else {
            for (i of retained.._.tokens.items.len) {
                * = _.map.remove(_.tokens.items[i]);
            }
        }
        _.tokens.shrinkRetainingCapacity(retained);
    }
}

/// Two lists of interned `Token` sequences (`before` and `after`) together with
/// their shared `Interner`, ready for diff computation.
pub struct InternedInput {
    alloc: std.mem.Allocator,
    pub before: std.ArrayList(Token),
    pub after: std.ArrayList(Token),
    pub interner: Interner,

    pub static fn init(alloc: std.mem.Allocator): InternedInput {
        return InternedInput {
            alloc: alloc,
            before: .empty,
            after: .empty,
            interner: Interner.init(alloc),
        };
    }

    /// Construct an `InternedInput` by splitting `before_text` and `after_text`
    /// into lines and interning every line.
    pub static fn fromLines(alloc: std.mem.Allocator, before_text: []const u8, after_text: []const u8): !InternedInput {
        const est_before = lines(before_text).estimateTokens();
        const est_after = lines(after_text).estimateTokens();
        let res = InternedInput.init(alloc);
        errdefer res.deinit();
        try res.reserve(est_before, est_after);
        try res.updateBeforeLines(before_text);
        try res.updateAfterLines(after_text);
        return res;
    }

    /// Construct an `InternedInput` from pre-tokenized slices of byte strings.
    pub static fn fromSlices(alloc: std.mem.Allocator, before_items: []const []const u8, after_items: []const []const u8): !InternedInput {
        let res = InternedInput.init(alloc);
        errdefer res.deinit();
        try res.reserve(@intCast(before_items.len), @intCast(after_items.len));
        try res.updateBeforeSlices(before_items);
        try res.updateAfterSlices(after_items);
        return res;
    }

    pub fn deinit(*_) {
        _.before.deinit(_.alloc);
        _.after.deinit(_.alloc);
        _.interner.deinit();
    }

    pub fn clear(*_) {
        _.before.clearRetainingCapacity();
        _.after.clearRetainingCapacity();
        _.interner.clear();
    }

    pub fn reserve(*_, cap_before: u32, cap_after: u32): !void {
        try _.before.ensureTotalCapacity(_.alloc, @as(usize, cap_before));
        try _.after.ensureTotalCapacity(_.alloc, @as(usize, cap_after));
        try _.interner.reserve(@as(usize, cap_before) + @as(usize, cap_after));
    }

    pub fn updateBeforeLines(*_, text: []const u8): !void {
        _.before.clearRetainingCapacity();
        let it = lines(text);
        while (line := it.next()) {
            const tok = try _.interner.intern(line);
            try _.before.append(_.alloc, tok);
        }
    }

    pub fn updateAfterLines(*_, text: []const u8): !void {
        _.after.clearRetainingCapacity();
        let it = lines(text);
        while (line := it.next()) {
            const tok = try _.interner.intern(line);
            try _.after.append(_.alloc, tok);
        }
    }

    pub fn updateBeforeSlices(*_, items: []const []const u8): !void {
        _.before.clearRetainingCapacity();
        for (i of 0..items.len) {
            const tok = try _.interner.intern(items[i]);
            try _.before.append(_.alloc, tok);
        }
    }

    pub fn updateAfterSlices(*_, items: []const []const u8): !void {
        _.after.clearRetainingCapacity();
        for (i of 0..items.len) {
            const tok = try _.interner.intern(items[i]);
            try _.after.append(_.alloc, tok);
        }
    }

    pub fn beforeSlice(): []const Token {
        return _.before.items;
    }

    pub fn afterSlice(): []const Token {
        return _.after.items;
    }
}
