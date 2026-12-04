// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 stream core primitives: FlowControl, State, Buffer, and Counts.
// Mirrors `h2::proto::streams::{flow_control, state, buffer, counts}`.

import {
    Reason,
    REASON_CANCEL,
    REASON_FLOW_CONTROL_ERROR,
    REASON_NO_ERROR,
    REASON_PROTOCOL_ERROR,
    REASON_STREAM_CLOSED,
    StreamId,
} from "./frame_core.cp";
import {
    DEFAULT_INITIAL_WINDOW_SIZE,
} from "./frame_settings.cp";
import {
    Initiator,
    ProtoError,
    protoErrConn,
    protoErrStream,
} from "./error.cp";
import {
    MAX_WINDOW_SIZE,
    PeerKind,
    WindowSize,
} from "./proto_control.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Maximum number of buffered frames per stream in [`StreamBuffer`].
pub const STREAM_BUFFER_CAP: usize = 32;

/// HTTP/2 stream or connection flow-control window (`proto::streams::FlowControl`).
///
/// Tracks `window_size` (which may become temporarily negative when `SETTINGS_INITIAL_WINDOW_SIZE`
/// decreases) and `available` bytes ready to send or receive.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FlowControl {
    /// Current flow-control window size (signed `i64` to allow negative values per RFC 9113 §6.9.2).
    pub window_size: i64 = 65535;
    /// Available positive capacity (`max(0, window_size)`).
    pub avail_bytes: WindowSize = DEFAULT_INITIAL_WINDOW_SIZE;

    /// Creates a new `FlowControl` initialized to `initial_size`.
    pub static fn new(initial_size: WindowSize): FlowControl {
        const clamped = if (initial_size > MAX_WINDOW_SIZE) MAX_WINDOW_SIZE else initial_size;
        return FlowControl{
            window_size: clamped as i64,
            avail_bytes: clamped,
        };
    }

    /// Returns the signed current window size.
    pub fn windowSize(): i64 {
        return _.window_size;
    }

    /// Returns the non-negative available window capacity.
    pub fn available(): WindowSize {
        return _.avail_bytes;
    }

    /// Returns true if available window capacity is zero.
    pub fn isUnavailable(): bool {
        return _.avail_bytes == 0;
    }

    /// Claims `sz` bytes of available capacity (e.g., when reserving or receiving DATA).
    /// Returns `ProtoError` (`FLOW_CONTROL_ERROR`) if `sz > avail_bytes`.
    pub fn claimCapacity(*_, sz: WindowSize): ProtoError? {
        if (sz > _.avail_bytes) {
            return protoErrConn(REASON_FLOW_CONTROL_ERROR, "flow control window exceeded");
        }
        _.avail_bytes -= sz;
        return null;
    }

    /// Decrements `window_size` by `sz` (called when sending or receiving a DATA frame).
    /// Returns `ProtoError` (`FLOW_CONTROL_ERROR`) on underflow below `-MAX_WINDOW_SIZE`.
    pub fn sendData(*_, sz: WindowSize): ProtoError? {
        if ((sz as i64) > _.window_size) {
            return protoErrConn(REASON_FLOW_CONTROL_ERROR, "send_data exceeds flow control window");
        }
        _.window_size -= sz as i64;
        if (_.window_size < (_.avail_bytes as i64)) {
            _.avail_bytes = if (_.window_size > 0) (_.window_size as WindowSize) else 0;
        }
        return null;
    }

    /// Decrements `window_size` and `avail_bytes` when receiving flow-controlled DATA bytes.
    pub fn recvData(*_, sz: WindowSize): ProtoError? {
        if ((sz as i64) > _.window_size) {
            return protoErrConn(REASON_FLOW_CONTROL_ERROR, "received data exceeds flow control window");
        }
        _.window_size -= sz as i64;
        if (_.avail_bytes >= sz) {
            _.avail_bytes -= sz;
        } else {
            _.avail_bytes = 0;
        }
        return null;
    }

    /// Increases `window_size` by `inc` (from `WINDOW_UPDATE` or `SETTINGS_INITIAL_WINDOW_SIZE` delta).
    ///
    /// Returns `ProtoError` (`FLOW_CONTROL_ERROR`) if `window_size + inc > MAX_WINDOW_SIZE`.
    pub fn incWindow(*_, inc: WindowSize): ProtoError? {
        const next = _.window_size + (inc as i64);
        if (next > (MAX_WINDOW_SIZE as i64)) {
            return protoErrConn(REASON_FLOW_CONTROL_ERROR, "flow control window overflow");
        }
        _.window_size = next;
        if (_.window_size > 0) {
            const avail_next = (_.avail_bytes as i64) + (inc as i64);
            if (avail_next > _.window_size) {
                _.avail_bytes = _.window_size as WindowSize;
            } else if (avail_next > 0) {
                _.avail_bytes = avail_next as WindowSize;
            }
        }
        return null;
    }

    /// Decreases `window_size` by `dec_amount` (from a lowered `SETTINGS_INITIAL_WINDOW_SIZE`).
    pub fn decWindow(*_, dec_amount: WindowSize): ProtoError? {
        _.window_size -= dec_amount as i64;
        if (_.window_size <= 0) {
            _.avail_bytes = 0;
        } else if ((_.avail_bytes as i64) > _.window_size) {
            _.avail_bytes = _.window_size as WindowSize;
        }
        return null;
    }

    /// Assigns `sz` bytes of additional available capacity (e.g. `release_capacity`).
    pub fn assignCapacity(*_, sz: WindowSize): ProtoError? {
        const next_avail = (_.avail_bytes as i64) + (sz as i64);
        if (next_avail > (MAX_WINDOW_SIZE as i64)) {
            return protoErrConn(REASON_FLOW_CONTROL_ERROR, "assign capacity overflow");
        }
        _.avail_bytes = next_avail as WindowSize;
        return null;
    }

    /// Computes how many bytes should be announced in a `WINDOW_UPDATE` frame, if any.
    pub fn unclaimedCapacity(): WindowSize {
        if (_.window_size <= 0) {
            return 0;
        }
        const win = _.window_size as WindowSize;
        if (_.avail_bytes >= win) {
            return _.avail_bytes - win;
        }
        return 0;
    }
}

/// Direction-specific state of a half-open or open stream (`proto::streams::state::Peer`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PeerState {
    /// Awaiting initial `HEADERS` frame.
    AwaitingHeaders,
    /// Streaming `DATA` frames (and optional trailing `HEADERS`).
    Streaming,
}

/// Lifecycle state of an HTTP/2 stream (RFC 9113 Section 5.1, `proto::streams::state::Inner`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum InnerState {
    /// Stream has not yet been opened.
    Idle,
    /// Local peer reserved stream via `PUSH_PROMISE`.
    ReservedLocal,
    /// Remote peer reserved stream via `PUSH_PROMISE`.
    ReservedRemote,
    /// Stream is open in both directions (`local` and `remote`).
    Open,
    /// Local side sent `END_STREAM`; remote side still open.
    HalfClosedLocal,
    /// Remote side sent `END_STREAM`; local side still open.
    HalfClosedRemote,
    /// Stream is closed cleanly or via reset/error.
    Closed,
}

/// Cause of stream closure (`proto::streams::state::Cause`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CloseCause {
    /// Both sides sent `END_STREAM` cleanly.
    EndStream,
    /// Stream was reset locally or remotely with a [`Reason`].
    Reset,
    /// Connection-level error terminated the stream.
    ConnectionError,
    /// Stream was scheduled for local reset (`RST_STREAM` queued).
    Scheduled,
}

/// Full HTTP/2 stream state machine (`proto::streams::State`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct StreamState {
    /// RFC 9113 stream lifecycle state.
    pub inner: InnerState = InnerState.Idle;
    /// Local direction sub-state (`AwaitingHeaders` or `Streaming`).
    pub local_peer: PeerState = PeerState.AwaitingHeaders;
    /// Remote direction sub-state (`AwaitingHeaders` or `Streaming`).
    pub remote_peer: PeerState = PeerState.AwaitingHeaders;
    /// Closure cause when `inner == Closed`.
    pub close_cause: CloseCause = CloseCause.EndStream;
    /// Error reason when closed via reset or error.
    pub close_reason: Reason = Reason{ code: 0 };
    /// Party that initiated closure.
    pub close_initiator: Initiator = Initiator.Library;

    /// Returns a fresh `Idle` stream state.
    pub static fn idle(): StreamState {
        return StreamState{
            inner: InnerState.Idle,
            local_peer: PeerState.AwaitingHeaders,
            remote_peer: PeerState.AwaitingHeaders,
            close_cause: CloseCause.EndStream,
            close_reason: REASON_NO_ERROR,
            close_initiator: Initiator.Library,
        };
    }

    /// Returns true if the stream is in `Idle`.
    pub fn isIdle(): bool {
        match (_.inner) {
            InnerState.Idle => return true;
            else => return false;
        }
    }

    /// Returns true if the stream is completely `Closed`.
    pub fn isClosed(): bool {
        match (_.inner) {
            InnerState.Closed => return true;
            else => return false;
        }
    }

    /// Returns true if the local send side is closed.
    pub fn isSendClosed(): bool {
        match (_.inner) {
            InnerState.HalfClosedLocal => return true;
            InnerState.Closed => return true;
            InnerState.ReservedRemote => return true;
            else => return false;
        }
    }

    /// Returns true if the remote recv side is closed.
    pub fn isRecvClosed(): bool {
        match (_.inner) {
            InnerState.HalfClosedRemote => return true;
            InnerState.Closed => return true;
            InnerState.ReservedLocal => return true;
            else => return false;
        }
    }

    /// Returns true if the stream is open for sending `DATA` frames.
    pub fn isSendStreaming(): bool {
        match (_.inner) {
            InnerState.Open => {
                match (_.local_peer) {
                    PeerState.Streaming => return true;
                    else => return false;
                }
            }
            InnerState.HalfClosedRemote => {
                match (_.local_peer) {
                    PeerState.Streaming => return true;
                    else => return false;
                }
            }
            else => return false;
        }
    }

    /// Returns true if the stream is open for receiving `DATA` frames.
    pub fn isRecvStreaming(): bool {
        match (_.inner) {
            InnerState.Open => {
                match (_.remote_peer) {
                    PeerState.Streaming => return true;
                    else => return false;
                }
            }
            InnerState.HalfClosedLocal => {
                match (_.remote_peer) {
                    PeerState.Streaming => return true;
                    else => return false;
                }
            }
            else => return false;
        }
    }

    /// Transitions state on sending `HEADERS` (`is_end_stream`, `is_informational`).
    pub fn sendOpen(*_, is_end_stream: bool, is_informational: bool): ProtoError? {
        if (is_informational) {
            // 1xx responses do not advance state to Streaming.
            if (_.isSendClosed()) {
                return protoErrConn(REASON_STREAM_CLOSED, "cannot send 1xx on send-closed stream");
            }
            return null;
        }
        match (_.inner) {
            InnerState.Idle => {
                _.local_peer = PeerState.Streaming;
                _.inner = if (is_end_stream) InnerState.HalfClosedLocal else InnerState.Open;
                return null;
            }
            InnerState.ReservedLocal => {
                _.local_peer = PeerState.Streaming;
                _.inner = if (is_end_stream) InnerState.Closed else InnerState.HalfClosedRemote;
                return null;
            }
            InnerState.Open => {
                _.local_peer = PeerState.Streaming;
                if (is_end_stream) {
                    _.inner = InnerState.HalfClosedLocal;
                }
                return null;
            }
            InnerState.HalfClosedRemote => {
                _.local_peer = PeerState.Streaming;
                if (is_end_stream) {
                    _.inner = InnerState.Closed;
                    _.close_cause = CloseCause.EndStream;
                }
                return null;
            }
            else => {
                return protoErrConn(REASON_STREAM_CLOSED, "send_open on closed stream");
            }
        }
    }

    /// Transitions state on receiving `HEADERS` (`is_end_stream`, `is_informational`).
    pub fn recvOpen(*_, sid: StreamId, is_end_stream: bool, is_informational: bool): ProtoError? {
        if (is_informational) {
            if (_.isRecvClosed()) {
                return protoErrStream(sid, REASON_STREAM_CLOSED, "received 1xx on recv-closed stream");
            }
            return null;
        }
        match (_.inner) {
            InnerState.Idle => {
                _.remote_peer = PeerState.Streaming;
                _.inner = if (is_end_stream) InnerState.HalfClosedRemote else InnerState.Open;
                return null;
            }
            InnerState.ReservedRemote => {
                _.remote_peer = PeerState.Streaming;
                _.inner = if (is_end_stream) InnerState.Closed else InnerState.HalfClosedLocal;
                return null;
            }
            InnerState.Open => {
                _.remote_peer = PeerState.Streaming;
                if (is_end_stream) {
                    _.inner = InnerState.HalfClosedRemote;
                }
                return null;
            }
            InnerState.HalfClosedLocal => {
                _.remote_peer = PeerState.Streaming;
                if (is_end_stream) {
                    _.inner = InnerState.Closed;
                    _.close_cause = CloseCause.EndStream;
                }
                return null;
            }
            else => {
                return protoErrStream(sid, REASON_STREAM_CLOSED, "received HEADERS on closed stream");
            }
        }
    }

    /// Transitions state on receiving `END_STREAM` (`DATA` or trailer `HEADERS`).
    pub fn recvClose(*_) {
        match (_.inner) {
            InnerState.Open => {
                _.inner = InnerState.HalfClosedRemote;
            }
            InnerState.HalfClosedLocal => {
                _.inner = InnerState.Closed;
                _.close_cause = CloseCause.EndStream;
            }
            else => {}
        }
    }

    /// Transitions state on sending `END_STREAM` (`DATA` or trailer `HEADERS`).
    pub fn sendClose(*_) {
        match (_.inner) {
            InnerState.Open => {
                _.inner = InnerState.HalfClosedLocal;
            }
            InnerState.HalfClosedRemote => {
                _.inner = InnerState.Closed;
                _.close_cause = CloseCause.EndStream;
            }
            else => {}
        }
    }

    /// Transitions state to `ReservedLocal` (server sending `PUSH_PROMISE`).
    pub fn reserveLocal(*_): ProtoError? {
        match (_.inner) {
            InnerState.Idle => {
                _.inner = InnerState.ReservedLocal;
                return null;
            }
            else => return protoErrConn(REASON_PROTOCOL_ERROR, "reserve_local on non-idle stream");
        }
    }

    /// Transitions state to `ReservedRemote` (client receiving `PUSH_PROMISE`).
    pub fn reserveRemote(*_): ProtoError? {
        match (_.inner) {
            InnerState.Idle => {
                _.inner = InnerState.ReservedRemote;
                return null;
            }
            else => return protoErrConn(REASON_PROTOCOL_ERROR, "reserve_remote on non-idle stream");
        }
    }

    /// Transitions state to `Closed` due to `RST_STREAM` with `reason` and `initiator`.
    pub fn setReset(*_, reason: Reason, init: Initiator) {
        _.inner = InnerState.Closed;
        _.close_cause = CloseCause.Reset;
        _.close_reason = reason;
        _.close_initiator = init;
    }

    /// Schedules a local reset (`RST_STREAM` queued).
    pub fn setScheduledReset(*_, reason: Reason) {
        _.inner = InnerState.Closed;
        _.close_cause = CloseCause.Scheduled;
        _.close_reason = reason;
        _.close_initiator = Initiator.Library;
    }

    /// Returns true if the stream was reset locally or remotely.
    pub fn isReset(): bool {
        match (_.inner) {
            InnerState.Closed => {
                match (_.close_cause) {
                    CloseCause.Reset => return true;
                    CloseCause.Scheduled => return true;
                    else => return false;
                }
            }
            else => return false;
        }
    }
}

/// Kind of buffered event inside a stream's pending queue (`proto::streams::buffer`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BufferedEventKind {
    /// Empty slot.
    Empty,
    /// Buffered `DATA` payload slice.
    Data,
    /// Buffered `HEADERS` frame notification.
    Headers,
    /// Buffered `TRAILERS` notification.
    Trailers,
    /// Buffered `RST_STREAM` error code.
    Reset,
}

/// Single entry inside a per-stream FIFO [`StreamBuffer`].
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BufferedEvent {
    /// Event discriminant.
    pub kind: BufferedEventKind = BufferedEventKind.Empty;
    /// Byte slice payload (for `Data`).
    pub data: []const u8 = "";
    /// Whether `END_STREAM` was set on this event.
    pub end_stream: bool = false;
    /// Error code (for `Reset`).
    pub reason: Reason = Reason{ code: 0 };
}

/// Fixed-capacity ring-buffer FIFO for per-stream pending frames (`proto::streams::Buffer`).
@[Copy, Clone, Debug]
pub struct StreamBuffer {
    /// Ring-buffer slots.
    pub items: [32]BufferedEvent = [BufferedEvent{
        kind: BufferedEventKind.Empty,
        data: "",
        end_stream: false,
        reason: Reason{ code: 0 },
    }; 32];
    /// Head index (next item to pop).
    pub head: usize = 0;
    /// Number of queued items (`0..=STREAM_BUFFER_CAP`).
    pub count: usize = 0;
    /// Total queued DATA payload bytes.
    pub queued_bytes: usize = 0;

    /// Creates an empty `StreamBuffer`.
    pub static fn new(): StreamBuffer {
        const empty_ev = BufferedEvent{
            kind: BufferedEventKind.Empty,
            data: "",
            end_stream: false,
            reason: Reason{ code: 0 },
        };
        const arr: [32]BufferedEvent = [empty_ev; 32];
        return StreamBuffer{
            items: arr,
            head: 0,
            count: 0,
            queued_bytes: 0,
        };
    }

    /// Returns true if the buffer has no queued events.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Returns the number of queued events.
    pub fn len(): usize {
        return _.count;
    }

    /// Pushes an event onto the back of the FIFO; returns false if full.
    pub fn pushBack(*_, ev: BufferedEvent): bool {
        if (_.count >= STREAM_BUFFER_CAP) {
            return false;
        }
        const tail = (_.head + _.count) % STREAM_BUFFER_CAP;
        _.items[tail] = ev;
        _.count += 1;
        match (ev.kind) {
            BufferedEventKind.Data => {
                _.queued_bytes += ev.data.len;
            }
            else => {}
        }
        return true;
    }

    /// Pops the front event from the FIFO, or returns `null` if empty.
    pub fn popFront(*_): BufferedEvent? {
        if (_.count == 0) {
            return null;
        }
        const ev = _.items[_.head];
        _.head = (_.head + 1) % STREAM_BUFFER_CAP;
        _.count -= 1;
        match (ev.kind) {
            BufferedEventKind.Data => {
                if (_.queued_bytes >= ev.data.len) {
                    _.queued_bytes -= ev.data.len;
                } else {
                    _.queued_bytes = 0;
                }
            }
            else => {}
        }
        return ev;
    }

    /// Clears all queued events and resets byte counters.
    pub fn clear(*_) {
        _.head = 0;
        _.count = 0;
        _.queued_bytes = 0;
    }
}

/// Active stream concurrency & reset counters (`proto::streams::Counts`).
///
/// Enforces `SETTINGS_MAX_CONCURRENT_STREAMS` for both locally and remotely initiated streams,
/// and tracks local/remote reset flood protection limits.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Counts {
    /// Local peer role (`Client` or `Server`).
    pub peer: PeerKind = PeerKind.Client;
    /// Maximum concurrent streams the remote peer may open (our `SETTINGS_MAX_CONCURRENT_STREAMS`).
    pub max_recv_streams: usize = 100;
    /// Current number of open remote-initiated streams.
    pub num_recv_streams: usize = 0;
    /// Maximum concurrent streams we may open (peer's `SETTINGS_MAX_CONCURRENT_STREAMS`).
    pub max_send_streams: usize = 100;
    /// Current number of open locally-initiated streams.
    pub num_send_streams: usize = 0;
    /// Number of locally-initiated streams currently queued waiting for concurrency slots.
    pub num_pending_open: usize = 0;
    /// Number of locally-reset streams currently retained in the reset queue.
    pub num_local_reset_streams: usize = 0;
    /// Maximum locally-reset streams retained.
    pub max_local_reset_streams: usize = 50;
    /// Number of remote-reset streams received on unopened/pending-accept streams.
    pub num_pending_accept_reset_streams: usize = 0;
    /// Maximum allowed pending-accept remote resets before `ENHANCE_YOUR_CALM`.
    pub max_pending_accept_reset_streams: usize = 20;
    /// Total count of remote `RST_STREAM` frames observed.
    pub num_remote_reset_streams: usize = 0;
    /// Maximum remote resets allowed before flood protection triggers.
    pub max_remote_reset_streams: usize = 20;

    /// Creates a new `Counts` tracker for `peer_kind`.
    pub static fn new(peer_kind: PeerKind, max_send: usize, max_recv: usize): Counts {
        return Counts{
            peer: peer_kind,
            max_recv_streams: max_recv,
            num_recv_streams: 0,
            max_send_streams: max_send,
            num_send_streams: 0,
            num_pending_open: 0,
            num_local_reset_streams: 0,
            max_local_reset_streams: 50,
            num_pending_accept_reset_streams: 0,
            max_pending_accept_reset_streams: 20,
            num_remote_reset_streams: 0,
            max_remote_reset_streams: 20,
        };
    }

    /// Returns true if we have capacity to open another locally-initiated stream.
    pub fn canIncNumSendStreams(): bool {
        return _.num_send_streams < _.max_send_streams;
    }

    /// Increments `num_send_streams`.
    pub fn incNumSendStreams(*_) {
        _.num_send_streams += 1;
    }

    /// Decrements `num_send_streams` (saturating at 0).
    pub fn decNumSendStreams(*_) {
        if (_.num_send_streams > 0) {
            _.num_send_streams -= 1;
        }
    }

    /// Returns true if the remote peer has capacity to open another stream.
    pub fn canIncNumRecvStreams(): bool {
        return _.num_recv_streams < _.max_recv_streams;
    }

    /// Increments `num_recv_streams`.
    pub fn incNumRecvStreams(*_) {
        _.num_recv_streams += 1;
    }

    /// Decrements `num_recv_streams` (saturating at 0).
    pub fn decNumRecvStreams(*_) {
        if (_.num_recv_streams > 0) {
            _.num_recv_streams -= 1;
        }
    }

    /// Updates `max_send_streams` from the remote peer's `SETTINGS_MAX_CONCURRENT_STREAMS`.
    pub fn applyRemoteMaxConcurrentStreams(*_, max_val: usize) {
        _.max_send_streams = max_val;
    }

    /// Updates `max_recv_streams` from our local `SETTINGS_MAX_CONCURRENT_STREAMS`.
    pub fn applyLocalMaxConcurrentStreams(*_, max_val: usize) {
        _.max_recv_streams = max_val;
    }

    /// Returns true if any active send or recv streams remain open.
    pub fn hasStreams(): bool {
        return _.num_send_streams > 0 || _.num_recv_streams > 0;
    }

    /// Returns true if `num_local_reset_streams` exceeds `max_local_reset_streams`.
    pub fn hasTooManyLocalResets(): bool {
        return _.num_local_reset_streams > _.max_local_reset_streams;
    }

    /// Records a remote `RST_STREAM` and returns true if flood limit is exceeded.
    pub fn recordRemoteReset(*_): bool {
        _.num_remote_reset_streams += 1;
        return _.num_remote_reset_streams > _.max_remote_reset_streams;
    }
}
