// Multiplexed stream state machine (`connection/stream.rs`).

const std = @import("std");
import { ConnectionError } from "./error.cp";
import { Chunks } from "./chunks.cp";
import { StreamId, Flags, Header, Frame, SYN, ACK, FIN, RST, emptyFrameBody } from "./frame.cp";
import { Config, FlowController, DEFAULT_CREDIT } from "./flow_control.cp";

/// Lifecycle state of a multiplexed Yamux stream.
pub enum StreamState {
    /// Both send and receive halves are open.
    Open,
    /// Local side sent FIN; remote may still send data.
    SendClosed,
    /// Remote side sent FIN; local may still send data.
    RecvClosed,
    /// Both halves are closed (or stream was reset).
    Closed,

    pub fn canRead(): bool {
        return switch (_) {
            StreamState.Open, StreamState.SendClosed => true,
            StreamState.RecvClosed, StreamState.Closed => false,
        };
    }

    pub fn canWrite(): bool {
        return switch (_) {
            StreamState.Open, StreamState.RecvClosed => true,
            StreamState.SendClosed, StreamState.Closed => false,
        };
    }
}

/// Pending handshake flag to attach to the next outbound frame for this stream.
pub enum HandshakeFlag {
    /// No handshake flag pending.
    None,
    /// Outbound stream must send SYN on its first frame.
    Syn,
    /// Inbound stream must send ACK on its first outbound frame.
    Ack,
}

/// Represents a single multiplexed Yamux stream inside a `Connection`.
pub struct Stream {
    pub id: StreamId,
    pub state: StreamState,
    pub is_outbound: bool,
    pub handshake: HandshakeFlag,
    pub acked: bool,
    pub reset_received: bool,
    pub read_after_close: bool,
    pub flow: FlowController,
    pub recv_buf: Chunks,

    pub static fn initOutbound(id: StreamId, read_after_close: bool, now_ns: u64): Stream {
        return Stream {
            id: id,
            state: StreamState.Open,
            is_outbound: true,
            handshake: HandshakeFlag.Syn,
            acked: false,
            reset_received: false,
            read_after_close: read_after_close,
            flow: FlowController.init(DEFAULT_CREDIT, DEFAULT_CREDIT, now_ns),
            recv_buf: Chunks.init(),
        };
    }

    pub static fn initInbound(id: StreamId, read_after_close: bool, now_ns: u64): Stream {
        return Stream {
            id: id,
            state: StreamState.Open,
            is_outbound: false,
            handshake: HandshakeFlag.Ack,
            acked: true,
            reset_received: false,
            read_after_close: read_after_close,
            flow: FlowController.init(DEFAULT_CREDIT, DEFAULT_CREDIT, now_ns),
            recv_buf: Chunks.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator, accumulated_max_stream_windows: *usize) {
        _.flow.releaseWindow(accumulated_max_stream_windows);
        _.recv_buf.deinit(alloc);
    }

    pub fn streamId(): StreamId {
        return _.id;
    }

    pub fn isOpen(): bool {
        return _.state == StreamState.Open;
    }

    pub fn isClosed(): bool {
        return _.state == StreamState.Closed;
    }

    pub fn isSendClosed(): bool {
        return !_.state.canWrite();
    }

    pub fn isRecvClosed(): bool {
        return !_.state.canRead();
    }

    pub fn readableBytes(): usize {
        return _.recv_buf.len();
    }

    pub fn sendWindow(): u32 {
        return _.flow.sendWindow();
    }

    pub fn receiveWindow(): u32 {
        return _.flow.receiveWindow();
    }

    pub fn maxReceiveWindow(): u32 {
        return _.flow.maxReceiveWindow();
    }

    /// Consumes any pending SYN or ACK flag and applies it to `frame`.
    pub fn applyHandshakeFlag(*_, frame: *Frame) {
        switch (_.handshake) {
            HandshakeFlag.None => {},
            HandshakeFlag.Syn => {
                frame.header.setSyn();
                _.handshake = HandshakeFlag.None;
            },
            HandshakeFlag.Ack => {
                frame.header.setAck();
                _.handshake = HandshakeFlag.None;
            },
        }
    }

    /// Applies an incoming FIN transition to the stream state.
    pub fn onRecvFin(*_) {
        switch (_.state) {
            StreamState.Open => _.state = StreamState.RecvClosed,
            StreamState.SendClosed => _.state = StreamState.Closed,
            StreamState.RecvClosed, StreamState.Closed => {},
        }
    }

    /// Applies an incoming RST transition to the stream state.
    pub fn onRecvRst(*_, alloc: std.mem.Allocator) {
        _.reset_received = true;
        _.state = StreamState.Closed;
        if (!_.read_after_close) {
            _.recv_buf.clear(alloc);
        }
    }

    /// Applies a local FIN (half-close send) transition.
    pub fn onSendFin(*_) {
        switch (_.state) {
            StreamState.Open => _.state = StreamState.SendClosed,
            StreamState.RecvClosed => _.state = StreamState.Closed,
            StreamState.SendClosed, StreamState.Closed => {},
        }
    }

    /// Marks the stream as acknowledged by the remote peer; returns `true` if this was the first ACK.
    pub fn markAcked(*_): bool {
        if (!_.acked) {
            _.acked = true;
            return true;
        }
        return false;
    }

    /// Delivers inbound payload bytes from a decoded `Data` frame into this stream's buffer.
    pub fn onRecvData(*_, alloc: std.mem.Allocator, payload: []u8): ConnectionError? {
        if (_.state == StreamState.RecvClosed || _.state == StreamState.Closed) {
            unsafe { alloc.free(payload); }
            return ConnectionError { protocol_error: "received data on recv-closed stream" };
        }
        const len_u32 = @as(u32, @intCast(payload.len));
        if (!_.flow.consumeReceiveWindow(len_u32)) {
            unsafe { alloc.free(payload); }
            return ConnectionError.invalid_window_update;
        }
        _.recv_buf.pushOwned(alloc, payload) catch {
            unsafe { alloc.free(payload); }
            return ConnectionError.out_of_memory;
        };
        return null;
    }

    /// Applies an inbound `WindowUpdate` frame credit to this stream's send window.
    pub fn onRecvWindowUpdate(*_, credit: u32): ConnectionError? {
        if (!_.flow.increaseSendWindowBy(credit)) {
            return ConnectionError.invalid_window_update;
        }
        return null;
    }

    /// Reads buffered data from this stream into `dst`, returning the byte count read
    /// and an optional `WindowUpdate` frame to send back to the remote peer.
    pub fn read(
        *_,
        alloc: std.mem.Allocator,
        dst: []u8,
        now_ns: u64,
        accumulated_max_stream_windows: *usize,
        rtt_ns: u64?,
        config: *const Config,
    ): StreamReadResult {
        if (_.recv_buf.isEmpty()) {
            if (_.reset_received) {
                return StreamReadResult { err: ConnectionError { stream_reset: _.id.val() } };
            }
            if (!_.state.canRead()) {
                return StreamReadResult.eof;
            }
            return StreamReadResult.would_block;
        }

        const n = _.recv_buf.readInto(alloc, dst);
        let win_update: Frame? = null;
        if (_.state.canRead()) {
            if (credit := _.flow.nextWindowUpdate(
                _.recv_buf.len(),
                now_ns,
                accumulated_max_stream_windows,
                rtt_ns,
                config,
            )) {
                if (credit > 0) {
                    let f = Frame.windowUpdate(_.id, credit);
                    _.applyHandshakeFlag(&f);
                    win_update = f;
                }
            }
        }
        return StreamReadResult {
            data: StreamReadData {
                bytes_read: n,
                window_update: win_update,
            },
        };
    }

    /// Splits and frames up to `min(data.len, send_window)` bytes into outbound `Data` frames
    /// respecting `config.split_send_size`.
    pub fn prepareWriteFrames(
        *_,
        alloc: std.mem.Allocator,
        data: []const u8,
        config: *const Config,
        out_frames: *std.ArrayList(Frame),
    ): StreamWriteResult {
        if (_.reset_received) {
            return StreamWriteResult { err: ConnectionError { stream_reset: _.id.val() } };
        }
        if (!_.state.canWrite()) {
            return StreamWriteResult { err: ConnectionError { stream_closed: _.id.val() } };
        }
        if (data.len == 0) {
            return StreamWriteResult { written: 0 };
        }
        const avail_win = @as(usize, @intCast(_.flow.sendWindow()));
        if (avail_win == 0) {
            return StreamWriteResult { written: 0 };
        }

        const to_send = if (data.len < avail_win) data.len else avail_win;
        let offset: usize = 0;
        while (offset < to_send) {
            const remaining = to_send - offset;
            const chunk_len = if (remaining < config.split_send_size) remaining else config.split_send_size;
            let frame = Frame.dataCopy(alloc, _.id, data[offset .. offset + chunk_len]) catch {
                return StreamWriteResult { err: ConnectionError.out_of_memory };
            };
            _.applyHandshakeFlag(&frame);
            if (!_.flow.consumeSendWindow(@as(u32, @intCast(chunk_len)))) {
                frame.deinit(alloc);
                return StreamWriteResult { err: ConnectionError.invalid_window_update };
            }
            out_frames.append(alloc, frame) catch {
                frame.deinit(alloc);
                return StreamWriteResult { err: ConnectionError.out_of_memory };
            };
            offset += chunk_len;
        }
        return StreamWriteResult { written: to_send };
    }

    /// Builds a FIN frame (empty Data frame with FIN flag) if send half is still open.
    pub fn buildFinFrame(*_): Frame? {
        if (!_.state.canWrite()) return null;
        _.onSendFin();
        let hdr = Header.data(_.id, 0);
        hdr.setFin();
        let f = Frame.init(hdr, emptyFrameBody());
        _.applyHandshakeFlag(&f);
        return f;
    }

    /// Builds an RST frame (WindowUpdate with 0 credit + RST flag) and closes the stream.
    pub fn buildRstFrame(*_, alloc: std.mem.Allocator): Frame {
        _.state = StreamState.Closed;
        _.recv_buf.clear(alloc);
        let f = Frame.windowUpdate(_.id, 0);
        f.header.setRst();
        _.handshake = HandshakeFlag.None;
        return f;
    }
}

/// Payload for `StreamReadResult.data`.
pub struct StreamReadData {
    pub bytes_read: usize,
    pub window_update: Frame?,
}

/// Result of `Stream.read`.
pub enum StreamReadResult {
    data: StreamReadData,
    would_block: void,
    eof: void,
    err: ConnectionError,
}

/// Result of `Stream.prepareWriteFrames`.
pub enum StreamWriteResult {
    written: usize,
    err: ConnectionError,
}
