// Streaming and all-at-once Git pkt-line decoders (ported from crates.io/gix-packetline@0.24.2 src/decode.rs)
const std = @import("std");
import { bytesEq } from "cap:bin";
import {
    U16_HEX_BYTES,
    MAX_DATA_LEN,
    MAX_LINE_LEN,
    FLUSH_LINE,
    DELIMITER_LINE,
    RESPONSE_END_LINE,
    PacketLineError,
    PacketLineRef,
} from "./types.cp";

/// Result of incremental `streaming()` decoding of a Git pkt-line.
pub union(enum) Stream {
    /// A single packet line was decoded completely.
    Complete: struct {
        line: PacketLineRef,
        bytes_consumed: usize,
    };
    /// More bytes are required before a complete packet line can be decoded.
    Incomplete: struct {
        bytes_needed: usize,
    };

    /// Return `true` if parsing completed.
    pub fn isComplete(): bool {
        return switch (_) {
            .Complete => true,
            .Incomplete => false,
        };
    }

    /// Return `true` if more bytes are needed.
    pub fn isIncomplete(): bool {
        return switch (_) {
            .Complete => false,
            .Incomplete => true,
        };
    }
}

/// Result of decoding a 4-byte ASCII hexadecimal pkt-line length prefix.
pub union(enum) PacketLineOrWantedSize {
    /// A special control packet (`Flush`, `Delimiter`, or `ResponseEnd`).
    Line: PacketLineRef;
    /// Number of payload bytes following the 4-byte prefix (`total_len - 4`).
    Wanted: u16;
}

/// Parse a single ASCII hex nibble (`0-9`, `a-f`, `A-F`) or return `InvalidHexPrefix`.
fn hexNibble(b: u8): PacketLineError!u16 {
    if (b >= '0' && b <= '9') return @as(u16, b - '0');
    if (b >= 'a' && b <= 'f') return @as(u16, b - 'a' + 10);
    if (b >= 'A' && b <= 'F') return @as(u16, b - 'A' + 10);
    return PacketLineError.InvalidHexPrefix;
}

/// Decode a 4-byte hexadecimal pkt-line length prefix into either a special `PacketLineRef`
/// or the number of additional payload bytes to read.
pub fn hexPrefix(four_bytes: []const u8): PacketLineError!PacketLineOrWantedSize {
    if (four_bytes.len < U16_HEX_BYTES) {
        return PacketLineError.NotEnoughData;
    }
    const prefix = four_bytes[0..U16_HEX_BYTES];

    if (bytesEq(prefix, FLUSH_LINE)) {
        return PacketLineOrWantedSize { Line: PacketLineRef { Flush: {} } };
    }
    if (bytesEq(prefix, DELIMITER_LINE)) {
        return PacketLineOrWantedSize { Line: PacketLineRef { Delimiter: {} } };
    }
    if (bytesEq(prefix, RESPONSE_END_LINE)) {
        return PacketLineOrWantedSize { Line: PacketLineRef { ResponseEnd: {} } };
    }

    const n0 = try hexNibble(prefix[0]);
    const n1 = try hexNibble(prefix[1]);
    const n2 = try hexNibble(prefix[2]);
    const n3 = try hexNibble(prefix[3]);
    const wanted_bytes: u16 = (n0 << 12) | (n1 << 8) | (n2 << 4) | n3;

    if (wanted_bytes == 3) {
        return PacketLineError.InvalidLengthThree;
    }
    if (wanted_bytes == 4) {
        return PacketLineError.InvalidEmptyLine;
    }

    return PacketLineOrWantedSize {
        Wanted: wanted_bytes - @as(u16, @intCast(U16_HEX_BYTES)),
    };
}

/// Validate that `data` does not exceed `MAX_LINE_LEN` and wrap it as `PacketLineRef.Data`.
pub fn toDataLine(data: []const u8): PacketLineError!PacketLineRef {
    if (data.len > MAX_LINE_LEN) {
        return PacketLineError.DataLengthLimitExceeded;
    }
    return PacketLineRef { Data: data };
}

/// Incrementally decode a single pkt-line from `data`, reporting either `Stream.Complete`
/// (with the borrowed `PacketLineRef` and `bytes_consumed`) or `Stream.Incomplete`
/// (with the exact `bytes_needed` to make further progress).
pub fn streaming(data: []const u8): PacketLineError!Stream {
    const data_len = data.len;
    if (data_len < U16_HEX_BYTES) {
        return Stream {
            Incomplete: .{ .bytes_needed = U16_HEX_BYTES - data_len },
        };
    }

    const parsed = try hexPrefix(data[0..U16_HEX_BYTES]);
    const payload_len: usize = switch (parsed) {
        .Line => |line| {
            return Stream {
                Complete: .{ .line = line, .bytes_consumed = U16_HEX_BYTES },
            };
        },
        .Wanted => |s| @as(usize, s),
    };

    const wanted_bytes = payload_len + U16_HEX_BYTES;
    if (wanted_bytes > MAX_LINE_LEN) {
        return PacketLineError.DataLengthLimitExceeded;
    }
    if (data_len < wanted_bytes) {
        return Stream {
            Incomplete: .{ .bytes_needed = wanted_bytes - data_len },
        };
    }

    const line = try toDataLine(data[U16_HEX_BYTES..wanted_bytes]);
    return Stream {
        Complete: .{ .line = line, .bytes_consumed = wanted_bytes },
    };
}

/// Decode one complete pkt-line from the start of `data`, failing with `NotEnoughData`
/// if `data` is truncated.
pub fn allAtOnce(data: []const u8): PacketLineError!PacketLineRef {
    const res = try streaming(data);
    return switch (res) {
        .Complete => |c| c.line,
        .Incomplete => PacketLineError.NotEnoughData,
    };
}

/// Count how many complete pkt-lines are contained in `data` (fails if trailing bytes are incomplete or invalid).
pub fn countLines(data: []const u8): PacketLineError!usize {
    let offset: usize = 0;
    let count: usize = 0;
    while (offset < data.len) {
        const res = try streaming(data[offset..]);
        switch (res) {
            .Complete => |c| {
                offset += c.bytes_consumed;
                count += 1;
            },
            .Incomplete => return PacketLineError.NotEnoughData,
        }
    }
    return count;
}

/// Decode all concatenated pkt-lines in `data` into a freshly allocated slice of borrowed `PacketLineRef`s.
pub fn decodeAll(alloc: std.mem.Allocator, data: []const u8): PacketLineError![]PacketLineRef {
    const total = try countLines(data);
    let out = unsafe { alloc.alloc(PacketLineRef, total) } catch return PacketLineError.OutOfMemory;
    errdefer { unsafe { alloc.free(out); } }

    let offset: usize = 0;
    let idx: usize = 0;
    while (offset < data.len) {
        const res = try streaming(data[offset..]);
        switch (res) {
            .Complete => |c| {
                out[idx] = c.line;
                idx += 1;
                offset += c.bytes_consumed;
            },
            .Incomplete => return PacketLineError.NotEnoughData,
        }
    }
    return out;
}

/// Zero-copy cursor over an in-memory byte slice decoding Git pkt-lines on demand.
pub struct SliceDecoder {
    input: []const u8;
    pos: usize;

    /// Create a new `SliceDecoder` over `data`.
    pub static fn init(data: []const u8): SliceDecoder {
        return SliceDecoder { input: data, pos: 0 };
    }

    /// Return the unconsumed suffix of the input buffer.
    pub fn remaining(): []const u8 {
        return _.input[_.pos..];
    }

    /// Return the number of bytes consumed so far.
    pub fn consumed(): usize {
        return _.pos;
    }

    /// Return `true` if all input bytes have been consumed.
    pub fn isEmpty(): bool {
        return _.pos >= _.input.len;
    }

    /// Reset the cursor back to byte 0.
    pub fn reset(*_) {
        _.pos = 0;
    }

    /// Peek the next pkt-line without advancing the cursor (`null` at EOF).
    pub fn peek(): PacketLineError!PacketLineRef? {
        if (_.pos >= _.input.len) return null;
        const res = try streaming(_.input[_.pos..]);
        return switch (res) {
            .Complete => |c| c.line,
            .Incomplete => PacketLineError.NotEnoughData,
        };
    }

    /// Decode and advance past the next pkt-line (`null` at EOF).
    pub fn next(*_): PacketLineError!PacketLineRef? {
        if (_.pos >= _.input.len) return null;
        const res = try streaming(_.input[_.pos..]);
        return switch (res) {
            .Complete => |c| {
                _.pos += c.bytes_consumed;
                return c.line;
            },
            .Incomplete => PacketLineError.NotEnoughData,
        };
    }
}
