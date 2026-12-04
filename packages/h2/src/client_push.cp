// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 Client Server Push (`Pushed`, `PushedResponseFuture`, `PushPromises`),
// `ClientHandshake` state machine, URI pseudo-header normalization, and BDP adaptive windowing.
// Mirrors `h2::client` (`src/client.rs`).

import {
    Reason,
    REASON_CANCEL,
    REASON_NO_ERROR,
    StreamId,
} from "./frame_core.cp";
import {
    DEFAULT_INITIAL_WINDOW_SIZE,
    MAX_INITIAL_WINDOW_SIZE,
} from "./frame_settings.cp";
import {
    Headers,
    Pseudo,
} from "./frame_headers.cp";
import {
    H2Error,
    Initiator,
    PollState,
    Protocol,
    UserError,
} from "./error.cp";
import {
    HeaderMap,
    hpackEqBytes,
} from "./hpack_header.cp";
import {
    MAX_WINDOW_SIZE,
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
    RecvStream,
    SendStream,
} from "./share.cp";
import {
    CLIENT_CONNECTION_PREFACE,
    ClientBuilder,
    ClientConnection,
    ClientHandshakeResult,
    HttpRequestHead,
    HttpResponseHead,
    SendRequest,
} from "./client.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Maximum pushed streams queued per parent client stream.
pub const MAX_PUSH_PROMISES_PER_STREAM: usize = 16;

/// Handle to await the response for a server-pushed stream (`h2::client::PushedResponseFuture`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PushedResponseFuture {
    /// Promised stream reference.
    pub stream_ref: OpaqueStreamRef = OpaqueStreamRef{ key: StreamKey{ index: 0, valid: false }, stream_id: StreamId{ raw: 0 } };

    /// Returns the server-initiated promised [`StreamId`].
    pub fn streamId(): StreamId {
        return _.stream_ref.stream_id;
    }

    /// Polls whether the server's pushed response `HEADERS` have arrived on `conn`.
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

    /// Cancels the pushed stream by sending `RST_STREAM(CANCEL)`.
    pub fn cancel(*_, conn: *ClientConnection) {
        if (!_.stream_ref.isValid()) {
            return;
        }
        conn.inner.streams.sendReset(_.stream_ref.key, REASON_CANCEL, Initiator.User);
    }
}

/// A received HTTP/2 Server Push promise (`h2::client::PushPromise`).
@[Copy, Clone, Debug]
pub struct ClientPushPromise {
    /// Promised request head (`:method`, `:scheme`, `:authority`, `:path`, headers).
    pub request: HttpRequestHead;
    /// Future handle to receive the pushed response headers and body.
    pub response: PushedResponseFuture;
    /// Parent client-initiated stream ID that triggered this push.
    pub parent_stream_id: StreamId = StreamId{ raw: 0 };

    /// Returns the promised stream ID.
    pub fn promisedStreamId(): StreamId {
        return _.response.streamId();
    }

    /// Returns the parent stream ID.
    pub fn parentStreamId(): StreamId {
        return _.parent_stream_id;
    }
}

/// Queue of incoming [`ClientPushPromise`] entries associated with a client stream (`h2::client::PushPromises`).
@[Copy, Clone, Debug]
pub struct PushPromises {
    /// Fixed-capacity FIFO of push promises.
    pub items: [16]ClientPushPromise;
    /// Read cursor.
    pub head: usize = 0;
    /// Number of queued promises.
    pub count: usize = 0;
    /// Parent client stream ID.
    pub parent_id: StreamId = StreamId{ raw: 0 };

    /// Creates an empty `PushPromises` queue for `parent`.
    pub static fn new(parent: StreamId): PushPromises {
        const empty_req = HttpRequestHead.new("GET", "https", "", "/");
        const empty_pp = ClientPushPromise{
            request: empty_req,
            response: PushedResponseFuture{ stream_ref: OpaqueStreamRef.none() },
            parent_stream_id: parent,
        };
        const arr: [16]ClientPushPromise = [empty_pp; 16];
        return PushPromises{
            items: arr,
            head: 0,
            count: 0,
            parent_id: parent,
        };
    }

    /// Returns true if no push promises are queued.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Returns the number of queued push promises.
    pub fn len(): usize {
        return _.count;
    }

    /// Enqueues a newly received [`ClientPushPromise`].
    pub fn push(*_, item: ClientPushPromise): bool {
        if (_.count >= MAX_PUSH_PROMISES_PER_STREAM) {
            return false;
        }
        const tail = (_.head + _.count) % MAX_PUSH_PROMISES_PER_STREAM;
        _.items[tail] = item;
        _.count += 1;
        return true;
    }

    /// Pops the next [`ClientPushPromise`] in FIFO order.
    pub fn nextPromise(*_): ClientPushPromise? {
        if (_.count == 0) {
            return null;
        }
        const item = _.items[_.head];
        _.head = (_.head + 1) % MAX_PUSH_PROMISES_PER_STREAM;
        _.count -= 1;
        return item;
    }

    /// Cancels all queued push promises on `conn` by sending `RST_STREAM(CANCEL)`.
    pub fn cancelAll(*_, conn: *ClientConnection) {
        while (_.count > 0) {
            if (p := _.nextPromise()) {
                let mut_resp = p.response;
                mut_resp.cancel(conn);
            }
        }
    }
}

/// Phase of an incremental [`ClientHandshake`] (`h2::client::Handshake`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClientHandshakePhase {
    /// Writing 24-byte HTTP/2 client connection preface + initial `SETTINGS`.
    WritingPreface,
    /// Waiting to flush initial bytes and receive server's initial `SETTINGS`.
    WaitingServerSettings,
    /// Handshake complete; connection and `SendRequest` are ready.
    Complete,
    /// Handshake failed with protocol or I/O error.
    Failed,
}

/// Incremental HTTP/2 client handshake state machine (`h2::client::Handshake`).
@[Copy, Clone, Debug]
pub struct ClientHandshake {
    /// Current handshake phase.
    pub phase: ClientHandshakePhase = ClientHandshakePhase.WritingPreface;
    /// Underlying client connection being initialized.
    pub conn: ClientConnection;
    /// Total preface bytes flushed so far.
    pub preface_bytes_flushed: usize = 0;

    /// Begins a new incremental client handshake from `builder`.
    pub static fn start(builder: ClientBuilder): ClientHandshake {
        let mut_b = builder;
        const res = mut_b.handshake();
        return ClientHandshake{
            phase: ClientHandshakePhase.WritingPreface,
            conn: res.connection,
            preface_bytes_flushed: 0,
        };
    }

    /// Flushes handshake outbound bytes into `dst` and advances phase.
    pub fn pollOutbound(*_, dst: []u8): usize {
        const n = _.conn.flushOutbound(dst);
        _.preface_bytes_flushed += n;
        if (_.preface_bytes_flushed >= CLIENT_CONNECTION_PREFACE.len) {
            match (_.phase) {
                ClientHandshakePhase.WritingPreface => {
                    _.phase = ClientHandshakePhase.WaitingServerSettings;
                }
                else => {}
            }
        }
        return n;
    }

    /// Ingests incoming server handshake bytes (`SETTINGS` / `SETTINGS ACK`) and advances phase.
    pub fn pollInbound(*_, src: []const u8): usize {
        const consumed = _.conn.ingestBytes(src);
        if (_ := _.conn.inner.last_error) {
            _.phase = ClientHandshakePhase.Failed;
            return consumed;
        }
        if (_.conn.inner.remote_settings_received) {
            * = _.conn.poll();
            _.phase = ClientHandshakePhase.Complete;
        }
        return consumed;
    }

    /// Returns true once the HTTP/2 client handshake has completed.
    pub fn isComplete(): bool {
        match (_.phase) {
            ClientHandshakePhase.Complete => return true;
            else => return false;
        }
    }

    /// Extracts `(SendRequest, ClientConnection)` once handshake is complete.
    pub fn finish(): ClientHandshakeResult {
        return ClientHandshakeResult{
            send_request: SendRequest{ active: _.isComplete() },
            connection: _.conn,
        };
    }
}

/// RFC 9113 Section 8.3.1 request URI target classification.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RequestUriForm {
    /// Standard origin-form (`GET /path?query`).
    OriginForm,
    /// Asterisk-form (`OPTIONS *`).
    AsteriskForm,
    /// Authority-form (`CONNECT host:port`).
    AuthorityForm,
}

/// Classifies the URI target form for a client request (`method`, `path`).
pub fn classifyRequestUriForm(method: string, path: string?): RequestUriForm {
    if (hpackEqBytes(method, "CONNECT")) {
        return RequestUriForm.AuthorityForm;
    }
    if (p := path) {
        if (hpackEqBytes(p, "*") && hpackEqBytes(method, "OPTIONS")) {
            return RequestUriForm.AsteriskForm;
        }
    }
    return RequestUriForm.OriginForm;
}

/// Normalizes an HTTP/2 `:path` pseudo-header per RFC 9113 Section 8.3.1:
/// empty path for `http`/`https` requests becomes `"/"`.
pub fn normalizeHttp2Path(method: string, scheme: string?, raw_path: string?): string? {
    if (hpackEqBytes(method, "CONNECT")) {
        return raw_path;
    }
    if (p := raw_path) {
        if (p.len > 0) {
            return p;
        }
    }
    if (s := scheme) {
        if (hpackEqBytes(s, "http") || hpackEqBytes(s, "https")) {
            return "/";
        }
    }
    return raw_path;
}

/// Bandwidth-Delay Product (BDP) adaptive flow-control window estimator.
///
/// Mirrors hyper/h2 adaptive window scaling: measures RTT via HTTP/2 `PING`/`PONG`
/// and dynamically scales the target connection and stream receive windows up to `max_window`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AdaptiveWindow {
    /// Current target flow-control window size in bytes.
    pub current_window: WindowSize = DEFAULT_INITIAL_WINDOW_SIZE;
    /// Maximum allowed window size (`<= 16 MiB` default cap, `<= MAX_WINDOW_SIZE`).
    pub max_window: WindowSize = 16777216;
    /// Minimum allowed window size (`DEFAULT_INITIAL_WINDOW_SIZE`).
    pub min_window: WindowSize = DEFAULT_INITIAL_WINDOW_SIZE;
    /// Bytes received since the last RTT measurement PING was sent.
    pub bytes_received_in_rtt: u64 = 0;
    /// Timestamp (ms) when the current BDP measurement PING was sent.
    pub ping_sent_at_ms: u64 = 0;
    /// True if a BDP measurement PING is currently in flight.
    pub ping_in_flight: bool = false;
    /// Exponentially weighted moving average RTT in milliseconds.
    pub smoothed_rtt_ms: u64 = 50;
    /// Estimated throughput in bytes per second.
    pub estimated_bps: u64 = 0;

    /// Creates a new `AdaptiveWindow` starting at `initial` up to `max_win`.
    pub static fn new(initial: WindowSize, max_win: WindowSize): AdaptiveWindow {
        const clamped_max = if (max_win > MAX_WINDOW_SIZE) MAX_WINDOW_SIZE else max_win;
        const clamped_init = if (initial < DEFAULT_INITIAL_WINDOW_SIZE) DEFAULT_INITIAL_WINDOW_SIZE else initial;
        return AdaptiveWindow{
            current_window: clamped_init,
            max_window: clamped_max,
            min_window: DEFAULT_INITIAL_WINDOW_SIZE,
            bytes_received_in_rtt: 0,
            ping_sent_at_ms: 0,
            ping_in_flight: false,
            smoothed_rtt_ms: 50,
            estimated_bps: 0,
        };
    }

    /// Records `bytes` received; returns true if a BDP measurement PING should be sent now.
    pub fn recordDataReceived(*_, bytes: usize, now_ms: u64): bool {
        _.bytes_received_in_rtt += bytes as u64;
        if (!_.ping_in_flight && _.bytes_received_in_rtt >= ((_.current_window as u64) / 2)) {
            _.ping_in_flight = true;
            _.ping_sent_at_ms = now_ms;
            return true;
        }
        return false;
    }

    /// Completes a BDP measurement on PONG receipt at `now_ms`, returning the new target window if updated.
    pub fn onPongReceived(*_, now_ms: u64): WindowSize? {
        if (!_.ping_in_flight) {
            return null;
        }
        _.ping_in_flight = false;
        let rtt_ms: u64 = 1;
        if (now_ms > _.ping_sent_at_ms) {
            rtt_ms = now_ms - _.ping_sent_at_ms;
        }
        // EWMA smoothing: 7/8 old + 1/8 new.
        _.smoothed_rtt_ms = (_.smoothed_rtt_ms * 7 + rtt_ms) / 8;
        if (_.smoothed_rtt_ms == 0) {
            _.smoothed_rtt_ms = 1;
        }
        // Compute BDP = bytes_in_rtt * 2 (headroom factor), clamped to [min_window, max_window].
        const bdp = _.bytes_received_in_rtt * 2;
        _.estimated_bps = (_.bytes_received_in_rtt * 1000) / rtt_ms;
        _.bytes_received_in_rtt = 0;

        let target: u64 = bdp;
        if (target < (_.min_window as u64)) {
            target = _.min_window as u64;
        }
        if (target > (_.max_window as u64)) {
            target = _.max_window as u64;
        }
        const next_win = target as WindowSize;
        if (next_win > _.current_window) {
            _.current_window = next_win;
            return next_win;
        }
        return null;
    }
}
