// Incremental UTF-8 byte stream decoder that buffers incomplete trailing multi-byte sequences.
const std = @import("std");

pub const Utf8StreamError = error {
    InvalidUtf8,
    OutOfMemory,
};

/// Result of inspecting a byte buffer for the longest valid UTF-8 prefix.
const Utf8PrefixResult = struct {
    pub valid_up_to: usize;
    pub incomplete_tail: bool;
};

/// Validate UTF-8 from the start of `bytes`, distinguishing an incomplete trailing
/// multi-byte sequence from a truly invalid byte sequence.
fn inspectUtf8Prefix(bytes: []const u8): Utf8PrefixResult {
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        if (b < 0x80) {
            i += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(b) catch {
            return Utf8PrefixResult { valid_up_to: i, incomplete_tail: false };
        };
        if (i + seq_len > bytes.len) {
            // Check that the partial continuation bytes present so far are valid 10xxxxxx
            let valid_partial = true;
            for (k of 1..(bytes.len - i)) {
                if ((bytes[i + k] & 0xC0) != 0x80) {
                    valid_partial = false;
                    break;
                }
            }
            return Utf8PrefixResult { valid_up_to: i, incomplete_tail: valid_partial };
        }
        * = std.unicode.utf8Decode(bytes[i..i + seq_len]) catch {
            return Utf8PrefixResult { valid_up_to: i, incomplete_tail: false };
        };
        i += seq_len;
    }
    return Utf8PrefixResult { valid_up_to: bytes.len, incomplete_tail: false };
}

/// Incremental UTF-8 decoder over arbitrary byte chunks.
pub struct Utf8Stream {
    pub buffer: std.ArrayListUnmanaged(u8) = .empty;
    pub terminated: bool = false;

    pub static fn init(): Utf8Stream {
        return Utf8Stream {
            buffer: .empty,
            terminated: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.buffer.deinit(allocator);
    }

    pub fn isTerminated(): bool {
        return _.terminated;
    }

    /// Push a chunk of raw bytes and extract the valid UTF-8 prefix.
    /// Any incomplete multi-byte character at the end is buffered for the next chunk.
    pub fn push(*_, allocator: std.mem.Allocator, chunk: []const u8): Utf8StreamError![]u8 {
        if (_.terminated) {
            return try unsafe { allocator.alloc(u8, 0) };
        }
        try _.buffer.appendSlice(allocator, chunk);
        const info = inspectUtf8Prefix(_.buffer.items);
        if (info.valid_up_to == _.buffer.items.len) {
            const out = try unsafe { allocator.dupe(u8, _.buffer.items) };
            _.buffer.clearRetainingCapacity();
            return out;
        }
        if (info.incomplete_tail) {
            const out = try unsafe { allocator.dupe(u8, _.buffer.items[0..info.valid_up_to]) };
            const rem_len = _.buffer.items.len - info.valid_up_to;
            std.mem.copyForwards(u8, _.buffer.items[0..rem_len], _.buffer.items[info.valid_up_to..]);
            _.buffer.items.len = rem_len;
            return out;
        }
        return Utf8StreamError.InvalidUtf8;
    }

    /// Terminate the stream and validate any remaining buffered bytes.
    pub fn finish(*_, allocator: std.mem.Allocator): Utf8StreamError!([]u8)? {
        if (_.terminated) {
            return null;
        }
        _.terminated = true;
        if (_.buffer.items.len == 0) {
            return null;
        }
        if (!std.unicode.utf8ValidateSlice(_.buffer.items)) {
            _.buffer.clearRetainingCapacity();
            return Utf8StreamError.InvalidUtf8;
        }
        const out = try unsafe { allocator.dupe(u8, _.buffer.items) };
        _.buffer.clearRetainingCapacity();
        return out;
    }
}
