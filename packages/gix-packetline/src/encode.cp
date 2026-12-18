// Git pkt-line encoders (ported from crates.io/gix-packetline@0.24.2 src/encode.rs & blocking_io/encode.rs)
const std = @import("std");
import {
    U16_HEX_BYTES,
    MAX_DATA_LEN,
    FLUSH_LINE,
    DELIMITER_LINE,
    RESPONSE_END_LINE,
    ERR_PREFIX,
    PacketLineError,
    Channel,
    ErrorRef,
    TextRef,
    BandRef,
    PacketLineRef,
} from "./types.cp";

const HEX_DIGITS: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
];

/// Encode a 16-bit unsigned integer as a 4-byte lowercase hexadecimal pkt-line prefix.
pub fn u16ToHex(val: u16): [U16_HEX_BYTES]u8 {
    return [
        HEX_DIGITS[@as(usize, (val >> 12) & 0x0F)],
        HEX_DIGITS[@as(usize, (val >> 8) & 0x0F)],
        HEX_DIGITS[@as(usize, (val >> 4) & 0x0F)],
        HEX_DIGITS[@as(usize, val & 0x0F)],
    ];
}

/// Allocator-backed dynamic byte buffer implementing the writer contract (`writeAll`, `flush`).
pub struct ByteBufferWriter {
    alloc: std.mem.Allocator;
    buf: std.ArrayListUnmanaged(u8);

    /// Initialize an empty `ByteBufferWriter`.
    pub static fn init(alloc: std.mem.Allocator): ByteBufferWriter {
        return ByteBufferWriter {
            alloc: alloc,
            buf: std.ArrayListUnmanaged(u8).empty,
        };
    }

    /// Initialize with pre-reserved capacity.
    pub static fn initCapacity(alloc: std.mem.Allocator, cap: usize): PacketLineError!ByteBufferWriter {
        let list = std.ArrayListUnmanaged(u8).initCapacity(alloc, cap) catch return PacketLineError.OutOfMemory;
        return ByteBufferWriter { alloc: alloc, buf: list };
    }

    /// Release all owned memory.
    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    /// Append `bytes` to the buffer.
    pub fn writeAll(*_, bytes: []const u8): PacketLineError!void {
        _.buf.appendSlice(_.alloc, bytes) catch return PacketLineError.OutOfMemory;
    }

    /// No-op flush satisfying the writer contract.
    pub fn flush(*_): PacketLineError!void {}

    /// Return a borrowed view of all bytes written so far.
    pub fn items(): []const u8 {
        return _.buf.items;
    }

    /// Alias for `items()`.
    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    /// Return the current byte length.
    pub fn len(): usize {
        return _.buf.items.len;
    }

    /// Clear all written bytes while keeping allocated capacity.
    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    /// Detach and return the owned slice (caller must free with `alloc.free`).
    pub fn toOwnedSlice(*_): PacketLineError![]u8 {
        return _.buf.toOwnedSlice(_.alloc) catch return PacketLineError.OutOfMemory;
    }
}

/// Zero-allocation fixed-slice writer implementing the writer contract (`writeAll`, `flush`).
pub struct FixedBufferWriter {
    storage: []u8;
    pos: usize;

    /// Create a `FixedBufferWriter` backed by `buf`.
    pub static fn init(buf: []u8): FixedBufferWriter {
        return FixedBufferWriter { storage: buf, pos: 0 };
    }

    /// Append `bytes` into the fixed buffer, failing with `BufferTooSmall` if space is insufficient.
    pub fn writeAll(*_, bytes: []const u8): PacketLineError!void {
        if (_.pos + bytes.len > _.storage.len) {
            return PacketLineError.BufferTooSmall;
        }
        @memcpy(_.storage[_.pos .. _.pos + bytes.len], bytes);
        _.pos += bytes.len;
    }

    /// No-op flush satisfying the writer contract.
    pub fn flush(*_): PacketLineError!void {}

    /// Return the slice of bytes written so far.
    pub fn written(): []const u8 {
        return _.storage[0.._.pos];
    }

    /// Return the remaining writable capacity in bytes.
    pub fn remaining(): usize {
        return _.storage.len - _.pos;
    }

    /// Reset write position to 0.
    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// Core helper writing `u16_hex(4 + prefix.len + data.len + suffix.len) || prefix || data || suffix` to `out`.
fn prefixedAndSuffixedToWrite(
    prefix: []const u8,
    data: []const u8,
    suffix: []const u8,
    out_raw: anytype,
): PacketLineError!usize {
    const out = if (comptime @typeInfo(@TypeOf(out_raw)) == .pointer and @typeInfo(@typeInfo(@TypeOf(out_raw)).pointer.child) == .pointer) out_raw.* else out_raw;
    const payload_len = prefix.len + data.len + suffix.len;
    if (payload_len > MAX_DATA_LEN) {
        return PacketLineError.DataLengthLimitExceeded;
    }
    if (data.len == 0) {
        return PacketLineError.EmptyPacketLine;
    }
    const total_len = payload_len + U16_HEX_BYTES;
    const hex_buf = u16ToHex(@as(u16, @intCast(total_len)));

    try out.writeAll(hex_buf[0..]);
    if (prefix.len > 0) {
        try out.writeAll(prefix);
    }
    try out.writeAll(data);
    if (suffix.len > 0) {
        try out.writeAll(suffix);
    }
    return total_len;
}

/// Write a `response-end` (`0002`) packet line to `out`. Returns `4`.
pub fn responseEndToWrite(out_raw: anytype): PacketLineError!usize {
    const out = if (comptime @typeInfo(@TypeOf(out_raw)) == .pointer and @typeInfo(@typeInfo(@TypeOf(out_raw)).pointer.child) == .pointer) out_raw.* else out_raw;
    try out.writeAll(RESPONSE_END_LINE);
    return U16_HEX_BYTES;
}

/// Write a `delimiter` (`0001`) packet line to `out`. Returns `4`.
pub fn delimToWrite(out_raw: anytype): PacketLineError!usize {
    const out = if (comptime @typeInfo(@TypeOf(out_raw)) == .pointer and @typeInfo(@typeInfo(@TypeOf(out_raw)).pointer.child) == .pointer) out_raw.* else out_raw;
    try out.writeAll(DELIMITER_LINE);
    return U16_HEX_BYTES;
}

/// Write a `flush` (`0000`) packet line to `out`. Returns `4`.
pub fn flushToWrite(out_raw: anytype): PacketLineError!usize {
    const out = if (comptime @typeInfo(@TypeOf(out_raw)) == .pointer and @typeInfo(@typeInfo(@TypeOf(out_raw)).pointer.child) == .pointer) out_raw.* else out_raw;
    try out.writeAll(FLUSH_LINE);
    return U16_HEX_BYTES;
}

/// Write an `"ERR <message>"` packet line to `out`.
pub fn errorToWrite(msg: []const u8, out: anytype): PacketLineError!usize {
    return prefixedAndSuffixedToWrite(ERR_PREFIX, msg, "", out);
}

/// Serialize an `ErrorRef` to `out` with `"ERR "` prefix.
pub fn writeError(err_ref: ErrorRef, out: anytype): PacketLineError!usize {
    return errorToWrite(err_ref.asSlice(), out);
}

/// Write a sideband packet line (`<channel_byte><data>`) to `out`.
pub fn bandToWrite(kind: Channel, data: []const u8, out: anytype): PacketLineError!usize {
    const ch_prefix: [1]u8 = [kind.toByte()];
    return prefixedAndSuffixedToWrite(ch_prefix[0..], data, "", out);
}

/// Serialize a `BandRef` to `out` using sideband encoding.
pub fn writeBand(band: BandRef, out: anytype): PacketLineError!usize {
    return switch (band) {
        .Data => |d| bandToWrite(.Data, d, out),
        .Progress => |d| bandToWrite(.Progress, d, out),
        .Error => |d| bandToWrite(.Error, d, out),
    };
}

/// Write a raw binary `data` packet line to `out`.
pub fn dataToWrite(data: []const u8, out: anytype): PacketLineError!usize {
    return prefixedAndSuffixedToWrite("", data, "", out);
}

/// Serialize any `PacketLineRef` (`Data`, `Flush`, `Delimiter`, `ResponseEnd`) to `out`.
pub fn writePacketLine(line: PacketLineRef, out: anytype): PacketLineError!usize {
    return switch (line) {
        .Data => |d| dataToWrite(d, out),
        .Flush => flushToWrite(out),
        .Delimiter => delimToWrite(out),
        .ResponseEnd => responseEndToWrite(out),
    };
}

/// Write a `text` packet line to `out`, appending a trailing `'\n'`.
pub fn textToWrite(text: []const u8, out: anytype): PacketLineError!usize {
    return prefixedAndSuffixedToWrite("", text, "\n", out);
}

/// Serialize a `TextRef` to `out` (appending `'\n'`).
pub fn writeText(text: TextRef, out: anytype): PacketLineError!usize {
    return textToWrite(text.asSlice(), out);
}

/// Encode a `flush` (`0000`) packet line into a caller-provided slice `buf`.
pub fn flushToBuf(buf: []u8): PacketLineError![]const u8 {
    let w = FixedBufferWriter.init(buf);
    * = try flushToWrite(&w);
    return w.written();
}

/// Encode a `delimiter` (`0001`) packet line into a caller-provided slice `buf`.
pub fn delimToBuf(buf: []u8): PacketLineError![]const u8 {
    let w = FixedBufferWriter.init(buf);
    * = try delimToWrite(&w);
    return w.written();
}

/// Encode a `response-end` (`0002`) packet line into a caller-provided slice `buf`.
pub fn responseEndToBuf(buf: []u8): PacketLineError![]const u8 {
    let w = FixedBufferWriter.init(buf);
    * = try responseEndToWrite(&w);
    return w.written();
}

/// Encode a raw data packet line into a caller-provided slice `buf`.
pub fn dataToBuf(data: []const u8, buf: []u8): PacketLineError![]const u8 {
    let w = FixedBufferWriter.init(buf);
    * = try dataToWrite(data, &w);
    return w.written();
}

/// Encode a text packet line (with trailing `'\n'`) into a caller-provided slice `buf`.
pub fn textToBuf(text: []const u8, buf: []u8): PacketLineError![]const u8 {
    let w = FixedBufferWriter.init(buf);
    * = try textToWrite(text, &w);
    return w.written();
}

/// Encode an `ERR ` packet line into a caller-provided slice `buf`.
pub fn errorToBuf(msg: []const u8, buf: []u8): PacketLineError![]const u8 {
    let w = FixedBufferWriter.init(buf);
    * = try errorToWrite(msg, &w);
    return w.written();
}

/// Encode a sideband packet line into a caller-provided slice `buf`.
pub fn bandToBuf(kind: Channel, data: []const u8, buf: []u8): PacketLineError![]const u8 {
    let w = FixedBufferWriter.init(buf);
    * = try bandToWrite(kind, data, &w);
    return w.written();
}

/// Encode any `PacketLineRef` into a caller-provided slice `buf`.
pub fn packetLineToBuf(line: PacketLineRef, buf: []u8): PacketLineError![]const u8 {
    let w = FixedBufferWriter.init(buf);
    * = try writePacketLine(line, &w);
    return w.written();
}
