// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 outgoing stream opening, HEADERS/DATA/TRAILERS/PUSH_PROMISE/RST_STREAM sending.
// Mirrors `h2::proto::streams::send`.

import {
    Reason,
    REASON_CANCEL,
    REASON_NO_ERROR,
    REASON_PROTOCOL_ERROR,
    StreamId,
} from "./frame_core.cp";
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
    ProtoError,
    UserError,
} from "./error.cp";
import {
    Codec,
    framedWriteBufferPushPromise,
} from "./codec_framed_write.cp";
import {
    Config,
    PeerKind,
    WindowSize,
} from "./proto_control.cp";
import {
    Counts,
} from "./proto_streams_core.cp";
import {
    STREAM_STORE_CAP,
    Store,
    StreamKey,
} from "./proto_streams_store.cp";
import { Prioritize } from "./proto_streams_prioritize.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Result of opening a new locally-initiated stream (`Send.open`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct OpenStreamResult {
    /// Allocated stream key when `ok` is true.
    pub key: StreamKey = StreamKey{ index: 0, valid: false };
    /// Allocated 31-bit stream ID when `ok` is true.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// True if stream allocation succeeded.
    pub ok: bool = false;
    /// User error when `ok` is false.
    pub err: UserError = UserError.Rejected;
}

/// Outgoing stream initiator & sender (`proto::streams::Send`).
@[Copy, Clone, Debug]
pub struct Send {
    /// Next stream ID to allocate for locally-initiated streams (`1, 3, 5...` or `2, 4, 6...`).
    pub next_stream_id: StreamId = StreamId{ raw: 1 };
    /// True once `next_stream_id` has overflowed `StreamId::MAX`.
    pub stream_id_overflowed: bool = false;
    /// Highest stream ID accepted by the remote peer (lowered on incoming `GOAWAY`).
    pub max_stream_id: StreamId = StreamId{ raw: 0x7FFF_FFFF };
    /// Peer's `SETTINGS_ENABLE_PUSH` value (must be true for server to send `PUSH_PROMISE`).
    pub is_push_enabled: bool = true;
    /// Peer's `SETTINGS_ENABLE_CONNECT_PROTOCOL` value (RFC 8441).
    pub is_extended_connect_enabled: bool = false;
    /// Outgoing frame prioritizer & flow-control scheduler.
    pub prioritize: Prioritize;
    /// Local peer role (`Client` or `Server`).
    pub peer: PeerKind = PeerKind.Client;

    /// Creates a new `Send` coordinator for `peer_kind` and `config`.
    pub static fn new(peer_kind: PeerKind, config: Config): Send {
        return Send{
            next_stream_id: config.next_stream_id,
            stream_id_overflowed: false,
            max_stream_id: StreamId.max(),
            is_push_enabled: true,
            is_extended_connect_enabled: false,
            prioritize: Prioritize.new(config),
            peer: peer_kind,
        };
    }

    /// Returns the next stream ID that will be allocated.
    pub fn nextStreamId(): StreamId {
        return _.next_stream_id;
    }

    /// Allocates and registers a new locally-initiated stream in `store`.
    pub fn open(*_, store: *Store, counts: *Counts, init_recv_win: WindowSize): OpenStreamResult {
        if (_.stream_id_overflowed) {
            return OpenStreamResult{
                key: StreamKey.none(),
                stream_id: StreamId.zero(),
                ok: false,
                err: UserError.OverflowedStreamId,
            };
        }
        const sid = _.next_stream_id;
        if (sid.gt(_.max_stream_id)) {
            return OpenStreamResult{
                key: StreamKey.none(),
                stream_id: StreamId.zero(),
                ok: false,
                err: UserError.Rejected,
            };
        }

        if (key := store.insert(sid, _.prioritize.init_window_size, init_recv_win)) {
            const nxt = sid.nextId();
            if (nxt.ok) {
                _.next_stream_id = nxt.stream_id;
            } else {
                _.stream_id_overflowed = true;
            }
            if (counts.canIncNumSendStreams()) {
                counts.incNumSendStreams();
                store.slab[key.index].is_counted = true;
            } else {
                _.prioritize.queueOpen(store, key, counts);
            }
            return OpenStreamResult{
                key: key,
                stream_id: sid,
                ok: true,
                err: UserError.Rejected,
            };
        }

        return OpenStreamResult{
            key: StreamKey.none(),
            stream_id: StreamId.zero(),
            ok: false,
            err: UserError.Rejected,
        };
    }

    /// Sends initial or response `HEADERS` on `key`.
    pub fn sendHeaders(*_, store: *Store, key: StreamKey, frame: Headers): UserError? {
        if (!key.valid || key.index >= STREAM_STORE_CAP || !store.slab[key.index].occupied) {
            return UserError.InactiveStreamId;
        }
        if (_ := store.slab[key.index].state.sendOpen(frame.isEndStream(), frame.isInformational())) {
            return UserError.UnexpectedFrameType;
        }
        _.prioritize.queueHeaders(store, key, frame);
        return null;
    }

    /// Sends trailing `HEADERS` (with `END_STREAM`) on `key`.
    pub fn sendTrailers(*_, store: *Store, key: StreamKey, frame: Headers): UserError? {
        if (!key.valid || key.index >= STREAM_STORE_CAP || !store.slab[key.index].occupied) {
            return UserError.InactiveStreamId;
        }
        if (!store.slab[key.index].state.isSendStreaming()) {
            return UserError.UnexpectedFrameType;
        }
        _.prioritize.queueTrailers(store, key, frame);
        return null;
    }

    /// Sends a `DATA` payload slice on `key` (optionally setting `END_STREAM`).
    pub fn sendData(*_, store: *Store, key: StreamKey, payload: []const u8, end_stream: bool): UserError? {
        if (!key.valid || key.index >= STREAM_STORE_CAP || !store.slab[key.index].occupied) {
            return UserError.InactiveStreamId;
        }
        if (!store.slab[key.index].state.isSendStreaming()) {
            return UserError.UnexpectedFrameType;
        }
        return _.prioritize.queueData(store, key, payload, end_stream);
    }

    /// Sends a `RST_STREAM` frame on `key` with `reason` and `initiator`.
    pub fn sendReset(*_, store: *Store, counts: *Counts, key: StreamKey, reason: Reason, init: Initiator) {
        if (!key.valid || key.index >= STREAM_STORE_CAP || !store.slab[key.index].occupied) {
            return;
        }
        if (store.slab[key.index].state.isReset()) {
            return;
        }
        const sid = store.slab[key.index].id;
        const was_counted = store.slab[key.index].is_counted;
        store.slab[key.index].state.setReset(reason, init);
        store.slab[key.index].is_counted = false;
        if (was_counted) {
            if (_.peer.isLocalInit(sid)) {
                counts.decNumSendStreams();
            } else {
                counts.decNumRecvStreams();
            }
        }
        counts.num_local_reset_streams += 1;
        _.prioritize.queueReset(store, key, reason);
    }

    /// Sends a `PUSH_PROMISE` frame (server-only) reserving a new even stream ID.
    pub fn sendPushPromise(*_, store: *Store, codec: *Codec, parent_key: StreamKey, frame: PushPromise, init_recv_win: WindowSize): OpenStreamResult {
        if (!_.peer.isServer() || !_.is_push_enabled) {
            return OpenStreamResult{
                key: StreamKey.none(),
                stream_id: StreamId.zero(),
                ok: false,
                err: UserError.PeerDisabledServerPush,
            };
        }
        if (!parent_key.valid || parent_key.index >= STREAM_STORE_CAP || !store.slab[parent_key.index].occupied) {
            return OpenStreamResult{
                key: StreamKey.none(),
                stream_id: StreamId.zero(),
                ok: false,
                err: UserError.InactiveStreamId,
            };
        }
        if (_.stream_id_overflowed) {
            return OpenStreamResult{
                key: StreamKey.none(),
                stream_id: StreamId.zero(),
                ok: false,
                err: UserError.OverflowedStreamId,
            };
        }
        const promised_id = _.next_stream_id;
        const nxt = promised_id.nextId();
        if (nxt.ok) {
            _.next_stream_id = nxt.stream_id;
        } else {
            _.stream_id_overflowed = true;
        }

        if (pkey := store.insert(promised_id, _.prioritize.init_window_size, init_recv_win)) {
            * = store.slab[pkey.index].state.reserveLocal();
            store.slab[pkey.index].is_pushed = true;
            store.slab[pkey.index].pushed_parent_id = store.slab[parent_key.index].id;
            let pp = frame;
            pp.promised_id = promised_id;
            * = framedWriteBufferPushPromise(&codec.writer, pp);
            return OpenStreamResult{
                key: pkey,
                stream_id: promised_id,
                ok: true,
                err: UserError.Rejected,
            };
        }

        return OpenStreamResult{
            key: StreamKey.none(),
            stream_id: StreamId.zero(),
            ok: false,
            err: UserError.Rejected,
        };
    }

    /// Applies peer `SETTINGS` updates (`max_concurrent_streams`, `enable_push`, `enable_connect_protocol`, `initial_window_size`).
    pub fn applyRemoteSettings(*_, store: *Store, counts: *Counts, settings: Settings): ProtoError? {
        if (mcs := settings.maxConcurrentStreams()) {
            counts.applyRemoteMaxConcurrentStreams(mcs as usize);
        }
        if (push := settings.isPushEnabled()) {
            _.is_push_enabled = push;
        }
        if (ext := settings.isExtendedConnectProtocolEnabled()) {
            _.is_extended_connect_enabled = ext;
        }
        return _.prioritize.applyRemoteSettings(store, settings);
    }

    /// Handles a received remote `GOAWAY` by preventing new streams above `last_stream_id`.
    pub fn recvGoAway(*_, last_stream_id: StreamId) {
        if (last_stream_id.lt(_.max_stream_id)) {
            _.max_stream_id = last_stream_id;
        }
    }

    /// Handles a received connection-level `WINDOW_UPDATE`.
    pub fn recvConnectionWindowUpdate(*_, store: *Store, inc: WindowSize): ProtoError? {
        return _.prioritize.recvConnectionWindowUpdate(store, inc);
    }

    /// Handles a received stream-level `WINDOW_UPDATE`.
    pub fn recvStreamWindowUpdate(*_, store: *Store, sid: StreamId, inc: WindowSize): ProtoError? {
        if (k := store.findKey(sid)) {
            return _.prioritize.recvStreamWindowUpdate(store, k, inc);
        }
        return null;
    }

    /// Requests `capacity` bytes of outgoing send capacity for `key`.
    pub fn reserveCapacity(*_, store: *Store, key: StreamKey, capacity: WindowSize) {
        _.prioritize.reserveCapacity(store, key, capacity);
    }

    /// Flushes queued outgoing frames into `codec`.
    pub fn pollComplete(*_, store: *Store, counts: *Counts, codec: *Codec): usize {
        return _.prioritize.pollComplete(store, counts, codec);
    }
}
