// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 stream reset expiration queue, CVE-2023-44487 rapid-reset protection,
// RFC 9113 Section 5.1 state transition validator, and Counts transition hooks.
// Mirrors `h2::proto::streams::{recv, counts, state}`.

import {
    Kind,
    Reason,
    REASON_CANCEL,
    REASON_ENHANCE_YOUR_CALM,
    REASON_NO_ERROR,
    REASON_PROTOCOL_ERROR,
    REASON_STREAM_CLOSED,
    StreamId,
} from "./frame_core.cp";
import {
    Initiator,
    ProtoError,
    protoErrConn,
    protoErrStream,
} from "./error.cp";
import {
    PeerKind,
} from "./proto_control.cp";
import {
    CloseCause,
    Counts,
    InnerState,
    PeerState,
    StreamState,
} from "./proto_streams_core.cp";
import {
    STREAM_STORE_CAP,
    Store,
    StreamKey,
} from "./proto_streams_store.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Maximum number of locally-reset stream timestamps retained in [`ResetExpirationQueue`].
pub const RESET_QUEUE_CAP: usize = 64;
/// Default retention duration for locally-reset streams (`30,000` ms = 30s).
pub const DEFAULT_RESET_RETENTION_MS: u64 = 30000;
/// Sliding window duration for rapid-reset flood detection (`10,000` ms = 10s).
pub const DEFAULT_RESET_FLOOD_WINDOW_MS: u64 = 10000;

/// Entry recording a locally-reset stream and the timestamp when it was reset.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ResetExpirationEntry {
    /// Slab key of the locally-reset stream.
    pub key: StreamKey = StreamKey{ index: 0, valid: false };
    /// Associated 31-bit stream ID.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Monotonic timestamp (ms) when `RST_STREAM` was queued.
    pub reset_at_ms: u64 = 0;
    /// True if this slot is active.
    pub active: bool = false;
}

/// Queue tracking locally-reset streams until they expire or exceed `max_local_reset_streams`.
///
/// Mirrors `h2::proto::streams::recv::Indices` reset expiration management (`src/proto/streams/recv.rs`).
@[Copy, Clone, Debug]
pub struct ResetExpirationQueue {
    /// Ring buffer of reset expiration entries.
    pub entries: [64]ResetExpirationEntry;
    /// Read cursor (oldest entry).
    pub head: usize = 0;
    /// Number of active entries.
    pub count: usize = 0;
    /// Maximum entries retained before evicting oldest.
    pub max_retained: usize = 50;
    /// Retention duration in milliseconds.
    pub retention_ms: u64 = DEFAULT_RESET_RETENTION_MS;

    /// Creates a new `ResetExpirationQueue`.
    pub static fn new(max_retained: usize, retention_ms: u64): ResetExpirationQueue {
        const empty = ResetExpirationEntry{
            key: StreamKey.none(),
            stream_id: StreamId.zero(),
            reset_at_ms: 0,
            active: false,
        };
        const arr: [64]ResetExpirationEntry = [empty; 64];
        const capped = if (max_retained > RESET_QUEUE_CAP) RESET_QUEUE_CAP else max_retained;
        return ResetExpirationQueue{
            entries: arr,
            head: 0,
            count: 0,
            max_retained: capped,
            retention_ms: retention_ms,
        };
    }

    /// Returns the number of tracked locally-reset streams.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns true if no locally-reset streams are currently tracked.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Records a locally-reset stream at `now_ms`, evicting oldest entries if capacity exceeded.
    pub fn push(*_, store: *Store, counts: *Counts, key: StreamKey, sid: StreamId, now_ms: u64): usize {
        let evicted: usize = 0;
        while (_.count >= _.max_retained && _.count > 0) {
            if (_.evictOldest(store, counts)) {
                evicted += 1;
            } else {
                break;
            }
        }
        if (_.count >= RESET_QUEUE_CAP) {
            return evicted;
        }
        const tail = (_.head + _.count) % RESET_QUEUE_CAP;
        _.entries[tail] = ResetExpirationEntry{
            key: key,
            stream_id: sid,
            reset_at_ms: now_ms,
            active: true,
        };
        _.count += 1;
        if (key.valid && key.index < STREAM_STORE_CAP) {
            store.slab[key.index].is_pending_reset_expiration = true;
        }
        return evicted;
    }

    /// Evicts the oldest entry from the queue and releases its stream slot if eligible.
    pub fn evictOldest(*_, store: *Store, counts: *Counts): bool {
        if (_.count == 0) {
            return false;
        }
        const entry = _.entries[_.head];
        _.entries[_.head].active = false;
        _.head = (_.head + 1) % RESET_QUEUE_CAP;
        _.count -= 1;
        if (entry.key.valid && entry.key.index < STREAM_STORE_CAP) {
            store.slab[entry.key.index].is_pending_reset_expiration = false;
            if (store.slab[entry.key.index].isReleased()) {
                store.remove(entry.key);
            }
        }
        if (counts.num_local_reset_streams > 0) {
            counts.num_local_reset_streams -= 1;
        }
        return true;
    }

    /// Expires all locally-reset streams older than `retention_ms` relative to `now_ms`.
    pub fn clearExpired(*_, store: *Store, counts: *Counts, now_ms: u64): usize {
        let expired: usize = 0;
        while (_.count > 0) {
            const oldest = _.entries[_.head];
            if (now_ms >= oldest.reset_at_ms && (now_ms - oldest.reset_at_ms) >= _.retention_ms) {
                if (_.evictOldest(store, counts)) {
                    expired += 1;
                } else {
                    break;
                }
            } else {
                break;
            }
        }
        return expired;
    }

    /// Checks whether `sid` is currently retained in the local reset queue (for late-frame tolerance).
    pub fn containsStreamId(sid: StreamId): bool {
        let i: usize = 0;
        while (i < _.count) {
            const idx = (_.head + i) % RESET_QUEUE_CAP;
            if (_.entries[idx].active && _.entries[idx].stream_id.eq(sid)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Clears all entries immediately.
    pub fn clearAll(*_, store: *Store, counts: *Counts): usize {
        let cleared: usize = 0;
        while (_.count > 0) {
            if (_.evictOldest(store, counts)) {
                cleared += 1;
            } else {
                break;
            }
        }
        return cleared;
    }
}

/// Sliding-window rapid-reset protection tracker (RFC 9113 / CVE-2023-44487 mitigation).
///
/// Tracks consecutive remote `RST_STREAM` frames within a rolling window and signals
/// `ENHANCE_YOUR_CALM` when excessive rapid-reset behavior is detected.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RapidResetGuard {
    /// Number of remote resets observed in the current window.
    pub window_resets: usize = 0;
    /// Timestamp (ms) when the current measurement window started.
    pub window_start_ms: u64 = 0;
    /// Window length in milliseconds.
    pub window_duration_ms: u64 = DEFAULT_RESET_FLOOD_WINDOW_MS;
    /// Maximum remote resets permitted per window before triggering `ENHANCE_YOUR_CALM`.
    pub max_resets_per_window: usize = 50;
    /// Number of pending-accept streams reset by remote before application accepted them.
    pub pending_accept_resets: usize = 0;
    /// Maximum pending-accept resets allowed.
    pub max_pending_accept_resets: usize = 20;
    /// Total remote resets observed across the lifetime of the connection.
    pub total_remote_resets: u64 = 0;

    /// Creates a new `RapidResetGuard`.
    pub static fn new(max_per_window: usize, max_pending_accept: usize, window_ms: u64): RapidResetGuard {
        return RapidResetGuard{
            window_resets: 0,
            window_start_ms: 0,
            window_duration_ms: window_ms,
            max_resets_per_window: max_per_window,
            pending_accept_resets: 0,
            max_pending_accept_resets: max_pending_accept,
            total_remote_resets: 0,
        };
    }

    /// Records a remote `RST_STREAM` at `now_ms`.
    /// Returns `ProtoError(ENHANCE_YOUR_CALM)` if the rapid-reset threshold is breached.
    pub fn recordReset(*_, now_ms: u64, was_pending_accept: bool): ProtoError? {
        if (_.window_start_ms == 0 || (now_ms >= _.window_start_ms && (now_ms - _.window_start_ms) >= _.window_duration_ms)) {
            _.window_start_ms = now_ms;
            _.window_resets = 0;
        }
        _.window_resets += 1;
        _.total_remote_resets += 1;
        if (was_pending_accept) {
            _.pending_accept_resets += 1;
        }
        if (_.window_resets > _.max_resets_per_window) {
            return protoErrConn(REASON_ENHANCE_YOUR_CALM, "remote reset rate limit exceeded");
        }
        if (_.pending_accept_resets > _.max_pending_accept_resets) {
            return protoErrConn(REASON_ENHANCE_YOUR_CALM, "pending accept reset limit exceeded");
        }
        return null;
    }

    /// Decrements `pending_accept_resets` when a reset pending-accept stream is drained.
    pub fn onPendingAcceptDrained(*_) {
        if (_.pending_accept_resets > 0) {
            _.pending_accept_resets -= 1;
        }
    }

    /// Resets the sliding window counters.
    pub fn resetWindow(*_, now_ms: u64) {
        _.window_start_ms = now_ms;
        _.window_resets = 0;
    }
}

/// Direction of a frame event for RFC 9113 Section 5.1 state validation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FrameDirection {
    /// Outgoing frame being sent by the local endpoint.
    Send,
    /// Incoming frame received from the remote peer.
    Recv,
}

/// Result of validating whether a frame kind is legal in a given [`InnerState`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum StateValidationResult {
    /// Frame is legal in this stream state.
    Allowed,
    /// Frame is illegal and causes a `PROTOCOL_ERROR` connection error.
    ProtocolError,
    /// Frame is illegal and causes a `STREAM_CLOSED` stream or connection error.
    StreamClosedError,
    /// Frame is ignored (e.g. `WINDOW_UPDATE` / `RST_STREAM` shortly after close).
    Ignored,
}

/// Validates whether receiving or sending `frame_kind` is legal in `state` per RFC 9113 Section 5.1.
pub fn validateFrameForState(state: InnerState, frame_kind: Kind, dir: FrameDirection): StateValidationResult {
    // Connection-level frames are never associated with stream state.
    match (frame_kind) {
        Kind.Settings => return StateValidationResult.ProtocolError;
        Kind.Ping => return StateValidationResult.ProtocolError;
        Kind.GoAway => return StateValidationResult.ProtocolError;
        Kind.Priority => return StateValidationResult.Allowed;
        Kind.Unknown => return StateValidationResult.Ignored;
        else => {}
    }

    match (state) {
        InnerState.Idle => {
            match (frame_kind) {
                Kind.Headers => return StateValidationResult.Allowed;
                Kind.PushPromise => return StateValidationResult.Allowed;
                else => return StateValidationResult.ProtocolError;
            }
        }
        InnerState.ReservedLocal => {
            match (dir) {
                FrameDirection.Send => {
                    match (frame_kind) {
                        Kind.Headers => return StateValidationResult.Allowed;
                        Kind.Reset => return StateValidationResult.Allowed;
                        Kind.Continuation => return StateValidationResult.Allowed;
                        else => return StateValidationResult.ProtocolError;
                    }
                }
                FrameDirection.Recv => {
                    match (frame_kind) {
                        Kind.Reset => return StateValidationResult.Allowed;
                        Kind.WindowUpdate => return StateValidationResult.Allowed;
                        else => return StateValidationResult.ProtocolError;
                    }
                }
            }
        }
        InnerState.ReservedRemote => {
            match (dir) {
                FrameDirection.Send => {
                    match (frame_kind) {
                        Kind.Reset => return StateValidationResult.Allowed;
                        Kind.WindowUpdate => return StateValidationResult.Allowed;
                        else => return StateValidationResult.ProtocolError;
                    }
                }
                FrameDirection.Recv => {
                    match (frame_kind) {
                        Kind.Headers => return StateValidationResult.Allowed;
                        Kind.Reset => return StateValidationResult.Allowed;
                        Kind.Continuation => return StateValidationResult.Allowed;
                        else => return StateValidationResult.ProtocolError;
                    }
                }
            }
        }
        InnerState.Open => {
            return StateValidationResult.Allowed;
        }
        InnerState.HalfClosedLocal => {
            match (dir) {
                FrameDirection.Send => {
                    match (frame_kind) {
                        Kind.WindowUpdate => return StateValidationResult.Allowed;
                        Kind.Reset => return StateValidationResult.Allowed;
                        else => return StateValidationResult.StreamClosedError;
                    }
                }
                FrameDirection.Recv => {
                    return StateValidationResult.Allowed;
                }
            }
        }
        InnerState.HalfClosedRemote => {
            match (dir) {
                FrameDirection.Send => {
                    return StateValidationResult.Allowed;
                }
                FrameDirection.Recv => {
                    match (frame_kind) {
                        Kind.WindowUpdate => return StateValidationResult.Allowed;
                        Kind.Reset => return StateValidationResult.Allowed;
                        else => return StateValidationResult.StreamClosedError;
                    }
                }
            }
        }
        InnerState.Closed => {
            match (frame_kind) {
                Kind.WindowUpdate => return StateValidationResult.Ignored;
                Kind.Reset => return StateValidationResult.Ignored;
                else => return StateValidationResult.StreamClosedError;
            }
        }
    }
}

/// Snapshot of stream counts before/after a state transition (`proto::streams::counts::Transition`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CountTransitionSnapshot {
    /// Whether the stream was counted before the transition.
    pub was_counted: bool = false;
    /// Whether the stream was closed before the transition.
    pub was_closed: bool = false;
    /// Stream identifier.
    pub stream_id: StreamId = StreamId{ raw: 0 };
}

/// Captures a [`CountTransitionSnapshot`] prior to mutating a stream's state.
pub fn beginCountTransition(store: *Store, key: StreamKey): CountTransitionSnapshot {
    if (!key.valid || key.index >= STREAM_STORE_CAP || !store.slab[key.index].occupied) {
        return CountTransitionSnapshot{
            was_counted: false,
            was_closed: true,
            stream_id: StreamId.zero(),
        };
    }
    return CountTransitionSnapshot{
        was_counted: store.slab[key.index].is_counted,
        was_closed: store.slab[key.index].state.isClosed(),
        stream_id: store.slab[key.index].id,
    };
}

/// Reconciles `counts` after a stream state transition using `snap` (`proto::streams::Counts::transition_after`).
///
/// Automatically decrements `num_send_streams` or `num_recv_streams` when a counted stream
/// transitions from open/half-closed into `Closed`, and removes released slots from `store`.
pub fn finishCountTransition(store: *Store, counts: *Counts, key: StreamKey, snap: CountTransitionSnapshot) {
    if (!key.valid || key.index >= STREAM_STORE_CAP || !store.slab[key.index].occupied) {
        return;
    }
    const now_closed = store.slab[key.index].state.isClosed();
    if (!snap.was_closed && now_closed && snap.was_counted) {
        store.slab[key.index].is_counted = false;
        if (counts.peer.isLocalInit(snap.stream_id)) {
            counts.decNumSendStreams();
        } else {
            counts.decNumRecvStreams();
        }
    }
    if (store.slab[key.index].isReleased()) {
        store.remove(key);
    }
}

/// Diagnostic summary of all stream states currently in [`Store`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StoreStateSummary {
    /// Count of `Idle` streams.
    pub idle_count: usize = 0;
    /// Count of `Open` streams.
    pub open_count: usize = 0;
    /// Count of `HalfClosedLocal` streams.
    pub half_closed_local_count: usize = 0;
    /// Count of `HalfClosedRemote` streams.
    pub half_closed_remote_count: usize = 0;
    /// Count of `ReservedLocal` + `ReservedRemote` streams.
    pub reserved_count: usize = 0;
    /// Count of `Closed` streams still retained in slab.
    pub closed_count: usize = 0;
}

/// Scans `store` and computes a [`StoreStateSummary`] breakdown.
pub fn summarizeStoreStates(store: *Store): StoreStateSummary {
    let summary = StoreStateSummary{
        idle_count: 0,
        open_count: 0,
        half_closed_local_count: 0,
        half_closed_remote_count: 0,
        reserved_count: 0,
        closed_count: 0,
    };
    let i: usize = 0;
    while (i < STREAM_STORE_CAP) {
        if (store.slab[i].occupied) {
            match (store.slab[i].state.inner) {
                InnerState.Idle => { summary.idle_count += 1; }
                InnerState.Open => { summary.open_count += 1; }
                InnerState.HalfClosedLocal => { summary.half_closed_local_count += 1; }
                InnerState.HalfClosedRemote => { summary.half_closed_remote_count += 1; }
                InnerState.ReservedLocal => { summary.reserved_count += 1; }
                InnerState.ReservedRemote => { summary.reserved_count += 1; }
                InnerState.Closed => { summary.closed_count += 1; }
            }
        }
        i += 1;
    }
    return summary;
}
