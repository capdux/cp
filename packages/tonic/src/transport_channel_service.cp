// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// Transport service primitives: GrpcTimeout, URI parser, AddOrigin, UserAgent,
// Reconnect state machine, SharedExec, BoxedIo, Connection, Connector, and DynamicServiceStream.

import {
    bytesEqual,
    bytesEqualIgnoreAsciiCase,
} from "./metadata_encoding.cp";
import { MetadataValue, formatU64Ascii, parseU64Ascii } from "./metadata_value.cp";
import { MetadataMap } from "./metadata_map.cp";
import { Code, Status, TimeoutExpired } from "./status.cp";
import { GRPC_TIMEOUT_HEADER } from "./request_response.cp";
import { HttpRequestEnvelope, HttpResponseEnvelope } from "./client.cp";
import { TransportError, TransportErrorKind } from "./transport_error_tls.cp";

const FEATURE_TRANSPORT: bool = true;
const FEATURE_CHANNEL: bool = true;
const FEATURE_SERVER: bool = true;

/// Default tonic `user-agent` header prefix.
pub const TONIC_USER_AGENT: string = "tonic/0.13.1";

/// Maximum digits permitted in a `grpc-timeout` header value (gRPC over HTTP/2 spec).
pub const MAX_TIMEOUT_DIGITS: usize = 8;

/// Maximum numeric value representable in an 8-digit `grpc-timeout` field (`99_999_999`).
pub const MAX_TIMEOUT_VALUE: u64 = 99999999;

/// Time unit suffixes defined by the gRPC `grpc-timeout` header specification.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum TimeoutUnit {
    /// Hours (`'H'`, 3_600_000_000 microseconds).
    Hour,
    /// Minutes (`'M'`, 60_000_000 microseconds).
    Minute,
    /// Seconds (`'S'`, 1_000_000 microseconds).
    Second,
    /// Milliseconds (`'m'`, 1_000 microseconds).
    Millisecond,
    /// Microseconds (`'u'`, 1 microsecond).
    Microsecond,
    /// Nanoseconds (`'n'`, 1/1_000 microsecond).
    Nanosecond,

    /// Parses a single ASCII unit byte into a `TimeoutUnit`.
    pub static fn fromByte(b: u8): TimeoutUnit? {
        if (b == 72) { return TimeoutUnit.Hour; }
        if (b == 77) { return TimeoutUnit.Minute; }
        if (b == 83) { return TimeoutUnit.Second; }
        if (b == 109) { return TimeoutUnit.Millisecond; }
        if (b == 117) { return TimeoutUnit.Microsecond; }
        if (b == 110) { return TimeoutUnit.Nanosecond; }
        return null;
    }

    /// Converts this `TimeoutUnit` to its ASCII suffix byte.
    pub fn toByte(): u8 {
        if (_ == TimeoutUnit.Hour) { return 72; }
        if (_ == TimeoutUnit.Minute) { return 77; }
        if (_ == TimeoutUnit.Second) { return 83; }
        if (_ == TimeoutUnit.Millisecond) { return 109; }
        if (_ == TimeoutUnit.Microsecond) { return 117; }
        return 110;
    }
}

/// Parses a `grpc-timeout` header (`1..=8` ASCII digits followed by `H`/`M`/`S`/`m`/`u`/`n`)
/// into microseconds. Returns `-1` on invalid syntax, leading `+`/`-`, or unknown unit.
pub fn tryParseGrpcTimeoutMicros(header: string): i64 {
    let start: usize = 0;
    let end: usize = header.len;
    while (start < end && (header[start] == 32 || header[start] == 9)) {
        start += 1;
    }
    while (end > start && (header[end - 1] == 32 || header[end - 1] == 9)) {
        end -= 1;
    }
    const slen = end - start;
    if (slen < 2 || slen > MAX_TIMEOUT_DIGITS + 1) {
        return -1;
    }
    if (header[start] == 43 || header[start] == 45) {
        return -1;
    }
    const unit = TimeoutUnit.fromByte(header[end - 1]) ?? return -1;
    const val = parseU64Ascii(header[start..(end - 1)]) ?? return -1;
    if (unit == TimeoutUnit.Hour) { return (val * 3600000000) as i64; }
    if (unit == TimeoutUnit.Minute) { return (val * 60000000) as i64; }
    if (unit == TimeoutUnit.Second) { return (val * 1000000) as i64; }
    if (unit == TimeoutUnit.Millisecond) { return (val * 1000) as i64; }
    if (unit == TimeoutUnit.Microsecond) { return val as i64; }
    return (val / 1000) as i64;
}

/// Formats a timeout in milliseconds into a valid `grpc-timeout` header (`<val>m`/`S`/`M`/`H`),
/// respecting gRPC's 8-digit value limit. Returns bytes written, or `0` if `out` is too small.
pub fn formatGrpcTimeoutMillis(ms: u64, out: []u8): usize {
    let val = ms;
    let unit: u8 = 109; // 'm'
    if (val > MAX_TIMEOUT_VALUE) {
        val = val / 1000;
        unit = 83; // 'S'
    }
    if (val > MAX_TIMEOUT_VALUE) {
        val = val / 60;
        unit = 77; // 'M'
    }
    if (val > MAX_TIMEOUT_VALUE) {
        val = val / 60;
        unit = 72; // 'H'
    }
    if (val > MAX_TIMEOUT_VALUE) {
        val = MAX_TIMEOUT_VALUE;
    }
    let tmp: [24]u8 = [0; 24];
    const n = formatU64Ascii(val, tmp[0..24]);
    if (n == 0 || n + 1 > out.len) {
        return 0;
    }
    let i: usize = 0;
    while (i < n) {
        out[i] = tmp[i];
        i += 1;
    }
    out[n] = unit;
    return n + 1;
}

/// gRPC timeout enforcement middleware (`tonic::transport::service::GrpcTimeout`).
///
/// Selects the minimum of the configured server/client timeout and any inbound
/// `grpc-timeout` header value, returning `Code.Cancelled` / `Code.DeadlineExceeded` on expiry.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct GrpcTimeout {
    /// Configured default timeout in microseconds (`0` means no default timeout).
    pub server_timeout_us: u64,

    /// Creates a new `GrpcTimeout` service wrapper.
    pub static fn new(timeout_micros: u64): GrpcTimeout {
        return GrpcTimeout { server_timeout_us: timeout_micros };
    }

    /// Computes the effective deadline in microseconds given an optional `grpc-timeout` header.
    /// Returns `0` if neither server timeout nor header timeout is present.
    pub fn effectiveTimeoutMicros(headers: MetadataMap): u64 {
        let client_us: u64 = 0;
        if (hdr := headers.get(GRPC_TIMEOUT_HEADER)) {
            if (s := hdr.toStr()) {
                const parsed = tryParseGrpcTimeoutMicros(s);
                if (parsed > 0) {
                    client_us = parsed as u64;
                }
            }
        }
        if (_.server_timeout_us == 0) {
            return client_us;
        }
        if (client_us == 0) {
            return _.server_timeout_us;
        }
        if (client_us < _.server_timeout_us) {
            return client_us;
        }
        return _.server_timeout_us;
    }

    /// Checks whether `elapsed_us` has exceeded `deadline_us`, returning a `TimeoutExpired` error.
    pub static fn checkExpired(elapsed_us: u64, deadline_us: u64): TimeoutExpired? {
        if (deadline_us > 0 && elapsed_us >= deadline_us) {
            return TimeoutExpired.new(elapsed_us);
        }
        return null;
    }
}

/// Parsed HTTP/HTTPS/UDS endpoint URI (`http://host:port/path`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct EndpointUri {
    pub raw_buf: [256]u8,
    pub raw_len: usize,
    pub scheme_buf: [16]u8,
    pub scheme_len: usize,
    pub host_buf: [128]u8,
    pub host_len: usize,
    pub port_num: u16,
    pub has_explicit_port: bool,
    pub path_buf: [128]u8,
    pub path_len: usize,

    /// Parses a URI string (e.g. `"https://api.example.com:443/v1"`).
    /// Returns `null` if the URI lacks a scheme or host.
    pub static fn parse(src: string): EndpointUri? {
        if (src.len == 0 || src.len > 256) {
            return null;
        }
        // Locate "://"
        let sep: usize = 0;
        let found_sep = false;
        let i: usize = 0;
        while (i + 2 < src.len) {
            if (src[i] == 58 && src[i + 1] == 47 && src[i + 2] == 47) {
                sep = i;
                found_sep = true;
                break;
            }
            i += 1;
        }
        if (!found_sep || sep == 0 || sep > 16) {
            return null;
        }

        let rbuf: [256]u8 = [0; 256];
        let ri: usize = 0;
        while (ri < src.len) {
            rbuf[ri] = src[ri];
            ri += 1;
        }

        let sbuf: [16]u8 = [0; 16];
        let si: usize = 0;
        while (si < sep) {
            let b = src[si];
            if (b >= 65 && b <= 90) { b = b + 32; }
            sbuf[si] = b;
            si += 1;
        }

        const auth_start = sep + 3;
        let auth_end = src.len;
        let pi: usize = auth_start;
        while (pi < src.len) {
            if (src[pi] == 47) {
                auth_end = pi;
                break;
            }
            pi += 1;
        }
        if (auth_end == auth_start) {
            return null;
        }

        // Split authority into host and optional :port (handles IPv6 [::1]:50051)
        let host_end = auth_end;
        let port_val: u16 = 0;
        let explicit_port = false;
        if (src[auth_start] == 91) {
            // IPv6 literal
            let close_br: usize = auth_start;
            while (close_br < auth_end && src[close_br] != 93) {
                close_br += 1;
            }
            if (close_br >= auth_end) {
                return null;
            }
            host_end = close_br + 1;
            if (host_end < auth_end && src[host_end] == 58) {
                const p = parseU64Ascii(src[(host_end + 1)..auth_end]) ?? return null;
                if (p > 65535) { return null; }
                port_val = p as u16;
                explicit_port = true;
            }
        } else {
            let colon = auth_end;
            let ci: usize = auth_start;
            while (ci < auth_end) {
                if (src[ci] == 58) {
                    colon = ci;
                    break;
                }
                ci += 1;
            }
            if (colon < auth_end) {
                host_end = colon;
                const p = parseU64Ascii(src[(colon + 1)..auth_end]) ?? return null;
                if (p > 65535) { return null; }
                port_val = p as u16;
                explicit_port = true;
            }
        }

        let hbuf: [128]u8 = [0; 128];
        let hlen = host_end - auth_start;
        if (hlen == 0 || hlen > 128) {
            return null;
        }
        let hi: usize = 0;
        while (hi < hlen) {
            hbuf[hi] = src[auth_start + hi];
            hi += 1;
        }

        let pbuf: [128]u8 = [0; 128];
        let plen: usize = 0;
        if (auth_end < src.len) {
            plen = src.len - auth_end;
            if (plen > 128) { plen = 128; }
            let k: usize = 0;
            while (k < plen) {
                pbuf[k] = src[auth_end + k];
                k += 1;
            }
        } else {
            pbuf[0] = 47; // '/'
            plen = 1;
        }

        if (!explicit_port) {
            if (bytesEqual(sbuf[0..sep], "https")) {
                port_val = 443;
            } else {
                port_val = 80;
            }
        }

        return EndpointUri {
            raw_buf: rbuf,
            raw_len: src.len,
            scheme_buf: sbuf,
            scheme_len: sep,
            host_buf: hbuf,
            host_len: hlen,
            port_num: port_val,
            has_explicit_port: explicit_port,
            path_buf: pbuf,
            path_len: plen,
        };
    }

    /// Returns the full raw URI string.
    pub fn asStr(): string { return _.raw_buf[0.._.raw_len]; }

    /// Returns the lowercase URI scheme (e.g. `"http"`, `"https"`, `"unix"`).
    pub fn scheme(): string { return _.scheme_buf[0.._.scheme_len]; }

    /// Returns the parsed host component.
    pub fn host(): string { return _.host_buf[0.._.host_len]; }

    /// Returns the effective TCP port (defaulting to 80 for http and 443 for https).
    pub fn port(): u16 { return _.port_num; }

    /// Returns the URI path component.
    pub fn path(): string { return _.path_buf[0.._.path_len]; }

    /// Returns true if the URI scheme is `"https"`.
    pub fn isHttps(): bool { return bytesEqual(_.scheme_buf[0.._.scheme_len], "https"); }

    /// Returns true if the URI scheme is `"http"`.
    pub fn isHttp(): bool { return bytesEqual(_.scheme_buf[0.._.scheme_len], "http"); }
}

/// Middleware that attaches an origin URI to outgoing HTTP/2 requests.
/// Mirrors `tonic::transport::channel::service::AddOrigin`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct AddOrigin {
    pub origin_uri: EndpointUri,

    /// Creates a new `AddOrigin` middleware for `uri`.
    pub static fn new(uri: EndpointUri): AddOrigin {
        return AddOrigin { origin_uri: uri };
    }

    /// Applies the configured origin URI to an outgoing `HttpRequestEnvelope`.
    pub fn applyToEnvelope(env: *HttpRequestEnvelope) {
        env.setOrigin(_.origin_uri.asStr());
    }
}

/// Middleware that injects the `user-agent` header on outgoing gRPC requests.
/// Mirrors `tonic::transport::channel::service::UserAgent`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct UserAgent {
    pub val_buf: [256]u8,
    pub val_len: usize,

    /// Creates a `UserAgent` combining an optional custom prefix with `tonic/0.13.1`.
    pub static fn new(custom: string?): UserAgent {
        let buf: [256]u8 = [0; 256];
        let pos: usize = 0;
        if (prefix := custom) {
            let lim = prefix.len;
            if (lim > 200) { lim = 200; }
            let i: usize = 0;
            while (i < lim) {
                buf[pos + i] = prefix[i];
                i += 1;
            }
            pos += lim;
            if (pos > 0 && pos < 255) {
                buf[pos] = 32; // ' '
                pos += 1;
            }
        }
        let j: usize = 0;
        while (j < TONIC_USER_AGENT.len && pos + j < 256) {
            buf[pos + j] = TONIC_USER_AGENT[j];
            j += 1;
        }
        pos += j;
        return UserAgent { val_buf: buf, val_len: pos };
    }

    /// Returns the formatted `user-agent` string.
    pub fn asStr(): string {
        return _.val_buf[0.._.val_len];
    }

    /// Injects the `user-agent` header into `env` if not already set.
    pub fn applyToEnvelope(env: *HttpRequestEnvelope) {
        if (!env.headers.containsKey("user-agent")) {
            const mv = MetadataValue.fromRawUnchecked(_.val_buf[0.._.val_len], false);
            * = env.headers.insert("user-agent", mv);
        }
    }
}

/// Connection lifecycle state for tonic's `Reconnect` middleware.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum ReconnectState {
    /// Not yet connected; will connect lazily on first request.
    Idle,
    /// Active connection attempt in progress.
    Connecting,
    /// Established HTTP/2 connection ready to serve requests.
    Connected,
    /// Backing off after a failed connection attempt.
    Backoff,
    /// Permanently closed.
    Closed,
}

/// Exponential backoff and reconnect state machine (`tonic::transport::channel::service::Reconnect`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Reconnect {
    pub state: ReconnectState,
    pub consecutive_failures: u32,
    pub base_backoff_ms: u64,
    pub max_backoff_ms: u64,
    pub total_reconnects: u64,

    /// Creates a new `Reconnect` manager in `Idle` state.
    pub static fn new(lazy: bool): Reconnect {
        return Reconnect {
            state: if (lazy) ReconnectState.Idle else ReconnectState.Connecting,
            consecutive_failures: 0,
            base_backoff_ms: 100,
            max_backoff_ms: 30000,
            total_reconnects: 0,
        };
    }

    /// Marks the connection as established and resets failure counters.
    pub fn onConnected(*_) {
        if (_.state == ReconnectState.Backoff || _.state == ReconnectState.Connecting) {
            _.total_reconnects += 1;
        }
        _.state = ReconnectState.Connected;
        _.consecutive_failures = 0;
    }

    /// Marks a connection failure and transitions to `Backoff`.
    pub fn onFailed(*_) {
        _.state = ReconnectState.Backoff;
        _.consecutive_failures += 1;
    }

    /// Marks the connection as permanently closed.
    pub fn close(*_) {
        _.state = ReconnectState.Closed;
    }

    /// Computes the next exponential backoff delay in milliseconds (capped at `max_backoff_ms`).
    pub fn nextBackoffMs(): u64 {
        let delay = _.base_backoff_ms;
        let i: u32 = 0;
        while (i < _.consecutive_failures && delay < _.max_backoff_ms) {
            delay = delay * 2;
            i += 1;
        }
        if (delay > _.max_backoff_ms) {
            return _.max_backoff_ms;
        }
        return delay;
    }

    /// Returns true if the connection is currently ready to dispatch requests.
    pub fn isConnected(): bool {
        return _.state == ReconnectState.Connected;
    }
}

/// Executor policy used by HTTP/2 client and server tasks (`tonic::transport::channel::service::SharedExec`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum SharedExecMode {
    /// Spawn tasks on the default runtime executor.
    DefaultRuntime,
    /// Inline synchronous execution (zero-overhead test/embedded mode).
    Inline,
}

/// Shared task executor handle (`tonic::transport::channel::service::SharedExec`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct SharedExec {
    pub mode: SharedExecMode,
    pub spawned_tasks: u64,

    /// Creates a `SharedExec` using the default runtime.
    pub static fn defaultRuntime(): SharedExec {
        return SharedExec { mode: SharedExecMode.DefaultRuntime, spawned_tasks: 0 };
    }

    /// Creates an inline `SharedExec`.
    pub static fn inlineExec(): SharedExec {
        return SharedExec { mode: SharedExecMode.Inline, spawned_tasks: 0 };
    }

    /// Records a spawned background task.
    pub fn recordSpawn(*_) {
        _.spawned_tasks += 1;
    }
}

/// Dynamic endpoint discovery event (`tonic::transport::channel::Change`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub enum DiscoveryChangeKind {
    Insert,
    Remove,
}

/// Service discovery change notification for a load-balanced `Channel`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct DiscoveryChange {
    pub kind: DiscoveryChangeKind,
    pub key: u64,
    pub uri: EndpointUri,

    /// Creates an `Insert` discovery event.
    pub static fn insert(k: u64, u: EndpointUri): DiscoveryChange {
        return DiscoveryChange { kind: DiscoveryChangeKind.Insert, key: k, uri: u };
    }

    /// Creates a `Remove` discovery event.
    pub static fn remove(k: u64, u: EndpointUri): DiscoveryChange {
        return DiscoveryChange { kind: DiscoveryChangeKind.Remove, key: k, uri: u };
    }
}

/// HTTP/2 client connection preface magic string (RFC 7540 Section 3.5).
pub const HTTP2_CLIENT_PREFACE: string = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";

/// Unified client I/O stream transport kind (`tonic::transport::channel::service::BoxedIo`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum ClientIoKind {
    Tcp,
    Tls,
    Unix,
}

/// Boxed client transport I/O wrapper tracking bytes read/written and open state.
/// Mirrors `tonic::transport::channel::service::BoxedIo`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct BoxedIo {
    pub kind: ClientIoKind,
    pub fd: i32,
    pub bytes_read: u64,
    pub bytes_written: u64,
    pub open: bool,

    /// Creates a new `BoxedIo` handle.
    pub static fn new(io_kind: ClientIoKind, file_desc: i32): BoxedIo {
        return BoxedIo {
            kind: io_kind,
            fd: file_desc,
            bytes_read: 0,
            bytes_written: 0,
            open: true,
        };
    }

    /// Records bytes transmitted on this transport stream.
    pub fn recordWrite(*_, n: u64) {
        _.bytes_written += n;
    }

    /// Records bytes received on this transport stream.
    pub fn recordRead(*_, n: u64) {
        _.bytes_read += n;
    }

    /// Shuts down the underlying transport stream.
    pub fn shutdown(*_) {
        _.open = false;
    }
}

/// Client HTTP/2 connection state machine (`tonic::transport::channel::service::Connection`).
///
/// Allocates odd HTTP/2 client stream IDs (`1, 3, 5, ...`), tracks connection and stream
/// flow-control windows, handles `PING` keepalive state, and processes `GOAWAY` frames.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ClientConnection {
    /// Underlying transport I/O handle.
    pub io: BoxedIo,
    /// Next odd HTTP/2 stream ID to allocate (`1, 3, 5, ...`).
    pub next_stream_id: u32,
    /// Number of currently active concurrent HTTP/2 streams.
    pub active_streams: u32,
    /// Remote peer's `SETTINGS_MAX_CONCURRENT_STREAMS`.
    pub peer_max_concurrent_streams: u32,
    /// Connection-level outbound flow-control window in bytes.
    pub send_window: i64,
    /// Connection-level inbound flow-control window in bytes.
    pub recv_window: i64,
    /// Whether the HTTP/2 client preface has been sent.
    pub preface_sent: bool,
    /// Whether a `GOAWAY` frame has been received from the server.
    pub goaway_received: bool,
    /// Last stream ID acknowledged in `GOAWAY`.
    pub last_goaway_stream_id: u32,
    /// Outstanding HTTP/2 `PING` counter.
    pub pending_pings: u32,

    /// Creates a new `ClientConnection` over `io`.
    pub static fn new(io_handle: BoxedIo): ClientConnection {
        return ClientConnection {
            io: io_handle,
            next_stream_id: 1,
            active_streams: 0,
            peer_max_concurrent_streams: 100,
            send_window: 65535,
            recv_window: 65535,
            preface_sent: false,
            goaway_received: false,
            last_goaway_stream_id: 0,
            pending_pings: 0,
        };
    }

    /// Marks the HTTP/2 client preface as transmitted.
    pub fn sendPreface(*_) {
        if (!_.preface_sent) {
            _.preface_sent = true;
            _.io.recordWrite(HTTP2_CLIENT_PREFACE.len as u64);
        }
    }

    /// Allocates the next odd client HTTP/2 stream ID if capacity allows and no GOAWAY was received.
    pub fn openStream(*_): u32? {
        if (!_.io.open || _.goaway_received) {
            return null;
        }
        if (_.active_streams >= _.peer_max_concurrent_streams) {
            return null;
        }
        if (_.next_stream_id >= 2147483645) {
            return null;
        }
        const sid = _.next_stream_id;
        _.next_stream_id += 2;
        _.active_streams += 1;
        return sid;
    }

    /// Closes an active stream and decrements the concurrency counter.
    pub fn closeStream(*_) {
        if (_.active_streams > 0) {
            _.active_streams -= 1;
        }
    }

    /// Consumes `bytes` from the outbound connection flow-control window.
    pub fn consumeSendWindow(*_, bytes: i64): bool {
        if (bytes > _.send_window) {
            return false;
        }
        _.send_window -= bytes;
        _.io.recordWrite(bytes as u64);
        return true;
    }

    /// Applies an incoming `WINDOW_UPDATE` increment to the outbound flow-control window.
    pub fn applySendWindowUpdate(*_, increment: u32): bool {
        if (increment == 0) {
            return false;
        }
        const next_w = _.send_window + (increment as i64);
        if (next_w > 2147483647) {
            return false;
        }
        _.send_window = next_w;
        return true;
    }

    /// Records a `GOAWAY` frame from the server, preventing new streams.
    pub fn onGoaway(*_, last_stream_id: u32) {
        _.goaway_received = true;
        _.last_goaway_stream_id = last_stream_id;
    }

    /// Records an outgoing HTTP/2 `PING` keepalive frame.
    pub fn sendPing(*_) {
        _.pending_pings += 1;
    }

    /// Records an incoming HTTP/2 `PING ACK` frame.
    pub fn onPingAck(*_) {
        if (_.pending_pings > 0) {
            _.pending_pings -= 1;
        }
    }

    /// Returns true if the connection can accept a new stream immediately.
    pub fn isReady(): bool {
        return _.io.open
            && !_.goaway_received
            && _.active_streams < _.peer_max_concurrent_streams
            && _.send_window > 0;
    }
}

/// Transport connector resolving `EndpointUri` into a `ClientConnection` (`tonic::transport::channel::service::Connector`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct TransportConnector {
    pub tls_enabled: bool,
    pub connect_timeout_ms: u64?,
    pub attempts: u64,
    pub successes: u64,
    pub failures: u64,

    /// Creates a new `TransportConnector`.
    pub static fn new(use_tls: bool, timeout_ms: u64?): TransportConnector {
        return TransportConnector {
            tls_enabled: use_tls,
            connect_timeout_ms: timeout_ms,
            attempts: 0,
            successes: 0,
            failures: 0,
        };
    }

    /// Resolves `uri` and establishes a `ClientConnection`, returning `null` if scheme is unsupported.
    pub fn connectUri(*_, uri: EndpointUri): ClientConnection? {
        _.attempts += 1;
        let io_kind = ClientIoKind.Tcp;
        if (uri.isHttps() || _.tls_enabled) {
            io_kind = ClientIoKind.Tls;
        } else if (bytesEqual(uri.scheme(), "unix")) {
            io_kind = ClientIoKind.Unix;
        } else if (!uri.isHttp()) {
            _.failures += 1;
            return null;
        }
        _.successes += 1;
        let conn = ClientConnection.new(BoxedIo.new(io_kind, 0));
        conn.sendPreface();
        return conn;
    }
}

/// Buffered ring queue of dynamic endpoint `DiscoveryChange` events
/// (`tonic::transport::channel::service::DynamicServiceStream`).
@[Clone, Debug]
pub struct DynamicServiceStream {
    pub queue: [32]DiscoveryChange,
    pub head: usize,
    pub tail: usize,
    pub len_count: usize,
    pub closed: bool,

    /// Creates an empty `DynamicServiceStream`.
    pub static fn new(): DynamicServiceStream {
        const default_uri = EndpointUri.parse("http://127.0.0.1:50051") ?? unreachable;
        let arr: [32]DiscoveryChange = [DiscoveryChange.insert(0, default_uri); 32];
        return DynamicServiceStream {
            queue: arr,
            head: 0,
            tail: 0,
            len_count: 0,
            closed: false,
        };
    }

    /// Pushes a `DiscoveryChange` event into the discovery stream queue.
    pub fn push(*_, ev: DiscoveryChange): bool {
        if (_.closed || _.len_count >= 32) {
            return false;
        }
        _.queue[_.tail] = ev;
        _.tail = (_.tail + 1) % 32;
        _.len_count += 1;
        return true;
    }

    /// Polls the next pending `DiscoveryChange` event, or `null` if empty.
    pub fn pollNext(*_): DiscoveryChange? {
        if (_.len_count == 0) {
            return null;
        }
        const ev = _.queue[_.head];
        _.head = (_.head + 1) % 32;
        _.len_count -= 1;
        return ev;
    }

    /// Marks the discovery stream as closed.
    pub fn close(*_) {
        _.closed = true;
    }

    /// Returns the number of queued discovery events.
    pub fn pendingCount(): usize {
        return _.len_count;
    }
}
