// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 stream table storage (`Store`, `Stream`, `StreamKey`, `ContentLength`, `StreamQueue`).
// Mirrors `h2::proto::streams::{store, stream}`.

import {
    Reason,
    REASON_NO_ERROR,
    StreamId,
} from "./frame_core.cp";
import {
    DEFAULT_INITIAL_WINDOW_SIZE,
} from "./frame_settings.cp";
import {
    Headers,
    Pseudo,
} from "./frame_headers.cp";
import { HeaderMap } from "./hpack_header.cp";
import {
    WindowSize,
} from "./proto_control.cp";
import {
    BufferedEvent,
    FlowControl,
    StreamBuffer,
    StreamState,
} from "./proto_streams_core.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Maximum concurrent streams stored in the fixed-capacity slab [`Store`] (`128`).
pub const STREAM_STORE_CAP: usize = 128;

/// Tracks expected vs remaining HTTP `content-length` on a stream (`proto::streams::stream::ContentLength`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ContentLengthKind {
    /// No `content-length` header was specified; arbitrary body length allowed.
    Omitted,
    /// `HEAD` request/response: body must be 0 bytes regardless of `content-length` header.
    Head,
    /// Explicit `content-length` specified; `remaining` bytes expected.
    Remaining,
}

/// Content-length validator for incoming/outgoing HTTP/2 stream bodies.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ContentLength {
    /// Mode (`Omitted`, `Head`, or `Remaining`).
    pub kind: ContentLengthKind = ContentLengthKind.Omitted;
    /// Remaining expected bytes when `kind == Remaining`.
    pub remaining: u64 = 0;

    /// Creates an `Omitted` content-length tracker.
    pub static fn omitted(): ContentLength {
        return ContentLength{ kind: ContentLengthKind.Omitted, remaining: 0 };
    }

    /// Creates a `Head` content-length tracker (0 body bytes allowed).
    pub static fn head(): ContentLength {
        return ContentLength{ kind: ContentLengthKind.Head, remaining: 0 };
    }

    /// Creates a `Remaining(len)` content-length tracker.
    pub static fn withLen(len: u64): ContentLength {
        return ContentLength{ kind: ContentLengthKind.Remaining, remaining: len };
    }

    /// Consumes `bytes` of body data; returns `false` if body exceeds declared `content-length`.
    pub fn consume(*_, bytes: u64): bool {
        match (_.kind) {
            ContentLengthKind.Omitted => return true;
            ContentLengthKind.Head => return bytes == 0;
            ContentLengthKind.Remaining => {
                if (bytes > _.remaining) {
                    return false;
                }
                _.remaining -= bytes;
                return true;
            }
        }
    }

    /// Validates at `END_STREAM` that all declared bytes were received.
    pub fn isComplete(): bool {
        match (_.kind) {
            ContentLengthKind.Omitted => return true;
            ContentLengthKind.Head => return true;
            ContentLengthKind.Remaining => return _.remaining == 0;
        }
    }
}

/// Slab index handle referencing a [`Stream`] inside [`Store`] (`proto::streams::store::Key`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StreamKey {
    /// Slot index in `[0, STREAM_STORE_CAP)`.
    pub index: usize = 0;
    /// True if this key is valid/occupied.
    pub valid: bool = false;

    /// Returns an invalid/null `StreamKey`.
    pub static fn none(): StreamKey {
        return StreamKey{ index: 0, valid: false };
    }

    /// Returns a valid `StreamKey` for slot `idx`.
    pub static fn at(idx: usize): StreamKey {
        return StreamKey{ index: idx, valid: true };
    }
}

/// Per-stream protocol state (`proto::streams::Stream`).
@[Copy, Clone, Debug]
pub struct Stream {
    /// Associated 31-bit HTTP/2 stream identifier.
    pub id: StreamId = StreamId{ raw: 0 };
    /// True if this slot in the slab is currently active.
    pub occupied: bool = false;
    /// RFC 9113 stream lifecycle state machine.
    pub state: StreamState;
    /// True if the stream is currently counted in `Counts.num_send_streams` or `num_recv_streams`.
    pub is_counted: bool = false;
    /// Reference count held by public handles (`SendStream`, `RecvStream`, `ResponseFuture`).
    pub ref_count: usize = 0;

    // ===== Send state =====
    /// Outgoing stream-level flow-control window.
    pub send_flow: FlowControl;
    /// Requested outgoing send capacity (`reserve_capacity`).
    pub requested_send_capacity: WindowSize = 0;
    /// Buffered outgoing bytes waiting in `pending_send`.
    pub buffered_send_data: usize = 0;
    /// True if this stream is currently queued in `Prioritize.pending_send`.
    pub is_pending_send: bool = false;
    /// True if this stream is queued waiting for send window capacity.
    pub is_pending_send_capacity: bool = false;
    /// True if this stream is queued waiting for concurrency slot (`max_send_streams`).
    pub is_pending_open: bool = false;
    /// FIFO of pending outgoing frames/events.
    pub pending_send: StreamBuffer;
    /// Outgoing `HEADERS` frame queued for transmission, if any.
    pub pending_send_headers: Headers? = null;
    /// Outgoing `TRAILERS` frame queued for transmission, if any.
    pub pending_send_trailers: Headers? = null;

    // ===== Recv state =====
    /// Incoming stream-level flow-control window.
    pub recv_flow: FlowControl;
    /// Target receive window size (for automatic `WINDOW_UPDATE` threshold).
    pub in_flight_recv_data: WindowSize = 0;
    /// True if this stream is queued for `accept()` on the server.
    pub is_pending_accept: bool = false;
    /// True if this stream is queued for local reset expiration.
    pub is_pending_reset_expiration: bool = false;
    /// FIFO of received frames/events awaiting consumption by `RecvStream`.
    pub pending_recv: StreamBuffer;
    /// Received initial `HEADERS` frame.
    pub recv_headers: Headers? = null;
    /// Received trailing `HEADERS` frame.
    pub recv_trailers: Headers? = null;
    /// Content-length validator for incoming body frames.
    pub content_length: ContentLength = ContentLength{ kind: ContentLengthKind.Omitted, remaining: 0 };
    /// True if the stream was initiated via `PUSH_PROMISE`.
    pub is_pushed: bool = false;
    /// Associated parent stream ID if `is_pushed == true`.
    pub pushed_parent_id: StreamId = StreamId{ raw: 0 };

    /// Creates a new initialized `Stream` slot for `sid`.
    pub static fn new(sid: StreamId, init_send_win: WindowSize, init_recv_win: WindowSize): Stream {
        return Stream{
            id: sid,
            occupied: true,
            state: StreamState.idle(),
            is_counted: false,
            ref_count: 1,
            send_flow: FlowControl.new(init_send_win),
            requested_send_capacity: 0,
            buffered_send_data: 0,
            is_pending_send: false,
            is_pending_send_capacity: false,
            is_pending_open: false,
            pending_send: StreamBuffer.new(),
            pending_send_headers: null,
            pending_send_trailers: null,
            recv_flow: FlowControl.new(init_recv_win),
            in_flight_recv_data: 0,
            is_pending_accept: false,
            is_pending_reset_expiration: false,
            pending_recv: StreamBuffer.new(),
            recv_headers: null,
            recv_trailers: null,
            content_length: ContentLength.omitted(),
            is_pushed: false,
            pushed_parent_id: StreamId.zero(),
        };
    }

    /// Creates an empty/unoccupied `Stream` slot.
    pub static fn empty(): Stream {
        let s = Stream.new(StreamId.zero(), DEFAULT_INITIAL_WINDOW_SIZE, DEFAULT_INITIAL_WINDOW_SIZE);
        s.occupied = false;
        s.ref_count = 0;
        return s;
    }

    /// Increments the external handle reference count.
    pub fn refInc(*_) {
        _.ref_count += 1;
    }

    /// Decrements the external handle reference count.
    pub fn refDec(*_) {
        if (_.ref_count > 0) {
            _.ref_count -= 1;
        }
    }

    /// Returns true if the stream is closed and has no remaining references or pending events.
    pub fn isReleased(): bool {
        return _.state.isClosed()
            && _.ref_count == 0
            && _.pending_send.isEmpty()
            && !_.is_pending_accept
            && !_.is_pending_reset_expiration;
    }

    /// Returns the remaining send capacity currently available for this stream.
    pub fn sendCapacity(): WindowSize {
        return _.send_flow.available();
    }

    /// Returns the remaining receive capacity currently available for this stream.
    pub fn recvCapacity(): WindowSize {
        return _.recv_flow.available();
    }
}

/// Fixed-capacity FIFO queue of [`StreamKey`] handles (used for accept, send, open, and reset queues).
@[Copy, Clone, Debug]
pub struct StreamQueue {
    /// Ring-buffer of stream keys.
    pub keys: [128]StreamKey = [StreamKey{ index: 0, valid: false }; 128];
    /// Read cursor.
    pub head: usize = 0;
    /// Number of queued stream keys.
    pub count: usize = 0;

    /// Creates an empty `StreamQueue`.
    pub static fn new(): StreamQueue {
        const empty_k = StreamKey.none();
        const arr: [128]StreamKey = [empty_k; 128];
        return StreamQueue{
            keys: arr,
            head: 0,
            count: 0,
        };
    }

    /// Returns true if the queue is empty.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Returns the number of queued stream keys.
    pub fn len(): usize {
        return _.count;
    }

    /// Pushes `key` onto the back of the queue; returns false if full.
    pub fn push(*_, key: StreamKey): bool {
        if (_.count >= STREAM_STORE_CAP) {
            return false;
        }
        const tail = (_.head + _.count) % STREAM_STORE_CAP;
        _.keys[tail] = key;
        _.count += 1;
        return true;
    }

    /// Pops the front `StreamKey`, or returns `null` if empty.
    pub fn pop(*_): StreamKey? {
        if (_.count == 0) {
            return null;
        }
        const k = _.keys[_.head];
        _.head = (_.head + 1) % STREAM_STORE_CAP;
        _.count -= 1;
        return k;
    }

    /// Clears the queue.
    pub fn clear(*_) {
        _.head = 0;
        _.count = 0;
    }
}

/// Fixed-capacity slab store for all active HTTP/2 streams on a connection (`proto::streams::Store`).
@[Copy, Clone, Debug]
pub struct Store {
    /// Fixed slab of stream entries.
    pub slab: [128]Stream;
    /// Number of currently occupied slots.
    pub active_count: usize = 0;

    /// Creates an empty `Store`.
    pub static fn new(): Store {
        const empty_s = Stream.empty();
        const arr: [128]Stream = [empty_s; 128];
        return Store{
            slab: arr,
            active_count: 0,
        };
    }

    /// Finds an active stream by its [`StreamId`], returning its [`StreamKey`] or `null`.
    pub fn findKey(sid: StreamId): StreamKey? {
        let i: usize = 0;
        while (i < STREAM_STORE_CAP) {
            if (_.slab[i].occupied && _.slab[i].id.eq(sid)) {
                return StreamKey.at(i);
            }
            i += 1;
        }
        return null;
    }

    /// Inserts a new stream with `sid` into the first free slot, returning its [`StreamKey`] or `null` if full.
    pub fn insert(*_, sid: StreamId, init_send_win: WindowSize, init_recv_win: WindowSize): StreamKey? {
        // Avoid duplicate insertion for an existing ID.
        if (existing := _.findKey(sid)) {
            return existing;
        }
        let i: usize = 0;
        while (i < STREAM_STORE_CAP) {
            if (!_.slab[i].occupied) {
                _.slab[i] = Stream.new(sid, init_send_win, init_recv_win);
                _.active_count += 1;
                return StreamKey.at(i);
            }
            i += 1;
        }
        return null;
    }

    /// Removes and frees the slot at `key`.
    pub fn remove(*_, key: StreamKey) {
        if (!key.valid || key.index >= STREAM_STORE_CAP) {
            return;
        }
        if (_.slab[key.index].occupied) {
            _.slab[key.index].occupied = false;
            if (_.active_count > 0) {
                _.active_count -= 1;
            }
        }
    }

    /// Returns the number of active streams currently stored in the slab.
    pub fn numActiveStreams(): usize {
        return _.active_count;
    }

    /// Returns true if the slab contains no active streams.
    pub fn isEmpty(): bool {
        return _.active_count == 0;
    }

    /// Reclaims any closed streams whose `isReleased()` predicate is true.
    pub fn purgeReleased(*_): usize {
        let purged: usize = 0;
        let i: usize = 0;
        while (i < STREAM_STORE_CAP) {
            if (_.slab[i].occupied && _.slab[i].isReleased()) {
                _.slab[i].occupied = false;
                if (_.active_count > 0) {
                    _.active_count -= 1;
                }
                purged += 1;
            }
            i += 1;
        }
        return purged;
    }
}
