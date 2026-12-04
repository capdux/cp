// Source: crates.io/h2 (https://github.com/hyperium/h2)
// Public HTTP/2 Client API: `Builder`, `Connection`, `SendRequest`, `ResponseFuture`,
// `Pushed`, `PushedResponseFuture`, and `handshake`.
// Mirrors `h2::client` (`src/client.rs`).

import {
    Reason,
    REASON_NO_ERROR,
    StreamId,
} from "./frame_core.cp";
import {
    DEFAULT_INITIAL_WINDOW_SIZE,
    DEFAULT_MAX_FRAME_SIZE,
    MAX_INITIAL_WINDOW_SIZE,
    MAX_MAX_FRAME_SIZE,
    Settings,
} from "./frame_settings.cp";
import {
    Headers,
    Pseudo,
} from "./frame_headers.cp";
import {
    H2Error,
    PollUnit,
    Protocol,
    UserError,
} from "./error.cp";
import {
    HeaderMap,
    hpackEqAsciiIgnoreCase,
    hpackEqBytes,
} from "./hpack_header.cp";
import {
    framedWriteRawBytes,
} from "./codec_framed_write.cp";
import {
    Config,
    PeerKind,
    WindowSize,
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

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// RFC 9113 Section 3.4 HTTP/2 client connection preface (`"PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n"`, 24 bytes).
pub const CLIENT_CONNECTION_PREFACE: string = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";

/// HTTP/2 client request specification passed to [`SendRequest.sendRequest`].
@[Copy, Clone, Debug]
pub struct HttpRequestHead {
    /// HTTP method (`"GET"`, `"POST"`, `"CONNECT"`, etc.).
    pub method: string = "GET";
    /// URI scheme (`"https"` or `"http"`).
    pub scheme: string? = "https";
    /// URI authority (`"example.com:443"`).
    pub authority: string? = null;
    /// Request path and query (`"/"`, `"/index.html?a=1"`).
    pub path: string? = "/";
    /// Optional RFC 8441 Extended CONNECT `:protocol` pseudo-header.
    pub protocol: Protocol? = null;
    /// Regular HTTP request headers.
    pub headers: HeaderMap;

    /// Creates a minimal HTTP/2 request head (`method`, `scheme`, `authority`, `path`).
    pub static fn new(method: string, scheme: string, authority: string, path: string): HttpRequestHead {
        return HttpRequestHead{
            method: method,
            scheme: scheme,
            authority: authority,
            path: path,
            protocol: null,
            headers: HeaderMap.new(),
        };
    }
}

/// HTTP/2 client response head returned when [`ResponseFuture`] completes.
@[Copy, Clone, Debug]
pub struct HttpResponseHead {
    /// 3-digit HTTP status code (e.g., `200`, `404`).
    pub status: u16 = 200;
    /// Response headers.
    pub headers: HeaderMap;
    /// Receive stream handle for reading response body `DATA` and trailers.
    pub body: RecvStream;
}

/// Validates that `req` obeys RFC 9113 Section 8.2 / 8.3 client request header rules.
///
/// Rejects connection-specific headers (`connection`, `keep-alive`, `proxy-connection`,
/// `transfer-encoding`, `upgrade`) and non-`"trailers"` `te` headers.
pub fn validateClientRequestHeaders(req: HttpRequestHead): UserError? {
    // Non-CONNECT requests must include scheme and path (or authority).
    const is_connect = hpackEqBytes(req.method, "CONNECT");
    if (!is_connect) {
        if (_ := req.scheme) {
            // scheme present
        } else {
            return UserError.MissingUriSchemeAndAuthority;
        }
        if (_ := req.path) {
            // path present
        } else {
            return UserError.MalformedHeaders;
        }
    } else {
        // Regular CONNECT must have authority; Extended CONNECT also has scheme/path/protocol.
        if (_ := req.authority) {
            // authority present
        } else {
            return UserError.MissingUriSchemeAndAuthority;
        }
    }

    let i: usize = 0;
    while (i < req.headers.count) {
        const name = req.headers.entries[i].field_name;
        const val = req.headers.entries[i].field_value;
        if (hpackEqAsciiIgnoreCase(name, "connection")
            || hpackEqAsciiIgnoreCase(name, "keep-alive")
            || hpackEqAsciiIgnoreCase(name, "proxy-connection")
            || hpackEqAsciiIgnoreCase(name, "transfer-encoding")
            || hpackEqAsciiIgnoreCase(name, "upgrade"))
        {
            return UserError.MalformedHeaders;
        }
        if (hpackEqAsciiIgnoreCase(name, "te") && !hpackEqAsciiIgnoreCase(val, "trailers")) {
            return UserError.MalformedHeaders;
        }
        i += 1;
    }
    return null;
}

/// Builder for configuring an HTTP/2 client connection (`h2::client::Builder`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClientBuilder {
    /// Underlying connection configuration.
    pub config: Config;

    /// Creates a new `ClientBuilder` with RFC 9113 default settings.
    pub static fn new(): ClientBuilder {
        return ClientBuilder{
            config: Config.defaultClient(),
        };
    }

    /// Sets `SETTINGS_INITIAL_WINDOW_SIZE` for newly created streams.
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

    /// Sets `SETTINGS_MAX_CONCURRENT_STREAMS` advertised to the server.
    pub fn maxConcurrentStreams(*_, max_val: u32) {
        _.config.settings.setMaxConcurrentStreams(max_val);
    }

    /// Sets `SETTINGS_ENABLE_PUSH` (`false` by default in `h2` 0.4).
    pub fn enablePush(*_, enable: bool) {
        _.config.settings.setEnablePush(enable);
    }

    /// Sets `SETTINGS_HEADER_TABLE_SIZE`.
    pub fn headerTableSize(*_, size: u32) {
        _.config.settings.setHeaderTableSize(size);
    }

    /// Sets maximum send buffer bytes per stream.
    pub fn maxSendBufferSize(*_, size: usize) {
        _.config.max_send_buffer_size = size;
    }

    /// Sets maximum concurrent locally-reset streams retained.
    pub fn maxConcurrentResetStreams(*_, max_val: usize) {
        _.config.reset_stream_max = max_val;
    }

    /// Performs the HTTP/2 client handshake: buffers the 24-byte client preface + initial `SETTINGS`.
    pub fn handshake(): ClientHandshakeResult {
        let proto = ProtoConnection.new(PeerKind.Client, _.config);
        // Write RFC 9113 client connection preface immediately.
        * = framedWriteRawBytes(&proto.codec.writer, CLIENT_CONNECTION_PREFACE);
        // Queue initial SETTINGS frame.
        * = proto.settings.sendPendingAck(&proto.codec);
        return ClientHandshakeResult{
            send_request: SendRequest{ active: true },
            connection: ClientConnection{ inner: proto },
        };
    }
}

/// Pair returned by [`ClientBuilder.handshake`] (`(SendRequest, Connection)`).
@[Copy, Clone, Debug]
pub struct ClientHandshakeResult {
    /// Handle used to submit HTTP/2 requests.
    pub send_request: SendRequest;
    /// Connection driver that must be polled to advance I/O and protocol state.
    pub connection: ClientConnection;
}

/// Future-like handle representing an in-flight HTTP/2 client response (`h2::client::ResponseFuture`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ResponseFuture {
    /// Associated stream reference.
    pub stream_ref: OpaqueStreamRef = OpaqueStreamRef{ key: StreamKey{ index: 0, valid: false }, stream_id: StreamId{ raw: 0 } };

    /// Returns the HTTP/2 [`StreamId`] of this request/response exchange.
    pub fn streamId(): StreamId {
        return _.stream_ref.stream_id;
    }

    /// Polls whether the server's response `HEADERS` have arrived on `conn`.
    pub fn pollResponse(conn: *ClientConnection): HttpResponseHead? {
        if (!_.stream_ref.isValid()) {
            return null;
        }
        const idx = _.stream_ref.key.index;
        if (idx >= STREAM_STORE_CAP || !conn.inner.streams.store.slab[idx].occupied) {
            return null;
        }
        if (hdrs := conn.inner.streams.store.slab[idx].recv_headers) {
            let code: u16 = 200;
            if (st := hdrs.header_block.pseudo.status) {
                code = st;
            }
            return HttpResponseHead{
                status: code,
                headers: hdrs.header_block.fields,
                body: RecvStream.fromRef(_.stream_ref),
            };
        }
        return null;
    }
}

/// Result of submitting a request via [`SendRequest.sendRequest`].
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SendRequestResult {
    /// Handle to await the server's response headers & body.
    pub response: ResponseFuture;
    /// Handle to stream request body `DATA` frames and trailers.
    pub send_stream: SendStream;
    /// True if request submission succeeded.
    pub ok: bool = false;
    /// Optional error when `ok` is false.
    pub err: H2Error? = null;
}

/// Client handle for submitting HTTP/2 requests (`h2::client::SendRequest`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SendRequest {
    /// True while the underlying connection is open for new requests.
    pub active: bool = true;

    /// Returns true if the connection currently has stream concurrency capacity for another request.
    pub fn isReady(conn: *ClientConnection): bool {
        if (!_.active || conn.inner.isClosed() || conn.inner.go_away.isGoingAway()) {
            return false;
        }
        return conn.inner.streams.counts.canIncNumSendStreams();
    }

    /// Submits an HTTP/2 request on `conn`.
    pub fn sendRequest(*_, conn: *ClientConnection, req: HttpRequestHead, end_of_stream: bool): SendRequestResult {
        if (verr := validateClientRequestHeaders(req)) {
            return SendRequestResult{
                response: ResponseFuture{ stream_ref: OpaqueStreamRef.none() },
                send_stream: SendStream.fromRef(OpaqueStreamRef.none()),
                ok: false,
                err: H2Error.fromUser(verr),
            };
        }
        const pseudo = Pseudo.request(req.method, req.scheme, req.authority, req.path, req.protocol);
        let hdrs = Headers.new(StreamId.zero(), pseudo, req.headers);
        if (end_of_stream) {
            hdrs.setEndStream();
        }
        const open_res = conn.inner.streams.sendRequest(hdrs);
        if (!open_res.ok) {
            return SendRequestResult{
                response: ResponseFuture{ stream_ref: OpaqueStreamRef.none() },
                send_stream: SendStream.fromRef(OpaqueStreamRef.none()),
                ok: false,
                err: H2Error.fromUser(open_res.err),
            };
        }
        const sref = OpaqueStreamRef{
            key: open_res.key,
            stream_id: open_res.stream_id,
        };
        let ss = SendStream.fromRef(sref);
        if (end_of_stream) {
            ss.is_closed = true;
        }
        return SendRequestResult{
            response: ResponseFuture{ stream_ref: sref },
            send_stream: ss,
            ok: true,
            err: null,
        };
    }
}

/// Client-side HTTP/2 connection driver (`h2::client::Connection`).
@[Copy, Clone, Debug]
pub struct ClientConnection {
    /// Underlying protocol connection state machine.
    pub inner: ProtoConnection;

    /// Sets the target connection-level flow-control receive window size.
    pub fn setTargetWindowSize(*_, size: u32) {
        * = _.inner.streams.setTargetConnectionWindowSize(size);
    }

    /// Returns a [`PingPongHandle`] for sending HTTP/2 PINGs on this connection.
    pub fn pingPong(): PingPongHandle {
        return PingPongHandle.new();
    }

    /// Ingests incoming transport wire bytes into the connection.
    pub fn ingestBytes(*_, data: []const u8): usize {
        return _.inner.ingestBytes(data);
    }

    /// Drives one protocol poll step.
    pub fn poll(*_): PollUnit {
        return _.inner.pollStep();
    }

    /// Flushes queued outgoing wire bytes into `dst`.
    pub fn flushOutbound(*_, dst: []u8): usize {
        return _.inner.flushOutbound(dst);
    }

    /// Initiates a graceful shutdown of the client connection.
    pub fn gracefulShutdown(*_) {
        _.inner.gracefulShutdown();
    }

    /// Returns the maximum concurrent send streams allowed by the server.
    pub fn maxConcurrentSendStreams(): usize {
        return _.inner.streams.maxSendStreams();
    }
}

/// Convenience function performing a default client HTTP/2 handshake (`h2::client::handshake`).
pub fn clientHandshake(): ClientHandshakeResult {
    let b = ClientBuilder.new();
    return b.handshake();
}
