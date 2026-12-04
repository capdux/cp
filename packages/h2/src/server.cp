// Source: crates.io/h2 (https://github.com/hyperium/h2)
// Public HTTP/2 Server API: `Builder`, `Connection`, `SendResponse`, `SendPushedResponse`,
// `ReadPreface`, `handshake`, and migrated `malformed!` macro (`src/server.rs:1667`).

import {
    Reason,
    REASON_NO_ERROR,
    REASON_PROTOCOL_ERROR,
    StreamId,
} from "./frame_core.cp";
import {
    DEFAULT_INITIAL_WINDOW_SIZE,
    DEFAULT_MAX_FRAME_SIZE,
    MAX_INITIAL_WINDOW_SIZE,
    Settings,
} from "./frame_settings.cp";
import {
    Headers,
    Pseudo,
    PushPromise,
} from "./frame_headers.cp";
import {
    H2Error,
    Initiator,
    PollUnit,
    ProtoError,
    Protocol,
    UserError,
    protoErrConn,
} from "./error.cp";
import {
    HeaderMap,
    hpackEqAsciiIgnoreCase,
    hpackEqBytes,
} from "./hpack_header.cp";
import {
    Config,
    PeerKind,
} from "./proto_control.cp";
import {
    STREAM_STORE_CAP,
    StreamKey,
} from "./proto_streams_store.cp";
import {
    OpaqueStreamRef,
    ProtoConnection,
} from "./proto_streams.cp";
import {
    PingPongHandle,
    RecvStream,
    SendStream,
} from "./share.cp";
import {
    CLIENT_CONNECTION_PREFACE,
    HttpRequestHead,
} from "./client.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Length in bytes of the RFC 9113 Section 3.4 client connection preface (`24`).
pub const CLIENT_PREFACE_LEN: usize = 24;

/// Migrated from Rust `macro_rules! malformed!` (`src/server.rs:1667`).
///
/// Constructs a `ProtoError` indicating a malformed incoming HTTP/2 request on `sid`
/// with diagnostic detail `msg`.
pub fn malformedRequest(sid: StreamId, msg: string): ProtoError {
    if (!sid.isZero()) {
        return ProtoError.libraryReset(sid, REASON_PROTOCOL_ERROR);
    }
    return protoErrConn(REASON_PROTOCOL_ERROR, msg);
}

/// Validates an incoming HTTP/2 request's pseudo-headers & regular headers per RFC 9113 Section 8.3.
///
/// Mirrors `h2::server::Peer::convert_poll_message` (`src/server.rs`).
pub fn validateServerRequest(sid: StreamId, pseudo: Pseudo, headers: HeaderMap, ext_connect_enabled: bool): ProtoError? {
    // Responses (`:status`) are illegal in client requests.
    if (_ := pseudo.status) {
        return malformedRequest(sid, "request contains :status pseudo-header");
    }

    // `:method` is mandatory on every HTTP/2 request.
    let method_str: string = "";
    if (m := pseudo.method) {
        if (m.len == 0) {
            return malformedRequest(sid, "empty :method pseudo-header");
        }
        method_str = m;
    } else {
        return malformedRequest(sid, "missing :method pseudo-header");
    }

    const is_connect = hpackEqBytes(method_str, "CONNECT");
    if (is_connect) {
        if (p := pseudo.protocol) {
            if (!ext_connect_enabled || p.isEmpty()) {
                return malformedRequest(sid, "extended CONNECT not enabled or empty :protocol");
            }
            if (_ := pseudo.scheme) {
                // ok
            } else {
                return malformedRequest(sid, "extended CONNECT missing :scheme");
            }
            if (_ := pseudo.path) {
                // ok
            } else {
                return malformedRequest(sid, "extended CONNECT missing :path");
            }
        } else {
            // Standard CONNECT must NOT include :scheme or :path, and MUST include :authority.
            if (_ := pseudo.scheme) {
                return malformedRequest(sid, "CONNECT request must not include :scheme");
            }
            if (_ := pseudo.path) {
                return malformedRequest(sid, "CONNECT request must not include :path");
            }
            if (_ := pseudo.authority) {
                // ok
            } else {
                return malformedRequest(sid, "CONNECT request missing :authority");
            }
        }
    } else {
        if (_ := pseudo.protocol) {
            return malformedRequest(sid, ":protocol only valid on CONNECT requests");
        }
        if (_ := pseudo.scheme) {
            // ok
        } else {
            return malformedRequest(sid, "missing :scheme pseudo-header");
        }
        if (path_val := pseudo.path) {
            if (path_val.len == 0) {
                return malformedRequest(sid, "empty :path pseudo-header");
            }
        } else {
            return malformedRequest(sid, "missing :path pseudo-header");
        }
    }

    // Reject connection-specific headers and invalid `te`.
    let i: usize = 0;
    while (i < headers.count) {
        const name = headers.entries[i].field_name;
        const val = headers.entries[i].field_value;
        if (hpackEqAsciiIgnoreCase(name, "connection")
            || hpackEqAsciiIgnoreCase(name, "keep-alive")
            || hpackEqAsciiIgnoreCase(name, "proxy-connection")
            || hpackEqAsciiIgnoreCase(name, "transfer-encoding")
            || hpackEqAsciiIgnoreCase(name, "upgrade"))
        {
            return malformedRequest(sid, "connection-specific header forbidden in HTTP/2");
        }
        if (hpackEqAsciiIgnoreCase(name, "te") && !hpackEqAsciiIgnoreCase(val, "trailers")) {
            return malformedRequest(sid, "TE header value must be 'trailers'");
        }
        i += 1;
    }

    return null;
}

/// State machine for reading and verifying the 24-byte HTTP/2 client connection preface (`server::ReadPreface`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReadPreface {
    /// Number of client preface bytes matched so far (`0..=24`).
    pub matched: usize = 0;
    /// True once all 24 bytes of `CLIENT_CONNECTION_PREFACE` have been verified.
    pub complete: bool = false;
    /// True if a byte mismatch was detected.
    pub failed: bool = false;

    /// Creates a new `ReadPreface` verifier.
    pub static fn new(): ReadPreface {
        return ReadPreface{
            matched: 0,
            complete: false,
            failed: false,
        };
    }

    /// Consumes leading preface bytes from `src`, returning how many bytes were consumed.
    pub fn consume(*_, src: []const u8): usize {
        if (_.complete || _.failed) {
            return 0;
        }
        let pos: usize = 0;
        while (pos < src.len && _.matched < CLIENT_PREFACE_LEN) {
            if (src[pos] != CLIENT_CONNECTION_PREFACE[_.matched]) {
                _.failed = true;
                return pos;
            }
            _.matched += 1;
            pos += 1;
        }
        if (_.matched == CLIENT_PREFACE_LEN) {
            _.complete = true;
        }
        return pos;
    }
}

/// Builder for configuring an HTTP/2 server connection (`h2::server::Builder`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ServerBuilder {
    /// Underlying connection configuration.
    pub config: Config;

    /// Creates a new `ServerBuilder` with RFC 9113 default settings.
    pub static fn new(): ServerBuilder {
        return ServerBuilder{
            config: Config.defaultServer(),
        };
    }

    /// Sets `SETTINGS_INITIAL_WINDOW_SIZE` for newly accepted streams.
    pub fn initialWindowSize(*_, size: u32) {
        const clamped = if ((size as usize) > MAX_INITIAL_WINDOW_SIZE) (MAX_INITIAL_WINDOW_SIZE as u32) else size;
        _.config.settings.setInitialWindowSize(clamped);
    }

    /// Sets the initial connection-level flow-control window size.
    pub fn initialConnectionWindowSize(*_, size: u32) {
        const clamped = if ((size as usize) > MAX_INITIAL_WINDOW_SIZE) (MAX_INITIAL_WINDOW_SIZE as u32) else size;
        _.config.initial_conn_window_size = clamped;
    }

    /// Sets `SETTINGS_MAX_FRAME_SIZE` (`16,384..=16,777,215`).
    pub fn maxFrameSize(*_, size: u32) {
        * = _.config.settings.setMaxFrameSize(size);
    }

    /// Sets `SETTINGS_MAX_HEADER_LIST_SIZE`.
    pub fn maxHeaderListSize(*_, size: u32) {
        _.config.settings.setMaxHeaderListSize(size);
    }

    /// Sets `SETTINGS_MAX_CONCURRENT_STREAMS` advertised to the client.
    pub fn maxConcurrentStreams(*_, max_val: u32) {
        _.config.settings.setMaxConcurrentStreams(max_val);
    }

    /// Sets `SETTINGS_HEADER_TABLE_SIZE`.
    pub fn headerTableSize(*_, size: u32) {
        _.config.settings.setHeaderTableSize(size);
    }

    /// Enables RFC 8441 Extended CONNECT protocol (`SETTINGS_ENABLE_CONNECT_PROTOCOL = 1`).
    pub fn enableConnectProtocol(*_) {
        _.config.settings.setEnableConnectProtocol(1);
    }

    /// Sets maximum send buffer bytes per stream.
    pub fn maxSendBufferSize(*_, size: usize) {
        _.config.max_send_buffer_size = size;
    }

    /// Sets maximum pending-accept remote reset streams (rapid-reset protection).
    pub fn maxPendingAcceptResetStreams(*_, max_val: usize) {
        _.config.max_pending_accept_reset_streams = max_val;
    }

    /// Creates a [`ServerConnection`] ready to verify the client preface and emit server `SETTINGS`.
    pub fn handshake(): ServerConnection {
        let proto = ProtoConnection.new(PeerKind.Server, _.config);
        * = proto.settings.sendPendingAck(&proto.codec);
        return ServerConnection{
            inner: proto,
            preface: ReadPreface.new(),
        };
    }
}

/// Handle used by a server to send an HTTP/2 response (and optional `PUSH_PROMISE`) on a stream (`h2::server::SendResponse`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SendResponse {
    /// Associated stream reference.
    pub stream_ref: OpaqueStreamRef = OpaqueStreamRef{ key: StreamKey{ index: 0, valid: false }, stream_id: StreamId{ raw: 0 } };
    /// True once final response headers have been sent.
    pub response_sent: bool = false;

    /// Returns the HTTP/2 [`StreamId`] of this request/response stream.
    pub fn streamId(): StreamId {
        return _.stream_ref.stream_id;
    }

    /// Sends an HTTP/2 response (`status`, `headers`) on `conn`, returning a [`SendStream`] for body data.
    pub fn sendResponse(*_, conn: *ServerConnection, status: u16, headers: HeaderMap, end_of_stream: bool): SendResponseResult {
        if (!_.stream_ref.isValid()) {
            return SendResponseResult{
                send_stream: SendStream.fromRef(OpaqueStreamRef.none()),
                ok: false,
                err: H2Error.fromUser(UserError.InactiveStreamId),
            };
        }
        const pseudo = Pseudo.response(status);
        let frame = Headers.new(_.stream_ref.stream_id, pseudo, headers);
        if (end_of_stream) {
            frame.setEndStream();
        }
        if (err := conn.inner.streams.sendResponse(_.stream_ref.key, frame)) {
            return SendResponseResult{
                send_stream: SendStream.fromRef(OpaqueStreamRef.none()),
                ok: false,
                err: H2Error.fromUser(err),
            };
        }
        if (!frame.isInformational()) {
            _.response_sent = true;
        }
        let ss = SendStream.fromRef(_.stream_ref);
        if (end_of_stream) {
            ss.is_closed = true;
        }
        return SendResponseResult{
            send_stream: ss,
            ok: true,
            err: null,
        };
    }

    /// Sends a `PUSH_PROMISE` frame on this stream, reserving a server-initiated stream for `req`.
    pub fn pushRequest(*_, conn: *ServerConnection, req: HttpRequestHead): PushRequestResult {
        if (!_.stream_ref.isValid()) {
            return PushRequestResult{
                pushed: SendPushedResponse{ stream_ref: OpaqueStreamRef.none() },
                ok: false,
                err: H2Error.fromUser(UserError.InactiveStreamId),
            };
        }
        if (!PushPromise.validateMethod(req.method)) {
            return PushRequestResult{
                pushed: SendPushedResponse{ stream_ref: OpaqueStreamRef.none() },
                ok: false,
                err: H2Error.fromUser(UserError.MalformedHeaders),
            };
        }
        const pseudo = Pseudo.request(req.method, req.scheme, req.authority, req.path, req.protocol);
        const pp = PushPromise.new(_.stream_ref.stream_id, StreamId.zero(), pseudo, req.headers);
        const open_res = conn.inner.streams.sendPushPromise(&conn.inner.codec, _.stream_ref.key, pp);
        if (!open_res.ok) {
            return PushRequestResult{
                pushed: SendPushedResponse{ stream_ref: OpaqueStreamRef.none() },
                ok: false,
                err: H2Error.fromUser(open_res.err),
            };
        }
        return PushRequestResult{
            pushed: SendPushedResponse{
                stream_ref: OpaqueStreamRef{
                    key: open_res.key,
                    stream_id: open_res.stream_id,
                },
            },
            ok: true,
            err: null,
        };
    }

    /// Terminates this stream by sending `RST_STREAM` with `reason`.
    pub fn sendReset(*_, conn: *ServerConnection, reason: Reason) {
        if (!_.stream_ref.isValid()) {
            return;
        }
        conn.inner.streams.sendReset(_.stream_ref.key, reason, Initiator.User);
    }

    /// Polls whether the client has reset this stream before response was sent.
    pub fn pollReset(conn: *ServerConnection): Reason? {
        if (_.response_sent || !_.stream_ref.isValid()) {
            return null;
        }
        const idx = _.stream_ref.key.index;
        if (idx >= STREAM_STORE_CAP || !conn.inner.streams.store.slab[idx].occupied) {
            return null;
        }
        if (conn.inner.streams.store.slab[idx].state.isReset()) {
            return conn.inner.streams.store.slab[idx].state.close_reason;
        }
        return null;
    }
}

/// Result of [`SendResponse.sendResponse`].
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SendResponseResult {
    /// Body send stream handle when `ok` is true.
    pub send_stream: SendStream;
    /// True if sending headers succeeded.
    pub ok: bool = false;
    /// Optional error when `ok` is false.
    pub err: H2Error? = null;
}

/// Handle for sending the response to a `PUSH_PROMISE` stream (`h2::server::SendPushedResponse`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SendPushedResponse {
    /// Associated promised stream reference.
    pub stream_ref: OpaqueStreamRef = OpaqueStreamRef{ key: StreamKey{ index: 0, valid: false }, stream_id: StreamId{ raw: 0 } };

    /// Returns the promised stream ID.
    pub fn streamId(): StreamId {
        return _.stream_ref.stream_id;
    }

    /// Sends the pushed HTTP/2 response headers on `conn`.
    pub fn sendResponse(*_, conn: *ServerConnection, status: u16, headers: HeaderMap, end_of_stream: bool): SendResponseResult {
        let sr = SendResponse{ stream_ref: _.stream_ref, response_sent: false };
        return sr.sendResponse(conn, status, headers, end_of_stream);
    }

    /// Resets the promised stream with `reason`.
    pub fn sendReset(*_, conn: *ServerConnection, reason: Reason) {
        if (!_.stream_ref.isValid()) {
            return;
        }
        conn.inner.streams.sendReset(_.stream_ref.key, reason, Initiator.User);
    }
}

/// Result of [`SendResponse.pushRequest`].
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PushRequestResult {
    /// Handle to send the pushed response when `ok` is true.
    pub pushed: SendPushedResponse;
    /// True if `PUSH_PROMISE` succeeded.
    pub ok: bool = false;
    /// Optional error when `ok` is false.
    pub err: H2Error? = null;
}

/// Incoming HTTP/2 request accepted by [`ServerConnection.accept`].
@[Copy, Clone, Debug]
pub struct AcceptedRequest {
    /// Decoded request pseudo-headers and regular headers.
    pub request: HttpRequestHead;
    /// Receive stream handle for reading request body `DATA` and trailers.
    pub body: RecvStream;
    /// Response handle for replying to the client.
    pub respond: SendResponse;
}

/// Server-side HTTP/2 connection driver (`h2::server::Connection`).
@[Copy, Clone, Debug]
pub struct ServerConnection {
    /// Underlying protocol connection state machine.
    pub inner: ProtoConnection;
    /// Client connection preface verifier (`PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n`).
    pub preface: ReadPreface;

    /// Sets the target connection-level flow-control receive window size.
    pub fn setTargetWindowSize(*_, size: u32) {
        * = _.inner.streams.setTargetConnectionWindowSize(size);
    }

    /// Returns a [`PingPongHandle`] for sending HTTP/2 PINGs on this connection.
    pub fn pingPong(): PingPongHandle {
        return PingPongHandle.new();
    }

    /// Ingests incoming transport wire bytes, verifying the client preface first before decoding frames.
    pub fn ingestBytes(*_, data: []const u8): usize {
        let offset: usize = 0;
        if (!_.preface.complete) {
            offset = _.preface.consume(data);
            if (_.preface.failed) {
                _.inner.handleProtoError(protoErrConn(REASON_PROTOCOL_ERROR, "invalid HTTP/2 client preface"));
                return offset;
            }
            if (!_.preface.complete) {
                return offset;
            }
        }
        if (offset < data.len) {
            offset += _.inner.ingestBytes(data[offset..data.len]);
        }
        return offset;
    }

    /// Accepts the next incoming HTTP/2 request from the client, if one is ready.
    pub fn accept(*_): AcceptedRequest? {
        if (sref := _.inner.streams.nextIncoming()) {
            const idx = sref.key.index;
            if (idx >= STREAM_STORE_CAP || !_.inner.streams.store.slab[idx].occupied) {
                return null;
            }
            if (hdrs := _.inner.streams.store.slab[idx].recv_headers) {
                const pseudo = hdrs.header_block.pseudo;
                const fields = hdrs.header_block.fields;
                const ext_en = _.inner.streams.recv.is_extended_connect_enabled;
                if (verr := validateServerRequest(sref.stream_id, pseudo, fields, ext_en)) {
                    _.inner.streams.sendReset(sref.key, REASON_PROTOCOL_ERROR, Initiator.Library);
                    * = verr;
                    return null;
                }
                let method_str: string = "GET";
                if (m := pseudo.method) {
                    method_str = m;
                }
                const req = HttpRequestHead{
                    method: method_str,
                    scheme: pseudo.scheme,
                    authority: pseudo.authority,
                    path: pseudo.path,
                    protocol: pseudo.protocol,
                    headers: fields,
                };
                return AcceptedRequest{
                    request: req,
                    body: RecvStream.fromRef(sref),
                    respond: SendResponse{ stream_ref: sref, response_sent: false },
                };
            }
        }
        return null;
    }

    /// Drives one protocol poll step.
    pub fn poll(*_): PollUnit {
        return _.inner.pollStep();
    }

    /// Flushes queued outgoing wire bytes into `dst`.
    pub fn flushOutbound(*_, dst: []u8): usize {
        return _.inner.flushOutbound(dst);
    }

    /// Initiates a graceful shutdown of the server connection.
    pub fn gracefulShutdown(*_) {
        _.inner.gracefulShutdown();
    }

    /// Initiates an abrupt shutdown of the server connection with `reason`.
    pub fn abruptShutdown(*_, reason: Reason) {
        _.inner.abruptShutdown(reason, "");
    }

    /// Returns the highest client stream ID processed so far.
    pub fn lastProcessedStreamId(): StreamId {
        return _.inner.streams.lastProcessedId();
    }
}

/// Convenience function performing a default server HTTP/2 handshake (`h2::server::handshake`).
pub fn serverHandshake(): ServerConnection {
    let b = ServerBuilder.new();
    return b.handshake();
}
