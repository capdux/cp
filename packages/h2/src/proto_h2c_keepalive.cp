// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 connection keepalive PING scheduler, graceful drain coordinator,
// RFC 7540 Section 3.2 `h2c` Upgrade (`HTTP2-Settings` base64url) codec,
// and ALPN `"h2"` / `"h2c"` protocol negotiation helpers.

import {
    Reason,
    REASON_NO_ERROR,
    REASON_PROTOCOL_ERROR,
    REASON_SETTINGS_TIMEOUT,
    StreamId,
} from "./frame_core.cp";
import {
    GoAway,
    Ping,
    PingPayload,
} from "./frame_control.cp";
import {
    DEFAULT_MAX_FRAME_SIZE,
    Settings,
} from "./frame_settings.cp";
import {
    H2Error,
    ProtoError,
    protoErrConn,
} from "./error.cp";
import {
    HeaderMap,
    hpackEqAsciiIgnoreCase,
    hpackEqBytes,
} from "./hpack_header.cp";
import {
    ProtoConnection,
} from "./proto_streams.cp";
import {
    UserPing,
} from "./share.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// ALPN protocol identifier for HTTP/2 over TLS (`"h2"`).
pub const ALPN_H2: string = "h2";
/// Cleartext HTTP/2 upgrade token (`"h2c"`).
pub const ALPN_H2C: string = "h2c";
/// Default HTTP/2 keepalive PING interval (`20,000` ms).
pub const DEFAULT_KEEPALIVE_INTERVAL_MS: u64 = 20000;
/// Default HTTP/2 keepalive PONG timeout (`10,000` ms).
pub const DEFAULT_KEEPALIVE_TIMEOUT_MS: u64 = 10000;
/// Default `SETTINGS` ACK timeout (`10,000` ms).
pub const DEFAULT_SETTINGS_ACK_TIMEOUT_MS: u64 = 10000;

/// State of an HTTP/2 connection keepalive monitor.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum KeepAliveState {
    /// Connection is idle or active; waiting for next keepalive interval.
    Idle,
    /// Keepalive PING has been sent; awaiting PONG before timeout deadline.
    PingSent,
    /// Keepalive PONG timed out; connection should be closed.
    TimedOut,
}

/// Action recommended by [`KeepAliveMonitor.pollTick`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum KeepAliveAction {
    /// No action required at this timestamp.
    None,
    /// Send a keepalive `PING` frame now.
    SendPing,
    /// Close the connection due to keepalive timeout.
    CloseTimeout,
}

/// HTTP/2 connection keepalive PING/PONG liveness monitor.
///
/// Tracks last received frame timestamp, schedules periodic keepalive `PING` frames
/// when idle (or while streams are active), and detects unresponsive peers.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct KeepAliveMonitor {
    /// Current keepalive state.
    pub state: KeepAliveState = KeepAliveState.Idle;
    /// Interval (ms) of inactivity before sending a keepalive PING.
    pub interval_ms: u64 = DEFAULT_KEEPALIVE_INTERVAL_MS;
    /// Maximum time (ms) to wait for a PONG before declaring timeout.
    pub timeout_ms: u64 = DEFAULT_KEEPALIVE_TIMEOUT_MS;
    /// Whether to send keepalive PINGs even when no streams are open.
    pub while_idle: bool = false;
    /// Timestamp (ms) of the last received wire activity.
    pub last_activity_ms: u64 = 0;
    /// Timestamp (ms) when the current keepalive PING was transmitted.
    pub ping_sent_ms: u64 = 0;
    /// Monotonic counter used to generate distinct 8-byte PING payloads.
    pub ping_seq: u64 = 1;
    /// Total keepalive PINGs sent.
    pub pings_sent: u64 = 0;
    /// Total keepalive PONGs received.
    pub pongs_received: u64 = 0;

    /// Creates a new `KeepAliveMonitor`.
    pub static fn new(interval_ms: u64, timeout_ms: u64, while_idle: bool): KeepAliveMonitor {
        return KeepAliveMonitor{
            state: KeepAliveState.Idle,
            interval_ms: interval_ms,
            timeout_ms: timeout_ms,
            while_idle: while_idle,
            last_activity_ms: 0,
            ping_sent_ms: 0,
            ping_seq: 1,
            pings_sent: 0,
            pongs_received: 0,
        };
    }

    /// Records inbound frame activity at `now_ms`, resetting idle timer.
    pub fn recordActivity(*_, now_ms: u64) {
        _.last_activity_ms = now_ms;
    }

    /// Records receipt of a matching keepalive PONG at `now_ms`.
    pub fn recordPong(*_, now_ms: u64) {
        _.last_activity_ms = now_ms;
        _.pongs_received += 1;
        _.state = KeepAliveState.Idle;
    }

    /// Generates the next 8-byte keepalive PING payload.
    pub fn nextPayload(*_): PingPayload {
        const seq = _.ping_seq;
        _.ping_seq += 1;
        return [
            ((seq >> 56) & 0xFF) as u8,
            ((seq >> 48) & 0xFF) as u8,
            ((seq >> 40) & 0xFF) as u8,
            ((seq >> 32) & 0xFF) as u8,
            ((seq >> 24) & 0xFF) as u8,
            ((seq >> 16) & 0xFF) as u8,
            ((seq >> 8) & 0xFF) as u8,
            (seq & 0xFF) as u8,
        ];
    }

    /// Evaluates timers at `now_ms` given whether active streams exist (`has_active_streams`).
    pub fn pollTick(*_, now_ms: u64, has_active_streams: bool): KeepAliveAction {
        if (_.last_activity_ms == 0) {
            _.last_activity_ms = now_ms;
            return KeepAliveAction.None;
        }
        match (_.state) {
            KeepAliveState.Idle => {
                if (!has_active_streams && !_.while_idle) {
                    return KeepAliveAction.None;
                }
                if (now_ms >= _.last_activity_ms && (now_ms - _.last_activity_ms) >= _.interval_ms) {
                    _.state = KeepAliveState.PingSent;
                    _.ping_sent_ms = now_ms;
                    _.pings_sent += 1;
                    return KeepAliveAction.SendPing;
                }
                return KeepAliveAction.None;
            }
            KeepAliveState.PingSent => {
                if (now_ms >= _.ping_sent_ms && (now_ms - _.ping_sent_ms) >= _.timeout_ms) {
                    _.state = KeepAliveState.TimedOut;
                    return KeepAliveAction.CloseTimeout;
                }
                return KeepAliveAction.None;
            }
            KeepAliveState.TimedOut => {
                return KeepAliveAction.CloseTimeout;
            }
        }
    }
}

/// Phase of a two-step RFC 9113 Section 6.8 graceful connection drain.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DrainPhase {
    /// Connection is serving normally.
    Active,
    /// First `GOAWAY(MAX_STREAM_ID, NO_ERROR)` + shutdown `PING` sent; awaiting PONG.
    SentInitialGoAway,
    /// Shutdown `PONG` received and final `GOAWAY(last_processed_id, NO_ERROR)` sent; draining remaining streams.
    DrainingStreams,
    /// All in-flight streams completed or drain deadline expired; connection closed.
    Complete,
}

/// Two-phase graceful HTTP/2 connection drain coordinator (RFC 9113 Section 6.8).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GracefulDrain {
    /// Current drain phase.
    pub phase: DrainPhase = DrainPhase.Active;
    /// Timestamp (ms) when graceful drain started.
    pub started_at_ms: u64 = 0;
    /// Maximum time (ms) to wait for in-flight streams before escalating to abrupt shutdown.
    pub max_drain_ms: u64 = 30000;
    /// Last stream ID locked in by the second `GOAWAY`.
    pub final_last_stream_id: StreamId = StreamId{ raw: 0 };

    /// Creates a new `GracefulDrain` coordinator with `max_drain_ms` timeout.
    pub static fn new(max_drain_ms: u64): GracefulDrain {
        return GracefulDrain{
            phase: DrainPhase.Active,
            started_at_ms: 0,
            max_drain_ms: max_drain_ms,
            final_last_stream_id: StreamId.zero(),
        };
    }

    /// Initiates graceful drain on `conn` at `now_ms`.
    pub fn start(*_, conn: *ProtoConnection, now_ms: u64) {
        match (_.phase) {
            DrainPhase.Active => {
                _.started_at_ms = now_ms;
                _.phase = DrainPhase.SentInitialGoAway;
                conn.gracefulShutdown();
            }
            else => {}
        }
    }

    /// Advances the drain state machine at `now_ms`.
    /// Returns true once the connection has completely drained and closed.
    pub fn poll(*_, conn: *ProtoConnection, now_ms: u64): bool {
        match (_.phase) {
            DrainPhase.Active => return false;
            DrainPhase.SentInitialGoAway => {
                if (!conn.ping_pong.shutdown_ping_pending && !conn.ping_pong.shutdown_ping_queued) {
                    _.final_last_stream_id = conn.streams.lastProcessedId();
                    _.phase = DrainPhase.DrainingStreams;
                }
                if (now_ms >= _.started_at_ms && (now_ms - _.started_at_ms) >= _.max_drain_ms) {
                    conn.abruptShutdown(REASON_NO_ERROR, "drain timeout");
                    _.phase = DrainPhase.Complete;
                    return true;
                }
                return false;
            }
            DrainPhase.DrainingStreams => {
                if (!conn.streams.hasStreams()) {
                    _.phase = DrainPhase.Complete;
                    return true;
                }
                if (now_ms >= _.started_at_ms && (now_ms - _.started_at_ms) >= _.max_drain_ms) {
                    conn.abruptShutdown(REASON_NO_ERROR, "drain timeout");
                    _.phase = DrainPhase.Complete;
                    return true;
                }
                return false;
            }
            DrainPhase.Complete => return true;
        }
    }
}

/// Base64url alphabet (RFC 4648 Section 5, no padding) for `HTTP2-Settings` header.
const B64URL_ALPHABET: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

fn b64UrlDecodeChar(ch: u8): u8 {
    if (ch >= 65 && ch <= 90) { return ch - 65; }       // A-Z -> 0..25
    if (ch >= 97 && ch <= 122) { return ch - 97 + 26; } // a-z -> 26..51
    if (ch >= 48 && ch <= 57) { return ch - 48 + 52; }  // 0-9 -> 52..61
    if (ch == 45) { return 62; }                        // '-' -> 62
    if (ch == 95) { return 63; }                        // '_' -> 63
    return 255;
}

/// Encodes raw `SETTINGS` payload bytes into unpadded base64url for the `HTTP2-Settings` header (RFC 7540 §3.2.1).
pub fn encodeHttp2SettingsHeader(raw_payload: []const u8, dst: []u8): usize {
    let out_pos: usize = 0;
    let i: usize = 0;
    while (i + 3 <= raw_payload.len) {
        if (out_pos + 4 > dst.len) { return 0; }
        const b0 = raw_payload[i] as u32;
        const b1 = raw_payload[i + 1] as u32;
        const b2 = raw_payload[i + 2] as u32;
        const triple = (b0 << 16) | (b1 << 8) | b2;
        dst[out_pos + 0] = B64URL_ALPHABET[((triple >> 18) & 0x3F) as usize];
        dst[out_pos + 1] = B64URL_ALPHABET[((triple >> 12) & 0x3F) as usize];
        dst[out_pos + 2] = B64URL_ALPHABET[((triple >> 6) & 0x3F) as usize];
        dst[out_pos + 3] = B64URL_ALPHABET[(triple & 0x3F) as usize];
        out_pos += 4;
        i += 3;
    }
    const rem = raw_payload.len - i;
    if (rem == 1) {
        if (out_pos + 2 > dst.len) { return 0; }
        const b0 = raw_payload[i] as u32;
        dst[out_pos + 0] = B64URL_ALPHABET[((b0 >> 2) & 0x3F) as usize];
        dst[out_pos + 1] = B64URL_ALPHABET[((b0 << 4) & 0x3F) as usize];
        out_pos += 2;
    } else if (rem == 2) {
        if (out_pos + 3 > dst.len) { return 0; }
        const b0 = raw_payload[i] as u32;
        const b1 = raw_payload[i + 1] as u32;
        const pair = (b0 << 8) | b1;
        dst[out_pos + 0] = B64URL_ALPHABET[((pair >> 10) & 0x3F) as usize];
        dst[out_pos + 1] = B64URL_ALPHABET[((pair >> 4) & 0x3F) as usize];
        dst[out_pos + 2] = B64URL_ALPHABET[((pair << 2) & 0x3F) as usize];
        out_pos += 3;
    }
    return out_pos;
}

/// Decodes an unpadded base64url `HTTP2-Settings` header value into raw `SETTINGS` payload bytes.
/// Returns bytes written, or `0` on invalid base64url input or buffer overflow.
pub fn decodeHttp2SettingsHeader(encoded: []const u8, dst: []u8): usize {
    if (encoded.len == 0 || (encoded.len % 4) == 1) {
        return 0;
    }
    let out_pos: usize = 0;
    let i: usize = 0;
    while (i + 4 <= encoded.len) {
        const c0 = b64UrlDecodeChar(encoded[i + 0]);
        const c1 = b64UrlDecodeChar(encoded[i + 1]);
        const c2 = b64UrlDecodeChar(encoded[i + 2]);
        const c3 = b64UrlDecodeChar(encoded[i + 3]);
        if (c0 > 63 || c1 > 63 || c2 > 63 || c3 > 63) {
            return 0;
        }
        if (out_pos + 3 > dst.len) { return 0; }
        const triple = ((c0 as u32) << 18) | ((c1 as u32) << 12) | ((c2 as u32) << 6) | (c3 as u32);
        dst[out_pos + 0] = ((triple >> 16) & 0xFF) as u8;
        dst[out_pos + 1] = ((triple >> 8) & 0xFF) as u8;
        dst[out_pos + 2] = (triple & 0xFF) as u8;
        out_pos += 3;
        i += 4;
    }
    const rem = encoded.len - i;
    if (rem == 2) {
        const c0 = b64UrlDecodeChar(encoded[i + 0]);
        const c1 = b64UrlDecodeChar(encoded[i + 1]);
        if (c0 > 63 || c1 > 63 || out_pos + 1 > dst.len) { return 0; }
        dst[out_pos] = (((c0 as u32) << 2) | ((c1 as u32) >> 4)) as u8;
        out_pos += 1;
    } else if (rem == 3) {
        const c0 = b64UrlDecodeChar(encoded[i + 0]);
        const c1 = b64UrlDecodeChar(encoded[i + 1]);
        const c2 = b64UrlDecodeChar(encoded[i + 2]);
        if (c0 > 63 || c1 > 63 || c2 > 63 || out_pos + 2 > dst.len) { return 0; }
        const v = ((c0 as u32) << 12) | ((c1 as u32) << 6) | (c2 as u32);
        dst[out_pos + 0] = ((v >> 10) & 0xFF) as u8;
        dst[out_pos + 1] = ((v >> 2) & 0xFF) as u8;
        out_pos += 2;
    }
    return out_pos;
}

/// Checks whether a set of HTTP/1.1 request headers requests an RFC 7540 `h2c` upgrade.
pub fn isH2cUpgradeRequest(headers: HeaderMap): bool {
    let has_upgrade_h2c = false;
    let has_http2_settings = false;
    let i: usize = 0;
    while (i < headers.count) {
        const n = headers.entries[i].field_name;
        const v = headers.entries[i].field_value;
        if (hpackEqAsciiIgnoreCase(n, "upgrade") && hpackEqAsciiIgnoreCase(v, ALPN_H2C)) {
            has_upgrade_h2c = true;
        }
        if (hpackEqAsciiIgnoreCase(n, "http2-settings") && v.len > 0) {
            has_http2_settings = true;
        }
        i += 1;
    }
    return has_upgrade_h2c && has_http2_settings;
}

/// Checks whether an ALPN negotiated protocol identifier is HTTP/2 (`"h2"` or `"h2c"`).
pub fn isAlpnHttp2(alpn: []const u8): bool {
    return hpackEqBytes(alpn, ALPN_H2) || hpackEqBytes(alpn, ALPN_H2C);
}

/// Summary of differences between two HTTP/2 [`Settings`] frames (`diffSettings`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SettingsDiff {
    /// True if `SETTINGS_HEADER_TABLE_SIZE` changed.
    pub header_table_size_changed: bool = false;
    /// True if `SETTINGS_ENABLE_PUSH` changed.
    pub enable_push_changed: bool = false;
    /// True if `SETTINGS_MAX_CONCURRENT_STREAMS` changed.
    pub max_concurrent_streams_changed: bool = false;
    /// True if `SETTINGS_INITIAL_WINDOW_SIZE` changed.
    pub initial_window_size_changed: bool = false;
    /// True if `SETTINGS_MAX_FRAME_SIZE` changed.
    pub max_frame_size_changed: bool = false;
    /// True if `SETTINGS_MAX_HEADER_LIST_SIZE` changed.
    pub max_header_list_size_changed: bool = false;
    /// True if `SETTINGS_ENABLE_CONNECT_PROTOCOL` changed.
    pub enable_connect_protocol_changed: bool = false;
    /// Total number of fields that differ.
    pub changed_count: usize = 0;

    /// Returns true if no setting parameters differ.
    pub fn isEmpty(): bool {
        return _.changed_count == 0;
    }
}

fn optU32Eq(a: u32?, b: u32?): bool {
    if (va := a) {
        if (vb := b) {
            return va == vb;
        }
        return false;
    }
    if (_ := b) {
        return false;
    }
    return true;
}

/// Computes a field-by-field [`SettingsDiff`] between `prev` and `next`.
pub fn diffSettings(prev: Settings, next: Settings): SettingsDiff {
    let d = SettingsDiff{
        header_table_size_changed: !optU32Eq(prev.opt_header_table_size, next.opt_header_table_size),
        enable_push_changed: !optU32Eq(prev.opt_enable_push, next.opt_enable_push),
        max_concurrent_streams_changed: !optU32Eq(prev.opt_max_concurrent_streams, next.opt_max_concurrent_streams),
        initial_window_size_changed: !optU32Eq(prev.opt_initial_window_size, next.opt_initial_window_size),
        max_frame_size_changed: !optU32Eq(prev.opt_max_frame_size, next.opt_max_frame_size),
        max_header_list_size_changed: !optU32Eq(prev.opt_max_header_list_size, next.opt_max_header_list_size),
        enable_connect_protocol_changed: !optU32Eq(prev.opt_enable_connect_protocol, next.opt_enable_connect_protocol),
        changed_count: 0,
    };
    if (d.header_table_size_changed) { d.changed_count += 1; }
    if (d.enable_push_changed) { d.changed_count += 1; }
    if (d.max_concurrent_streams_changed) { d.changed_count += 1; }
    if (d.initial_window_size_changed) { d.changed_count += 1; }
    if (d.max_frame_size_changed) { d.changed_count += 1; }
    if (d.max_header_list_size_changed) { d.changed_count += 1; }
    if (d.enable_connect_protocol_changed) { d.changed_count += 1; }
    return d;
}

/// Merges non-null parameters from `overlay` on top of `base` [`Settings`].
pub fn mergeSettings(base: Settings, overlay: Settings): Settings {
    let out = base;
    if (v := overlay.opt_header_table_size) { out.opt_header_table_size = v; }
    if (v := overlay.opt_enable_push) { out.opt_enable_push = v; }
    if (v := overlay.opt_max_concurrent_streams) { out.opt_max_concurrent_streams = v; }
    if (v := overlay.opt_initial_window_size) { out.opt_initial_window_size = v; }
    if (v := overlay.opt_max_frame_size) { out.opt_max_frame_size = v; }
    if (v := overlay.opt_max_header_list_size) { out.opt_max_header_list_size = v; }
    if (v := overlay.opt_enable_connect_protocol) { out.opt_enable_connect_protocol = v; }
    return out;
}

/// Parsed RFC 7838 `Alt-Svc` alternative service advertisement entry.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AltSvcEntry {
    /// Advertised ALPN protocol token (e.g., `"h2"`, `"h3"`).
    pub protocol: string = "";
    /// Alternative authority host:port (e.g., `":443"`, `"alt.example.com:8443"`).
    pub authority: string = "";
    /// Max-age lifetime in seconds (`ma=`, default `86400`).
    pub max_age_secs: u64 = 86400;
    /// Whether `persist=1` was specified.
    pub persist: bool = false;
    /// True if parsing succeeded.
    pub valid: bool = false;
}

/// Parses the first alternative service entry from an RFC 7838 `Alt-Svc` header value
/// (e.g. `h2=":443"; ma=2592000; persist=1`).
pub fn parseAltSvcFirst(header_val: []const u8): AltSvcEntry {
    let invalid = AltSvcEntry{
        protocol: "",
        authority: "",
        max_age_secs: 86400,
        persist: false,
        valid: false,
    };
    if (header_val.len == 0 || hpackEqAsciiIgnoreCase(header_val, "clear")) {
        return invalid;
    }
    let pos: usize = 0;
    while (pos < header_val.len && (header_val[pos] == 32 || header_val[pos] == 9)) {
        pos += 1;
    }
    const proto_start = pos;
    while (pos < header_val.len && header_val[pos] != 61 && header_val[pos] != 44 && header_val[pos] != 59) {
        pos += 1;
    }
    if (pos >= header_val.len || header_val[pos] != 61 || pos == proto_start) {
        return invalid;
    }
    const proto_slice = header_val[proto_start..pos];
    pos += 1; // skip '='

    if (pos >= header_val.len || header_val[pos] != 34) {
        return invalid;
    }
    pos += 1; // skip opening '"'
    const auth_start = pos;
    while (pos < header_val.len && header_val[pos] != 34) {
        pos += 1;
    }
    if (pos >= header_val.len || pos == auth_start) {
        return invalid;
    }
    const auth_slice = header_val[auth_start..pos];
    pos += 1; // skip closing '"'

    let entry = AltSvcEntry{
        protocol: proto_slice,
        authority: auth_slice,
        max_age_secs: 86400,
        persist: false,
        valid: true,
    };

    // Parse optional '; ma=N' / '; persist=1' parameters up to comma or end.
    while (pos < header_val.len && header_val[pos] != 44) {
        while (pos < header_val.len && (header_val[pos] == 59 || header_val[pos] == 32 || header_val[pos] == 9)) {
            pos += 1;
        }
        if (pos >= header_val.len || header_val[pos] == 44) {
            break;
        }
        const k_start = pos;
        while (pos < header_val.len && header_val[pos] != 61 && header_val[pos] != 59 && header_val[pos] != 44) {
            pos += 1;
        }
        const k_slice = header_val[k_start..pos];
        if (pos < header_val.len && header_val[pos] == 61) {
            pos += 1;
            const v_start = pos;
            while (pos < header_val.len && header_val[pos] != 59 && header_val[pos] != 44 && header_val[pos] != 32) {
                pos += 1;
            }
            const v_slice = header_val[v_start..pos];
            if (hpackEqAsciiIgnoreCase(k_slice, "ma")) {
                let parsed: u64 = 0;
                let j: usize = 0;
                let ok_num = v_slice.len > 0;
                while (j < v_slice.len) {
                    if (v_slice[j] < 48 || v_slice[j] > 57) {
                        ok_num = false;
                        break;
                    }
                    parsed = parsed * 10 + ((v_slice[j] - 48) as u64);
                    j += 1;
                }
                if (ok_num) {
                    entry.max_age_secs = parsed;
                }
            } else if (hpackEqAsciiIgnoreCase(k_slice, "persist") && hpackEqBytes(v_slice, "1")) {
                entry.persist = true;
            }
        }
    }

    return entry;
}
