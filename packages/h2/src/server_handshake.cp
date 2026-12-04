// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 ServerHandshake state machine, RFC 8441 Extended CONNECT helpers,
// SettingsOrder builder, ConnectionStats, and in-memory loopback ConnectionDriver.
// Mirrors `h2::server` (`src/server.rs`), `h2::frame::settings`, and `h2::proto::connection`.

import {
    HEADER_LEN,
    Head,
    Kind,
    Reason,
    REASON_NO_ERROR,
    REASON_PROTOCOL_ERROR,
    StreamId,
} from "./frame_core.cp";
import {
    SETTING_ID_ENABLE_CONNECT_PROTOCOL,
    SETTING_ID_ENABLE_PUSH,
    SETTING_ID_HEADER_TABLE_SIZE,
    SETTING_ID_INITIAL_WINDOW_SIZE,
    SETTING_ID_MAX_CONCURRENT_STREAMS,
    SETTING_ID_MAX_FRAME_SIZE,
    SETTING_ID_MAX_HEADER_LIST_SIZE,
    Setting,
    SettingKind,
    Settings,
} from "./frame_settings.cp";
import {
    H2Error,
    PollUnit,
    ProtoError,
    Protocol,
    UserError,
} from "./error.cp";
import {
    HeaderMap,
    hpackEqBytes,
} from "./hpack_header.cp";
import {
    ClientConnection,
    HttpRequestHead,
} from "./client.cp";
import {
    AcceptedRequest,
    ServerBuilder,
    ServerConnection,
    malformedRequest,
} from "./server.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Number of known RFC 9113 / RFC 8441 HTTP/2 SETTINGS parameter kinds (`7`).
pub const SETTINGS_ORDER_MAX_LEN: usize = 7;

/// Custom wire serialization ordering for HTTP/2 `SETTINGS` parameters.
///
/// Mirrors `h2::frame::SettingsOrder` / `SettingsOrderBuilder`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SettingsOrder {
    /// Ordered sequence of setting parameter kinds.
    pub order: [7]SettingKind = [
        SettingKind.HeaderTableSize,
        SettingKind.EnablePush,
        SettingKind.MaxConcurrentStreams,
        SettingKind.InitialWindowSize,
        SettingKind.MaxFrameSize,
        SettingKind.MaxHeaderListSize,
        SettingKind.EnableConnectProtocol,
    ];
    /// Number of entries configured in `order[0..count]`.
    pub count: usize = 7;

    /// Returns the default RFC 9113 ascending ID order (`1, 2, 3, 4, 5, 6, 8`).
    pub static fn default(): SettingsOrder {
        const arr: [7]SettingKind = [
            SettingKind.HeaderTableSize,
            SettingKind.EnablePush,
            SettingKind.MaxConcurrentStreams,
            SettingKind.InitialWindowSize,
            SettingKind.MaxFrameSize,
            SettingKind.MaxHeaderListSize,
            SettingKind.EnableConnectProtocol,
        ];
        return SettingsOrder{ order: arr, count: 7 };
    }

    /// Creates an empty `SettingsOrder` for custom builder population.
    pub static fn empty(): SettingsOrder {
        const arr: [7]SettingKind = [
            SettingKind.HeaderTableSize,
            SettingKind.HeaderTableSize,
            SettingKind.HeaderTableSize,
            SettingKind.HeaderTableSize,
            SettingKind.HeaderTableSize,
            SettingKind.HeaderTableSize,
            SettingKind.HeaderTableSize,
        ];
        return SettingsOrder{ order: arr, count: 0 };
    }

    /// Appends `kind` to the custom ordering if not already present.
    pub fn push(*_, kind: SettingKind): bool {
        if (_.count >= SETTINGS_ORDER_MAX_LEN) {
            return false;
        }
        let i: usize = 0;
        while (i < _.count) {
            if (settingKindEq(_.order[i], kind)) {
                return false;
            }
            i += 1;
        }
        _.order[_.count] = kind;
        _.count += 1;
        return true;
    }

    /// Encodes `settings` into `dst` at `offset` following this custom [`SettingsOrder`].
    pub fn encodeSettings(settings: Settings, dst: []u8, offset: usize): usize {
        if (settings.isAck()) {
            return settings.encode(dst, offset);
        }
        // Count how many ordered settings are populated.
        let populated: usize = 0;
        let i: usize = 0;
        while (i < _.count) {
            if (_ := getSettingValue(settings, _.order[i])) {
                populated += 1;
            }
            i += 1;
        }
        const plen = populated * 6;
        if (offset + HEADER_LEN + plen > dst.len) {
            return 0;
        }
        const h = Head.new(Kind.Settings, settings.flags.asU8(), StreamId.zero());
        * = h.encode(plen, dst, offset);
        let pos = offset + HEADER_LEN;
        let j: usize = 0;
        while (j < _.count) {
            if (val := getSettingValue(settings, _.order[j])) {
                const s = Setting{ param_kind: _.order[j], val: val };
                pos += s.encode(dst, pos);
            }
            j += 1;
        }
        return pos - offset;
    }
}

fn settingKindEq(a: SettingKind, b: SettingKind): bool {
    const s_a = Setting{ param_kind: a, val: 0 };
    const s_b = Setting{ param_kind: b, val: 0 };
    return s_a.wireId() == s_b.wireId();
}

fn getSettingValue(s: Settings, kind: SettingKind): u32? {
    match (kind) {
        SettingKind.HeaderTableSize => return s.opt_header_table_size;
        SettingKind.EnablePush => return s.opt_enable_push;
        SettingKind.MaxConcurrentStreams => return s.opt_max_concurrent_streams;
        SettingKind.InitialWindowSize => return s.opt_initial_window_size;
        SettingKind.MaxFrameSize => return s.opt_max_frame_size;
        SettingKind.MaxHeaderListSize => return s.opt_max_header_list_size;
        SettingKind.EnableConnectProtocol => return s.opt_enable_connect_protocol;
    }
}

/// Phase of an incremental [`ServerHandshake`] (`h2::server::Handshake`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ServerHandshakePhase {
    /// Reading and verifying the 24-byte client preface (`PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n`).
    ReadingPreface,
    /// Reading the client's initial `SETTINGS` frame and flushing server `SETTINGS` + `ACK`.
    NegotiatingSettings,
    /// Handshake complete; server is ready to accept HTTP/2 requests.
    Complete,
    /// Handshake failed due to invalid preface or protocol error.
    Failed,
}

/// Incremental HTTP/2 server handshake state machine (`h2::server::Handshake`).
@[Copy, Clone, Debug]
pub struct ServerHandshake {
    /// Current handshake phase.
    pub phase: ServerHandshakePhase = ServerHandshakePhase.ReadingPreface;
    /// Underlying server connection.
    pub conn: ServerConnection;

    /// Begins a new incremental server handshake from `builder`.
    pub static fn start(builder: ServerBuilder): ServerHandshake {
        let mut_b = builder;
        return ServerHandshake{
            phase: ServerHandshakePhase.ReadingPreface,
            conn: mut_b.handshake(),
        };
    }

    /// Ingests incoming client handshake bytes and advances phase.
    pub fn pollInbound(*_, src: []const u8): usize {
        const consumed = _.conn.ingestBytes(src);
        if (_.conn.preface.failed) {
            _.phase = ServerHandshakePhase.Failed;
            return consumed;
        }
        if (_ := _.conn.inner.last_error) {
            _.phase = ServerHandshakePhase.Failed;
            return consumed;
        }
        if (_.conn.preface.complete) {
            if (_.conn.inner.remote_settings_received) {
                * = _.conn.poll();
                _.phase = ServerHandshakePhase.Complete;
            } else {
                _.phase = ServerHandshakePhase.NegotiatingSettings;
            }
        }
        return consumed;
    }

    /// Flushes server `SETTINGS` and `SETTINGS ACK` bytes into `dst`.
    pub fn pollOutbound(*_, dst: []u8): usize {
        * = _.conn.poll();
        return _.conn.flushOutbound(dst);
    }

    /// Returns true once the server handshake has completed.
    pub fn isComplete(): bool {
        match (_.phase) {
            ServerHandshakePhase.Complete => return true;
            else => return false;
        }
    }

    /// Extracts the initialized [`ServerConnection`].
    pub fn finish(): ServerConnection {
        return _.conn;
    }
}

/// RFC 8441 Extended CONNECT protocol classification (WebSocket / WebTransport over HTTP/2).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ExtendedConnectKind {
    /// Not an Extended CONNECT request.
    None,
    /// RFC 8441 WebSocket over HTTP/2 (`:protocol = "websocket"`).
    WebSocket,
    /// WebTransport over HTTP/2 (`:protocol = "webtransport"`).
    WebTransport,
    /// Custom/extension `:protocol` token.
    Custom,
}

/// Classifies an accepted request for RFC 8441 Extended CONNECT handling.
pub fn classifyExtendedConnect(req: HttpRequestHead): ExtendedConnectKind {
    if (!hpackEqBytes(req.method, "CONNECT")) {
        return ExtendedConnectKind.None;
    }
    if (proto := req.protocol) {
        if (hpackEqBytes(proto.asStr(), "websocket")) {
            return ExtendedConnectKind.WebSocket;
        }
        if (hpackEqBytes(proto.asStr(), "webtransport")) {
            return ExtendedConnectKind.WebTransport;
        }
        if (!proto.isEmpty()) {
            return ExtendedConnectKind.Custom;
        }
    }
    return ExtendedConnectKind.None;
}

/// Validates an RFC 8441 WebSocket-over-HTTP/2 request (`sec-websocket-version: 13`, `:scheme`, `:path`).
pub fn validateWebSocketConnect(sid: StreamId, req: HttpRequestHead): ProtoError? {
    if (_ := req.scheme) {
        // ok
    } else {
        return malformedRequest(sid, "WebSocket CONNECT missing :scheme");
    }
    if (_ := req.path) {
        // ok
    } else {
        return malformedRequest(sid, "WebSocket CONNECT missing :path");
    }
    if (ver := req.headers.get("sec-websocket-version")) {
        if (!hpackEqBytes(ver, "13")) {
            return malformedRequest(sid, "unsupported sec-websocket-version");
        }
    }
    return null;
}

/// Telemetry & operational statistics for an HTTP/2 connection.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ConnectionStats {
    /// Total wire bytes transferred client -> server.
    pub client_to_server_bytes: u64 = 0;
    /// Total wire bytes transferred server -> client.
    pub server_to_client_bytes: u64 = 0;
    /// Total client frames buffered.
    pub client_frames_sent: u64 = 0;
    /// Total server frames buffered.
    pub server_frames_sent: u64 = 0;
    /// Number of driver pump iterations executed.
    pub pump_cycles: u64 = 0;
}

/// In-memory loopback driver pumping wire frames directly between a [`ClientConnection`]
/// and a [`ServerConnection`] for deterministic zero-socket testing and verification.
@[Copy, Clone, Debug]
pub struct LoopbackDriver {
    /// Cumulative transfer statistics.
    pub stats: ConnectionStats = ConnectionStats{
        client_to_server_bytes: 0,
        server_to_client_bytes: 0,
        client_frames_sent: 0,
        server_frames_sent: 0,
        pump_cycles: 0,
    };

    /// Creates a new `LoopbackDriver`.
    pub static fn new(): LoopbackDriver {
        return LoopbackDriver{
            stats: ConnectionStats{
                client_to_server_bytes: 0,
                server_to_client_bytes: 0,
                client_frames_sent: 0,
                server_frames_sent: 0,
                pump_cycles: 0,
            },
        };
    }

    /// Pumps one round of queued bytes in both directions (`client <-> server`).
    /// Returns total bytes moved in this cycle.
    pub fn pumpOnce(*_, client: *ClientConnection, server: *ServerConnection): usize {
        let scratch: [16384]u8 = [0; 16384];
        let moved: usize = 0;

        * = client.poll();
        const c_out = client.flushOutbound(scratch[0..16384]);
        if (c_out > 0) {
            * = server.ingestBytes(scratch[0..c_out]);
            _.stats.client_to_server_bytes += c_out as u64;
            moved += c_out;
        }

        * = server.poll();
        const s_out = server.flushOutbound(scratch[0..16384]);
        if (s_out > 0) {
            * = client.ingestBytes(scratch[0..s_out]);
            _.stats.server_to_client_bytes += s_out as u64;
            moved += s_out;
        }

        _.stats.client_frames_sent = client.inner.codec.writer.frames_buffered;
        _.stats.server_frames_sent = server.inner.codec.writer.frames_buffered;
        _.stats.pump_cycles += 1;
        return moved;
    }

    /// Pumps until quiescent (0 bytes moved) or `max_rounds` is reached.
    pub fn pumpUntilIdle(*_, client: *ClientConnection, server: *ServerConnection, max_rounds: usize): usize {
        let total: usize = 0;
        let round: usize = 0;
        while (round < max_rounds) {
            const m = _.pumpOnce(client, server);
            total += m;
            if (m == 0) {
                break;
            }
            round += 1;
        }
        return total;
    }
}
