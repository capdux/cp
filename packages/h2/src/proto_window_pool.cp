// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 RFC 9113 Section 8.2/8.3 strict header & trailer validator, multiplexed
// connection pool manager, and protocol extension traits (`FrameReader`, `FrameWriter`,
// `StreamObserver`, `H2Service`).

import {
    Kind,
    Reason,
    REASON_NO_ERROR,
    REASON_PROTOCOL_ERROR,
    StreamId,
} from "./frame_core.cp";
import {
    Headers,
    Pseudo,
    parseStatusCode,
    parseU64,
} from "./frame_headers.cp";
import {
    H2Error,
    ProtoError,
    UserError,
    protoErrConn,
    protoErrStream,
} from "./error.cp";
import {
    Header,
    HeaderMap,
    hpackEqAsciiIgnoreCase,
    hpackEqBytes,
    isValidHeaderName,
    isValidHeaderValue,
} from "./hpack_header.cp";
import {
    DecodedFrame,
    FramedRead,
    framedReadDecode,
} from "./codec_framed_read.cp";
import {
    FramedWrite,
    framedWriteFlushInto,
} from "./codec_framed_write.cp";
import {
    WindowSize,
} from "./proto_control.cp";
import {
    ClientConnection,
    HttpRequestHead,
    HttpResponseHead,
} from "./client.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Maximum number of HTTP/2 connections tracked in a [`ConnectionPool`].
pub const CONNECTION_POOL_CAP: usize = 32;

/// Trait for decoding HTTP/2 frames from a raw wire byte slice.
pub trait FrameReader {
    /// Decodes the next complete frame from `wire`.
    fn decodeNext(*_, wire: []const u8): DecodedFrame;
}

/// Trait for flushing queued HTTP/2 wire bytes into a destination slice.
pub trait FrameWriter {
    /// Drains queued outgoing wire bytes into `dst`, returning byte count written.
    fn flushWire(*_, dst: []u8): usize;
}

/// Trait for observing HTTP/2 stream lifecycle events (telemetry, tracing, metrics).
pub trait StreamObserver {
    /// Invoked when a stream transitions to open.
    fn onStreamOpened(*_, sid: StreamId);
    /// Invoked when a stream closes cleanly or via reset.
    fn onStreamClosed(*_, sid: StreamId, reason: Reason);
    /// Invoked when `DATA` bytes are transferred on a stream.
    fn onDataTransferred(*_, sid: StreamId, bytes: usize);
}

/// Trait for handling accepted HTTP/2 requests in a server service loop.
pub trait H2Service {
    /// Computes an HTTP status code for an incoming request head.
    fn handleRequestHead(req: HttpRequestHead): u16;
}

/// Concrete [`StreamObserver`] recording per-connection stream and byte metrics.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MetricsStreamObserver {
    /// Total streams opened.
    pub streams_opened: u64 = 0;
    /// Total streams closed cleanly (`NO_ERROR`).
    pub streams_closed_ok: u64 = 0;
    /// Total streams closed with an error reason.
    pub streams_closed_err: u64 = 0;
    /// Total `DATA` bytes observed across all streams.
    pub data_bytes_total: u64 = 0;
    /// Last opened stream ID.
    pub last_opened_id: StreamId = StreamId{ raw: 0 };

    /// Creates a zeroed `MetricsStreamObserver`.
    pub static fn new(): MetricsStreamObserver {
        return MetricsStreamObserver{
            streams_opened: 0,
            streams_closed_ok: 0,
            streams_closed_err: 0,
            data_bytes_total: 0,
            last_opened_id: StreamId.zero(),
        };
    }
}

impl StreamObserver for MetricsStreamObserver {
    fn onStreamOpened(*_, sid: StreamId) {
        _.streams_opened += 1;
        _.last_opened_id = sid;
    }

    fn onStreamClosed(*_, sid: StreamId, reason: Reason) {
        * = sid;
        if (reason.isNoError()) {
            _.streams_closed_ok += 1;
        } else {
            _.streams_closed_err += 1;
        }
    }

    fn onDataTransferred(*_, sid: StreamId, bytes: usize) {
        * = sid;
        _.data_bytes_total += bytes as u64;
    }
}

/// Concrete [`H2Service`] returning `200 OK` for standard requests and `405 Method Not Allowed` otherwise.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DefaultH2Service {
    /// Whether `CONNECT` requests are accepted.
    pub allow_connect: bool = false;
}

impl H2Service for DefaultH2Service {
    fn handleRequestHead(req: HttpRequestHead): u16 {
        if (hpackEqBytes(req.method, "CONNECT")) {
            return if (_.allow_connect) (200 as u16) else (405 as u16);
        }
        return 200;
    }
}

/// Returns true if `name` is an HTTP/1.1 connection-specific header forbidden in HTTP/2 (RFC 9113 §8.2.2).
pub fn isForbiddenConnectionHeader(name: []const u8): bool {
    return hpackEqAsciiIgnoreCase(name, "connection")
        || hpackEqAsciiIgnoreCase(name, "keep-alive")
        || hpackEqAsciiIgnoreCase(name, "proxy-connection")
        || hpackEqAsciiIgnoreCase(name, "transfer-encoding")
        || hpackEqAsciiIgnoreCase(name, "upgrade");
}

/// Validates an HTTP/2 `:scheme` token per RFC 3986 Section 3.1 (`ALPHA *( ALPHA / DIGIT / "+" / "-" / "." )`).
pub fn isValidScheme(scheme: []const u8): bool {
    if (scheme.len == 0) {
        return false;
    }
    const c0 = scheme[0];
    const is_alpha0 = (c0 >= 65 && c0 <= 90) || (c0 >= 97 && c0 <= 122);
    if (!is_alpha0) {
        return false;
    }
    let i: usize = 1;
    while (i < scheme.len) {
        const b = scheme[i];
        const ok = (b >= 65 && b <= 90)
            || (b >= 97 && b <= 122)
            || (b >= 48 && b <= 57)
            || b == 43 // '+'
            || b == 45 // '-'
            || b == 46; // '.'
        if (!ok) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Validates an HTTP/2 `:method` token per RFC 9110 Section 5.6.2 (`1*tchar`).
pub fn isValidMethod(method: []const u8): bool {
    if (method.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < method.len) {
        const b = method[i];
        if (b <= 32 || b >= 127 || b == 58 || b == 47) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Validates an HTTP/2 `:authority` value (no userinfo `'@'`, no whitespace/control chars).
pub fn isValidAuthority(auth: []const u8): bool {
    if (auth.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < auth.len) {
        const b = auth[i];
        // RFC 9113 Section 8.3.1: :authority MUST NOT include deprecated userinfo subcomponent ('@').
        if (b == 64 || b <= 32 || b >= 127) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Checks whether `headers` contains conflicting duplicate `content-length` values (RFC 9110 §8.6).
///
/// Returns `null` if valid, or `ProtoError` if conflicting `content-length` headers exist.
pub fn validateContentLengthHeaders(sid: StreamId, headers: HeaderMap): ProtoError? {
    let seen_val: u64? = null;
    let i: usize = 0;
    while (i < headers.count) {
        if (hpackEqAsciiIgnoreCase(headers.entries[i].field_name, "content-length")) {
            if (parsed := parseU64(headers.entries[i].field_value)) {
                if (prev := seen_val) {
                    if (prev != parsed) {
                        return protoErrStream(sid, REASON_PROTOCOL_ERROR, "conflicting duplicate content-length headers");
                    }
                } else {
                    seen_val = parsed;
                }
            } else {
                return protoErrStream(sid, REASON_PROTOCOL_ERROR, "invalid content-length header value");
            }
        }
        i += 1;
    }
    return null;
}

/// Validates an incoming HTTP/2 response `HEADERS` block per RFC 9113 Section 8.3.2.
pub fn validateResponseHeaders(sid: StreamId, pseudo: Pseudo, headers: HeaderMap): ProtoError? {
    // Request pseudo-headers are strictly forbidden in responses.
    if (_ := pseudo.method) { return protoErrStream(sid, REASON_PROTOCOL_ERROR, "response contains :method"); }
    if (_ := pseudo.scheme) { return protoErrStream(sid, REASON_PROTOCOL_ERROR, "response contains :scheme"); }
    if (_ := pseudo.authority) { return protoErrStream(sid, REASON_PROTOCOL_ERROR, "response contains :authority"); }
    if (_ := pseudo.path) { return protoErrStream(sid, REASON_PROTOCOL_ERROR, "response contains :path"); }
    if (_ := pseudo.protocol) { return protoErrStream(sid, REASON_PROTOCOL_ERROR, "response contains :protocol"); }

    if (st := pseudo.status) {
        if (st < 100 || st > 999) {
            return protoErrStream(sid, REASON_PROTOCOL_ERROR, "invalid :status range");
        }
    } else {
        return protoErrStream(sid, REASON_PROTOCOL_ERROR, "response missing :status pseudo-header");
    }

    let i: usize = 0;
    while (i < headers.count) {
        const name = headers.entries[i].field_name;
        const val = headers.entries[i].field_value;
        if (!isValidHeaderName(name) || !isValidHeaderValue(val)) {
            return protoErrStream(sid, REASON_PROTOCOL_ERROR, "invalid response header syntax");
        }
        if (isForbiddenConnectionHeader(name)) {
            return protoErrStream(sid, REASON_PROTOCOL_ERROR, "forbidden connection-specific response header");
        }
        i += 1;
    }

    return validateContentLengthHeaders(sid, headers);
}

/// Validates an HTTP/2 trailing `HEADERS` block per RFC 9113 Section 8.1 (no pseudo-headers, no connection headers).
pub fn validateTrailerHeaders(sid: StreamId, pseudo: Pseudo, headers: HeaderMap): ProtoError? {
    if (!pseudo.isEmpty()) {
        return protoErrStream(sid, REASON_PROTOCOL_ERROR, "trailers MUST NOT contain pseudo-headers");
    }
    let i: usize = 0;
    while (i < headers.count) {
        const name = headers.entries[i].field_name;
        const val = headers.entries[i].field_value;
        if (!isValidHeaderName(name) || !isValidHeaderValue(val)) {
            return protoErrStream(sid, REASON_PROTOCOL_ERROR, "invalid trailer header syntax");
        }
        if (isForbiddenConnectionHeader(name)) {
            return protoErrStream(sid, REASON_PROTOCOL_ERROR, "forbidden connection-specific trailer header");
        }
        i += 1;
    }
    return null;
}

/// Entry representing one pooled HTTP/2 multiplexed client connection slot.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PooledConnectionMeta {
    /// Origin authority key (e.g. `"api.example.com:443"`).
    pub authority: string = "";
    /// Current number of active in-flight streams on this connection.
    pub active_streams: usize = 0;
    /// Peer-advertised `SETTINGS_MAX_CONCURRENT_STREAMS`.
    pub max_streams: usize = 100;
    /// True if the connection is going away (`GOAWAY` sent or received) and must not accept new streams.
    pub going_away: bool = false;
    /// Timestamp (ms) of last stream checkout or release.
    pub last_used_ms: u64 = 0;
    /// True if this pool slot is occupied.
    pub occupied: bool = false;

    /// Returns true if this connection can multiplex another concurrent stream.
    pub fn hasCapacity(): bool {
        return _.occupied && !_.going_away && _.active_streams < _.max_streams;
    }
}

/// HTTP/2 multiplexed client connection pool metadata coordinator.
///
/// Tracks concurrent stream capacity per origin authority, prefers least-loaded
/// active HTTP/2 connections, evicts `GOAWAY` or idle-expired connections, and enforces
/// per-origin concurrency caps.
@[Copy, Clone, Debug]
pub struct ConnectionPool {
    /// Fixed-capacity array of pooled connection descriptors.
    pub slots: [32]PooledConnectionMeta;
    /// Number of active pooled connections.
    pub count: usize = 0;
    /// Idle timeout (ms) after which 0-stream connections are evicted.
    pub idle_timeout_ms: u64 = 60000;

    /// Creates a new `ConnectionPool` with `idle_timeout_ms`.
    pub static fn new(idle_timeout_ms: u64): ConnectionPool {
        const empty = PooledConnectionMeta{
            authority: "",
            active_streams: 0,
            max_streams: 100,
            going_away: false,
            last_used_ms: 0,
            occupied: false,
        };
        const arr: [32]PooledConnectionMeta = [empty; 32];
        return ConnectionPool{
            slots: arr,
            count: 0,
            idle_timeout_ms: idle_timeout_ms,
        };
    }

    /// Registers a new HTTP/2 connection for `authority` in the pool, returning its slot index or `null` if full.
    pub fn register(*_, authority: string, max_streams: usize, now_ms: u64): usize? {
        let i: usize = 0;
        while (i < CONNECTION_POOL_CAP) {
            if (!_.slots[i].occupied) {
                _.slots[i] = PooledConnectionMeta{
                    authority: authority,
                    active_streams: 0,
                    max_streams: max_streams,
                    going_away: false,
                    last_used_ms: now_ms,
                    occupied: true,
                };
                _.count += 1;
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Checks out a stream slot on the least-loaded ready connection matching `authority`.
    pub fn checkout(*_, authority: string, now_ms: u64): usize? {
        let best_idx: usize = CONNECTION_POOL_CAP;
        let best_load: usize = 0xFFFF_FFFF;

        let i: usize = 0;
        while (i < CONNECTION_POOL_CAP) {
            if (_.slots[i].hasCapacity() && hpackEqBytes(_.slots[i].authority, authority)) {
                if (_.slots[i].active_streams < best_load) {
                    best_load = _.slots[i].active_streams;
                    best_idx = i;
                }
            }
            i += 1;
        }

        if (best_idx >= CONNECTION_POOL_CAP) {
            return null;
        }
        _.slots[best_idx].active_streams += 1;
        _.slots[best_idx].last_used_ms = now_ms;
        return best_idx;
    }

    /// Releases a completed stream slot on pool entry `slot_idx`.
    pub fn releaseStream(*_, slot_idx: usize, now_ms: u64) {
        if (slot_idx >= CONNECTION_POOL_CAP || !_.slots[slot_idx].occupied) {
            return;
        }
        if (_.slots[slot_idx].active_streams > 0) {
            _.slots[slot_idx].active_streams -= 1;
        }
        _.slots[slot_idx].last_used_ms = now_ms;
        if (_.slots[slot_idx].going_away && _.slots[slot_idx].active_streams == 0) {
            _.slots[slot_idx].occupied = false;
            if (_.count > 0) {
                _.count -= 1;
            }
        }
    }

    /// Marks connection `slot_idx` as going away (no new streams will be checked out).
    pub fn markGoingAway(*_, slot_idx: usize) {
        if (slot_idx >= CONNECTION_POOL_CAP || !_.slots[slot_idx].occupied) {
            return;
        }
        _.slots[slot_idx].going_away = true;
        if (_.slots[slot_idx].active_streams == 0) {
            _.slots[slot_idx].occupied = false;
            if (_.count > 0) {
                _.count -= 1;
            }
        }
    }

    /// Evicts all idle connections with `active_streams == 0` that exceeded `idle_timeout_ms`.
    pub fn evictIdle(*_, now_ms: u64): usize {
        let evicted: usize = 0;
        let i: usize = 0;
        while (i < CONNECTION_POOL_CAP) {
            if (_.slots[i].occupied && _.slots[i].active_streams == 0) {
                if (now_ms >= _.slots[i].last_used_ms && (now_ms - _.slots[i].last_used_ms) >= _.idle_timeout_ms) {
                    _.slots[i].occupied = false;
                    if (_.count > 0) {
                        _.count -= 1;
                    }
                    evicted += 1;
                }
            }
            i += 1;
        }
        return evicted;
    }
}
