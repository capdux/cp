// Packet-line Writer (ported from crates.io/gix-packetline@0.24.2 src/blocking_io/write.rs)
const std = @import("std");
import {
    U16_HEX_BYTES,
    MAX_DATA_LEN,
    PacketLineError,
    Channel,
    BandRef,
    PacketLineRef,
} from "./types.cp";
import {
    ByteBufferWriter,
    dataToWrite,
    textToWrite,
    flushToWrite,
    delimToWrite,
    responseEndToWrite,
    errorToWrite,
    bandToWrite,
    writeBand,
    writePacketLine,
} from "./encode.cp";

/// A writer that frames all incoming bytes as Git pkt-lines (either binary or text mode),
/// automatically splitting payloads larger than `MAX_DATA_LEN` across multiple packet lines.
pub fn Writer(comptime Inner: type): type {
    return struct {
        const Self = @This();

        inner: Inner,
        binary: bool,

        /// Create a new `Writer` wrapping `inner_writer` in binary mode by default.
        pub static fn init(inner_writer: Inner): Self {
            return Self {
                inner: inner_writer,
                binary: true,
            };
        }

        /// Switch to binary mode: each `write()` emits bytes verbatim as pkt-line data.
        pub fn enableBinaryMode(*_) {
            _.binary = true;
        }

        /// Switch to text mode: each `write()` appends a trailing `'\n'` to each pkt-line.
        pub fn enableTextMode(*_) {
            _.binary = false;
        }

        /// Return `true` if currently in binary mode, `false` if in text mode.
        pub fn isBinary(): bool {
            return _.binary;
        }

        /// Borrow a mutable pointer to the inner writer.
        pub fn innerMut(*_): *Inner {
            return &_.inner;
        }

        /// Borrow a const pointer to the inner writer.
        pub fn innerRef(): *const Inner {
            return &_.inner;
        }

        /// Consume this wrapper and return the inner writer.
        pub fn intoInner(): Inner {
            return _.inner;
        }

        /// Write `buf` as one or more pkt-lines (splitting at `MAX_DATA_LEN`, or `MAX_DATA_LEN - 1` in text mode).
        /// Returns the number of payload bytes consumed from `buf` (excluding pkt-line headers & added newlines).
        pub fn write(*_, buf: []const u8): PacketLineError!usize {
            if (buf.len == 0) {
                return PacketLineError.EmptyPacketLine;
            }
            const max_chunk: usize = if (_.binary) MAX_DATA_LEN else (MAX_DATA_LEN - 1);
            let remaining = buf;
            let total_payload: usize = 0;

            while (remaining.len > 0) {
                const take = if (remaining.len < max_chunk) remaining.len else max_chunk;
                const chunk = remaining[0..take];
                const wire_written = if (_.binary)
                    try dataToWrite(chunk, if (comptime @typeInfo(Inner) == .pointer) _.inner else &_.inner)
                else
                    try textToWrite(chunk, if (comptime @typeInfo(Inner) == .pointer) _.inner else &_.inner);
                const overhead: usize = U16_HEX_BYTES + (if (_.binary) @as(usize, 0) else @as(usize, 1));
                total_payload += wire_written - overhead;
                remaining = remaining[take..];
            }
            return total_payload;
        }

        /// Write the entire `buf` as pkt-lines.
        pub fn writeAll(*_, buf: []const u8): PacketLineError!void {
            * = try _.write(buf);
        }

        /// Write a `flush` (`0000`) packet directly to the inner writer.
        pub fn writeFlush(*_): PacketLineError!usize {
            return flushToWrite(if (comptime @typeInfo(Inner) == .pointer) _.inner else &_.inner);
        }

        /// Write a `delimiter` (`0001`) packet directly to the inner writer.
        pub fn writeDelim(*_): PacketLineError!usize {
            return delimToWrite(if (comptime @typeInfo(Inner) == .pointer) _.inner else &_.inner);
        }

        /// Write a `response-end` (`0002`) packet directly to the inner writer.
        pub fn writeResponseEnd(*_): PacketLineError!usize {
            return responseEndToWrite(if (comptime @typeInfo(Inner) == .pointer) _.inner else &_.inner);
        }

        /// Write an `"ERR <msg>"` packet directly to the inner writer.
        pub fn writeErrorLine(*_, msg: []const u8): PacketLineError!usize {
            return errorToWrite(msg, if (comptime @typeInfo(Inner) == .pointer) _.inner else &_.inner);
        }

        /// Write a sideband packet (`kind` + `data`) directly to the inner writer.
        pub fn writeBandData(*_, kind: Channel, data: []const u8): PacketLineError!usize {
            return bandToWrite(kind, data, if (comptime @typeInfo(Inner) == .pointer) _.inner else &_.inner);
        }

        /// Serialize a `BandRef` directly to the inner writer.
        pub fn writeBandRef(*_, band: BandRef): PacketLineError!usize {
            return writeBand(band, if (comptime @typeInfo(Inner) == .pointer) _.inner else &_.inner);
        }

        /// Serialize a `PacketLineRef` directly to the inner writer.
        pub fn writeLine(*_, line: PacketLineRef): PacketLineError!usize {
            return writePacketLine(line, if (comptime @typeInfo(Inner) == .pointer) _.inner else &_.inner);
        }

        /// Flush the inner writer.
        pub fn flush(*_): PacketLineError!void {
            if (comptime @typeInfo(Inner) == .pointer) {
                try _.inner.*.flush();
            } else {
                try _.inner.flush();
            }
        }
    };
}

/// Concrete convenience packet-line writer backed by a dynamically growing `ByteBufferWriter`.
pub struct ByteWriter {
    inner: Writer(ByteBufferWriter);

    /// Initialize an empty `ByteWriter` in binary mode.
    pub static fn init(alloc: std.mem.Allocator): ByteWriter {
        return ByteWriter {
            inner: Writer(ByteBufferWriter).init(ByteBufferWriter.init(alloc)),
        };
    }

    /// Release all owned memory.
    pub fn deinit(*_) {
        _.inner.innerMut().deinit();
    }

    /// Switch to binary mode.
    pub fn enableBinaryMode(*_) {
        _.inner.enableBinaryMode();
    }

    /// Switch to text mode (appending `'\n'` to each `write` / `writeAll`).
    pub fn enableTextMode(*_) {
        _.inner.enableTextMode();
    }

    /// Write `buf` as one or more pkt-lines.
    pub fn write(*_, buf: []const u8): PacketLineError!usize {
        return _.inner.write(buf);
    }

    /// Write all bytes of `buf` as pkt-lines.
    pub fn writeAll(*_, buf: []const u8): PacketLineError!void {
        try _.inner.writeAll(buf);
    }

    /// Write a `flush` (`0000`) packet.
    pub fn writeFlush(*_): PacketLineError!usize {
        return _.inner.writeFlush();
    }

    /// Write a `delimiter` (`0001`) packet.
    pub fn writeDelim(*_): PacketLineError!usize {
        return _.inner.writeDelim();
    }

    /// Write a `response-end` (`0002`) packet.
    pub fn writeResponseEnd(*_): PacketLineError!usize {
        return _.inner.writeResponseEnd();
    }

    /// Write an `"ERR <msg>"` packet.
    pub fn writeErrorLine(*_, msg: []const u8): PacketLineError!usize {
        return _.inner.writeErrorLine(msg);
    }

    /// Write a sideband packet.
    pub fn writeBandData(*_, kind: Channel, data: []const u8): PacketLineError!usize {
        return _.inner.writeBandData(kind, data);
    }

    /// Return all wire-encoded bytes written so far.
    pub fn bytes(): []const u8 {
        return _.inner.innerRef().items();
    }

    /// Detach and return the owned wire-encoded byte slice.
    pub fn toOwnedSlice(*_): PacketLineError![]u8 {
        return _.inner.innerMut().toOwnedSlice();
    }
}
