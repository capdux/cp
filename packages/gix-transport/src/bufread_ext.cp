// Extended packet-line buffered reader, RequestWriter, and SetServiceResponse.
// Ported from `crates.io/gix-transport@0.63.0`
// (`src/client/blocking_io/bufread_ext.rs`, `src/client/blocking_io/request.rs`,
//  `src/client/async_io/bufread_ext.rs`, `src/client/async_io/request.rs`).

const std = @import("std");
import {
    PacketLineError,
    PacketLineRef,
    TextRef,
    ProgressAction,
    ProgressCallback,
    StreamingPeekableIter,
    WithSidebands,
    Writer,
    ByteBufferWriter,
    writePacketLine,
    writeText,
} from "gix-packetline";
import {
    Protocol,
    WriteMode,
    MessageKind,
    IoErrorKind,
    TransportError,
} from "./types.cp";
import { Capabilities } from "./capabilities.cp";

/// Delimiter sets used when resetting packet-line readers according to protocol version.
pub const V1_STOP_DELIMITERS: [1]PacketLineRef = [PacketLineRef.flush()];
pub const V2_STOP_DELIMITERS: [2]PacketLineRef = [
    PacketLineRef.delimiter(),
    PacketLineRef.flush(),
];

/// A progress/error callback handle matching `HandleProgress<'a>` in `gix-transport`.
pub struct HandleProgress {
    pub ctx: (*anyopaque)? = null;
    pub callback: ProgressCallback? = null;

    /// Construct an active `HandleProgress` callback.
    pub static fn init(ctx: (*anyopaque)?, callback: ProgressCallback): HandleProgress {
        return HandleProgress { ctx: ctx, callback: callback };
    }

    /// Construct an unset/no-op `HandleProgress`.
    pub static fn none(): HandleProgress {
        return HandleProgress { ctx: null, callback: null };
    }

    /// Return `true` if a callback is installed.
    pub fn isSet(): bool {
        return _.callback != null;
    }

    /// Invoke the callback if set; otherwise return `ProgressAction.Continue`.
    pub fn invoke(is_error: bool, text: []const u8): ProgressAction {
        if (cb := _.callback) {
            return cb(_.ctx, is_error, text);
        }
        return ProgressAction.Continue;
    }
}

/// Result of peeking the next raw data packet line.
pub struct PeekDataLineResult {
    pub has_line: bool = false;
    pub ok: bool = true;
    pub data: []const u8 = "";
    pub err: TransportError = TransportError {};

    /// Construct an EOF / delimiter-stopped result (`None`).
    pub static fn none(): PeekDataLineResult {
        return PeekDataLineResult { has_line: false, ok: true };
    }

    /// Construct a successful peek result (`Some(Ok(data))`).
    pub static fn some(data: []const u8): PeekDataLineResult {
        return PeekDataLineResult { has_line: true, ok: true, data: data };
    }

    /// Construct an error peek result (`Some(Err(err))`).
    pub static fn fail(err: TransportError): PeekDataLineResult {
        return PeekDataLineResult { has_line: true, ok: false, err: err };
    }
}

/// Result of reading a single packet line from `ReadlineBufRead`.
pub struct ReadlineOutcome {
    pub has_line: bool = false;
    pub ok: bool = true;
    pub line: PacketLineRef = PacketLineRef.flush(),
    pub err: TransportError = TransportError {};

    /// Construct an EOF / stopped outcome (`None`).
    pub static fn none(): ReadlineOutcome {
        return ReadlineOutcome { has_line: false, ok: true };
    }

    /// Construct a successful packet-line outcome (`Some(Ok(line))`).
    pub static fn some(line: PacketLineRef): ReadlineOutcome {
        return ReadlineOutcome { has_line: true, ok: true, line: line };
    }

    /// Construct an error outcome (`Some(Err(err))`).
    pub static fn fail(err: TransportError): ReadlineOutcome {
        return ReadlineOutcome { has_line: true, ok: false, err: err };
    }
}

/// Extended buffered packet-line reader over a `StreamingPeekableIter(R)` with sideband support.
/// Implements the contract of both `ReadlineBufRead` and `ExtendedBufRead` from upstream `gix-transport`.
pub fn ExtendedPacketReader(comptime R: type): type {
    return struct {
        const Self = @This();
        const Sidebands = WithSidebands(R);

        inner: Sidebands,

        /// Construct an `ExtendedPacketReader` without a progress handler.
        pub static fn init(parent_iter: *StreamingPeekableIter(R)): Self {
            return Self {
                inner: Sidebands.init(parent_iter),
            };
        }

        /// Construct an `ExtendedPacketReader` with an initial progress handler.
        pub static fn withProgress(
            parent_iter: *StreamingPeekableIter(R),
            handler: HandleProgress,
        ): Self {
            let reader = Self.init(parent_iter);
            reader.setProgressHandler(handler);
            return reader;
        }

        /// Release/reset the underlying reader.
        pub fn deinit(*_) {
            _.inner.deinit();
        }

        /// Set or clear the progress handler to receive sideband channels 2 and 3.
        pub fn setProgressHandler(*_, handler: HandleProgress?) {
            if (h := handler) {
                _.inner.setProgressHandler(h.ctx, h.callback);
            } else {
                _.inner.setProgressHandler(null, null);
            }
        }

        /// Peek the next raw data packet line without consuming it.
        pub fn peekDataLine(*_): PeekDataLineResult {
            const res = _.inner.peekDataLine() catch |e| {
                return PeekDataLineResult.fail(TransportError.lineDecode(@errorName(e)));
            };
            if (line := res) {
                return PeekDataLineResult.some(line);
            }
            return PeekDataLineResult.none();
        }

        /// Read a single raw packet line into the internal buffer and return it.
        pub fn readline(*_): ReadlineOutcome {
            const res = _.inner.readDataLine() catch |e| {
                return ReadlineOutcome.fail(TransportError.lineDecode(@errorName(e)));
            };
            if (line := res) {
                return ReadlineOutcome.some(line);
            }
            return ReadlineOutcome.none();
        }

        /// Read a single packet line as UTF-8 text and append it to `out`, returning the number of bytes appended.
        pub fn readlineStr(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): PacketLineError!usize {
            const maybe_line = try _.inner.readDataLine();
            const line = maybe_line ?? return 0;
            const slice = line.asSlice() ?? return 0;
            out.appendSlice(alloc, slice) catch return PacketLineError.OutOfMemory;
            return slice.len;
        }

        /// Read demultiplexed bytes into `dest` (handling sidebands when a progress handler is set).
        pub fn read(*_, dest: []u8): PacketLineError!usize {
            return _.inner.read(dest);
        }

        /// Refill and return the internal buffered slice.
        pub fn fillBuf(*_): PacketLineError![]const u8 {
            return _.inner.fillBuf();
        }

        /// Consume `amt` bytes from the internal buffer.
        pub fn consume(*_, amt: usize) {
            _.inner.consume(amt);
        }

        /// Read all remaining demultiplexed bytes until EOF or delimiter into `out`.
        pub fn readToEnd(*_, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): PacketLineError!usize {
            let total: usize = 0;
            let tmp: [4096]u8 = undefined;
            while (true) {
                const n = try _.inner.read(&tmp);
                if (n == 0) break;
                out.appendSlice(alloc, tmp[0..n]) catch return PacketLineError.OutOfMemory;
                total += n;
            }
            return total;
        }

        /// Reset the reader to allow reading past a previous stop, configuring stop delimiters
        /// according to the protocol version (V0/V1 stop at Flush; V2 stops at Delimiter or Flush).
        pub fn reset(*_, version: Protocol) {
            switch (version) {
                .V0, .V1 => _.inner.resetWith(&V1_STOP_DELIMITERS),
                .V2 => _.inner.resetWith(&V2_STOP_DELIMITERS),
            }
        }

        /// Return the kind of delimiter message at which the reader stopped, if any.
        pub fn stoppedAt(): MessageKind? {
            if (delim := _.inner.stoppedAt()) {
                return MessageKind.fromPacketLineRef(delim);
            }
            return null;
        }
    };
}

/// Response returned from `Transport.handshake()`.
pub fn SetServiceResponse(comptime R: type): type {
    return struct {
        const Self = @This();

        /// The protocol version actually negotiated with the server.
        pub actual_protocol: Protocol = Protocol.V2;
        /// Capabilities advertised by the server.
        pub capabilities: Capabilities = Capabilities {};
        /// In Protocol V0/V1, the stream of remote refs and their peeled counterparts.
        pub refs: ExtendedPacketReader(R)? = null;

        /// Free owned capability data and reset any ref reader.
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.capabilities.deinit(alloc);
            if (r := &_.refs) {
                if (reader := r.*) {
                    let mutable_reader = reader;
                    mutable_reader.deinit();
                }
                _.refs = null;
            }
        }
    };
}

/// A packet-line writer that, once finished writing a request, transitions into an
/// `ExtendedPacketReader(R)` to read the server's response while emitting its closing `on_into_read` message.
pub fn RequestWriter(comptime W: type, comptime R: type): type {
    return struct {
        const Self = @This();

        on_into_read: MessageKind,
        writer: Writer(W),
        reader: ExtendedPacketReader(R),
        trace: bool,

        /// Create a new `RequestWriter` wrapping `inner_writer` and `response_reader`.
        pub static fn newFromBufread(
            inner_writer: W,
            response_reader: ExtendedPacketReader(R),
            write_mode: WriteMode,
            on_into_read: MessageKind,
            trace: bool,
        ): Self {
            let pkt_writer = Writer(W).init(inner_writer);
            switch (write_mode) {
                .Binary => pkt_writer.enableBinaryMode(),
                .OneLfTerminatedLinePerWriteCall => pkt_writer.enableTextMode(),
            }
            return Self {
                on_into_read: on_into_read,
                writer: pkt_writer,
                reader: response_reader,
                trace: trace,
            };
        }

        /// Write bytes according to the configured `WriteMode`.
        pub fn write(*_, buf: []const u8): PacketLineError!usize {
            return _.writer.write(buf);
        }

        /// Write all bytes in `buf` as packet line(s).
        pub fn writeAll(*_, buf: []const u8): PacketLineError!void {
            return _.writer.writeAll(buf);
        }

        /// Flush the underlying writer.
        pub fn flush(*_): PacketLineError!void {
            return _.writer.flush();
        }

        /// Write an explicit `MessageKind` packet line (`Flush`, `Delimiter`, `ResponseEnd`, or `Text`).
        pub fn writeMessage(*_, message: MessageKind): PacketLineError!void {
            const inner = _.writer.innerMut();
            switch (message) {
                .Flush => {
                    * = try writePacketLine(W, PacketLineRef.flush(), inner);
                },
                .Delimiter => {
                    * = try writePacketLine(W, PacketLineRef.delimiter(), inner);
                },
                .ResponseEnd => {
                    * = try writePacketLine(W, PacketLineRef.responseEnd(), inner);
                },
                .Text => |t| {
                    * = try writeText(W, TextRef.init(t), inner);
                },
            }
        }

        /// Finish writing the request by sending `on_into_read` and flushing, then return the response reader.
        pub fn intoRead(*_): PacketLineError!ExtendedPacketReader(R) {
            try _.writeMessage(_.on_into_read);
            try _.writer.flush();
            return _.reader;
        }

        /// Return the underlying writer and reader without emitting `on_into_read`.
        pub fn intoParts(*_): struct { writer: W, reader: ExtendedPacketReader(R) } {
            return .{
                .writer = _.writer.intoInner(),
                .reader = _.reader,
            };
        }
    };
}

/// Result of a write operation returning either success or a `TransportError`.
pub struct TransportUnitResult {
    pub ok: bool = true;
    pub err: TransportError = TransportError {};

    /// Construct a successful unit result.
    pub static fn success(): TransportUnitResult {
        return TransportUnitResult { ok: true, err: TransportError.ok() };
    }

    /// Construct a failed unit result.
    pub static fn fail(err: TransportError): TransportUnitResult {
        return TransportUnitResult { ok: false, err: err };
    }
}
