// Core Git pkt-line wire protocol types and constants (ported from crates.io/gix-packetline@0.24.2 src/lib.rs)
const std = @import("std");
import { bytesEq } from "cap:bin";

/// Number of ASCII hexadecimal bytes in a pkt-line length prefix.
pub const U16_HEX_BYTES: usize = 4;
/// Maximum payload bytes allowed in a single Git pkt-line (65520 - 4 = 65516).
pub const MAX_DATA_LEN: usize = 65516;
/// Maximum total wire length of a single Git pkt-line (including 4-byte hex prefix).
pub const MAX_LINE_LEN: usize = MAX_DATA_LEN + U16_HEX_BYTES;

/// Wire encoding of a flush packet (`0000`).
pub const FLUSH_LINE: []const u8 = "0000";
/// Wire encoding of a delimiter packet (`0001`).
pub const DELIMITER_LINE: []const u8 = "0001";
/// Wire encoding of a response-end packet (`0002`).
pub const RESPONSE_END_LINE: []const u8 = "0002";
/// Prefix marking an out-of-band `ERR ` packet line.
pub const ERR_PREFIX: []const u8 = "ERR ";

/// Error set for Git pkt-line encoding, decoding, streaming, and sideband processing.
pub error PacketLineError {
    /// The 4-byte length prefix was not valid hexadecimal ASCII.
    InvalidHexPrefix,
    /// Received invalid pkt-line length `0003`.
    InvalidLengthThree,
    /// Received invalid empty pkt-line `0004`.
    InvalidEmptyLine,
    /// Payload or declared wire length exceeds `MAX_DATA_LEN` / `MAX_LINE_LEN`.
    DataLengthLimitExceeded,
    /// Input ended before the full pkt-line was available.
    NotEnoughData,
    /// Attempted to decode a sideband or data payload from a non-data packet line.
    NotADataLine,
    /// Sideband channel byte was not 1 (Data), 2 (Progress), or 3 (Error).
    InvalidSidebandChannel,
    /// Attempted to encode an empty data line (which would produce invalid `0004`).
    EmptyPacketLine,
    /// Encountered an `ERR ` packet line while `fail_on_err_lines` was enabled.
    ErrLineEncountered,
    /// Progress handler returned `ProgressAction.Break` to abort reading.
    InterruptedByUser,
    /// Encountered unexpected EOF or a non-data line in a data-only context.
    UnexpectedEof,
    /// Packet line bytes were not valid UTF-8 when reading into a text buffer.
    InvalidUtf8,
    /// Caller-supplied output buffer was too small.
    BufferTooSmall,
    /// Memory allocation failed.
    OutOfMemory,
    /// Underlying reader/writer I/O failure.
    IoError,
}

/// One of three sideband channels allowing multiplexed information over a single Git connection.
pub enum Channel {
    /// Channel 1: usable binary/pack data.
    Data,
    /// Channel 2: user-readable progress information.
    Progress,
    /// Channel 3: user-readable error information (usually terminates the connection).
    Error,

    /// Decode a sideband channel from its 1-byte wire identifier (`1`, `2`, or `3`).
    pub static fn fromByte(b: u8): PacketLineError!Channel {
        return switch (b) {
            1 => .Data,
            2 => .Progress,
            3 => .Error,
            else => PacketLineError.InvalidSidebandChannel,
        };
    }

    /// Return the 1-byte wire identifier for this channel (`1`, `2`, or `3`).
    pub fn toByte(): u8 {
        return switch (_) {
            .Data => 1,
            .Progress => 2,
            .Error => 3,
        };
    }

    /// Return a human-readable channel name.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Data => "data",
            .Progress => "progress",
            .Error => "error",
        };
    }
}

/// A borrowed packet line representing an error message (with `ERR ` stripped when checked).
pub struct ErrorRef {
    data: []const u8;

    /// Construct an `ErrorRef` wrapping `slice`.
    pub static fn init(slice: []const u8): ErrorRef {
        return ErrorRef { data: slice };
    }

    /// Return the raw error bytes.
    pub fn asSlice(): []const u8 {
        return _.data;
    }

    /// Return the error bytes with any trailing `\r` or `\n` removed.
    pub fn trimmed(): []const u8 {
        let end = _.data.len;
        while (end > 0 && (_.data[end - 1] == '\n' || _.data[end - 1] == '\r')) {
            end -= 1;
        }
        return _.data[0..end];
    }

    /// Byte-wise equality comparison.
    pub fn eql(other: ErrorRef): bool {
        return bytesEq(_.data, other.data);
    }

    /// Returns `true` if the error slice is empty.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }
}

/// A borrowed packet line representing text with a single trailing `\n` stripped if present.
pub struct TextRef {
    data: []const u8;

    /// Construct a `TextRef` from raw bytes, stripping a single trailing `\n` if present.
    pub static fn fromSlice(raw: []const u8): TextRef {
        if (raw.len > 0 && raw[raw.len - 1] == '\n') {
            return TextRef { data: raw[0 .. raw.len - 1] };
        }
        return TextRef { data: raw };
    }

    /// Return the text bytes (without the stripped trailing `\n`).
    pub fn asSlice(): []const u8 {
        return _.data;
    }

    /// Return the text bytes with leading and trailing ASCII whitespace trimmed.
    pub fn trimmed(): []const u8 {
        return std.mem.trim(u8, _.data, " \t\r\n");
    }

    /// Byte-wise equality comparison.
    pub fn eql(other: TextRef): bool {
        return bytesEq(_.data, other.data);
    }

    /// Returns `true` if the text slice is empty.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }
}

/// A decoded sideband frame carried inside a Git pkt-line.
pub union(enum) BandRef {
    /// Channel 1: payload data.
    Data: []const u8;
    /// Channel 2: progress message.
    Progress: []const u8;
    /// Channel 3: error message.
    Error: []const u8;

    /// Return the `Channel` corresponding to this band variant.
    pub fn channel(): Channel {
        return switch (_) {
            .Data => .Data,
            .Progress => .Progress,
            .Error => .Error,
        };
    }

    /// Return the payload bytes carried in this band (excluding the 1-byte channel prefix).
    pub fn asSlice(): []const u8 {
        return switch (_) {
            .Data => |d| d,
            .Progress => |d| d,
            .Error => |d| d,
        };
    }

    /// Interpret this band's payload as a `TextRef` (trailing `\n` stripped).
    pub fn asText(): TextRef {
        return TextRef.fromSlice(_.asSlice());
    }

    /// Structural equality check between two `BandRef` values.
    pub fn eql(other: BandRef): bool {
        return _.channel() == other.channel() && bytesEq(_.asSlice(), other.asSlice());
    }
}

/// A borrowed Git packet line referencing a slice of bytes without copying.
pub union(enum) PacketLineRef {
    /// A chunk of raw payload data (1..=65516 bytes).
    Data: []const u8;
    /// Flush packet (`0000`).
    Flush: void;
    /// Delimiter packet (`0001`).
    Delimiter: void;
    /// Response-end packet (`0002`).
    ResponseEnd: void;

    pub static fn flush(): PacketLineRef { return PacketLineRef { .Flush = {} }; }
    pub static fn delimiter(): PacketLineRef { return PacketLineRef { .Delimiter = {} }; }
    pub static fn responseEnd(): PacketLineRef { return PacketLineRef { .ResponseEnd = {} }; }

    /// Return the underlying byte slice if this is `PacketLineRef.Data`, otherwise `null`.
    pub fn asSlice(): ([]const u8)? {
        return switch (_) {
            .Data => |d| d,
            .Flush, .Delimiter, .ResponseEnd => null,
        };
    }

    /// Interpret this data line verbatim as an unchecked `ErrorRef`.
    pub fn asError(): ErrorRef? {
        if (d := _.asSlice()) {
            return ErrorRef.init(d);
        }
        return null;
    }

    /// Check whether this data line begins with `"ERR "` and, if so, return `ErrorRef` of the message after `"ERR "`.
    pub fn checkError(): ErrorRef? {
        if (d := _.asSlice()) {
            if (d.len >= ERR_PREFIX.len && bytesEq(d[0..ERR_PREFIX.len], ERR_PREFIX)) {
                return ErrorRef.init(d[ERR_PREFIX.len..]);
            }
        }
        return null;
    }

    /// Interpret this data line as a `TextRef` (stripping a single trailing `\n` if present).
    pub fn asText(): TextRef? {
        if (d := _.asSlice()) {
            return TextRef.fromSlice(d);
        }
        return null;
    }

    /// Interpret this data line's slice as a `BandRef` of the given explicit `kind` channel.
    pub fn asBand(kind: Channel): BandRef? {
        if (d := _.asSlice()) {
            return switch (kind) {
                .Data => BandRef { Data: d },
                .Progress => BandRef { Progress: d },
                .Error => BandRef { Error: d },
            };
        }
        return null;
    }

    /// Decode the leading sideband channel byte (`1`=Data, `2`=Progress, `3`=Error) from this data line.
    pub fn decodeBand(): PacketLineError!BandRef {
        const d = _.asSlice() orelse return PacketLineError.NotADataLine;
        if (d.len == 0) return PacketLineError.NotADataLine;
        const ch = try Channel.fromByte(d[0]);
        const payload = d[1..];
        return switch (ch) {
            .Data => BandRef { Data: payload },
            .Progress => BandRef { Progress: payload },
            .Error => BandRef { Error: payload },
        };
    }

    /// Return `true` if this is a special control packet (`Flush`, `Delimiter`, or `ResponseEnd`).
    pub fn isSpecial(): bool {
        return switch (_) {
            .Data => false,
            .Flush, .Delimiter, .ResponseEnd => true,
        };
    }

    /// Return `true` if this is `PacketLineRef.Flush`.
    pub fn isFlush(): bool {
        return switch (_) {
            .Flush => true,
            else => false,
        };
    }

    /// Return `true` if this is `PacketLineRef.Delimiter`.
    pub fn isDelimiter(): bool {
        return switch (_) {
            .Delimiter => true,
            else => false,
        };
    }

    /// Return `true` if this is `PacketLineRef.ResponseEnd`.
    pub fn isResponseEnd(): bool {
        return switch (_) {
            .ResponseEnd => true,
            else => false,
        };
    }

    /// Return `true` if this is `PacketLineRef.Data`.
    pub fn isData(): bool {
        return switch (_) {
            .Data => true,
            else => false,
        };
    }

    /// Return the total wire-encoded byte length of this packet line.
    pub fn encodedLen(): usize {
        return switch (_) {
            .Data => |d| d.len + U16_HEX_BYTES,
            .Flush, .Delimiter, .ResponseEnd => U16_HEX_BYTES,
        };
    }

    /// Value equality comparison between two `PacketLineRef` instances.
    pub fn eql(other: PacketLineRef): bool {
        return switch (_) {
            .Flush => other.isFlush(),
            .Delimiter => other.isDelimiter(),
            .ResponseEnd => other.isResponseEnd(),
            .Data => |d| {
                if (od := other.asSlice()) {
                    return bytesEq(d, od);
                }
                return false;
            },
        };
    }

    /// Return a static tag name for debugging/tracing (`"DATA"`, `"FLUSH"`, `"DELIM"`, `"RESPONSE_END"`).
    pub fn tagName(): []const u8 {
        return switch (_) {
            .Data => "DATA",
            .Flush => "FLUSH",
            .Delimiter => "DELIM",
            .ResponseEnd => "RESPONSE_END",
        };
    }
}

/// Heap-owned variant of `PacketLineRef` for storing decoded packet lines across buffer resets.
pub union(enum) PacketLineOwned {
    Data: []u8;
    Flush: void;
    Delimiter: void;
    ResponseEnd: void;

    /// Clone a borrowed `PacketLineRef` into a heap-owned `PacketLineOwned`.
    pub static fn fromRef(alloc: std.mem.Allocator, line: PacketLineRef): PacketLineError!PacketLineOwned {
        return switch (line) {
            .Data => |d| {
                const copy = unsafe { alloc.dupe(u8, d) } catch return PacketLineError.OutOfMemory;
                return PacketLineOwned { Data: copy };
            },
            .Flush => PacketLineOwned { Flush: {} },
            .Delimiter => PacketLineOwned { Delimiter: {} },
            .ResponseEnd => PacketLineOwned { ResponseEnd: {} },
        };
    }

    /// Borrow this owned packet line as a `PacketLineRef`.
    pub fn asRef(): PacketLineRef {
        return switch (_) {
            .Data => |d| PacketLineRef { Data: d },
            .Flush => PacketLineRef { Flush: {} },
            .Delimiter => PacketLineRef { Delimiter: {} },
            .ResponseEnd => PacketLineRef { ResponseEnd: {} },
        };
    }

    /// Release any heap memory owned by `Data`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .Data => |d| {
                unsafe { alloc.free(d); }
                _.* = PacketLineOwned { Flush: {} };
            },
            else => {},
        }
    }
}
