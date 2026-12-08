// Yamux multiplexed session state machine (`connection.rs`, `connection/closing.rs`, `connection/cleanup.rs`).

const std = @import("std");
import { ConnectionError, GoAwayCode } from "./error.cp";
import {
    StreamId,
    Tag,
    Header,
    Frame,
    FrameCodec,
    DEFAULT_MAX_FRAME_SIZE,
    CONNECTION_ID,
    emptyFrameBody,
} from "./frame.cp";
import {
    Config,
    Rtt,
    RttAction,
    DEFAULT_CREDIT,
    MAX_ACK_BACKLOG,
} from "./flow_control.cp";
import { Stream, StreamState, StreamReadResult, StreamWriteResult } from "./stream.cp";

/// Whether this endpoint acts as the Yamux client (odd StreamIds) or server (even StreamIds).
pub enum Mode {
    Client,
    Server,

    pub fn initialStreamId(): u32 {
        return switch (_) {
            Mode.Client => 1,
            Mode.Server => 2,
        };
    }

    pub fn isValidRemoteStreamId(id: StreamId): bool {
        if (id.isSession()) return false;
        return switch (_) {
            Mode.Client => id.isServer(),
            Mode.Server => id.isClient(),
        };
    }

    pub fn isValidLocalStreamId(id: StreamId): bool {
        if (id.isSession()) return false;
        return switch (_) {
            Mode.Client => id.isClient(),
            Mode.Server => id.isServer(),
        };
    }
}

/// Session lifecycle state.
pub enum ConnectionState {
    /// Normal active multiplexing.
    Active,
    /// GoAway sent or received; no new streams allowed.
    Closing,
    /// Session fully closed.
    Closed,
}

/// Events produced while processing inbound wire frames.
pub enum ConnectionEvent {
    inbound_stream: StreamId,
    stream_data: StreamId,
    stream_fin: StreamId,
    stream_rst: StreamId,
    ping_received: u32,
    pong_received: u32,
    go_away: GoAwayCode,
}

/// Result of opening a new outbound stream.
pub enum OpenStreamResult {
    ok: StreamId,
    err: ConnectionError,
}

/// Result of reading from a stream via `Connection.readStream`.
pub enum ConnReadResult {
    bytes: usize,
    would_block: void,
    eof: void,
    err: ConnectionError,
}

/// Result of writing to a stream via `Connection.writeStream`.
pub enum ConnWriteResult {
    bytes: usize,
    err: ConnectionError,
}

/// Full Yamux multiplexed connection state machine.
pub struct Connection {
    pub mode: Mode,
    pub config: Config,
    pub state: ConnectionState,
    pub next_stream_id: u32,
    pub stream_id_exhausted: bool,
    pub ack_backlog: usize,
    pub accumulated_max_stream_windows: usize,
    pub rtt: Rtt,
    pub codec: FrameCodec,
    pub streams: std.AutoHashMapUnmanaged(u32, Stream),
    pub inbound_queue: std.ArrayList(StreamId),
    pub inbound_head: usize,
    pub outbound_wire: std.ArrayList(u8),
    pub events: std.ArrayList(ConnectionEvent),
    pub remote_go_away: GoAwayCode?,
    pub now_ns: u64,

    pub static fn init(config: Config, mode: Mode, now_ns: u64): Connection {
        if (!config.validate()) {
            @panic("invalid yamux Config");
        }
        return Connection {
            mode: mode,
            config: config,
            state: ConnectionState.Active,
            next_stream_id: mode.initialStreamId(),
            stream_id_exhausted: false,
            ack_backlog: 0,
            accumulated_max_stream_windows: 0,
            rtt: Rtt.init(now_ns),
            codec: FrameCodec.init(DEFAULT_MAX_FRAME_SIZE),
            streams: .{},
            inbound_queue: std.ArrayList(StreamId).empty,
            inbound_head: 0,
            outbound_wire: std.ArrayList(u8).empty,
            events: std.ArrayList(ConnectionEvent).empty,
            remote_go_away: null,
            now_ns: now_ns,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let it = _.streams.valueIterator();
        while (s := it.next()) {
            s.deinit(alloc, &_.accumulated_max_stream_windows);
        }
        _.streams.deinit(alloc);
        _.inbound_queue.deinit(alloc);
        _.outbound_wire.deinit(alloc);
        _.events.deinit(alloc);
        _.codec.deinit(alloc);
    }

    /// Advances the connection's monotonic clock (in nanoseconds).
    pub fn setNowNs(*_, now_ns: u64) {
        _.now_ns = now_ns;
    }

    pub fn isClosed(): bool {
        return _.state == ConnectionState.Closed;
    }

    pub fn activeStreamCount(): usize {
        return _.streams.count();
    }

    pub fn rttNs(): u64? {
        return _.rtt.get();
    }

    pub fn pendingOutboundBytes(): usize {
        return _.outbound_wire.items.len;
    }

    /// Drains all encoded outbound wire bytes into a newly allocated slice.
    pub fn takeOutboundBytes(*_, alloc: std.mem.Allocator): ![]u8 {
        return _.outbound_wire.toOwnedSlice(alloc);
    }

    /// Pops the next newly accepted inbound `StreamId`, if any.
    pub fn nextInboundStream(*_): StreamId? {
        if (_.inbound_head >= _.inbound_queue.items.len) return null;
        const sid = _.inbound_queue.items[_.inbound_head];
        _.inbound_head += 1;
        if (_.inbound_head == _.inbound_queue.items.len) {
            _.inbound_queue.clearRetainingCapacity();
            _.inbound_head = 0;
        }
        return sid;
    }

    /// Drains recorded `ConnectionEvent`s since the last call.
    pub fn takeEvents(*_, alloc: std.mem.Allocator): ![]ConnectionEvent {
        return _.events.toOwnedSlice(alloc);
    }

    /// Looks up a stream by `StreamId`.
    pub fn getStream(id: StreamId): *const Stream? {
        return _.streams.getPtr(id.val());
    }

    fn enqueueFrame(*_, alloc: std.mem.Allocator, frame: *Frame): ConnectionError? {
        frame.encodeTo(alloc, &_.outbound_wire) catch return ConnectionError.out_of_memory;
        return null;
    }

    /// Triggers an RTT measurement ping if the ping interval has elapsed.
    pub fn pollRttPing(*_, alloc: std.mem.Allocator): ConnectionError? {
        if (_.state != ConnectionState.Active) return null;
        if (ping_frame := _.rtt.nextPing(_.now_ns)) {
            let f = ping_frame;
            defer f.deinit(alloc);
            return _.enqueueFrame(alloc, &f);
        }
        return null;
    }

    /// Opens a new outbound stream, emitting an initial SYN WindowUpdate(0) frame.
    pub fn openOutboundStream(*_, alloc: std.mem.Allocator): OpenStreamResult {
        if (_.state != ConnectionState.Active) {
            return OpenStreamResult { err: ConnectionError.closed };
        }
        if (_.streams.count() >= _.config.max_num_streams) {
            return OpenStreamResult { err: ConnectionError.too_many_streams };
        }
        if (_.ack_backlog >= MAX_ACK_BACKLOG) {
            return OpenStreamResult { err: ConnectionError.too_many_streams };
        }
        if (_.stream_id_exhausted) {
            return OpenStreamResult { err: ConnectionError.no_more_stream_ids };
        }

        const raw_id = _.next_stream_id;
        const next_res = @addWithOverflow(_.next_stream_id, 2);
        if (next_res[1] != 0) {
            _.stream_id_exhausted = true;
        } else {
            _.next_stream_id = next_res[0];
        }

        const sid = StreamId.init(raw_id);
        let stream = Stream.initOutbound(sid, _.config.read_after_close, _.now_ns);
        // Send SYN immediately via a 0-credit WindowUpdate frame so remote accepts the stream promptly.
        let syn_frame = Frame.windowUpdate(sid, 0);
        stream.applyHandshakeFlag(&syn_frame);

        _.streams.put(alloc, raw_id, stream) catch {
            return OpenStreamResult { err: ConnectionError.out_of_memory };
        };
        _.ack_backlog += 1;

        if (e := _.enqueueFrame(alloc, &syn_frame)) {
            return OpenStreamResult { err: e };
        }
        return OpenStreamResult { ok: sid };
    }

    /// Writes `data` to stream `id`, splitting into frames of at most `config.split_send_size`
    /// and respecting the stream's send flow-control window.
    pub fn writeStream(*_, alloc: std.mem.Allocator, id: StreamId, data: []const u8): ConnWriteResult {
        if (_.state == ConnectionState.Closed) {
            return ConnWriteResult { err: ConnectionError.closed };
        }
        let stream = _.streams.getPtr(id.val()) orelse {
            return ConnWriteResult { err: ConnectionError { stream_not_found: id.val() } };
        };

        let frames = std.ArrayList(Frame).empty;
        defer {
            for (i of 0..frames.items.len) {
                frames.items[i].deinit(alloc);
            }
            frames.deinit(alloc);
        }

        const res = stream.prepareWriteFrames(alloc, data, &_.config, &frames);
        switch (res) {
            .err => |e| return ConnWriteResult { err: e },
            .written => |n| {
                for (i of 0..frames.items.len) {
                    if (e := _.enqueueFrame(alloc, &frames.items[i])) {
                        return ConnWriteResult { err: e };
                    }
                }
                return ConnWriteResult { bytes: n };
            },
        }
    }

    /// Reads buffered data from stream `id` into `dst`, automatically emitting a
    /// `WindowUpdate` frame if the receive window threshold is crossed.
    pub fn readStream(*_, alloc: std.mem.Allocator, id: StreamId, dst: []u8): ConnReadResult {
        let stream = _.streams.getPtr(id.val()) orelse {
            return ConnReadResult { err: ConnectionError { stream_not_found: id.val() } };
        };

        const res = stream.read(
            alloc,
            dst,
            _.now_ns,
            &_.accumulated_max_stream_windows,
            _.rtt.get(),
            &_.config,
        );
        switch (res) {
            .data => |d| {
                if (wu := d.window_update) {
                    let f = wu;
                    defer f.deinit(alloc);
                    if (e := _.enqueueFrame(alloc, &f)) {
                        return ConnReadResult { err: e };
                    }
                }
                return ConnReadResult { bytes: d.bytes_read };
            },
            .would_block => return ConnReadResult.would_block,
            .eof => return ConnReadResult.eof,
            .err => |e| return ConnReadResult { err: e },
        }
    }

    /// Half-closes the send side of stream `id` by sending a FIN frame.
    pub fn closeStream(*_, alloc: std.mem.Allocator, id: StreamId): ConnectionError? {
        let stream = _.streams.getPtr(id.val()) orelse {
            return ConnectionError { stream_not_found: id.val() };
        };
        if (fin := stream.buildFinFrame()) {
            let f = fin;
            defer f.deinit(alloc);
            if (e := _.enqueueFrame(alloc, &f)) {
                return e;
            }
        }
        _.cleanupClosedStream(alloc, id);
        return null;
    }

    /// Immediately resets stream `id` by sending an RST frame and removing it.
    pub fn resetStream(*_, alloc: std.mem.Allocator, id: StreamId): ConnectionError? {
        let stream = _.streams.getPtr(id.val()) orelse {
            return ConnectionError { stream_not_found: id.val() };
        };
        let rst = stream.buildRstFrame(alloc);
        defer rst.deinit(alloc);
        if (e := _.enqueueFrame(alloc, &rst)) {
            return e;
        }
        _.removeStream(alloc, id);
        return null;
    }

    /// Initiates a graceful shutdown by sending a `GoAway(Normal)` frame.
    pub fn close(*_, alloc: std.mem.Allocator): ConnectionError? {
        if (_.state == ConnectionState.Closed) return null;
        _.state = ConnectionState.Closed;
        let ga = Frame.term();
        defer ga.deinit(alloc);
        if (e := _.enqueueFrame(alloc, &ga)) {
            return e;
        }
        if (!_.config.read_after_close) {
            let it = _.streams.valueIterator();
            while (s := it.next()) {
                s.recv_buf.clear(alloc);
                s.state = StreamState.Closed;
            }
        }
        return null;
    }

    fn removeStream(*_, alloc: std.mem.Allocator, id: StreamId) {
        if (kv := _.streams.fetchRemove(id.val())) {
            let s = kv.value;
            if (s.is_outbound && !s.acked && _.ack_backlog > 0) {
                _.ack_backlog -= 1;
            }
            s.deinit(alloc, &_.accumulated_max_stream_windows);
        }
    }

    fn cleanupClosedStream(*_, alloc: std.mem.Allocator, id: StreamId) {
        if (s := _.streams.getPtr(id.val())) {
            if (s.state == StreamState.Closed && s.recv_buf.isEmpty()) {
                _.removeStream(alloc, id);
            }
        }
    }

    /// Feeds raw wire bytes received from the peer and processes all complete frames.
    pub fn feedWireBytes(*_, alloc: std.mem.Allocator, wire_bytes: []const u8): ConnectionError? {
        if (_.state == ConnectionState.Closed) {
            return ConnectionError.closed;
        }
        _.codec.feed(alloc, wire_bytes) catch return ConnectionError.out_of_memory;

        while (true) {
            switch (_.codec.decodeNext(alloc)) {
                .need_more => return null,
                .err => |de| {
                    let ga = Frame.protocolError();
                    defer ga.deinit(alloc);
                    * = _.enqueueFrame(alloc, &ga);
                    _.state = ConnectionState.Closed;
                    return ConnectionError { decode: de };
                },
                .frame => |frame_val| {
                    let frame = frame_val;
                    if (e := _.processFrame(alloc, &frame)) {
                        frame.deinit(alloc);
                        return e;
                    }
                    frame.deinit(alloc);
                },
            }
        }
    }

    /// Processes a single decoded inbound `Frame`.
    pub fn processFrame(*_, alloc: std.mem.Allocator, frame: *Frame): ConnectionError? {
        const hdr = frame.header;
        switch (hdr.tag) {
            Tag.Ping => return _.onPing(alloc, hdr),
            Tag.GoAway => return _.onGoAway(alloc, hdr),
            Tag.Data => return _.onData(alloc, frame),
            Tag.WindowUpdate => return _.onWindowUpdate(alloc, hdr),
        }
    }

    fn onPing(*_, alloc: std.mem.Allocator, hdr: Header): ConnectionError? {
        const pid = hdr.pingId();
        if (hdr.flags.isSyn()) {
            _.events.append(alloc, ConnectionEvent { ping_received: pid }) catch return ConnectionError.out_of_memory;
            let pong = Frame.pong(pid);
            defer pong.deinit(alloc);
            return _.enqueueFrame(alloc, &pong);
        }
        if (hdr.flags.isAck()) {
            _.events.append(alloc, ConnectionEvent { pong_received: pid }) catch return ConnectionError.out_of_memory;
            switch (_.rtt.handlePong(pid, _.now_ns)) {
                .none => return null,
                .terminate => |ga_val| {
                    let ga = ga_val;
                    defer ga.deinit(alloc);
                    * = _.enqueueFrame(alloc, &ga);
                    _.state = ConnectionState.Closed;
                    return ConnectionError { protocol_error: "unexpected or mismatched pong" };
                },
            }
        }
        return null;
    }

    fn onGoAway(*_, alloc: std.mem.Allocator, hdr: Header): ConnectionError? {
        const code = hdr.goAwayCode();
        _.remote_go_away = code;
        _.state = ConnectionState.Closing;
        _.events.append(alloc, ConnectionEvent { go_away: code }) catch return ConnectionError.out_of_memory;
        return null;
    }

    fn ensureInboundStream(*_, alloc: std.mem.Allocator, sid: StreamId): ConnectionError? {
        if (!_.mode.isValidRemoteStreamId(sid)) {
            let ga = Frame.protocolError();
            defer ga.deinit(alloc);
            * = _.enqueueFrame(alloc, &ga);
            _.state = ConnectionState.Closed;
            return ConnectionError { protocol_error: "invalid remote stream id parity" };
        }
        if (_.streams.contains(sid.val())) {
            let ga = Frame.protocolError();
            defer ga.deinit(alloc);
            * = _.enqueueFrame(alloc, &ga);
            _.state = ConnectionState.Closed;
            return ConnectionError { protocol_error: "duplicate SYN for existing stream" };
        }
        if (_.streams.count() >= _.config.max_num_streams || _.state != ConnectionState.Active) {
            // Reject stream cleanly with RST.
            let rst = Frame.windowUpdate(sid, 0);
            rst.header.setRst();
            defer rst.deinit(alloc);
            return _.enqueueFrame(alloc, &rst);
        }

        const stream = Stream.initInbound(sid, _.config.read_after_close, _.now_ns);
        _.streams.put(alloc, sid.val(), stream) catch return ConnectionError.out_of_memory;
        _.inbound_queue.append(alloc, sid) catch return ConnectionError.out_of_memory;
        _.events.append(alloc, ConnectionEvent { inbound_stream: sid }) catch return ConnectionError.out_of_memory;
        return null;
    }

    fn onData(*_, alloc: std.mem.Allocator, frame: *Frame): ConnectionError? {
        const hdr = frame.header;
        const sid = hdr.stream_id;

        if (hdr.flags.isSyn()) {
            if (e := _.ensureInboundStream(alloc, sid)) return e;
        }

        let stream = _.streams.getPtr(sid.val()) orelse {
            // Data for unknown/closed stream: send RST unless already RST.
            if (!hdr.flags.isRst()) {
                let rst = Frame.windowUpdate(sid, 0);
                rst.header.setRst();
                defer rst.deinit(alloc);
                * = _.enqueueFrame(alloc, &rst);
            }
            return null;
        };

        if (hdr.flags.isAck() && stream.markAcked()) {
            if (stream.is_outbound && _.ack_backlog > 0) {
                _.ack_backlog -= 1;
            }
        }

        if (frame.body.len > 0) {
            // Transfer ownership of body buffer to the stream.
            const payload = frame.body;
            frame.body = emptyFrameBody();
            if (e := stream.onRecvData(alloc, payload)) {
                return e;
            }
            _.events.append(alloc, ConnectionEvent { stream_data: sid }) catch return ConnectionError.out_of_memory;
        }

        if (hdr.flags.isFin()) {
            stream.onRecvFin();
            _.events.append(alloc, ConnectionEvent { stream_fin: sid }) catch return ConnectionError.out_of_memory;
            _.cleanupClosedStream(alloc, sid);
        }
        if (hdr.flags.isRst()) {
            stream.onRecvRst(alloc);
            _.events.append(alloc, ConnectionEvent { stream_rst: sid }) catch return ConnectionError.out_of_memory;
            _.cleanupClosedStream(alloc, sid);
        }
        return null;
    }

    fn onWindowUpdate(*_, alloc: std.mem.Allocator, hdr: Header): ConnectionError? {
        const sid = hdr.stream_id;

        if (hdr.flags.isSyn()) {
            if (e := _.ensureInboundStream(alloc, sid)) return e;
        }

        let stream = _.streams.getPtr(sid.val()) orelse {
            return null;
        };

        if (hdr.flags.isAck() && stream.markAcked()) {
            if (stream.is_outbound && _.ack_backlog > 0) {
                _.ack_backlog -= 1;
            }
        }

        if (hdr.credit() > 0) {
            if (e := stream.onRecvWindowUpdate(hdr.credit())) {
                return e;
            }
        }

        if (hdr.flags.isFin()) {
            stream.onRecvFin();
            _.events.append(alloc, ConnectionEvent { stream_fin: sid }) catch return ConnectionError.out_of_memory;
            _.cleanupClosedStream(alloc, sid);
        }
        if (hdr.flags.isRst()) {
            stream.onRecvRst(alloc);
            _.events.append(alloc, ConnectionEvent { stream_rst: sid }) catch return ConnectionError.out_of_memory;
            _.cleanupClosedStream(alloc, sid);
        }
        return null;
    }
}
