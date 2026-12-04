// Source: crates.io/h2 (https://github.com/hyperium/h2)
// Unified HTTP/2 Streams manager and Connection driver loop.
// Mirrors `h2::proto::streams::{streams, mod}` and `h2::proto::connection`.

import {
    Reason,
    REASON_NO_ERROR,
    REASON_PROTOCOL_ERROR,
    StreamId,
} from "./frame_core.cp";
import {
    Data,
    GoAway,
    Ping,
    Priority,
    Reset,
    WindowUpdate,
} from "./frame_control.cp";
import {
    DEFAULT_INITIAL_WINDOW_SIZE,
    Settings,
} from "./frame_settings.cp";
import {
    Headers,
    PushPromise,
} from "./frame_headers.cp";
import {
    Initiator,
    PollState,
    PollUnit,
    ProtoError,
    UserError,
    protoErrConn,
} from "./error.cp";
import {
    DecodedFrame,
    DecodedFrameKind,
} from "./codec_framed_read.cp";
import {
    Codec,
    codecFlushInto,
    codecNew,
    codecPendingWriteLen,
    codecReadFrame,
    framedWriteBufferReset,
    framedWriteRawBytes,
} from "./codec_framed_write.cp";
import {
    Config,
    PeerKind,
    PingPong,
    ProtoGoAway,
    ProtoSettings,
    ReceivedPing,
    WindowSize,
} from "./proto_control.cp";
import {
    BufferedEvent,
    Counts,
} from "./proto_streams_core.cp";
import {
    STREAM_STORE_CAP,
    Store,
    StreamKey,
} from "./proto_streams_store.cp";
import {
    Recv,
    RecvAction,
    RecvResult,
} from "./proto_streams_recv.cp";
import {
    OpenStreamResult,
    Send,
} from "./proto_streams_send.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Opaque lightweight handle to a stream inside [`Streams`] (`proto::streams::OpaqueStreamRef`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OpaqueStreamRef {
    /// Slab key pointing into `Streams.store`.
    pub key: StreamKey = StreamKey{ index: 0, valid: false };
    /// Associated 31-bit HTTP/2 stream ID.
    pub stream_id: StreamId = StreamId{ raw: 0 };

    /// Creates an invalid/empty `OpaqueStreamRef`.
    pub static fn none(): OpaqueStreamRef {
        return OpaqueStreamRef{
            key: StreamKey.none(),
            stream_id: StreamId.zero(),
        };
    }

    /// Returns true if this reference points to a valid stream slot.
    pub fn isValid(): bool {
        return _.key.valid;
    }

    /// Returns the 31-bit stream ID.
    pub fn streamId(): StreamId {
        return _.stream_id;
    }
}

/// Unified stream coordinator combining [`Store`], [`Counts`], [`Recv`], and [`Send`] (`proto::Streams`).
@[Copy, Clone, Debug]
pub struct Streams {
    /// Active stream slab storage.
    pub store: Store;
    /// Local and remote concurrency & reset counters.
    pub counts: Counts;
    /// Incoming frame processor & accept queue.
    pub recv: Recv;
    /// Outgoing stream initiator & prioritizer.
    pub send: Send;
    /// Local peer role (`Client` or `Server`).
    pub peer: PeerKind = PeerKind.Client;
    /// Optional fatal connection error recorded on `Streams`.
    pub conn_error: ProtoError? = null;

    /// Creates a new `Streams` coordinator for `peer_kind` and `config`.
    pub static fn new(peer_kind: PeerKind, config: Config): Streams {
        let max_recv: usize = 100;
        if (m := config.settings.maxConcurrentStreams()) {
            max_recv = m as usize;
        }
        return Streams{
            store: Store.new(),
            counts: Counts.new(peer_kind, config.initial_max_send_streams, max_recv),
            recv: Recv.new(peer_kind, config),
            send: Send.new(peer_kind, config),
            peer: peer_kind,
            conn_error: null,
        };
    }

    /// Opens a new locally-initiated stream and sends initial `HEADERS`.
    pub fn sendRequest(*_, frame: Headers): OpenStreamResult {
        const res = _.send.open(&_.store, &_.counts, _.recv.init_window_sz);
        if (!res.ok) {
            return res;
        }
        let h = frame;
        h.stream_id = res.stream_id;
        if (err := _.send.sendHeaders(&_.store, res.key, h)) {
            return OpenStreamResult{
                key: StreamKey.none(),
                stream_id: StreamId.zero(),
                ok: false,
                err: err,
            };
        }
        return res;
    }

    /// Sends response `HEADERS` on an existing remote-initiated stream `key`.
    pub fn sendResponse(*_, key: StreamKey, frame: Headers): UserError? {
        return _.send.sendHeaders(&_.store, key, frame);
    }

    /// Sends trailing `HEADERS` on `key`.
    pub fn sendTrailers(*_, key: StreamKey, frame: Headers): UserError? {
        return _.send.sendTrailers(&_.store, key, frame);
    }

    /// Sends `DATA` payload bytes on `key`.
    pub fn sendData(*_, key: StreamKey, payload: []const u8, end_stream: bool): UserError? {
        return _.send.sendData(&_.store, key, payload, end_stream);
    }

    /// Sends `RST_STREAM` on `key` with `reason`.
    pub fn sendReset(*_, key: StreamKey, reason: Reason, init: Initiator) {
        _.send.sendReset(&_.store, &_.counts, key, reason, init);
    }

    /// Sends a `PUSH_PROMISE` frame on `parent_key` (server-only).
    pub fn sendPushPromise(*_, codec: *Codec, parent_key: StreamKey, frame: PushPromise): OpenStreamResult {
        return _.send.sendPushPromise(&_.store, codec, parent_key, frame, _.recv.init_window_sz);
    }

    /// Reserves `capacity` bytes of outgoing send capacity on `key`.
    pub fn reserveCapacity(*_, key: StreamKey, capacity: WindowSize) {
        _.send.reserveCapacity(&_.store, key, capacity);
    }

    /// Releases `sz` bytes of received stream capacity on `key`.
    pub fn releaseCapacity(*_, key: StreamKey, sz: WindowSize): UserError? {
        return _.recv.releaseStreamCapacity(&_.store, key, sz);
    }

    /// Sets the target connection-level receive flow-control window size.
    pub fn setTargetConnectionWindowSize(*_, target: WindowSize): ProtoError? {
        return _.recv.setTargetConnectionWindow(target);
    }

    /// Pops the next buffered incoming event (`Data`, `Headers`, `Trailers`, `Reset`) for `key`.
    pub fn pollStreamEvent(*_, key: StreamKey): BufferedEvent? {
        if (!key.valid || key.index >= STREAM_STORE_CAP || !_.store.slab[key.index].occupied) {
            return null;
        }
        return _.store.slab[key.index].pending_recv.popFront();
    }

    /// Accepts the next incoming remotely-initiated stream (server `accept()`).
    pub fn nextIncoming(*_): OpaqueStreamRef? {
        if (k := _.recv.nextAccept(&_.store)) {
            return OpaqueStreamRef{
                key: k,
                stream_id: _.store.slab[k.index].id,
            };
        }
        return null;
    }

    /// Processes an incoming `HEADERS` frame.
    pub fn recvHeaders(*_, frame: Headers): RecvResult {
        return _.recv.recvHeaders(&_.store, &_.counts, frame);
    }

    /// Processes an incoming `DATA` frame.
    pub fn recvData(*_, frame: Data): RecvResult {
        return _.recv.recvData(&_.store, frame);
    }

    /// Processes an incoming `RST_STREAM` frame.
    pub fn recvReset(*_, frame: Reset): RecvResult {
        return _.recv.recvReset(&_.store, &_.counts, frame);
    }

    /// Processes an incoming `PUSH_PROMISE` frame.
    pub fn recvPushPromise(*_, frame: PushPromise): RecvResult {
        return _.recv.recvPushPromise(&_.store, frame);
    }

    /// Processes an incoming `WINDOW_UPDATE` frame (stream 0 = connection, non-zero = stream).
    pub fn recvWindowUpdate(*_, frame: WindowUpdate): ProtoError? {
        if (frame.streamId().isZero()) {
            return _.send.recvConnectionWindowUpdate(&_.store, frame.sizeIncrement());
        }
        return _.send.recvStreamWindowUpdate(&_.store, frame.streamId(), frame.sizeIncrement());
    }

    /// Applies remote `SETTINGS` to stream counts and flow control windows.
    pub fn applyRemoteSettings(*_, settings: Settings): ProtoError? {
        return _.send.applyRemoteSettings(&_.store, &_.counts, settings);
    }

    /// Records a received `GOAWAY` frame across both `recv` and `send`.
    pub fn recvGoAway(*_, frame: GoAway) {
        _.recv.recvGoAway(frame);
        _.send.recvGoAway(frame.lastStreamId());
    }

    /// Handles a fatal connection-level error, marking all active streams reset.
    pub fn handleError(*_, err: ProtoError) {
        _.conn_error = err;
        let r = REASON_PROTOCOL_ERROR;
        if (er := err.reason()) {
            r = er;
        }
        let i: usize = 0;
        while (i < STREAM_STORE_CAP) {
            if (_.store.slab[i].occupied && !_.store.slab[i].state.isClosed()) {
                _.store.slab[i].state.setReset(r, err.initiator);
            }
            i += 1;
        }
    }

    /// Flushes pending `WINDOW_UPDATE` frames and scheduled outgoing stream frames into `codec`.
    pub fn pollComplete(*_, codec: *Codec): usize {
        let total = _.recv.sendPendingWindowUpdates(&_.store, codec);
        total += _.send.pollComplete(&_.store, &_.counts, codec);
        * = _.store.purgeReleased();
        return total;
    }

    /// Returns true if any active streams remain open.
    pub fn hasStreams(): bool {
        return _.counts.hasStreams();
    }

    /// Returns the highest remotely-initiated stream ID processed so far.
    pub fn lastProcessedId(): StreamId {
        return _.recv.lastProcessedId();
    }

    /// Returns the maximum send streams currently allowed by peer `SETTINGS_MAX_CONCURRENT_STREAMS`.
    pub fn maxSendStreams(): usize {
        return _.counts.max_send_streams;
    }

    /// Returns the maximum recv streams currently advertised by local `SETTINGS_MAX_CONCURRENT_STREAMS`.
    pub fn maxRecvStreams(): usize {
        return _.counts.max_recv_streams;
    }
}

/// Connection lifecycle state (`proto::connection::State`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ConnectionState {
    /// Normal active HTTP/2 connection.
    Open,
    /// Graceful or abrupt closing in progress (GOAWAY queued/flushing).
    Closing,
    /// Connection completely closed.
    Closed,
}

/// Full HTTP/2 protocol connection driver (`proto::Connection`, `src/proto/connection.rs`).
///
/// Orchestrates `Codec`, `ProtoGoAway`, `PingPong`, `ProtoSettings`, and `Streams`.
@[Copy, Clone, Debug]
pub struct ProtoConnection {
    /// Current connection lifecycle state.
    pub state: ConnectionState = ConnectionState.Open;
    /// Optional fatal error that closed this connection.
    pub last_error: ProtoError? = null;
    /// Bidirectional wire frame codec (HPACK encoder/decoder + frame buffers).
    pub codec: Codec;
    /// Connection-level `GOAWAY` state machine.
    pub go_away: ProtoGoAway;
    /// Connection-level `PING`/`PONG` state machine.
    pub ping_pong: PingPong;
    /// Connection-level `SETTINGS` negotiation state machine.
    pub settings: ProtoSettings;
    /// All active HTTP/2 streams on this connection.
    pub streams: Streams;
    /// Local peer role (`Client` or `Server`).
    pub peer: PeerKind = PeerKind.Client;
    /// True once initial peer `SETTINGS` frame has been received.
    pub remote_settings_received: bool = false;

    /// Creates a new [`ProtoConnection`] for `peer_kind` and `config`.
    pub static fn new(peer_kind: PeerKind, config: Config): ProtoConnection {
        return ProtoConnection{
            state: ConnectionState.Open,
            last_error: null,
            codec: codecNew(),
            go_away: ProtoGoAway.new(),
            ping_pong: PingPong.new(),
            settings: ProtoSettings.new(config.settings),
            streams: Streams.new(peer_kind, config),
            peer: peer_kind,
            remote_settings_received: false,
        };
    }

    /// Initiates a graceful shutdown (`GOAWAY(MAX_STREAM_ID, NO_ERROR)` + shutdown PING).
    pub fn gracefulShutdown(*_) {
        _.go_away.goAway(GoAway.new(StreamId.max(), REASON_NO_ERROR));
        _.ping_pong.pingShutdown();
        _.state = ConnectionState.Closing;
    }

    /// Initiates an abrupt shutdown with `reason` and optional `debug_data`.
    pub fn abruptShutdown(*_, reason: Reason, debug_data: []const u8) {
        const last_id = _.streams.lastProcessedId();
        _.go_away.goAwayNow(GoAway.withDebugData(last_id, reason, debug_data));
        _.state = ConnectionState.Closing;
    }

    /// Ingests raw wire bytes from the transport, decoding and dispatching all complete frames.
    ///
    /// Returns total bytes consumed from `wire_in`, or sets `_.error` on protocol failure.
    pub fn ingestBytes(*_, wire_in: []const u8): usize {
        let offset: usize = 0;
        while (offset < wire_in.len) {
            const decoded = codecReadFrame(&_.codec, wire_in[offset..wire_in.len]);
            if (err := decoded.err) {
                _.handleProtoError(err);
                return offset + decoded.consumed;
            }
            if (decoded.consumed == 0) {
                break;
            }
            offset += decoded.consumed;
            _.dispatchFrame(decoded);
            if (_ := _.last_error) {
                return offset;
            }
        }
        return offset;
    }

    /// Dispatches a single decoded frame into `settings`, `ping_pong`, `go_away`, or `streams`.
    pub fn dispatchFrame(*_, decoded: DecodedFrame) {
        match (decoded.kind) {
            DecodedFrameKind.None => {}
            DecodedFrameKind.Ignored => {}
            DecodedFrameKind.Settings => {
                if (err := _.settings.recvSettings(decoded.settings_frame, &_.codec)) {
                    _.handleProtoError(err);
                    return;
                }
                if (remote_s := _.settings.takeRemote()) {
                    _.remote_settings_received = true;
                    if (err := _.streams.applyRemoteSettings(remote_s)) {
                        _.handleProtoError(err);
                        return;
                    }
                }
            }
            DecodedFrameKind.Ping => {
                const outcome = _.ping_pong.recvPing(decoded.ping_frame);
                match (outcome) {
                    ReceivedPing.ShutdownPong => {
                        const last_id = _.streams.lastProcessedId();
                        _.go_away.goAway(GoAway.new(last_id, REASON_NO_ERROR));
                    }
                    else => {}
                }
            }
            DecodedFrameKind.GoAway => {
                _.streams.recvGoAway(decoded.go_away_frame);
                if (!decoded.go_away_frame.reason().isNoError()) {
                    _.last_error = ProtoError.remoteGoAway(
                        decoded.go_away_frame.debugData(),
                        decoded.go_away_frame.reason(),
                    );
                    _.state = ConnectionState.Closing;
                }
            }
            DecodedFrameKind.WindowUpdate => {
                if (err := _.streams.recvWindowUpdate(decoded.window_update_frame)) {
                    _.handleProtoError(err);
                }
            }
            DecodedFrameKind.Headers => {
                const res = _.streams.recvHeaders(decoded.headers_frame);
                _.applyRecvResult(res);
            }
            DecodedFrameKind.Data => {
                const res = _.streams.recvData(decoded.data_frame);
                _.applyRecvResult(res);
            }
            DecodedFrameKind.Reset => {
                const res = _.streams.recvReset(decoded.reset_frame);
                _.applyRecvResult(res);
            }
            DecodedFrameKind.PushPromise => {
                const res = _.streams.recvPushPromise(decoded.push_promise_frame);
                _.applyRecvResult(res);
            }
            DecodedFrameKind.Priority => {
                // RFC 9113 deprecates PRIORITY; validated on parse and safely ignored.
            }
        }
    }

    /// Applies a [`RecvResult`], sending `RST_STREAM` or escalating to connection `GOAWAY`.
    pub fn applyRecvResult(*_, res: RecvResult) {
        match (res.action) {
            RecvAction.Ok => {}
            RecvAction.ResetStream => {
                const rst = Reset.new(res.stream_id, res.reset_reason);
                * = framedWriteBufferReset(&_.codec.writer, rst);
            }
            RecvAction.ConnectionError => {
                if (e := res.conn_err) {
                    _.handleProtoError(e);
                }
            }
        }
    }

    /// Records a fatal protocol error and queues an abrupt `GOAWAY`.
    pub fn handleProtoError(*_, err: ProtoError) {
        _.last_error = err;
        _.streams.handleError(err);
        let r = REASON_PROTOCOL_ERROR;
        if (er := err.reason()) {
            r = er;
        }
        const last_id = _.streams.lastProcessedId();
        _.go_away.goAwayNow(GoAway.withDebugData(last_id, r, err.debug_data));
        _.state = ConnectionState.Closing;
    }

    /// Drives one full protocol poll step: flushes SETTINGS/ACK, PING/PONG, GOAWAY, WINDOW_UPDATE, and stream frames.
    pub fn pollStep(*_): PollUnit {
        * = _.settings.sendPendingAck(&_.codec);
        * = _.ping_pong.sendPending(&_.codec);
        * = _.go_away.pollGoAway(&_.codec);
        * = _.streams.pollComplete(&_.codec);

        if (_.go_away.shouldCloseNow() && codecPendingWriteLen(&_.codec) == 0) {
            _.state = ConnectionState.Closed;
            if (e := _.last_error) {
                return PollUnit.readyErr(e);
            }
            return PollUnit.readyOk();
        }
        if (_.go_away.isGoingAway() && !_.streams.hasStreams() && codecPendingWriteLen(&_.codec) == 0) {
            _.state = ConnectionState.Closed;
            return PollUnit.readyOk();
        }
        return PollUnit.pending();
    }

    /// Flushes queued outgoing wire bytes from `_.codec` into `dst`.
    pub fn flushOutbound(*_, dst: []u8): usize {
        return codecFlushInto(&_.codec, dst);
    }

    /// Returns true if the connection has reached `Closed`.
    pub fn isClosed(): bool {
        match (_.state) {
            ConnectionState.Closed => return true;
            else => return false;
        }
    }
}
