// Source: crates.io/str_stack@0.1.1 (https://github.com/Stebalien/str_stack, MIT/Apache-2.0) | Upstream LOC: 347 -> CP LOC: 343 (98.8%)
//
// A string allocation library. This is primarily useful when you want to allocate a bunch of
// small strings, use them, and then destroy them all together.
//
// Ported 1:1 from Rust `str_stack` 0.1.1 to pure CP.
const std = @import("std");

/// Size hint returned by `Iter.sizeHint()`.
pub struct SizeHint {
    pub lower: usize,
    pub upper: usize?,
}

/// Iterator over the strings stored in a `StrStack`.
/// Supports forward iteration (`next`), double-ended iteration (`nextBack`),
/// exact size (`len`, `sizeHint`), `count`, and `last`.
pub struct Iter {
    pub data: []const u8,
    pub ends: []const usize,

    /// Clone this iterator at its current position.
    pub fn clone(): Iter {
        return Iter {
            data: _.data,
            ends: _.ends,
        };
    }

    /// Advance the iterator from the front and return the next string slice, or `null` if exhausted.
    pub fn next(*_): ([]const u8)? {
        const n = _.ends.len;
        if (n <= 1) {
            return null;
        }
        const start = _.ends[0];
        const end = _.ends[1];
        _.ends = _.ends[1..];
        return _.data[start..end];
    }

    /// Advance the iterator from the back and return the last string slice, or `null` if exhausted.
    pub fn nextBack(*_): ([]const u8)? {
        const n = _.ends.len;
        if (n <= 1) {
            return null;
        }
        const start = _.ends[n - 2];
        const end = _.ends[n - 1];
        _.ends = _.ends[0..(n - 1)];
        return _.data[start..end];
    }

    /// Return the exact remaining number of strings in this iterator.
    pub fn len(): usize {
        if (_.ends.len <= 1) {
            return 0;
        }
        return _.ends.len - 1;
    }

    /// Return the size hint `(len, Some(len))`.
    pub fn sizeHint(): SizeHint {
        const remaining = _.len();
        return SizeHint {
            lower: remaining,
            upper: remaining,
        };
    }

    /// Consume the remaining count of elements in this iterator.
    pub fn count(): usize {
        return _.sizeHint().lower;
    }

    /// Return the last string slice in this iterator, advancing from the back.
    pub fn last(*_): ([]const u8)? {
        return _.nextBack();
    }
}

/// A writer helper for building a single string in-place on a `StrStack`.
///
/// Call `writeStr` / `writeChar` / `writeFmt` as needed, then call `finish()`
/// to finalize the entry and obtain its index on the stack.
pub struct Writer {
    pub stack: *StrStack,
    pub finished: bool,

    /// Append a string slice to the string currently being built.
    pub fn writeStr(*_, s: []const u8): !void {
        try _.stack.data.appendSlice(_.stack.alloc, s);
    }

    /// Append a single Unicode scalar value (`u21`) encoded as UTF-8 to the string being built.
    pub fn writeChar(*_, c: u21): !void {
        let buf: [4]u8 = [0, 0, 0, 0];
        const n = std.unicode.utf8Encode(c, &buf) catch return error.InvalidUtf8;
        try _.stack.data.appendSlice(_.stack.alloc, buf[0..n]);
    }

    /// Append a single ASCII byte to the string currently being built.
    pub fn writeByte(*_, b: u8): !void {
        try _.stack.data.append(_.stack.alloc, b);
    }

    /// Append formatted text to the string currently being built.
    pub fn writeFmt(*_, comptime fmt: []const u8, args: anytype): !void {
        const formatted = try std.fmt.allocPrint(_.stack.alloc, fmt, args);
        defer _.stack.alloc.free(formatted);
        try _.stack.data.appendSlice(_.stack.alloc, formatted);
    }

    /// Finish pushing the string onto the stack and return its index.
    /// Safe to call once; subsequent calls return the finalized index without duplicating.
    pub fn finish(*_): !usize {
        if (!_.finished) {
            const idx = _.stack.len();
            try _.stack.ends.append(_.stack.alloc, _.stack.data.items.len);
            _.finished = true;
            return idx;
        }
        if (_.stack.len() == 0) {
            return 0;
        }
        return _.stack.len() - 1;
    }
}

/// A contiguous string stack that allocates many small strings in a single backing buffer
/// and frees them all together on `deinit()`.
pub struct StrStack {
    pub alloc: std.mem.Allocator,
    pub data: std.ArrayList(u8),
    pub ends: std.ArrayList(usize),

    /// Create a new empty `StrStack`.
    pub static fn new(alloc: std.mem.Allocator): !StrStack {
        return StrStack.withCapacity(alloc, 0, 0);
    }

    /// Create a default empty `StrStack` (alias for `new`).
    pub static fn defaultInit(alloc: std.mem.Allocator): !StrStack {
        return StrStack.new(alloc);
    }

    /// Create a new `StrStack` with the given byte and string capacities.
    ///
    /// You will be able to push `bytes` bytes and create `strings` strings before reallocating.
    pub static fn withCapacity(alloc: std.mem.Allocator, bytes: usize, strings: usize): !StrStack {
        let data_buf: std.ArrayList(u8) = .empty;
        errdefer data_buf.deinit(alloc);
        if (bytes > 0) {
            try data_buf.ensureTotalCapacity(alloc, bytes);
        }

        let ends_buf: std.ArrayList(usize) = .empty;
        errdefer ends_buf.deinit(alloc);
        try ends_buf.ensureTotalCapacity(alloc, strings + 1);
        // Putting the initial 0 sentinel avoids branch checks during indexing and iteration.
        ends_buf.appendAssumeCapacity(0);

        return StrStack {
            alloc: alloc,
            data: data_buf,
            ends: ends_buf,
        };
    }

    /// Release all memory held by this `StrStack`.
    pub fn deinit(*_) {
        _.data.deinit(_.alloc);
        _.ends.deinit(_.alloc);
    }

    /// Clone this `StrStack` using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): !StrStack {
        let data_copy: std.ArrayList(u8) = .empty;
        errdefer data_copy.deinit(alloc);
        try data_copy.appendSlice(alloc, _.data.items);

        let ends_copy: std.ArrayList(usize) = .empty;
        errdefer ends_copy.deinit(alloc);
        try ends_copy.appendSlice(alloc, _.ends.items);

        return StrStack {
            alloc: alloc,
            data: data_copy,
            ends: ends_copy,
        };
    }

    /// Push a string onto the string stack.
    ///
    /// Returns the index of the pushed string on the stack.
    pub fn push(*_, s: []const u8): !usize {
        try _.data.appendSlice(_.alloc, s);
        try _.ends.append(_.alloc, _.data.items.len);
        return _.len() - 1;
    }

    /// Return the string at `index`, panicking if `index >= len()`.
    pub fn index(idx: usize): []const u8 {
        if (idx >= _.len()) {
            @panic("index out of bounds");
        }
        return _.getUnchecked(idx);
    }

    /// Return the string at `index`, or `null` if `index >= len()`.
    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.len()) {
            return null;
        }
        return _.getUnchecked(idx);
    }

    /// Returns a slice to the string at the given index without performing bounds checking.
    /// The caller must ensure that `idx < _.len()`.
    pub fn getUnchecked(idx: usize): []const u8 {
        const start = _.ends.items[idx];
        const end = _.ends.items[idx + 1];
        return _.data.items[start..end];
    }

    /// Iterate over the strings on the stack.
    pub fn iter(): Iter {
        return Iter {
            data: _.data.items,
            ends: _.ends.items,
        };
    }

    /// Remove the top string from the stack.
    ///
    /// Returns `true` iff a string was removed.
    pub fn pop(*_): bool {
        if (_.ends.items.len <= 1) {
            return false;
        }
        _.ends.items.len -= 1;
        const new_end = _.ends.items[_.ends.items.len - 1];
        _.data.items.len = new_end;
        return true;
    }

    /// Clear the stack without releasing allocated capacity.
    pub fn clear(*_) {
        _.ends.items.len = 1;
        _.data.items.len = 0;
    }

    /// Returns the number of strings on the stack.
    pub fn len(): usize {
        if (_.ends.items.len <= 1) {
            return 0;
        }
        return _.ends.items.len - 1;
    }

    /// Returns `true` if there are no strings on the stack.
    pub fn isEmpty(): bool {
        return _.ends.items.len <= 1;
    }

    /// Truncate the stack to `new_len` strings.
    pub fn truncate(*_, new_len: usize) {
        const max_ends = std.math.maxInt(usize);
        const target_ends: usize = if (new_len < max_ends) new_len + 1 else max_ends;
        if (target_ends < _.ends.items.len) {
            _.ends.items.len = target_ends;
            const new_data_len = _.ends.items[_.ends.items.len - 1];
            _.data.items.len = new_data_len;
        }
    }

    /// Read UTF-8 bytes from `source` into the string stack as a single entry.
    ///
    /// Returns the index of the new string, or an error if `source` is not valid UTF-8.
    pub fn consume(*_, source: []const u8): !usize {
        if (!std.unicode.utf8ValidateSlice(source)) {
            return error.InvalidUtf8;
        }
        try _.data.appendSlice(_.alloc, source);
        try _.ends.append(_.alloc, _.data.items.len);
        return _.len() - 1;
    }

    /// Returns a `Writer` helper for building a string in-place on this string stack.
    pub fn writer(*_): Writer {
        return Writer {
            stack: _,
            finished: false,
        };
    }

    /// Format arguments directly onto the string stack as a new string entry and return its index.
    pub fn writeFmt(*_, comptime fmt: []const u8, args: anytype): !usize {
        let w = _.writer();
        try w.writeFmt(fmt, args);
        return w.finish();
    }

    /// Extend the stack by pushing every string slice in `items`.
    pub fn extend(*_, items: []const []const u8): !void {
        try _.ends.ensureUnusedCapacity(_.alloc, items.len);
        for (item of items) {
            * = try _.push(item);
        }
    }

    /// Construct a `StrStack` from a slice of string slices (mirrors `FromIterator`).
    pub static fn fromSlice(alloc: std.mem.Allocator, items: []const []const u8): !StrStack {
        let stack = try StrStack.new(alloc);
        errdefer stack.deinit();
        try stack.extend(items);
        return stack;
    }

    /// Format the stack as a debug list `["a", "b", ...]` into a newly allocated string.
    pub fn formatDebug(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, '[');
        let it = _.iter();
        let first = true;
        while (true) {
            const next_opt = it.next();
            if (next_opt == null) {
                break;
            }
            if (!first) {
                try out.appendSlice(alloc, ", ");
            }
            first = false;
            try out.append(alloc, '"');
            try out.appendSlice(alloc, next_opt.?);
            try out.append(alloc, '"');
        }
        try out.append(alloc, ']');
        return out.toOwnedSlice(alloc);
    }
}
