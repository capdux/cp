// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 outgoing frame prioritization, flow-control scheduling, and frame chunking.
// Mirrors `h2::proto::streams::prioritize`.

import {
    Reason,
    REASON_CANCEL,
    REASON_FLOW_CONTROL_ERROR,
    StreamId,
} from "./frame_core.cp";
import {
    Data,
    Reset,
} from "./frame_control.cp";
import {
    DEFAULT_INITIAL_WINDOW_SIZE,
    DEFAULT_MAX_FRAME_SIZE,
    Settings,
} from "./frame_settings.cp";
import {
    Headers,
    PushPromise,
} from "./frame_headers.cp";
import {
    Initiator,
    PollState,
    ProtoError,
    SendError,
    UserError,
    protoErrConn,
} from "./error.cp";
import {
    Codec,
    framedWriteBufferData,
    framedWriteBufferHeaders,
    framedWriteBufferPushPromise,
    framedWriteBufferReset,
    framedWriteHasCapacity,
} from "./codec_framed_write.cp";
import {
    Config,
    MAX_WINDOW_SIZE,
    WindowSize,
} from "./proto_control.cp";
import {
    BufferedEvent,
    BufferedEventKind,
    Counts,
    FlowControl,
} from "./proto_streams_core.cp";
import {
    STREAM_STORE_CAP,
    Store,
    Stream,
    StreamKey,
    StreamQueue,
} from "./proto_streams_store.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Outgoing frame scheduler and connection-level send flow-control coordinator (`proto::streams::Prioritize`).
@[Copy, Clone, Debug]
pub struct Prioritize {
    /// Streams with frames ready to be written to the codec.
    pub pending_send: StreamQueue;
    /// Streams waiting for connection-level send flow-control window capacity.
    pub pending_capacity: StreamQueue;
    /// Streams waiting for `SETTINGS_MAX_CONCURRENT_STREAMS` slots before sending initial `HEADERS`.
    pub pending_open: StreamQueue;
    /// Connection-level outgoing flow-control window.
    pub flow: FlowControl;
    /// Negotiated peer `SETTINGS_INITIAL_WINDOW_SIZE` applied to newly opened streams.
    pub init_window_size: WindowSize = DEFAULT_INITIAL_WINDOW_SIZE;
    /// Maximum send buffer bytes permitted per stream.
    pub max_buffer_size: usize = 409600;
    /// Total frames flushed by this scheduler.
    pub frames_flushed: u64 = 0;

    /// Creates a new `Prioritize` scheduler from `config`.
    pub static fn new(config: Config): Prioritize {
        return Prioritize{
            pending_send: StreamQueue.new(),
            pending_capacity: StreamQueue.new(),
            pending_open: StreamQueue.new(),
            flow: FlowControl.new(DEFAULT_INITIAL_WINDOW_SIZE),
            init_window_size: DEFAULT_INITIAL_WINDOW_SIZE,
            max_buffer_size: config.max_send_buffer_size,
            frames_flushed: 0,
        };
    }

    /// Returns the configured maximum per-stream send buffer size.
    pub fn maxBufferSize(): usize {
        return _.max_buffer_size;
    }

    /// Returns the connection-level available outgoing flow-control window.
    pub fn connAvailableWindow(): WindowSize {
        return _.flow.available();
    }

    /// Returns true if any streams are queued for sending or opening.
    pub fn hasPendingWork(): bool {
        return !_.pending_send.isEmpty() || !_.pending_open.isEmpty();
    }

    /// Enqueues a stream into `pending_send` if not already queued.
    pub fn scheduleSend(*_, store: *Store, key: StreamKey) {
        if (!key.valid || key.index >= STREAM_STORE_CAP) {
            return;
        }
        if (!store.slab[key.index].is_pending_send) {
            if (_.pending_send.push(key)) {
                store.slab[key.index].is_pending_send = true;
            }
        }
    }

    /// Enqueues a stream into `pending_capacity` to await connection window updates.
    pub fn scheduleCapacity(*_, store: *Store, key: StreamKey) {
        if (!key.valid || key.index >= STREAM_STORE_CAP) {
            return;
        }
        if (!store.slab[key.index].is_pending_send_capacity) {
            if (_.pending_capacity.push(key)) {
                store.slab[key.index].is_pending_send_capacity = true;
            }
        }
    }

    /// Enqueues a stream into `pending_open` when `max_send_streams` is temporarily saturated.
    pub fn queueOpen(*_, store: *Store, key: StreamKey, counts: *Counts) {
        if (!key.valid || key.index >= STREAM_STORE_CAP) {
            return;
        }
        if (!store.slab[key.index].is_pending_open) {
            if (_.pending_open.push(key)) {
                store.slab[key.index].is_pending_open = true;
                counts.num_pending_open += 1;
            }
        }
    }

    /// Queues a `HEADERS` frame on `key` and schedules it for transmission.
    pub fn queueHeaders(*_, store: *Store, key: StreamKey, frame: Headers) {
        if (!key.valid || key.index >= STREAM_STORE_CAP) {
            return;
        }
        store.slab[key.index].pending_send_headers = frame;
        * = store.slab[key.index].pending_send.pushBack(BufferedEvent{
            kind: BufferedEventKind.Headers,
            data: "",
            end_stream: frame.isEndStream(),
            reason: Reason.fromU32(0),
        });
        _.scheduleSend(store, key);
    }

    /// Queues a trailing `HEADERS` frame on `key` and schedules it for transmission.
    pub fn queueTrailers(*_, store: *Store, key: StreamKey, frame: Headers) {
        if (!key.valid || key.index >= STREAM_STORE_CAP) {
            return;
        }
        store.slab[key.index].pending_send_trailers = frame;
        * = store.slab[key.index].pending_send.pushBack(BufferedEvent{
            kind: BufferedEventKind.Trailers,
            data: "",
            end_stream: true,
            reason: Reason.fromU32(0),
        });
        _.scheduleSend(store, key);
    }

    /// Queues a `DATA` payload slice on `key` and schedules it for transmission.
    pub fn queueData(*_, store: *Store, key: StreamKey, payload: []const u8, end_stream: bool): UserError? {
        if (!key.valid || key.index >= STREAM_STORE_CAP) {
            return UserError.InactiveStreamId;
        }
        const ok = store.slab[key.index].pending_send.pushBack(BufferedEvent{
            kind: BufferedEventKind.Data,
            data: payload,
            end_stream: end_stream,
            reason: Reason.fromU32(0),
        });
        if (!ok) {
            return UserError.PayloadTooBig;
        }
        store.slab[key.index].buffered_send_data += payload.len;
        _.scheduleSend(store, key);
        return null;
    }

    /// Queues a `RST_STREAM` frame on `key`, clearing any unsent DATA frames.
    pub fn queueReset(*_, store: *Store, key: StreamKey, reason: Reason) {
        if (!key.valid || key.index >= STREAM_STORE_CAP) {
            return;
        }
        store.slab[key.index].pending_send.clear();
        store.slab[key.index].buffered_send_data = 0;
        * = store.slab[key.index].pending_send.pushBack(BufferedEvent{
            kind: BufferedEventKind.Reset,
            data: "",
            end_stream: true,
            reason: reason,
        });
        _.scheduleSend(store, key);
    }

    /// Requests `capacity` bytes of outgoing send flow-control capacity for `key`.
    pub fn reserveCapacity(*_, store: *Store, key: StreamKey, capacity: WindowSize) {
        if (!key.valid || key.index >= STREAM_STORE_CAP) {
            return;
        }
        store.slab[key.index].requested_send_capacity = capacity;
        _.assignConnectionCapacity(store, key);
    }

    /// Assigns connection-level send capacity to `key` up to its requested capacity and stream window.
    pub fn assignConnectionCapacity(*_, store: *Store, key: StreamKey) {
        if (!key.valid || key.index >= STREAM_STORE_CAP) {
            return;
        }
        const stream_avail = store.slab[key.index].send_flow.available();
        const conn_avail = _.flow.available();
        const req = store.slab[key.index].requested_send_capacity;
        if (req == 0) {
            return;
        }
        if (conn_avail == 0 || stream_avail == 0) {
            _.scheduleCapacity(store, key);
            return;
        }
        let grant = req;
        if (grant > stream_avail) { grant = stream_avail; }
        if (grant > conn_avail) { grant = conn_avail; }
        if (grant > 0) {
            * = _.flow.claimCapacity(grant);
            store.slab[key.index].requested_send_capacity -= grant;
        }
    }

    /// Handles a connection-level `WINDOW_UPDATE` increment and wakes waiting streams.
    pub fn recvConnectionWindowUpdate(*_, store: *Store, inc: WindowSize): ProtoError? {
        if (err := _.flow.incWindow(inc)) {
            return err;
        }
        // Wake streams queued in pending_capacity.
        let woken = _.pending_capacity.len();
        let i: usize = 0;
        while (i < woken) {
            if (k := _.pending_capacity.pop()) {
                store.slab[k.index].is_pending_send_capacity = false;
                _.assignConnectionCapacity(store, k);
                if (!store.slab[k.index].pending_send.isEmpty()) {
                    _.scheduleSend(store, k);
                }
            }
            i += 1;
        }
        return null;
    }

    /// Handles a stream-level `WINDOW_UPDATE` increment on `key`.
    pub fn recvStreamWindowUpdate(*_, store: *Store, key: StreamKey, inc: WindowSize): ProtoError? {
        if (!key.valid || key.index >= STREAM_STORE_CAP) {
            return null;
        }
        if (err := store.slab[key.index].send_flow.incWindow(inc)) {
            return err;
        }
        if (!store.slab[key.index].pending_send.isEmpty()) {
            _.scheduleSend(store, key);
        }
        return null;
    }

    /// Applies peer `SETTINGS_INITIAL_WINDOW_SIZE` delta to all open streams (RFC 9113 §6.9.2).
    pub fn applyRemoteSettings(*_, store: *Store, settings: Settings): ProtoError? {
        if (new_win := settings.initialWindowSize()) {
            const old_win = _.init_window_size;
            _.init_window_size = new_win;
            let i: usize = 0;
            while (i < STREAM_STORE_CAP) {
                if (store.slab[i].occupied && !store.slab[i].state.isClosed()) {
                    if (new_win >= old_win) {
                        const delta = new_win - old_win;
                        if (err := store.slab[i].send_flow.incWindow(delta)) {
                            return err;
                        }
                    } else {
                        const delta = old_win - new_win;
                        if (err := store.slab[i].send_flow.decWindow(delta)) {
                            return err;
                        }
                    }
                }
                i += 1;
            }
        }
        return null;
    }

    /// Promotes streams from `pending_open` to `pending_send` while concurrency slots are available.
    pub fn pollPendingOpen(*_, store: *Store, counts: *Counts): usize {
        let opened: usize = 0;
        while (counts.canIncNumSendStreams() && !_.pending_open.isEmpty()) {
            if (k := _.pending_open.pop()) {
                store.slab[k.index].is_pending_open = false;
                if (counts.num_pending_open > 0) {
                    counts.num_pending_open -= 1;
                }
                if (!store.slab[k.index].state.isClosed()) {
                    counts.incNumSendStreams();
                    store.slab[k.index].is_counted = true;
                    _.scheduleSend(store, k);
                    opened += 1;
                }
            }
        }
        return opened;
    }

    /// Flushes queued frames from `pending_send` into `codec` respecting flow control and `max_frame_size`.
    ///
    /// Returns the number of frames buffered into `codec` during this poll cycle.
    pub fn pollComplete(*_, store: *Store, counts: *Counts, codec: *Codec): usize {
        * = _.pollPendingOpen(store, counts);
        let sent_count: usize = 0;
        const max_frame = codec.writer.max_frame_size as usize;

        while (framedWriteHasCapacity(&codec.writer) && !_.pending_send.isEmpty()) {
            if (k := _.pending_send.pop()) {
                store.slab[k.index].is_pending_send = false;
                if (!store.slab[k.index].occupied) {
                    continue;
                }
                if (ev := store.slab[k.index].pending_send.popFront()) {
                    match (ev.kind) {
                        BufferedEventKind.Headers => {
                            if (hdrs := store.slab[k.index].pending_send_headers) {
                                * = framedWriteBufferHeaders(&codec.writer, hdrs);
                                store.slab[k.index].pending_send_headers = null;
                                sent_count += 1;
                                _.frames_flushed += 1;
                            }
                        }
                        BufferedEventKind.Trailers => {
                            if (trl := store.slab[k.index].pending_send_trailers) {
                                * = framedWriteBufferHeaders(&codec.writer, trl);
                                store.slab[k.index].pending_send_trailers = null;
                                store.slab[k.index].state.sendClose();
                                sent_count += 1;
                                _.frames_flushed += 1;
                            }
                        }
                        BufferedEventKind.Reset => {
                            const rst = Reset.new(store.slab[k.index].id, ev.reason);
                            * = framedWriteBufferReset(&codec.writer, rst);
                            sent_count += 1;
                            _.frames_flushed += 1;
                        }
                        BufferedEventKind.Data => {
                            const payload = ev.data;
                            if (payload.len == 0) {
                                let df = Data.new(store.slab[k.index].id, payload);
                                df.setEndStream(ev.end_stream);
                                * = framedWriteBufferData(&codec.writer, df);
                                if (ev.end_stream) {
                                    store.slab[k.index].state.sendClose();
                                }
                                sent_count += 1;
                                _.frames_flushed += 1;
                            } else {
                                const conn_win = _.flow.windowSize();
                                const stream_win = store.slab[k.index].send_flow.windowSize();
                                if (conn_win <= 0 || stream_win <= 0) {
                                    // Re-queue and wait for WINDOW_UPDATE.
                                    * = store.slab[k.index].pending_send.pushBack(ev);
                                    _.scheduleCapacity(store, k);
                                    continue;
                                }
                                let chunk_len = payload.len;
                                if (chunk_len > max_frame) { chunk_len = max_frame; }
                                if ((chunk_len as i64) > conn_win) { chunk_len = conn_win as usize; }
                                if ((chunk_len as i64) > stream_win) { chunk_len = stream_win as usize; }

                                const is_last_chunk = chunk_len == payload.len;
                                let df = Data.new(store.slab[k.index].id, payload[0..chunk_len]);
                                df.setEndStream(is_last_chunk && ev.end_stream);
                                * = framedWriteBufferData(&codec.writer, df);
                                * = _.flow.sendData(chunk_len as WindowSize);
                                * = store.slab[k.index].send_flow.sendData(chunk_len as WindowSize);
                                if (store.slab[k.index].buffered_send_data >= chunk_len) {
                                    store.slab[k.index].buffered_send_data -= chunk_len;
                                } else {
                                    store.slab[k.index].buffered_send_data = 0;
                                }
                                sent_count += 1;
                                _.frames_flushed += 1;

                                if (!is_last_chunk) {
                                    // Queue remaining bytes for next scheduling turn.
                                    * = store.slab[k.index].pending_send.pushBack(BufferedEvent{
                                        kind: BufferedEventKind.Data,
                                        data: payload[chunk_len..payload.len],
                                        end_stream: ev.end_stream,
                                        reason: Reason.fromU32(0),
                                    });
                                } else if (ev.end_stream) {
                                    store.slab[k.index].state.sendClose();
                                }
                            }
                        }
                        BufferedEventKind.Empty => {}
                    }
                    // Re-schedule if more events remain on this stream.
                    if (!store.slab[k.index].pending_send.isEmpty()) {
                        _.scheduleSend(store, k);
                    }
                }
            }
        }
        return sent_count;
    }
}
