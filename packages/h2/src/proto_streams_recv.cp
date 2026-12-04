// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 incoming frame processing, stream accept queue, flow-control window release,
// and reset flood protection. Mirrors `h2::proto::streams::recv`.

import {
    Reason,
    REASON_ENHANCE_YOUR_CALM,
    REASON_FLOW_CONTROL_ERROR,
    REASON_NO_ERROR,
    REASON_PROTOCOL_ERROR,
    REASON_REFUSED_STREAM,
    REASON_STREAM_CLOSED,
    StreamId,
} from "./frame_core.cp";
import {
    Data,
    GoAway,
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
    parseU64,
} from "./frame_headers.cp";
import {
    Initiator,
    ProtoError,
    UserError,
    protoErrConn,
    protoErrStream,
} from "./error.cp";
import {
    Codec,
    framedWriteBufferWindowUpdate,
} from "./codec_framed_write.cp";
import {
    Config,
    MAX_WINDOW_SIZE,
    PeerKind,
    WindowSize,
} from "./proto_control.cp";
import {
    BufferedEvent,
    BufferedEventKind,
    Counts,
    FlowControl,
} from "./proto_streams_core.cp";
import {
    ContentLength,
    STREAM_STORE_CAP,
    Store,
    StreamKey,
    StreamQueue,
} from "./proto_streams_store.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Outcome of processing an incoming `HEADERS` frame (`proto::streams::recv::RecvHeaderBlockError`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum RecvAction {
    /// Frame processed normally.
    Ok,
    /// Stream was refused or reset; caller should emit `RST_STREAM` with `reset_reason`.
    ResetStream,
    /// Connection-level protocol error; caller should emit `GOAWAY`.
    ConnectionError,
}

/// Result returned by [`Recv`] frame-ingestion methods.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct RecvResult {
    /// Outcome action.
    pub action: RecvAction = RecvAction.Ok;
    /// Stream identifier (when `action == ResetStream`).
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Reset reason (when `action == ResetStream`).
    pub reset_reason: Reason = Reason{ code: 0 };
    /// Optional connection error (when `action == ConnectionError`).
    pub conn_err: ProtoError? = null;

    /// Returns a successful `RecvResult`.
    pub static fn ok(): RecvResult {
        return RecvResult{
            action: RecvAction.Ok,
            stream_id: StreamId.zero(),
            reset_reason: REASON_NO_ERROR,
            conn_err: null,
        };
    }

    /// Returns a stream-level reset `RecvResult`.
    pub static fn reset(sid: StreamId, r: Reason): RecvResult {
        return RecvResult{
            action: RecvAction.ResetStream,
            stream_id: sid,
            reset_reason: r,
            conn_err: null,
        };
    }

    /// Returns a connection-level error `RecvResult`.
    pub static fn connErr(e: ProtoError): RecvResult {
        return RecvResult{
            action: RecvAction.ConnectionError,
            stream_id: StreamId.zero(),
            reset_reason: REASON_PROTOCOL_ERROR,
            conn_err: e,
        };
    }
}

/// Incoming stream & frame receiver (`proto::streams::Recv`).
///
/// Manages connection-level receive flow control, `last_processed_id`, incoming stream
/// concurrency enforcement, `pending_accept` queue, and automatic `WINDOW_UPDATE` generation.
@[Copy, Clone, Debug]
pub struct Recv {
    /// Initial receive window size advertised in local `SETTINGS_INITIAL_WINDOW_SIZE`.
    pub init_window_sz: WindowSize = DEFAULT_INITIAL_WINDOW_SIZE;
    /// Connection-level incoming flow-control window.
    pub flow: FlowControl;
    /// Target connection-level receive window size.
    pub target_conn_window: WindowSize = DEFAULT_INITIAL_WINDOW_SIZE;
    /// Bytes currently in flight on the connection awaiting `release_capacity`.
    pub in_flight_data: WindowSize = 0;
    /// Highest remotely-initiated stream ID accepted so far.
    pub last_processed_id: StreamId = StreamId{ raw: 0 };
    /// Next expected minimum remotely-initiated stream ID.
    pub next_stream_id: StreamId = StreamId{ raw: 1 };
    /// Highest stream ID accepted before entering `GOAWAY` (closing).
    pub max_stream_id: StreamId = StreamId{ raw: 0x7FFF_FFFF };
    /// Queue of newly opened remote streams waiting for `Server::accept()`.
    pub pending_accept: StreamQueue;
    /// Queue of streams that need a stream-level `WINDOW_UPDATE` sent.
    pub pending_window_updates: StreamQueue;
    /// True if a connection-level `WINDOW_UPDATE` is pending transmission.
    pub pending_conn_window_update: WindowSize = 0;
    /// True if remote server push is enabled (`SETTINGS_ENABLE_PUSH`).
    pub is_push_enabled: bool = false;
    /// True if extended CONNECT protocol (RFC 8441) is enabled.
    pub is_extended_connect_enabled: bool = false;
    /// Local peer role (`Client` or `Server`).
    pub peer: PeerKind = PeerKind.Client;

    /// Creates a new `Recv` state machine for `peer_kind` and `config`.
    pub static fn new(peer_kind: PeerKind, config: Config): Recv {
        let init_win = DEFAULT_INITIAL_WINDOW_SIZE;
        if (w := config.settings.initialWindowSize()) {
            init_win = w;
        }
        const conn_win = config.initial_conn_window_size;
        let push_en = peer_kind.isClient();
        if (p := config.settings.isPushEnabled()) {
            push_en = p;
        }
        let ext_conn = false;
        if (e := config.settings.isExtendedConnectProtocolEnabled()) {
            ext_conn = e;
        }
        const first_remote = if (peer_kind.isServer()) StreamId.fromU32(1) else StreamId.fromU32(2);
        return Recv{
            init_window_sz: init_win,
            flow: FlowControl.new(DEFAULT_INITIAL_WINDOW_SIZE),
            target_conn_window: conn_win,
            in_flight_data: 0,
            last_processed_id: StreamId.zero(),
            next_stream_id: first_remote,
            max_stream_id: StreamId.max(),
            pending_accept: StreamQueue.new(),
            pending_window_updates: StreamQueue.new(),
            pending_conn_window_update: 0,
            is_push_enabled: push_en,
            is_extended_connect_enabled: ext_conn,
            peer: peer_kind,
        };
    }

    /// Returns the highest remotely-initiated stream ID processed so far.
    pub fn lastProcessedId(): StreamId {
        return _.last_processed_id;
    }

    /// Updates the connection target receive window size and queues a `WINDOW_UPDATE` if increased.
    pub fn setTargetConnectionWindow(*_, target: WindowSize): ProtoError? {
        if (target > MAX_WINDOW_SIZE) {
            return protoErrConn(REASON_FLOW_CONTROL_ERROR, "target connection window exceeds MAX_WINDOW_SIZE");
        }
        if (target > _.target_conn_window) {
            const delta = target - _.target_conn_window;
            _.pending_conn_window_update += delta;
        }
        _.target_conn_window = target;
        return null;
    }

    /// Releases `sz` bytes of received connection capacity and schedules a `WINDOW_UPDATE` when threshold met.
    pub fn releaseConnectionCapacity(*_, sz: WindowSize) {
        if (_.in_flight_data >= sz) {
            _.in_flight_data -= sz;
        } else {
            _.in_flight_data = 0;
        }
        const cur_win = _.flow.windowSize();
        const desired = _.target_conn_window as i64;
        if (cur_win + (_.pending_conn_window_update as i64) < desired) {
            const deficit = (desired - cur_win - (_.pending_conn_window_update as i64)) as WindowSize;
            // Send WINDOW_UPDATE once at least half the target window is reclaimable.
            if (deficit >= (_.target_conn_window / 2) || deficit >= sz) {
                _.pending_conn_window_update += sz;
            }
        }
    }

    /// Releases `sz` bytes of received stream capacity and queues a stream `WINDOW_UPDATE` if needed.
    pub fn releaseStreamCapacity(*_, store: *Store, key: StreamKey, sz: WindowSize): UserError? {
        if (!key.valid || key.index >= STREAM_STORE_CAP || !store.slab[key.index].occupied) {
            return UserError.InactiveStreamId;
        }
        if (sz > store.slab[key.index].in_flight_recv_data) {
            return UserError.ReleaseCapacityTooBig;
        }
        store.slab[key.index].in_flight_recv_data -= sz;
        if (_ := store.slab[key.index].recv_flow.assignCapacity(sz)) {
            return UserError.ReleaseCapacityTooBig;
        }
        * = _.pending_window_updates.push(key);
        _.releaseConnectionCapacity(sz);
        return null;
    }

    /// Opens or looks up a stream for an incoming `HEADERS` frame and validates RFC 9113 rules.
    pub fn recvHeaders(*_, store: *Store, counts: *Counts, frame: Headers): RecvResult {
        const sid = frame.streamId();
        if (sid.isZero()) {
            return RecvResult.connErr(protoErrConn(REASON_PROTOCOL_ERROR, "HEADERS on stream 0"));
        }

        // Check whether this stream already exists.
        if (existing_key := store.findKey(sid)) {
            const idx = existing_key.index;
            if (store.slab[idx].state.isRecvClosed()) {
                return RecvResult.connErr(protoErrConn(REASON_STREAM_CLOSED, "HEADERS on closed stream"));
            }
            // Trailers or response headers on an existing stream.
            const is_trailers = store.slab[idx].state.isRecvStreaming();
            if (is_trailers) {
                if (!frame.header_block.pseudo.isEmpty()) {
                    return RecvResult.reset(sid, REASON_PROTOCOL_ERROR);
                }
                if (!frame.isEndStream()) {
                    return RecvResult.reset(sid, REASON_PROTOCOL_ERROR);
                }
                if (!store.slab[idx].content_length.isComplete()) {
                    return RecvResult.reset(sid, REASON_PROTOCOL_ERROR);
                }
                store.slab[idx].recv_trailers = frame;
                store.slab[idx].state.recvClose();
                * = store.slab[idx].pending_recv.pushBack(BufferedEvent{
                    kind: BufferedEventKind.Trailers,
                    data: "",
                    end_stream: true,
                    reason: REASON_NO_ERROR,
                });
                return RecvResult.ok();
            }

            // Response headers on a client-initiated or reserved stream.
            if (err := store.slab[idx].state.recvOpen(sid, frame.isEndStream(), frame.isInformational())) {
                return RecvResult.connErr(err);
            }
            if (!frame.isInformational()) {
                store.slab[idx].recv_headers = frame;
                if (cl_str := frame.header_block.fields.get("content-length")) {
                    if (cl_val := parseU64(cl_str)) {
                        store.slab[idx].content_length = ContentLength.withLen(cl_val);
                    }
                }
                * = store.slab[idx].pending_recv.pushBack(BufferedEvent{
                    kind: BufferedEventKind.Headers,
                    data: "",
                    end_stream: frame.isEndStream(),
                    reason: REASON_NO_ERROR,
                });
            }
            return RecvResult.ok();
        }

        // New stream initiated by remote peer.
        if (!_.peer.isRemoteInit(sid)) {
            return RecvResult.connErr(protoErrConn(REASON_PROTOCOL_ERROR, "HEADERS with invalid peer stream ID parity"));
        }
        if (sid.lt(_.next_stream_id)) {
            return RecvResult.connErr(protoErrConn(REASON_STREAM_CLOSED, "HEADERS on already-closed stream ID"));
        }
        if (sid.gt(_.max_stream_id)) {
            return RecvResult.reset(sid, REASON_REFUSED_STREAM);
        }
        if (!counts.canIncNumRecvStreams()) {
            return RecvResult.reset(sid, REASON_REFUSED_STREAM);
        }
        if (frame.isOverSize()) {
            return RecvResult.reset(sid, REASON_REFUSED_STREAM);
        }

        // Advance last_processed_id and next_stream_id.
        _.last_processed_id = sid;
        const nxt = sid.nextId();
        if (nxt.ok) {
            _.next_stream_id = nxt.stream_id;
        }

        if (new_key := store.insert(sid, DEFAULT_INITIAL_WINDOW_SIZE, _.init_window_sz)) {
            const idx = new_key.index;
            if (err := store.slab[idx].state.recvOpen(sid, frame.isEndStream(), frame.isInformational())) {
                return RecvResult.connErr(err);
            }
            counts.incNumRecvStreams();
            store.slab[idx].is_counted = true;
            store.slab[idx].recv_headers = frame;

            if (frame.header_block.pseudo.isHeadMethod()) {
                store.slab[idx].content_length = ContentLength.head();
            } else if (cl_str := frame.header_block.fields.get("content-length")) {
                if (cl_val := parseU64(cl_str)) {
                    store.slab[idx].content_length = ContentLength.withLen(cl_val);
                }
            }

            if (_.pending_accept.push(new_key)) {
                store.slab[idx].is_pending_accept = true;
            }
            return RecvResult.ok();
        }

        return RecvResult.reset(sid, REASON_REFUSED_STREAM);
    }

    /// Processes an incoming `DATA` frame, updating connection + stream flow control and content-length.
    pub fn recvData(*_, store: *Store, frame: Data): RecvResult {
        const sid = frame.streamId();
        const flow_len = frame.flowControlledLen() as WindowSize;

        // Connection-level flow control ALWAYS applies even if stream is closed/reset (RFC 9113 §6.9).
        if (flow_len > 0) {
            if (err := _.flow.recvData(flow_len)) {
                return RecvResult.connErr(err);
            }
            _.in_flight_data += flow_len;
        }

        if (key := store.findKey(sid)) {
            const idx = key.index;
            if (!store.slab[idx].state.isRecvStreaming()) {
                // Release connection window for ignored DATA on closed stream.
                _.releaseConnectionCapacity(flow_len);
                if (store.slab[idx].state.isReset()) {
                    return RecvResult.ok();
                }
                return RecvResult.connErr(protoErrConn(REASON_STREAM_CLOSED, "DATA received on closed stream"));
            }

            if (flow_len > 0) {
                if (err := store.slab[idx].recv_flow.recvData(flow_len)) {
                    return RecvResult.reset(sid, REASON_FLOW_CONTROL_ERROR);
                }
                store.slab[idx].in_flight_recv_data += flow_len;
            }

            const body_len = frame.payload().len as u64;
            if (!store.slab[idx].content_length.consume(body_len)) {
                return RecvResult.reset(sid, REASON_PROTOCOL_ERROR);
            }
            if (frame.isEndStream() && !store.slab[idx].content_length.isComplete()) {
                return RecvResult.reset(sid, REASON_PROTOCOL_ERROR);
            }

            * = store.slab[idx].pending_recv.pushBack(BufferedEvent{
                kind: BufferedEventKind.Data,
                data: frame.payload(),
                end_stream: frame.isEndStream(),
                reason: REASON_NO_ERROR,
            });

            if (frame.isEndStream()) {
                store.slab[idx].state.recvClose();
            }
            return RecvResult.ok();
        }

        _.releaseConnectionCapacity(flow_len);
        if (sid.le(_.last_processed_id)) {
            return RecvResult.ok();
        }
        return RecvResult.connErr(protoErrConn(REASON_PROTOCOL_ERROR, "DATA on idle stream"));
    }

    /// Processes an incoming `RST_STREAM` frame, including rapid-reset flood protection.
    pub fn recvReset(*_, store: *Store, counts: *Counts, frame: Reset): RecvResult {
        const sid = frame.streamId();
        if (counts.recordRemoteReset()) {
            return RecvResult.connErr(protoErrConn(REASON_ENHANCE_YOUR_CALM, "too many remote RST_STREAM frames"));
        }
        if (key := store.findKey(sid)) {
            const idx = key.index;
            const was_counted = store.slab[idx].is_counted;
            store.slab[idx].state.setReset(frame.reason(), Initiator.Remote);
            store.slab[idx].is_counted = false;
            if (was_counted) {
                if (_.peer.isRemoteInit(sid)) {
                    counts.decNumRecvStreams();
                } else {
                    counts.decNumSendStreams();
                }
            }
            * = store.slab[idx].pending_recv.pushBack(BufferedEvent{
                kind: BufferedEventKind.Reset,
                data: "",
                end_stream: true,
                reason: frame.reason(),
            });
            return RecvResult.ok();
        }
        if (sid.gt(_.last_processed_id) && _.peer.isRemoteInit(sid)) {
            return RecvResult.connErr(protoErrConn(REASON_PROTOCOL_ERROR, "RST_STREAM on idle stream"));
        }
        return RecvResult.ok();
    }

    /// Processes an incoming `PUSH_PROMISE` frame (client-only when `SETTINGS_ENABLE_PUSH == 1`).
    pub fn recvPushPromise(*_, store: *Store, frame: PushPromise): RecvResult {
        if (_.peer.isServer() || !_.is_push_enabled) {
            return RecvResult.connErr(protoErrConn(REASON_PROTOCOL_ERROR, "PUSH_PROMISE received when push disabled"));
        }
        const promised = frame.promisedId();
        if (!promised.isServerInitiated() || promised.lt(_.next_stream_id)) {
            return RecvResult.connErr(protoErrConn(REASON_PROTOCOL_ERROR, "invalid PUSH_PROMISE promised stream ID"));
        }
        _.last_processed_id = promised;
        const nxt = promised.nextId();
        if (nxt.ok) {
            _.next_stream_id = nxt.stream_id;
        }
        if (pkey := store.insert(promised, DEFAULT_INITIAL_WINDOW_SIZE, _.init_window_sz)) {
            const idx = pkey.index;
            if (err := store.slab[idx].state.reserveRemote()) {
                return RecvResult.connErr(err);
            }
            store.slab[idx].is_pushed = true;
            store.slab[idx].pushed_parent_id = frame.streamId();
            return RecvResult.ok();
        }
        return RecvResult.reset(promised, REASON_REFUSED_STREAM);
    }

    /// Records a received remote `GOAWAY` frame, capping `max_stream_id`.
    pub fn recvGoAway(*_, frame: GoAway) {
        if (frame.lastStreamId().lt(_.max_stream_id)) {
            _.max_stream_id = frame.lastStreamId();
        }
    }

    /// Flushes any pending connection-level and stream-level `WINDOW_UPDATE` frames into `codec`.
    pub fn sendPendingWindowUpdates(*_, store: *Store, codec: *Codec): usize {
        let sent: usize = 0;
        if (_.pending_conn_window_update > 0) {
            const inc = _.pending_conn_window_update;
            const wu = WindowUpdate.new(StreamId.zero(), inc);
            if (_ := framedWriteBufferWindowUpdate(&codec.writer, wu)) {
                return sent;
            }
            * = _.flow.incWindow(inc);
            _.pending_conn_window_update = 0;
            sent += 1;
        }
        while (!_.pending_window_updates.isEmpty()) {
            if (k := _.pending_window_updates.pop()) {
                if (!store.slab[k.index].occupied || store.slab[k.index].state.isRecvClosed()) {
                    continue;
                }
                const unclaimed = store.slab[k.index].recv_flow.unclaimedCapacity();
                if (unclaimed > 0) {
                    const wu = WindowUpdate.new(store.slab[k.index].id, unclaimed);
                    if (_ := framedWriteBufferWindowUpdate(&codec.writer, wu)) {
                        * = _.pending_window_updates.push(k);
                        return sent;
                    }
                    * = store.slab[k.index].recv_flow.incWindow(unclaimed);
                    sent += 1;
                }
            }
        }
        return sent;
    }

    /// Pops the next incoming stream from `pending_accept` (for `Server::accept()`).
    pub fn nextAccept(*_, store: *Store): StreamKey? {
        while (!_.pending_accept.isEmpty()) {
            if (k := _.pending_accept.pop()) {
                store.slab[k.index].is_pending_accept = false;
                if (store.slab[k.index].occupied) {
                    return k;
                }
            }
        }
        return null;
    }
}
