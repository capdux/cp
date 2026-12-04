// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 connection control state machines: Peer, GoAway, PingPong, Settings, and Config.
// Mirrors `h2::proto::{peer, go_away, ping_pong, settings, mod}`.

import {
    Reason,
    REASON_NO_ERROR,
    REASON_PROTOCOL_ERROR,
    StreamId,
} from "./frame_core.cp";
import {
    GoAway,
    Ping,
    PING_SHUTDOWN_PAYLOAD,
    PING_USER_PAYLOAD,
} from "./frame_control.cp";
import {
    DEFAULT_INITIAL_WINDOW_SIZE,
    DEFAULT_MAX_FRAME_SIZE,
    DEFAULT_SETTINGS_HEADER_TABLE_SIZE,
    MAX_INITIAL_WINDOW_SIZE,
    Settings,
} from "./frame_settings.cp";
import {
    PollState,
    ProtoError,
    SendError,
    UserError,
    protoErrConn,
} from "./error.cp";
import {
    Codec,
    framedWriteBufferGoAway,
    framedWriteBufferPing,
    framedWriteBufferSettings,
    framedWriteSetMaxFrameSize,
    framedWriteUpdateHeaderTableSize,
} from "./codec_framed_write.cp";
import {
    framedReadApplyHeaderTableSize,
    framedReadQueueHeaderTableSize,
    framedReadSetMaxFrameSize,
    framedReadSetMaxHeaderListSize,
} from "./codec_framed_read.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Unsigned 32-bit HTTP/2 flow-control window size (`proto::WindowSize`).
pub type WindowSize = u32;

/// Maximum RFC 9113 flow-control window size (`2^31 - 1` = `2,147,483,647`).
pub const MAX_WINDOW_SIZE: u32 = 0x7FFF_FFFF;
/// Default maximum number of pending locally-reset streams retained for race handling.
pub const DEFAULT_RESET_STREAM_MAX: usize = 50;
/// Default maximum concurrent send streams if remote does not advertise a limit.
pub const DEFAULT_REMOTE_RESET_STREAM_MAX: usize = 20;
/// Default maximum send buffer size per stream (`400 KiB`).
pub const DEFAULT_MAX_SEND_BUFFER_SIZE_CONFIG: usize = 409600;
/// Default local pending accept reset count limit.
pub const DEFAULT_MAX_PENDING_ACCEPT_RESET_STREAMS: usize = 20;

/// Identifies whether the local endpoint is acting as an HTTP/2 Client or Server (`proto::peer::Dyn`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PeerKind {
    /// Local endpoint is a Client (initiates odd stream IDs `1, 3, 5, ...`).
    Client,
    /// Local endpoint is a Server (initiates even stream IDs `2, 4, 6, ...`).
    Server,

    /// Returns true if this peer is a Server.
    pub fn isServer(): bool {
        match (_) {
            PeerKind.Server => return true;
            PeerKind.Client => return false;
        }
    }

    /// Returns true if this peer is a Client.
    pub fn isClient(): bool {
        match (_) {
            PeerKind.Client => return true;
            PeerKind.Server => return false;
        }
    }

    /// Returns the first stream ID this peer is allowed to initiate (`1` for client, `2` for server).
    pub fn firstStreamId(): StreamId {
        match (_) {
            PeerKind.Client => return StreamId.fromU32(1);
            PeerKind.Server => return StreamId.fromU32(2);
        }
    }

    /// Returns true if `id` is a valid stream ID initiated by the local peer.
    pub fn isLocalInit(id: StreamId): bool {
        if (id.isZero()) {
            return false;
        }
        match (_) {
            PeerKind.Client => return id.isClientInitiated();
            PeerKind.Server => return id.isServerInitiated();
        }
    }

    /// Returns true if `id` is a valid stream ID initiated by the remote peer.
    pub fn isRemoteInit(id: StreamId): bool {
        if (id.isZero()) {
            return false;
        }
        match (_) {
            PeerKind.Client => return id.isServerInitiated();
            PeerKind.Server => return id.isClientInitiated();
        }
    }
}

/// Trait abstracting Client vs Server peer-specific protocol behavior (`proto::Peer`).
pub trait Peer {
    /// Returns the [`PeerKind`] (`Client` or `Server`).
    fn peerKind(): PeerKind;
    /// Returns true if server push is permitted to be initiated by this peer.
    fn canInitiatePush(): bool;
}

/// Client peer implementation of [`Peer`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClientPeer {
    /// Marker field.
    pub is_client: bool = true;
}

impl Peer for ClientPeer {
    fn peerKind(): PeerKind {
        return PeerKind.Client;
    }

    fn canInitiatePush(): bool {
        return false;
    }
}

/// Server peer implementation of [`Peer`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ServerPeer {
    /// Marker field.
    pub is_server: bool = true;
}

impl Peer for ServerPeer {
    fn peerKind(): PeerKind {
        return PeerKind.Server;
    }

    fn canInitiatePush(): bool {
        return true;
    }
}

/// Connection configuration parameters (`proto::Config`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Config {
    /// Initial stream ID for locally initiated streams (`1` for client, `2` for server).
    pub next_stream_id: StreamId = StreamId{ raw: 1 };
    /// Initial maximum send buffer size per stream.
    pub initial_max_send_streams: usize = 100;
    /// Maximum number of locally reset streams kept in the reset queue.
    pub reset_stream_max: usize = DEFAULT_RESET_STREAM_MAX;
    /// Maximum duration (ms) to keep locally reset streams.
    pub reset_stream_duration_ms: u64 = 30000;
    /// Maximum remote resets before sending `ENHANCE_YOUR_CALM`.
    pub remote_reset_stream_max: usize = DEFAULT_REMOTE_RESET_STREAM_MAX;
    /// Maximum pending accept reset streams.
    pub max_pending_accept_reset_streams: usize = DEFAULT_MAX_PENDING_ACCEPT_RESET_STREAMS;
    /// Local `SETTINGS` advertised during handshake.
    pub settings: Settings;
    /// Initial target connection-level flow control window size.
    pub initial_conn_window_size: u32 = DEFAULT_INITIAL_WINDOW_SIZE;
    /// Maximum send buffer bytes per stream.
    pub max_send_buffer_size: usize = DEFAULT_MAX_SEND_BUFFER_SIZE_CONFIG;
    /// Whether `h2` automatically adjusts flow control windows.
    pub adaptive_window: bool = false;

    /// Returns default client connection [`Config`].
    pub static fn defaultClient(): Config {
        let s = Settings.default();
        s.setInitialWindowSize(DEFAULT_INITIAL_WINDOW_SIZE);
        s.setMaxFrameSize(DEFAULT_MAX_FRAME_SIZE);
        s.setEnablePush(false);
        return Config{
            next_stream_id: StreamId.fromU32(1),
            initial_max_send_streams: 100,
            reset_stream_max: DEFAULT_RESET_STREAM_MAX,
            reset_stream_duration_ms: 30000,
            remote_reset_stream_max: DEFAULT_REMOTE_RESET_STREAM_MAX,
            max_pending_accept_reset_streams: DEFAULT_MAX_PENDING_ACCEPT_RESET_STREAMS,
            settings: s,
            initial_conn_window_size: DEFAULT_INITIAL_WINDOW_SIZE,
            max_send_buffer_size: DEFAULT_MAX_SEND_BUFFER_SIZE_CONFIG,
            adaptive_window: false,
        };
    }

    /// Returns default server connection [`Config`].
    pub static fn defaultServer(): Config {
        let s = Settings.default();
        s.setInitialWindowSize(DEFAULT_INITIAL_WINDOW_SIZE);
        s.setMaxFrameSize(DEFAULT_MAX_FRAME_SIZE);
        return Config{
            next_stream_id: StreamId.fromU32(2),
            initial_max_send_streams: 100,
            reset_stream_max: DEFAULT_RESET_STREAM_MAX,
            reset_stream_duration_ms: 30000,
            remote_reset_stream_max: DEFAULT_REMOTE_RESET_STREAM_MAX,
            max_pending_accept_reset_streams: DEFAULT_MAX_PENDING_ACCEPT_RESET_STREAMS,
            settings: s,
            initial_conn_window_size: DEFAULT_INITIAL_WINDOW_SIZE,
            max_send_buffer_size: DEFAULT_MAX_SEND_BUFFER_SIZE_CONFIG,
            adaptive_window: false,
        };
    }
}

/// Lifecycle state of a connection-level `GOAWAY` handshake (`proto::go_away::GoingAway`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GoAwayPhase {
    /// Connection is open; no GOAWAY initiated.
    Open,
    /// Graceful/abrupt GOAWAY queued and awaiting wire transmission.
    Queued,
    /// GOAWAY has been buffered into the codec and is flushing.
    GoingAway,
    /// Connection is completely shut down.
    Closed,
}

/// Reason why a GOAWAY was triggered (`proto::go_away::CloseReason`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CloseReason {
    /// Normal graceful shutdown (`NO_ERROR`).
    Graceful,
    /// Abrupt protocol or user error shutdown.
    Abrupt,
}

/// Connection-level `GOAWAY` state machine (`proto::GoAway`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ProtoGoAway {
    /// Current phase of the GOAWAY state machine.
    pub phase: GoAwayPhase = GoAwayPhase.Open;
    /// Pending or last transmitted `GOAWAY` frame.
    pub frame: GoAway = GoAway{ last_id: StreamId{ raw: 0 }, error_code: Reason{ code: 0 }, debug_bytes: "" };
    /// Whether the connection should immediately close once GOAWAY is flushed.
    pub should_close_now: bool = false;
    /// Highest stream ID communicated in the last GOAWAY.
    pub last_processed_id: StreamId = StreamId{ raw: 0 };

    /// Creates a new open `ProtoGoAway` tracker.
    pub static fn new(): ProtoGoAway {
        return ProtoGoAway{
            phase: GoAwayPhase.Open,
            frame: GoAway.new(StreamId.zero(), REASON_NO_ERROR),
            should_close_now: false,
            last_processed_id: StreamId.zero(),
        };
    }

    /// Initiates a GOAWAY with `frame`, enforcing RFC 9113 monotonic `last_stream_id` decrease.
    pub fn goAway(*_, f: GoAway) {
        match (_.phase) {
            GoAwayPhase.Open => {
                _.frame = f;
                _.last_processed_id = f.lastStreamId();
                _.phase = GoAwayPhase.Queued;
                if (!f.reason().isNoError()) {
                    _.should_close_now = true;
                }
            }
            GoAwayPhase.Queued => {
                // Only lower last_stream_id or escalate error reason.
                if (f.lastStreamId().le(_.last_processed_id)) {
                    _.frame = f;
                    _.last_processed_id = f.lastStreamId();
                }
                if (!f.reason().isNoError()) {
                    _.should_close_now = true;
                }
            }
            GoAwayPhase.GoingAway => {
                if (f.lastStreamId().lt(_.last_processed_id) || !f.reason().isNoError()) {
                    _.frame = f;
                    _.last_processed_id = f.lastStreamId();
                    _.phase = GoAwayPhase.Queued;
                    if (!f.reason().isNoError()) {
                        _.should_close_now = true;
                    }
                }
            }
            GoAwayPhase.Closed => {}
        }
    }

    /// Queues a graceful shutdown GOAWAY (`NO_ERROR`, `StreamId::MAX`).
    pub fn goAwayNow(*_, f: GoAway) {
        _.should_close_now = true;
        _.goAway(f);
    }

    /// Returns true if a GOAWAY frame is waiting to be sent.
    pub fn isQueued(): bool {
        match (_.phase) {
            GoAwayPhase.Queued => return true;
            else => return false;
        }
    }

    /// Returns true if the connection is currently going away or closed.
    pub fn isGoingAway(): bool {
        match (_.phase) {
            GoAwayPhase.Open => return false;
            else => return true;
        }
    }

    /// Returns true if the connection should close immediately upon flushing GOAWAY.
    pub fn shouldCloseNow(): bool {
        return _.should_close_now;
    }

    /// Polls and buffers any queued GOAWAY frame into `codec`.
    pub fn pollGoAway(*_, codec: *Codec): GoAway? {
        match (_.phase) {
            GoAwayPhase.Queued => {
                if (_ := framedWriteBufferGoAway(&codec.writer, _.frame)) {
                    return null;
                }
                _.phase = if (_.should_close_now) GoAwayPhase.Closed else GoAwayPhase.GoingAway;
                return _.frame;
            }
            else => return null;
        }
    }
}

/// Action returned when receiving an incoming `PING` or `PONG` frame (`proto::ping_pong::ReceivedPing`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ReceivedPing {
    /// Incoming PING received; PONG has been queued.
    MustAck,
    /// Incoming PONG matched a pending user PING.
    UserPong,
    /// Incoming PONG matched the graceful shutdown PING.
    ShutdownPong,
    /// Incoming PONG was unsolicited or unknown (ignored per RFC 9113).
    UnknownPong,
}

/// State of user-initiated PINGs (`proto::ping_pong::UserPings`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum UserPingState {
    /// No user PING currently in flight.
    Idle,
    /// User PING queued to be written to the codec.
    PendingSend,
    /// User PING written to wire; awaiting peer's PONG.
    AwaitingPong,
    /// Matching PONG received; ready to deliver to user.
    PongReceived,
    /// Connection closed before PONG arrived.
    Closed,
}

/// Connection-level `PING` / `PONG` state machine (`proto::PingPong`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PingPong {
    /// Pending peer PONG payload to echo back.
    pub pending_pong: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    /// True if a peer PING requires a PONG response.
    pub has_pending_pong: bool = false;
    /// Pending outgoing user PING payload.
    pub user_payload: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    /// Current user PING lifecycle state.
    pub user_state: UserPingState = UserPingState.Idle;
    /// True if a graceful shutdown PING has been sent and awaits PONG.
    pub shutdown_ping_pending: bool = false;
    /// True if the graceful shutdown PING needs to be written to wire.
    pub shutdown_ping_queued: bool = false;

    /// Creates a fresh idle `PingPong` state machine.
    pub static fn new(): PingPong {
        const z: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        return PingPong{
            pending_pong: z,
            has_pending_pong: false,
            user_payload: z,
            user_state: UserPingState.Idle,
            shutdown_ping_pending: false,
            shutdown_ping_queued: false,
        };
    }

    /// Queues a user-initiated `PING` with `payload`.
    /// Returns `UserError.SendPingWhilePending` if another user PING is already in flight.
    pub fn sendUserPing(*_, payload: [8]u8): UserError? {
        match (_.user_state) {
            UserPingState.Idle => {
                _.user_payload = payload;
                _.user_state = UserPingState.PendingSend;
                return null;
            }
            else => return UserError.SendPingWhilePending;
        }
    }

    /// Queues the graceful-shutdown `PING` frame (`PING_SHUTDOWN_PAYLOAD`).
    pub fn pingShutdown(*_) {
        if (!_.shutdown_ping_pending && !_.shutdown_ping_queued) {
            _.shutdown_ping_queued = true;
        }
    }

    /// Handles an incoming `PING` or `PONG` frame from the remote peer.
    pub fn recvPing(*_, frame: Ping): ReceivedPing {
        if (!frame.isAck()) {
            _.pending_pong = frame.payload();
            _.has_pending_pong = true;
            return ReceivedPing.MustAck;
        }
        const incoming = frame.payload();
        if (_.shutdown_ping_pending && eq8(incoming, PING_SHUTDOWN_PAYLOAD)) {
            _.shutdown_ping_pending = false;
            return ReceivedPing.ShutdownPong;
        }
        match (_.user_state) {
            UserPingState.AwaitingPong => {
                if (eq8(incoming, _.user_payload)) {
                    _.user_state = UserPingState.PongReceived;
                    return ReceivedPing.UserPong;
                }
            }
            else => {}
        }
        return ReceivedPing.UnknownPong;
    }

    /// Polls whether a user PONG has been received, resetting state to `Idle` when consumed.
    pub fn pollUserPong(*_): ([8]u8)? {
        match (_.user_state) {
            UserPingState.PongReceived => {
                _.user_state = UserPingState.Idle;
                return _.user_payload;
            }
            else => return null;
        }
    }

    /// Flushes any queued PONG, shutdown PING, or user PING frames into `codec`.
    pub fn sendPending(*_, codec: *Codec): bool {
        let sent_any = false;
        if (_.has_pending_pong) {
            const pong_frame = Ping.pong(_.pending_pong);
            if (_ := framedWriteBufferPing(&codec.writer, pong_frame)) {
                return sent_any;
            }
            _.has_pending_pong = false;
            sent_any = true;
        }
        if (_.shutdown_ping_queued) {
            const sp = Ping.shutdown();
            if (_ := framedWriteBufferPing(&codec.writer, sp)) {
                return sent_any;
            }
            _.shutdown_ping_queued = false;
            _.shutdown_ping_pending = true;
            sent_any = true;
        }
        match (_.user_state) {
            UserPingState.PendingSend => {
                const up = Ping.new(_.user_payload);
                if (_ := framedWriteBufferPing(&codec.writer, up)) {
                    return sent_any;
                }
                _.user_state = UserPingState.AwaitingPong;
                sent_any = true;
            }
            else => {}
        }
        return sent_any;
    }
}

fn eq8(a: [8]u8, b: [8]u8): bool {
    let i: usize = 0;
    while (i < 8) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Local SETTINGS transmission state (`proto::settings::Local`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LocalSettingsState {
    /// Local settings are synchronized with the peer.
    Synced,
    /// Local settings are queued to be sent to the peer.
    ToSend,
    /// Local settings were sent and we are awaiting the peer's `SETTINGS` ACK.
    WaitingAck,
}

/// Connection-level `SETTINGS` negotiation state machine (`proto::Settings`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ProtoSettings {
    /// Current local settings.
    pub local: Settings;
    /// State of local settings transmission/ACK.
    pub local_state: LocalSettingsState = LocalSettingsState.ToSend;
    /// Remote settings received from the peer awaiting ACK/application.
    pub remote: Settings? = null;
    /// True if we owe the peer a `SETTINGS` ACK frame.
    pub need_send_ack: bool = false;
    /// Whether the peer's initial SETTINGS frame has been received.
    pub remote_received_initial: bool = false;

    /// Creates a new `ProtoSettings` tracker initialized with `local_settings`.
    pub static fn new(local_settings: Settings): ProtoSettings {
        return ProtoSettings{
            local: local_settings,
            local_state: LocalSettingsState.ToSend,
            remote: null,
            need_send_ack: false,
            remote_received_initial: false,
        };
    }

    /// Queues updated local settings to send to the peer.
    /// Returns `UserError.SendSettingsWhilePending` if previous local settings are unacknowledged.
    pub fn sendSettings(*_, next: Settings): UserError? {
        match (_.local_state) {
            LocalSettingsState.Synced => {
                _.local = next;
                _.local_state = LocalSettingsState.ToSend;
                return null;
            }
            else => return UserError.SendSettingsWhilePending;
        }
    }

    /// Processes an incoming `SETTINGS` frame from the remote peer.
    ///
    /// Returns `ProtoError` if an unsolicited `SETTINGS` ACK is received.
    pub fn recvSettings(*_, frame: Settings, codec: *Codec): ProtoError? {
        if (frame.isAck()) {
            match (_.local_state) {
                LocalSettingsState.WaitingAck => {
                    _.local_state = LocalSettingsState.Synced;
                    // Apply local SETTINGS_MAX_FRAME_SIZE & SETTINGS_HEADER_TABLE_SIZE on ACK.
                    if (mfs := _.local.maxFrameSize()) {
                        * = framedReadSetMaxFrameSize(&codec.reader, mfs);
                    }
                    if (mhls := _.local.maxHeaderListSize()) {
                        framedReadSetMaxHeaderListSize(&codec.reader, mhls as usize);
                    }
                    if (hts := _.local.headerTableSize()) {
                        framedReadApplyHeaderTableSize(&codec.reader, hts as usize);
                    }
                    return null;
                }
                else => {
                    return protoErrConn(REASON_PROTOCOL_ERROR, "received unexpected SETTINGS ACK");
                }
            }
        }
        // Non-ACK remote settings: record for application and schedule ACK.
        _.remote = frame;
        _.need_send_ack = true;
        _.remote_received_initial = true;

        if (mfs := frame.maxFrameSize()) {
            * = framedWriteSetMaxFrameSize(&codec.writer, mfs);
        }
        if (hts := frame.headerTableSize()) {
            framedWriteUpdateHeaderTableSize(&codec.writer, hts as usize);
        }
        return null;
    }

    /// Buffers pending outgoing `SETTINGS` or `SETTINGS` ACK frames into `codec`.
    pub fn sendPendingAck(*_, codec: *Codec): bool {
        let sent_any = false;
        match (_.local_state) {
            LocalSettingsState.ToSend => {
                if (hts := _.local.headerTableSize()) {
                    framedReadQueueHeaderTableSize(&codec.reader, hts as usize);
                }
                if (_ := framedWriteBufferSettings(&codec.writer, _.local)) {
                    return sent_any;
                }
                _.local_state = LocalSettingsState.WaitingAck;
                sent_any = true;
            }
            else => {}
        }
        if (_.need_send_ack) {
            if (_ := framedWriteBufferSettings(&codec.writer, Settings.ack())) {
                return sent_any;
            }
            _.need_send_ack = false;
            sent_any = true;
        }
        return sent_any;
    }

    /// Takes the latest unapplied remote `SETTINGS` frame, if any.
    pub fn takeRemote(*_): Settings? {
        const r = _.remote;
        _.remote = null;
        return r;
    }
}
