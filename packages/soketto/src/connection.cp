// WebSocket connection Sender & Receiver framing state machines (Client & Server modes).
// Mirrors soketto/src/connection.rs.
const std = @import("std");
import {
    OpCode,
    Header,
    BaseCodec,
    BaseError,
    DEFAULT_MAX_DATA_SIZE,
    applyMaskU32,
} from "./base.cp";
import {
    Data,
    DataKind,
    Incoming,
    ByteSlice125,
    CloseReason,
    CLOSE_NORMAL,
    CLOSE_PROTOCOL_ERROR,
    DataError,
} from "./data.cp";

pub const MAX_MESSAGE_SIZE: usize = DEFAULT_MAX_DATA_SIZE;
pub const MAX_FRAME_SIZE: usize = DEFAULT_MAX_DATA_SIZE;

/// Endpoint role: `Client` MUST mask outgoing frames and expect unmasked incoming frames;
/// `Server` MUST send unmasked frames and require masked incoming frames (RFC 6455 Section 5.1).
pub enum Mode {
    Client,
    Server,

    pub fn isClient(): bool { return _ == .Client; }
    pub fn isServer(): bool { return _ == .Server; }
}

pub error ConnectionError {
    Closed,
    UnexpectedOpCode,
    UnexpectedContinuation,
    ExpectedContinuation,
    MessageTooLarge,
    FrameTooLarge,
    InvalidUtf8,
    MissingClientMask,
    UnexpectedServerMask,
    InvalidCloseFrame,
    BaseCodecFailed,
    IncompleteFrame,
    OutOfMemory,
}

/// Configuration for `Sender` and `Receiver` pair created by `ConnectionBuilder`.
pub struct ConnectionConfig {
    pub mode: Mode,
    pub max_message_size: usize,
    pub max_frame_size: usize,
    pub max_buffer_size: usize,
    pub allow_rsv1: bool,
    pub auto_pong: bool,
    pub mask_seed: u32,

    pub static fn default(mode: Mode): ConnectionConfig {
        return ConnectionConfig {
            mode: mode,
            max_message_size: MAX_MESSAGE_SIZE,
            max_frame_size: MAX_FRAME_SIZE,
            max_buffer_size: 64 * 1024,
            allow_rsv1: false,
            auto_pong: true,
            mask_seed: 0x37fa213d,
        };
    }
}

/// Generates a deterministic-or-seeded 32-bit masking key using xorshift32.
fn nextMaskKey(state: *u32): u32 {
    let x = state.*;
    if (x == 0) x = 0x37fa213d;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state.* = x;
    return x;
}

/// WebSocket outgoing frame encoder (`Sender`).
/// Encodes Text, Binary, fragmented messages, Ping, Pong, and Close frames into an output buffer,
/// applying RFC 6455 masking automatically in `Mode.Client`.
pub struct Sender {
    pub mode: Mode,
    pub codec: BaseCodec,
    pub mask_state: u32,
    pub closed: bool,
    pub out_buf: std.ArrayListUnmanaged(u8),
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, cfg: ConnectionConfig): Sender {
        let codec = BaseCodec.init();
        codec.setMaxDataSize(cfg.max_frame_size);
        if (cfg.allow_rsv1) codec.addReservedBits(true, false, false);
        return Sender {
            mode: cfg.mode,
            codec: codec,
            mask_state: cfg.mask_seed,
            closed: false,
            out_buf: .empty,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        _.out_buf.deinit(_.alloc);
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    pub fn pendingBytes(): []const u8 {
        return _.out_buf.items;
    }

    pub fn clearPending(*_) {
        _.out_buf.clearRetainingCapacity();
    }

    pub fn takePending(*_): ![]u8 {
        return _.out_buf.toOwnedSlice(_.alloc);
    }

    fn makeHeader(*_, opcode: OpCode, fin: bool, payload_len: usize): Header {
        let hdr = Header.new(opcode);
        hdr.setFin(fin);
        hdr.setLen(payload_len);
        if (_.mode == .Client) {
            hdr.setMask(nextMaskKey(&_.mask_state));
        }
        return hdr;
    }

    /// Sends a single UTF-8 text message frame.
    pub fn sendText(*_, text: []const u8): !usize {
        if (_.closed) return ConnectionError.Closed;
        if (!std.unicode.utf8ValidateSlice(text)) return ConnectionError.InvalidUtf8;
        const hdr = _.makeHeader(.Text, true, text.len);
        return _.codec.encodeFrame(hdr, text, &_.out_buf, _.alloc);
    }

    /// Sends a single binary message frame.
    pub fn sendBinary(*_, payload: []const u8): !usize {
        if (_.closed) return ConnectionError.Closed;
        const hdr = _.makeHeader(.Binary, true, payload.len);
        return _.codec.encodeFrame(hdr, payload, &_.out_buf, _.alloc);
    }

    /// Sends a binary message split into multiple fragments of at most `chunk_size` bytes.
    pub fn sendBinaryFragmented(*_, payload: []const u8, chunk_size: usize): !usize {
        if (_.closed) return ConnectionError.Closed;
        const step: usize = if (chunk_size == 0) 1 else chunk_size;
        let written: usize = 0;
        let offset: usize = 0;
        let first = true;
        while (offset < payload.len || first) {
            const end = @min(offset + step, payload.len);
            const fin = end >= payload.len;
            const op: OpCode = if (first) .Binary else .Continue;
            const hdr = _.makeHeader(op, fin, end - offset);
            written += try _.codec.encodeFrame(hdr, payload[offset..end], &_.out_buf, _.alloc);
            offset = end;
            first = false;
            if (payload.len == 0) break;
        }
        return written;
    }

    /// Sends a Ping control frame (payload <= 125 bytes).
    pub fn sendPing(*_, data: ByteSlice125): !usize {
        if (_.closed) return ConnectionError.Closed;
        const hdr = _.makeHeader(.Ping, true, data.len());
        return _.codec.encodeFrame(hdr, data.asBytes(), &_.out_buf, _.alloc);
    }

    /// Sends a Pong control frame (payload <= 125 bytes).
    pub fn sendPong(*_, data: ByteSlice125): !usize {
        if (_.closed) return ConnectionError.Closed;
        const hdr = _.makeHeader(.Pong, true, data.len());
        return _.codec.encodeFrame(hdr, data.asBytes(), &_.out_buf, _.alloc);
    }

    /// Sends a Close control frame with an optional `CloseReason` and marks the sender closed.
    pub fn close(*_, reason: CloseReason?): !usize {
        if (_.closed) return 0;
        _.closed = true;
        if (r := reason) {
            let buf: [125]u8 = undefined;
            const n = r.encodePayload(&buf) catch return ConnectionError.InvalidCloseFrame;
            const hdr = _.makeHeader(.Close, true, n);
            return _.codec.encodeFrame(hdr, buf[0..n], &_.out_buf, _.alloc);
        }
        const hdr = _.makeHeader(.Close, true, 0);
        return _.codec.encodeFrame(hdr, "", &_.out_buf, _.alloc);
    }
}

/// Result of computing a Close frame response to a peer's Close frame payload.
pub struct CloseAnswer {
    pub header: Header,
    pub reason: CloseReason?,
    pub reply_payload: [2]u8,
    pub reply_len: usize,
}

/// Parses an incoming Close frame payload and constructs the appropriate RFC 6455 reply header.
pub fn closeAnswer(data: []const u8): ConnectionError!CloseAnswer {
    let hdr = Header.new(.Close);
    if (data.len == 0) {
        return CloseAnswer {
            header: hdr,
            reason: null,
            reply_payload: [ 0, 0 ],
            reply_len: 0,
        };
    }
    const reason_opt = CloseReason.parsePayload(data) catch {
        // Respond with 1002 Protocol Error on malformed close payload
        let err_buf: [2]u8 = undefined;
        std.mem.writeInt(u16, &err_buf, CLOSE_PROTOCOL_ERROR, .big);
        hdr.setLen(2);
        return CloseAnswer {
            header: hdr,
            reason: null,
            reply_payload: err_buf,
            reply_len: 2,
        };
    };
    if (r := reason_opt) {
        let ok_buf: [2]u8 = undefined;
        std.mem.writeInt(u16, &ok_buf, r.code, .big);
        hdr.setLen(2);
        return CloseAnswer {
            header: hdr,
            reason: r,
            reply_payload: ok_buf,
            reply_len: 2,
        };
    }
    return CloseAnswer {
        header: hdr,
        reason: null,
        reply_payload: [ 0, 0 ],
        reply_len: 0,
    };
}

/// WebSocket incoming frame stream decoder and message reassembler (`Receiver`).
pub struct Receiver {
    pub mode: Mode,
    pub codec: BaseCodec,
    pub max_message_size: usize,
    pub closed: bool,
    pub in_progress_kind: DataKind?,
    pub frag_buf: std.ArrayListUnmanaged(u8),
    pub last_message: std.ArrayListUnmanaged(u8),
    pub last_pong: std.ArrayListUnmanaged(u8),
    pub pending_pongs: std.ArrayListUnmanaged(u8),
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, cfg: ConnectionConfig): Receiver {
        let codec = BaseCodec.init();
        codec.setMaxDataSize(cfg.max_frame_size);
        if (cfg.allow_rsv1) codec.addReservedBits(true, false, false);
        return Receiver {
            mode: cfg.mode,
            codec: codec,
            max_message_size: cfg.max_message_size,
            closed: false,
            in_progress_kind: null,
            frag_buf: .empty,
            last_message: .empty,
            last_pong: .empty,
            pending_pongs: .empty,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        _.frag_buf.deinit(_.alloc);
        _.last_message.deinit(_.alloc);
        _.last_pong.deinit(_.alloc);
        _.pending_pongs.deinit(_.alloc);
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    /// Consumes frames from `wire` starting at `offset.*` until a complete `Incoming` event
    /// (complete Data message, Pong, or Close) is decoded.
    /// Automatically handles Ping frames by recording their payload in `pending_pongs`.
    pub fn receiveFromSlice(*_, wire: []u8, offset: *usize): !Incoming? {
        if (_.closed) return ConnectionError.Closed;

        while (offset.* < wire.len) {
            const rem = wire[offset.*..];
            const frame = _.codec.decodeFrameInPlace(rem) catch |e| {
                if (e == BaseError.UnexpectedEof) return null;
                return ConnectionError.BaseCodecFailed;
            };

            // Enforce RFC 6455 Section 5.1 masking rules
            if (_.mode == .Server && !frame.header.masked) {
                return ConnectionError.MissingClientMask;
            }
            if (_.mode == .Client && frame.header.masked) {
                return ConnectionError.UnexpectedServerMask;
            }

            const payload = rem[frame.payload_start .. frame.payload_start + frame.payload_len];
            offset.* += frame.total_bytes;

            switch (frame.header.opcode) {
                .Ping => {
                    _.pending_pongs.clearRetainingCapacity();
                    try _.pending_pongs.appendSlice(_.alloc, payload);
                    continue;
                },
                .Pong => {
                    _.last_pong.clearRetainingCapacity();
                    try _.last_pong.appendSlice(_.alloc, payload);
                    return Incoming.fromPong(_.last_pong.items);
                },
                .Close => {
                    _.closed = true;
                    const ans = try closeAnswer(payload);
                    return Incoming.fromClose(ans.reason);
                },
                .Text, .Binary => {
                    if (_.in_progress_kind != null) {
                        return ConnectionError.ExpectedContinuation;
                    }
                    const kind: DataKind = if (frame.header.opcode == .Text) .Text else .Binary;
                    if (frame.header.fin) {
                        if (payload.len > _.max_message_size) return ConnectionError.MessageTooLarge;
                        if (kind == .Text && !std.unicode.utf8ValidateSlice(payload)) {
                            return ConnectionError.InvalidUtf8;
                        }
                        _.last_message.clearRetainingCapacity();
                        try _.last_message.appendSlice(_.alloc, payload);
                        const d = if (kind == .Text) Data.text(_.last_message.items) else Data.binary(_.last_message.items);
                        return Incoming.fromData(d);
                    } else {
                        if (payload.len > _.max_message_size) return ConnectionError.MessageTooLarge;
                        _.in_progress_kind = kind;
                        _.frag_buf.clearRetainingCapacity();
                        try _.frag_buf.appendSlice(_.alloc, payload);
                    }
                },
                .Continue => {
                    const kind = _.in_progress_kind orelse return ConnectionError.UnexpectedContinuation;
                    if (_.frag_buf.items.len + payload.len > _.max_message_size) {
                        return ConnectionError.MessageTooLarge;
                    }
                    try _.frag_buf.appendSlice(_.alloc, payload);
                    if (frame.header.fin) {
                        _.in_progress_kind = null;
                        if (kind == .Text && !std.unicode.utf8ValidateSlice(_.frag_buf.items)) {
                            return ConnectionError.InvalidUtf8;
                        }
                        _.last_message.clearRetainingCapacity();
                        try _.last_message.appendSlice(_.alloc, _.frag_buf.items);
                        _.frag_buf.clearRetainingCapacity();
                        const d = if (kind == .Text) Data.text(_.last_message.items) else Data.binary(_.last_message.items);
                        return Incoming.fromData(d);
                    }
                },
                else => return ConnectionError.UnexpectedOpCode,
            }
        }
        return null;
    }
}

/// Pair of `Sender` and `Receiver` produced by `ConnectionBuilder.finish`.
pub struct ConnectionPair {
    pub sender: Sender,
    pub receiver: Receiver,
}

/// Builder for configuring a WebSocket `Sender` + `Receiver` connection pair.
pub struct ConnectionBuilder {
    pub config: ConnectionConfig,

    pub static fn init(mode: Mode): ConnectionBuilder {
        return ConnectionBuilder { config: ConnectionConfig.default(mode) };
    }

    pub fn setMaxMessageSize(*_, max: usize) {
        _.config.max_message_size = max;
    }

    pub fn setMaxFrameSize(*_, max: usize) {
        _.config.max_frame_size = max;
    }

    pub fn setMaxBufferSize(*_, max: usize) {
        _.config.max_buffer_size = max;
    }

    pub fn allowRsv1(*_, allow: bool) {
        _.config.allow_rsv1 = allow;
    }

    pub fn finish(alloc: std.mem.Allocator): ConnectionPair {
        return ConnectionPair {
            sender: Sender.init(alloc, _.config),
            receiver: Receiver.init(alloc, _.config),
        };
    }
}
