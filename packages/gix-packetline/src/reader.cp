// Streaming peekable Git pkt-line reader (ported from crates.io/gix-packetline@0.24.2 src/read.rs & blocking_io/read.rs)
const std = @import("std");
import {
    U16_HEX_BYTES,
    MAX_LINE_LEN,
    PacketLineError,
    PacketLineRef,
} from "./types.cp";
import { hexPrefix, toDataLine, allAtOnce } from "./decode.cp";
import { u16ToHex } from "./encode.cp";

/// Control-flow signal returned by sideband progress/error callbacks.
pub enum ProgressAction {
    /// Continue reading subsequent sideband packet lines.
    Continue,
    /// Abort reading immediately, returning `PacketLineError.InterruptedByUser`.
    Break,

    /// Returns `true` if this action is `ProgressAction.Break`.
    pub fn isBreak(): bool {
        return _ == .Break;
    }

    /// Returns `true` if this action is `ProgressAction.Continue`.
    pub fn isContinue(): bool {
        return _ == .Continue;
    }
}

/// Captured message from an `"ERR "` packet line when `fail_on_err_lines` is enabled.
pub struct ErrLineMessage {
    alloc: std.mem.Allocator;
    data: []u8;

    /// Clone an error message slice into an owned `ErrLineMessage`.
    pub static fn init(alloc: std.mem.Allocator, msg: []const u8): PacketLineError!ErrLineMessage {
        const copy = unsafe { alloc.dupe(u8, msg) } catch return PacketLineError.OutOfMemory;
        return ErrLineMessage { alloc: alloc, data: copy };
    }

    /// Return the borrowed error message slice (with `"ERR "` stripped).
    pub fn asSlice(): []const u8 {
        return _.data;
    }

    /// Free owned memory.
    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.data); }
    }
}

/// Concrete in-memory byte slice reader satisfying the `StreamingPeekableIter` reader contract (`readExact`).
pub struct SliceReader {
    data: []const u8;
    pos: usize;

    /// Construct a `SliceReader` starting at byte 0 of `input`.
    pub static fn init(input: []const u8): SliceReader {
        return SliceReader { data: input, pos: 0 };
    }

    /// Read up to `dest.len` bytes into `dest`, returning the number of bytes read (`0` at EOF).
    pub fn read(*_, dest: []u8): PacketLineError!usize {
        if (_.pos >= _.data.len || dest.len == 0) return 0;
        const avail = _.data.len - _.pos;
        const n = if (avail < dest.len) avail else dest.len;
        @memcpy(dest[0..n], _.data[_.pos .. _.pos + n]);
        _.pos += n;
        return n;
    }

    /// Read exactly `dest.len` bytes into `dest`, returning `UnexpectedEof` if fewer bytes remain.
    pub fn readExact(*_, dest: []u8): PacketLineError!void {
        if (_.pos + dest.len > _.data.len) {
            return PacketLineError.UnexpectedEof;
        }
        @memcpy(dest, _.data[_.pos .. _.pos + dest.len]);
        _.pos += dest.len;
    }

    /// Return the unconsumed suffix of the underlying byte slice.
    pub fn remaining(): []const u8 {
        return _.data[_.pos..];
    }

    /// Return the current read offset in bytes.
    pub fn position(): usize {
        return _.pos;
    }

    /// Return `true` if the reader has reached the end of the slice.
    pub fn isEof(): bool {
        return _.pos >= _.data.len;
    }

    /// Reset read offset back to 0.
    pub fn rewind(*_) {
        _.pos = 0;
    }
}

/// Helper checking whether `line` equals any entry in `delimiters`.
fn matchesDelimiter(delimiters: []const PacketLineRef, line: PacketLineRef): PacketLineRef? {
    for (d of delimiters) {
        if (d.eql(line)) return d;
    }
    return null;
}

/// Streaming, peekable Git packet-line iterator that reads one pkt-line at a time
/// without consuming past configured stop delimiters (e.g. `Flush`, `Delimiter`, `ResponseEnd`).
pub fn StreamingPeekableIter(comptime R: type): type {
    return struct {
        const Self = @This();

        alloc: std.mem.Allocator,
        reader: R,
        buf: std.ArrayListUnmanaged(u8),
        peek_buf: std.ArrayListUnmanaged(u8),
        delimiters: []const PacketLineRef,
        fail_on_err_lines: bool,
        is_done: bool,
        stopped_at: PacketLineRef?,
        last_err_msg: ErrLineMessage?,
        trace: bool,
        lines_read: usize,

        /// Create a new `StreamingPeekableIter` from `source`, stopping when any line in `stop_delimiters` is read.
        pub static fn init(
            alloc: std.mem.Allocator,
            source: R,
            stop_delimiters: []const PacketLineRef,
            enable_trace: bool,
        ): PacketLineError!Self {
            let main_buf = std.ArrayListUnmanaged(u8).empty;
            main_buf.resize(alloc, MAX_LINE_LEN) catch return PacketLineError.OutOfMemory;
            return Self {
                alloc: alloc,
                reader: source,
                buf: main_buf,
                peek_buf: std.ArrayListUnmanaged(u8).empty,
                delimiters: stop_delimiters,
                fail_on_err_lines: false,
                is_done: false,
                stopped_at: null,
                last_err_msg: null,
                trace: enable_trace,
                lines_read: 0,
            };
        }

        /// Release internal buffers and any captured error message.
        pub fn deinit(*_) {
            _.buf.deinit(_.alloc);
            _.peek_buf.deinit(_.alloc);
            if (err_msg := _.last_err_msg) {
                let owned = err_msg;
                owned.deinit();
                _.last_err_msg = null;
            }
        }

        /// Borrow a mutable pointer to the underlying reader (bypasses any buffered peek line).
        pub fn innerMut(*_): *R {
            return &_.reader;
        }

        /// Borrow a const pointer to the underlying reader.
        pub fn innerRef(): *const R {
            return &_.reader;
        }

        /// Return the packet line that stopped iteration, or `null` if not stopped by a delimiter.
        pub fn stoppedAt(): PacketLineRef? {
            return _.stopped_at;
        }

        /// Return the captured `"ERR "` message if iteration stopped due to `failOnErrLines(true)`.
        pub fn lastErrMessage(): ([]const u8)? {
            if (err_msg := _.last_err_msg) {
                return err_msg.asSlice();
            }
            return null;
        }

        /// Return `true` if iteration has reached a delimiter, EOF, or an `ERR ` stop condition.
        pub fn isDone(): bool {
            return _.is_done;
        }

        /// Return the total number of non-delimiter packet lines decoded so far.
        pub fn linesRead(): usize {
            return _.lines_read;
        }

        /// Return a const view of the active internal line buffer (used by `WithSidebands`).
        pub fn activeBuf(): []const u8 {
            return _.buf.items;
        }

        /// Reset iteration state while clearing delimiters (allowing continuation after a delimiter).
        pub fn reset(*_) {
            const empty: []const PacketLineRef = &.{};
            _.resetWith(empty);
        }

        /// Reset iteration state and install a new set of `stop_delimiters`.
        pub fn resetWith(*_, stop_delimiters: []const PacketLineRef) {
            _.delimiters = stop_delimiters;
            _.is_done = false;
            _.stopped_at = null;
            if (err_msg := _.last_err_msg) {
                let owned = err_msg;
                owned.deinit();
                _.last_err_msg = null;
            }
        }

        /// Configure whether encountering an `"ERR "` packet line halts iteration with `ErrLineEncountered`.
        pub fn failOnErrLines(*_, value: bool) {
            _.fail_on_err_lines = value;
        }

        /// Replace the underlying reader with `new_reader` and reset all iteration state.
        pub fn replace(*_, new_reader: R): R {
            const prev = _.reader;
            _.reader = new_reader;
            _.peek_buf.clearRetainingCapacity();
            _.reset();
            _.fail_on_err_lines = false;
            return prev;
        }

        /// Modify the peek buffer at payload `position` (excluding the 4-byte hex prefix),
        /// overwriting it with `replace_with`, truncating to `position + 1`, and updating the 4-byte hex length.
        pub fn peekBufferReplaceAndTruncate(*_, position: usize, replace_with: u8): PacketLineError!void {
            const wire_pos = position + U16_HEX_BYTES;
            if (wire_pos >= _.peek_buf.items.len) {
                return PacketLineError.BufferTooSmall;
            }
            _.peek_buf.items[wire_pos] = replace_with;
            const new_len = wire_pos + 1;
            _.peek_buf.shrinkRetainingCapacity(new_len);
            const hex = u16ToHex(@as(u16, @intCast(new_len)));
            @memcpy(_.peek_buf.items[0..U16_HEX_BYTES], hex[0..]);
        }

        /// Internal low-level read of exactly one packet line from `_.reader` into `target`.
        /// Returns total wire bytes populated (`4` for special packets, `4 + payload_len` for data).
        fn readOneInto(*_, target: *std.ArrayListUnmanaged(u8)): PacketLineError!usize {
            if (target.items.len < MAX_LINE_LEN) {
                target.resize(_.alloc, MAX_LINE_LEN) catch return PacketLineError.OutOfMemory;
            }
            const hex_slice = target.items[0..U16_HEX_BYTES];
            try _.reader.readExact(hex_slice);

            const parsed = try hexPrefix(hex_slice);
            const payload_len: usize = switch (parsed) {
                .Line => return U16_HEX_BYTES,
                .Wanted => |w| @as(usize, w),
            };
            const total_len = U16_HEX_BYTES + payload_len;
            if (total_len > MAX_LINE_LEN) {
                return PacketLineError.DataLengthLimitExceeded;
            }
            try _.reader.readExact(target.items[U16_HEX_BYTES..total_len]);
            * = try toDataLine(target.items[U16_HEX_BYTES..total_len]);
            return total_len;
        }

        /// Shared read/peek engine handling delimiter stops, `ERR ` checks, and buffer sizing.
        fn readExhaustive(*_, target: *std.ArrayListUnmanaged(u8), shrink_to_fit: bool): PacketLineError!PacketLineRef? {
            const wire_len = _.readOneInto(target) catch |err| {
                target.clearRetainingCapacity();
                if (err == PacketLineError.UnexpectedEof) {
                    _.is_done = true;
                    return null;
                }
                return err;
            };

            const line = try allAtOnce(target.items[0..wire_len]);
            if (delim := matchesDelimiter(_.delimiters, line)) {
                _.is_done = true;
                _.stopped_at = delim;
                target.clearRetainingCapacity();
                return null;
            }

            if (_.fail_on_err_lines) {
                if (err_ref := line.checkError()) {
                    if (prev := _.last_err_msg) {
                        let owned = prev;
                        owned.deinit();
                    }
                    _.last_err_msg = try ErrLineMessage.init(_.alloc, err_ref.asSlice());
                    _.is_done = true;
                    _.stopped_at = null;
                    target.clearRetainingCapacity();
                    return PacketLineError.ErrLineEncountered;
                }
            }

            if (shrink_to_fit) {
                target.shrinkRetainingCapacity(wire_len);
            }
            _.lines_read += 1;
            return line;
        }

        /// Read and return the next packet line (borrowing from internal buffer until the next read/peek).
        /// Returns `null` when a delimiter or natural EOF is reached.
        pub fn readLine(*_): PacketLineError!PacketLineRef? {
            if (_.is_done) return null;
            if (_.peek_buf.items.len > 0) {
                const tmp = _.peek_buf;
                _.peek_buf = _.buf;
                _.buf = tmp;
                _.peek_buf.clearRetainingCapacity();
                return try allAtOnce(_.buf.items);
            }
            return _.readExhaustive(&_.buf, false);
        }

        /// Peek the next packet line without consuming it. Repeated calls return the same line.
        pub fn peekLine(*_): PacketLineError!PacketLineRef? {
            if (_.is_done) return null;
            if (_.peek_buf.items.len == 0) {
                return _.readExhaustive(&_.peek_buf, true);
            }
            return try allAtOnce(_.peek_buf.items);
        }
    };
}

/// Concrete convenience type alias for `StreamingPeekableIter(SliceReader)`.
pub type SliceStreamingIter = StreamingPeekableIter(SliceReader);
