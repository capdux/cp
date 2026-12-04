// Source: crates.io/h2 (https://github.com/hyperium/h2)
// Public HTTP/2 shared stream and control handles:
// `SendStream`, `RecvStream`, `FlowControl`, `PingPong`, `Ping`, `Pong`.
// Mirrors `h2::share` (`src/share.rs`).

import {
    Reason,
    REASON_CANCEL,
    REASON_NO_ERROR,
    StreamId,
} from "./frame_core.cp";
import {
    Headers,
    Pseudo,
} from "./frame_headers.cp";
import {
    H2Error,
    Initiator,
    UserError,
} from "./error.cp";
import { HeaderMap } from "./hpack_header.cp";
import {
    PING_USER_PAYLOAD,
    PingPayload,
} from "./frame_control.cp";
import { WindowSize } from "./proto_control.cp";
import {
    BufferedEvent,
    BufferedEventKind,
} from "./proto_streams_core.cp";
import {
    STREAM_STORE_CAP,
    StreamKey,
} from "./proto_streams_store.cp";
import {
    OpaqueStreamRef,
    ProtoConnection,
} from "./proto_streams.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;
/// Compile-time feature gate mirroring Cargo `stream` feature.
const FEATURE_STREAM: bool = true;

/// Handle to send body `DATA` frames, trailers, or `RST_STREAM` on an HTTP/2 stream (`h2::SendStream`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SendStream {
    /// Internal stream reference pointing into a [`ProtoConnection`].
    pub inner: OpaqueStreamRef = OpaqueStreamRef{ key: StreamKey{ index: 0, valid: false }, stream_id: StreamId{ raw: 0 } };
    /// True once `END_STREAM` or `RST_STREAM` has been sent via this handle.
    pub is_closed: bool = false;

    /// Creates a `SendStream` handle from an [`OpaqueStreamRef`].
    pub static fn fromRef(stream_ref: OpaqueStreamRef): SendStream {
        return SendStream{
            inner: stream_ref,
            is_closed: false,
        };
    }

    /// Returns the HTTP/2 [`StreamId`] associated with this send stream.
    pub fn streamId(): StreamId {
        return _.inner.stream_id;
    }

    /// Requests `cap_bytes` bytes of outgoing send flow-control capacity.
    pub fn reserveCapacity(*_, conn: *ProtoConnection, cap_bytes: usize) {
        if (_.is_closed || !_.inner.isValid()) {
            return;
        }
        conn.streams.reserveCapacity(_.inner.key, cap_bytes as WindowSize);
    }

    /// Returns the currently available outgoing send capacity in bytes.
    pub fn capacity(conn: *ProtoConnection): usize {
        if (_.is_closed || !_.inner.isValid()) {
            return 0;
        }
        const idx = _.inner.key.index;
        if (idx >= STREAM_STORE_CAP || !conn.streams.store.slab[idx].occupied) {
            return 0;
        }
        return conn.streams.store.slab[idx].sendCapacity() as usize;
    }

    /// Sends a single `DATA` frame payload on this stream.
    ///
    /// Set `end_of_stream = true` if no further `DATA` or trailers will be sent.
    pub fn sendData(*_, conn: *ProtoConnection, data: []const u8, end_of_stream: bool): H2Error? {
        if (_.is_closed || !_.inner.isValid()) {
            return H2Error.fromUser(UserError.InactiveStreamId);
        }
        if (err := conn.streams.sendData(_.inner.key, data, end_of_stream)) {
            return H2Error.fromUser(err);
        }
        if (end_of_stream) {
            _.is_closed = true;
        }
        return null;
    }

    /// Sends trailing HTTP headers on this stream, implicitly setting `END_STREAM`.
    pub fn sendTrailers(*_, conn: *ProtoConnection, trailers: HeaderMap): H2Error? {
        if (_.is_closed || !_.inner.isValid()) {
            return H2Error.fromUser(UserError.InactiveStreamId);
        }
        const frame = Headers.trailers(_.inner.stream_id, trailers);
        if (err := conn.streams.sendTrailers(_.inner.key, frame)) {
            return H2Error.fromUser(err);
        }
        _.is_closed = true;
        return null;
    }

    /// Immediately terminates the stream by sending a `RST_STREAM` frame with `reason`.
    pub fn sendReset(*_, conn: *ProtoConnection, reason: Reason) {
        if (!_.inner.isValid()) {
            return;
        }
        conn.streams.sendReset(_.inner.key, reason, Initiator.User);
        _.is_closed = true;
    }

    /// Polls whether the remote peer has reset this stream, returning its [`Reason`] if reset.
    pub fn pollReset(conn: *ProtoConnection): Reason? {
        if (!_.inner.isValid()) {
            return null;
        }
        const idx = _.inner.key.index;
        if (idx >= STREAM_STORE_CAP || !conn.streams.store.slab[idx].occupied) {
            return null;
        }
        if (conn.streams.store.slab[idx].state.isReset()) {
            return conn.streams.store.slab[idx].state.close_reason;
        }
        return null;
    }
}

/// Flow-control capacity release handle associated with a [`RecvStream`] (`h2::FlowControl`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FlowControlHandle {
    /// Internal stream reference.
    pub inner: OpaqueStreamRef = OpaqueStreamRef{ key: StreamKey{ index: 0, valid: false }, stream_id: StreamId{ raw: 0 } };

    /// Creates a `FlowControlHandle` for `stream_ref`.
    pub static fn fromRef(stream_ref: OpaqueStreamRef): FlowControlHandle {
        return FlowControlHandle{ inner: stream_ref };
    }

    /// Returns the number of bytes currently available in the stream's receive window.
    pub fn availableCapacity(conn: *ProtoConnection): usize {
        if (!_.inner.isValid()) {
            return 0;
        }
        const idx = _.inner.key.index;
        if (idx >= STREAM_STORE_CAP || !conn.streams.store.slab[idx].occupied) {
            return 0;
        }
        return conn.streams.store.slab[idx].recvCapacity() as usize;
    }

    /// Returns the number of bytes currently held by the application (not yet released).
    pub fn usedCapacity(conn: *ProtoConnection): usize {
        if (!_.inner.isValid()) {
            return 0;
        }
        const idx = _.inner.key.index;
        if (idx >= STREAM_STORE_CAP || !conn.streams.store.slab[idx].occupied) {
            return 0;
        }
        return conn.streams.store.slab[idx].in_flight_recv_data as usize;
    }

    /// Releases `sz` bytes of receive capacity back to the HTTP/2 connection & stream flow-control windows.
    pub fn releaseCapacity(*_, conn: *ProtoConnection, sz: usize): H2Error? {
        if (!_.inner.isValid()) {
            return H2Error.fromUser(UserError.InactiveStreamId);
        }
        if (err := conn.streams.releaseCapacity(_.inner.key, sz as WindowSize)) {
            return H2Error.fromUser(err);
        }
        return null;
    }
}

/// Result of polling the next body chunk from a [`RecvStream`].
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct RecvDataChunk {
    /// Received `DATA` bytes (empty when `is_end_stream` or `err != null`).
    pub data: []const u8 = "";
    /// True if this chunk was present (false when stream ended or pending).
    pub has_data: bool = false;
    /// True if the stream reached `END_STREAM`.
    pub is_end_stream: bool = false;
    /// Optional stream or connection error.
    pub err: H2Error? = null;
}

/// Handle to receive body `DATA` frames and trailers from an HTTP/2 stream (`h2::RecvStream`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RecvStream {
    /// Internal stream reference.
    pub inner: OpaqueStreamRef = OpaqueStreamRef{ key: StreamKey{ index: 0, valid: false }, stream_id: StreamId{ raw: 0 } };
    /// Associated receive flow-control handle.
    pub flow_control: FlowControlHandle = FlowControlHandle{ inner: OpaqueStreamRef{ key: StreamKey{ index: 0, valid: false }, stream_id: StreamId{ raw: 0 } } };
    /// True once `END_STREAM` has been observed on this stream.
    pub end_stream_seen: bool = false;

    /// Creates a `RecvStream` handle from an [`OpaqueStreamRef`].
    pub static fn fromRef(stream_ref: OpaqueStreamRef): RecvStream {
        return RecvStream{
            inner: stream_ref,
            flow_control: FlowControlHandle.fromRef(stream_ref),
            end_stream_seen: false,
        };
    }

    /// Returns the HTTP/2 [`StreamId`] of this receive stream.
    pub fn streamId(): StreamId {
        return _.inner.stream_id;
    }

    /// Returns true if the remote peer has closed its send half (`END_STREAM` received).
    pub fn isEndStream(conn: *ProtoConnection): bool {
        if (_.end_stream_seen || !_.inner.isValid()) {
            return true;
        }
        const idx = _.inner.key.index;
        if (idx >= STREAM_STORE_CAP || !conn.streams.store.slab[idx].occupied) {
            return true;
        }
        return conn.streams.store.slab[idx].state.isRecvClosed()
            && conn.streams.store.slab[idx].pending_recv.isEmpty();
    }

    /// Polls the next `DATA` frame payload from this receive stream.
    pub fn pollData(*_, conn: *ProtoConnection): RecvDataChunk {
        if (!_.inner.isValid()) {
            return RecvDataChunk{
                data: "",
                has_data: false,
                is_end_stream: true,
                err: null,
            };
        }
        if (ev := conn.streams.pollStreamEvent(_.inner.key)) {
            match (ev.kind) {
                BufferedEventKind.Data => {
                    if (ev.end_stream) {
                        _.end_stream_seen = true;
                    }
                    return RecvDataChunk{
                        data: ev.data,
                        has_data: true,
                        is_end_stream: ev.end_stream,
                        err: null,
                    };
                }
                BufferedEventKind.Reset => {
                    _.end_stream_seen = true;
                    return RecvDataChunk{
                        data: "",
                        has_data: false,
                        is_end_stream: true,
                        err: H2Error.fromReason(ev.reason),
                    };
                }
                BufferedEventKind.Trailers => {
                    _.end_stream_seen = true;
                    return RecvDataChunk{
                        data: "",
                        has_data: false,
                        is_end_stream: true,
                        err: null,
                    };
                }
                else => {}
            }
        }
        return RecvDataChunk{
            data: "",
            has_data: false,
            is_end_stream: _.end_stream_seen,
            err: null,
        };
    }

    /// Returns the received trailing headers (`HeaderMap`), if any were received.
    pub fn trailers(conn: *ProtoConnection): HeaderMap? {
        if (!_.inner.isValid()) {
            return null;
        }
        const idx = _.inner.key.index;
        if (idx >= STREAM_STORE_CAP || !conn.streams.store.slab[idx].occupied) {
            return null;
        }
        if (t := conn.streams.store.slab[idx].recv_trailers) {
            return t.header_block.fields;
        }
        return null;
    }

    /// Releases `sz` bytes of received flow-control capacity back to the peer.
    pub fn releaseCapacity(*_, conn: *ProtoConnection, sz: usize): H2Error? {
        return _.flow_control.releaseCapacity(conn, sz);
    }

    /// Stream-feature helper returning `pollData` (`@cfg(FEATURE_STREAM)`).
    @cfg(FEATURE_STREAM)
    pub fn nextChunk(*_, conn: *ProtoConnection): RecvDataChunk {
        return _.pollData(conn);
    }
}

/// Opaque user-initiated HTTP/2 PING token (`h2::Ping`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UserPing {
    /// 8-byte opaque PING payload.
    pub payload: PingPayload = [0x3b, 0x7c, 0xdb, 0x7a, 0x0b, 0x87, 0x16, 0xb4];

    /// Creates a new opaque user `Ping` using the default `PING_USER_PAYLOAD`.
    pub static fn opaquePing(): UserPing {
        return UserPing{ payload: PING_USER_PAYLOAD };
    }

    /// Creates a user `Ping` with custom 8-byte payload.
    pub static fn withPayload(data: PingPayload): UserPing {
        return UserPing{ payload: data };
    }
}

/// Received HTTP/2 PONG response (`h2::Pong`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Pong {
    /// Echoed 8-byte payload.
    pub payload: PingPayload = [0, 0, 0, 0, 0, 0, 0, 0];

    /// Creates a `Pong` from an 8-byte payload.
    pub static fn fromPayload(data: PingPayload): Pong {
        return Pong{ payload: data };
    }
}

/// Public handle for sending HTTP/2 `PING` frames and polling for `PONG` responses (`h2::PingPong`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PingPongHandle {
    /// Marker indicating whether this handle is active.
    pub active: bool = true;

    /// Creates a new `PingPongHandle`.
    pub static fn new(): PingPongHandle {
        return PingPongHandle{ active: true };
    }

    /// Queues a user `PING` frame on `conn`.
    pub fn sendPing(*_, conn: *ProtoConnection, ping: UserPing): H2Error? {
        if (err := conn.ping_pong.sendUserPing(ping.payload)) {
            return H2Error.fromUser(err);
        }
        return null;
    }

    /// Polls for a matching `PONG` response on `conn`.
    pub fn pollPong(*_, conn: *ProtoConnection): Pong? {
        if (p := conn.ping_pong.pollUserPong()) {
            return Pong.fromPayload(p);
        }
        return null;
    }
}
