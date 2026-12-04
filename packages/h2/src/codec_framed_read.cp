// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 framed reader (`h2::codec::FramedRead`), CONTINUATION reassembly,
// RFC 9113 frame dispatch, and migrated `header_block!` macro (`src/codec/framed_read.rs:169`).

import {
    HEADER_LEN,
    FrameError,
    FrameSize,
    Head,
    Kind,
    Reason,
    REASON_COMPRESSION_ERROR,
    REASON_FRAME_SIZE_ERROR,
    REASON_PROTOCOL_ERROR,
    StreamId,
    frameErrorReason,
} from "./frame_core.cp";
import {
    Data,
    DataFlags,
    GoAway,
    Ping,
    Priority,
    Reset,
    StreamDependency,
    WindowUpdate,
} from "./frame_control.cp";
import {
    DEFAULT_MAX_FRAME_SIZE,
    DEFAULT_SETTINGS_HEADER_TABLE_SIZE,
    MAX_MAX_FRAME_SIZE,
    Settings,
} from "./frame_settings.cp";
import {
    ContinuationFlag,
    DEFAULT_MAX_HEADER_LIST_SIZE,
    Headers,
    HeadersFlag,
    Pseudo,
    PushPromise,
    PushPromiseFlag,
} from "./frame_headers.cp";
import {
    ProtoError,
    protoErrConn,
    protoErrStream,
} from "./error.cp";
import { HeaderMap } from "./hpack_header.cp";
import {
    Decoder,
    decoderDefault,
    decoderQueueSizeUpdate,
    decoderSetMaxAllowedTableSize,
} from "./hpack_decoder.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Default maximum consecutive `CONTINUATION` frames allowed per header block (`5`).
pub const DEFAULT_MAX_CONTINUATIONS: usize = 5;
/// Scratch buffer capacity for reassembling `HEADERS` + `CONTINUATION` blocks (`32 KiB`).
pub const CONTINUATION_BUF_CAP: usize = 32768;

/// Kind of frame expected to be completed by subsequent `CONTINUATION` frames.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ContinuableKind {
    /// No partial header block in flight.
    None,
    /// Reassembling a `HEADERS` frame.
    Headers,
    /// Reassembling a `PUSH_PROMISE` frame.
    PushPromise,
}

/// Partial header block reassembly state (`h2::codec::framed_read::Partial`).
@[Copy, Clone, Debug]
pub struct PartialHeaderBlock {
    /// Whether reassembling `HEADERS`, `PUSH_PROMISE`, or `None`.
    pub kind: ContinuableKind = ContinuableKind.None;
    /// Original 9-byte frame header of the initiating `HEADERS` or `PUSH_PROMISE` frame.
    pub head: Head = Head{ frame_kind: Kind.Unknown, flag_bits: 0, stream_id: StreamId{ raw: 0 } };
    /// Number of `CONTINUATION` frames accumulated so far.
    pub continuations_count: usize = 0;
    /// Accumulated payload bytes (including initial fragment + continuations).
    pub buf: [32768]u8 = [0; 32768];
    /// Current valid byte length in `buf`.
    pub buf_len: usize = 0;

    /// Creates an idle `PartialHeaderBlock`.
    pub static fn idle(): PartialHeaderBlock {
        const empty_buf: [32768]u8 = [0; 32768];
        return PartialHeaderBlock{
            kind: ContinuableKind.None,
            head: Head.new(Kind.Unknown, 0, StreamId.zero()),
            continuations_count: 0,
            buf: empty_buf,
            buf_len: 0,
        };
    }

    /// Returns true if a continuation sequence is currently in progress.
    pub fn isActive(): bool {
        match (_.kind) {
            ContinuableKind.None => return false;
            else => return true;
        }
    }

    /// Resets the partial state back to idle.
    pub fn reset(*_) {
        _.kind = ContinuableKind.None;
        _.continuations_count = 0;
        _.buf_len = 0;
    }

    /// Appends raw fragment bytes to `buf`; returns false on overflow.
    pub fn appendBytes(*_, src: []const u8): bool {
        if (_.buf_len + src.len > CONTINUATION_BUF_CAP) {
            return false;
        }
        let i: usize = 0;
        while (i < src.len) {
            _.buf[_.buf_len + i] = src[i];
            i += 1;
        }
        _.buf_len += src.len;
        return true;
    }
}

/// Unified decoded HTTP/2 frame discriminant (`h2::frame::Frame`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DecodedFrameKind {
    /// No frame decoded yet (need more bytes or waiting for CONTINUATION).
    None,
    /// `DATA` frame.
    Data,
    /// `HEADERS` frame.
    Headers,
    /// `PRIORITY` frame.
    Priority,
    /// `RST_STREAM` frame.
    Reset,
    /// `SETTINGS` frame.
    Settings,
    /// `PUSH_PROMISE` frame.
    PushPromise,
    /// `PING` frame.
    Ping,
    /// `GOAWAY` frame.
    GoAway,
    /// `WINDOW_UPDATE` frame.
    WindowUpdate,
    /// Unknown / extension frame (ignored per RFC 9113 Section 4.1).
    Ignored,
}

/// Decoded HTTP/2 frame container returned by [`FramedRead`].
@[Copy, Clone, Debug]
pub struct DecodedFrame {
    /// Discriminant indicating which frame field is populated.
    pub kind: DecodedFrameKind = DecodedFrameKind.None;
    /// Total wire bytes consumed from the input buffer.
    pub consumed: usize = 0;
    /// Decoded `DATA` frame (valid when `kind == Data`).
    pub data_frame: Data;
    /// Decoded `HEADERS` frame (valid when `kind == Headers`).
    pub headers_frame: Headers;
    /// Decoded `PRIORITY` frame (valid when `kind == Priority`).
    pub priority_frame: Priority;
    /// Decoded `RST_STREAM` frame (valid when `kind == Reset`).
    pub reset_frame: Reset;
    /// Decoded `SETTINGS` frame (valid when `kind == Settings`).
    pub settings_frame: Settings;
    /// Decoded `PUSH_PROMISE` frame (valid when `kind == PushPromise`).
    pub push_promise_frame: PushPromise;
    /// Decoded `PING` frame (valid when `kind == Ping`).
    pub ping_frame: Ping;
    /// Decoded `GOAWAY` frame (valid when `kind == GoAway`).
    pub go_away_frame: GoAway;
    /// Decoded `WINDOW_UPDATE` frame (valid when `kind == WindowUpdate`).
    pub window_update_frame: WindowUpdate;
    /// Optional protocol error encountered during decoding.
    pub err: ProtoError? = null;
}

/// Constructs an empty [`DecodedFrame`] with `kind` and `consumed`.
pub fn emptyDecodedFrame(kind: DecodedFrameKind, consumed: usize, err: ProtoError?): DecodedFrame {
    return DecodedFrame{
        kind: kind,
        consumed: consumed,
        data_frame: Data.new(StreamId.zero(), ""),
        headers_frame: Headers.new(StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
        priority_frame: Priority.new(StreamId.zero(), StreamDependency.new(StreamId.zero(), 0, false)),
        reset_frame: Reset.new(StreamId.zero(), Reason.fromU32(0)),
        settings_frame: Settings.default(),
        push_promise_frame: PushPromise.new(StreamId.zero(), StreamId.zero(), Pseudo.empty(), HeaderMap.new()),
        ping_frame: Ping.new([0, 0, 0, 0, 0, 0, 0, 0]),
        go_away_frame: GoAway.new(StreamId.zero(), Reason.fromU32(0)),
        window_update_frame: WindowUpdate.new(StreamId.zero(), 0),
        err: err,
    };
}

/// Maps a [`FrameError`] on a given [`Head`] into the appropriate connection or stream [`ProtoError`].
pub fn mapFrameError(frame_head: Head, err: FrameError): ProtoError {
    const reason = frameErrorReason(err);
    match (err) {
        FrameError.InvalidDependencyId => {
            return protoErrStream(frame_head.streamId(), reason, "invalid stream dependency");
        }
        FrameError.MalformedMessage => {
            if (!frame_head.streamId().isZero()) {
                return protoErrStream(frame_head.streamId(), reason, "malformed message");
            }
            return protoErrConn(reason, "malformed message");
        }
        else => {
            return protoErrConn(reason, "frame decode error");
        }
    }
}

/// Migrated from Rust `macro_rules! header_block!` (`src/codec/framed_read.rs:169`).
///
/// Decodes a complete `HEADERS` or `PUSH_PROMISE` payload with `decoder` and `max_header_list_size`.
pub fn decodeHeaderBlock(
    is_push_promise: bool,
    frame_head: Head,
    payload: []const u8,
    max_header_list_size: usize,
    decoder: *Decoder,
    consumed: usize,
): DecodedFrame {
    if (is_push_promise) {
        const res = PushPromise.load(frame_head, payload, max_header_list_size, decoder);
        if (!res.ok) {
            return emptyDecodedFrame(DecodedFrameKind.None, consumed, mapFrameError(frame_head, res.err));
        }
        let out = emptyDecodedFrame(DecodedFrameKind.PushPromise, consumed, null);
        out.push_promise_frame = res.frame;
        return out;
    }
    const res = Headers.load(frame_head, payload, max_header_list_size, decoder);
    if (!res.ok) {
        return emptyDecodedFrame(DecodedFrameKind.None, consumed, mapFrameError(frame_head, res.err));
    }
    let out = emptyDecodedFrame(DecodedFrameKind.Headers, consumed, null);
    out.headers_frame = res.frame;
    return out;
}

/// HTTP/2 wire frame reader & HPACK decoder (`h2::codec::FramedRead`).
@[Copy, Clone, Debug]
pub struct FramedRead {
    /// Stateful HPACK decoder for this connection.
    pub hpack: Decoder;
    /// Negotiated maximum incoming frame payload size (`SETTINGS_MAX_FRAME_SIZE`).
    pub max_frame_size: u32 = DEFAULT_MAX_FRAME_SIZE;
    /// Negotiated maximum decoded header list size (`SETTINGS_MAX_HEADER_LIST_SIZE`).
    pub max_header_list_size: usize = DEFAULT_MAX_HEADER_LIST_SIZE;
    /// Maximum allowed consecutive `CONTINUATION` frames per header block.
    pub max_continuations: usize = DEFAULT_MAX_CONTINUATIONS;
    /// Active partial header block awaiting `CONTINUATION` frames.
    pub partial: PartialHeaderBlock;
}

/// Creates a new [`FramedRead`] with RFC 9113 default limits.
pub fn framedReadNew(): FramedRead {
    return FramedRead{
        hpack: decoderDefault(),
        max_frame_size: DEFAULT_MAX_FRAME_SIZE,
        max_header_list_size: DEFAULT_MAX_HEADER_LIST_SIZE,
        max_continuations: DEFAULT_MAX_CONTINUATIONS,
        partial: PartialHeaderBlock.idle(),
    };
}

/// Updates the maximum incoming frame payload size (`SETTINGS_MAX_FRAME_SIZE`).
pub fn framedReadSetMaxFrameSize(fr: *FramedRead, size: u32): bool {
    if (size < DEFAULT_MAX_FRAME_SIZE || size > MAX_MAX_FRAME_SIZE) {
        return false;
    }
    fr.max_frame_size = size;
    return true;
}

/// Updates the maximum decoded header list size (`SETTINGS_MAX_HEADER_LIST_SIZE`).
pub fn framedReadSetMaxHeaderListSize(fr: *FramedRead, size: usize) {
    fr.max_header_list_size = size;
}

/// Updates the maximum allowed consecutive `CONTINUATION` frames.
pub fn framedReadSetMaxContinuations(fr: *FramedRead, max_cont: usize) {
    fr.max_continuations = max_cont;
}

/// Queues a local `SETTINGS_HEADER_TABLE_SIZE` update on the HPACK decoder.
pub fn framedReadQueueHeaderTableSize(fr: *FramedRead, size: usize) {
    decoderQueueSizeUpdate(&fr.hpack, size);
}

/// Applies the negotiated `SETTINGS_HEADER_TABLE_SIZE` limit to the HPACK decoder.
pub fn framedReadApplyHeaderTableSize(fr: *FramedRead, size: usize) {
    decoderSetMaxAllowedTableSize(&fr.hpack, size);
}

/// Decodes the next complete HTTP/2 frame from `buf`.
///
/// - If `buf` does not contain a complete frame yet, returns `kind = None, consumed = 0, err = null`.
/// - If a `HEADERS` or `PUSH_PROMISE` frame lacks `END_HEADERS`, buffers it in `fr.partial` and
///   returns `kind = None, consumed = frame_total, err = null` until the final `CONTINUATION` arrives.
/// - Enforces RFC 9113 Section 6.10 ordering (only `CONTINUATION` on the same stream while partial is active).
pub fn framedReadDecode(fr: *FramedRead, buf: []const u8): DecodedFrame {
    if (buf.len < HEADER_LEN) {
        return emptyDecodedFrame(DecodedFrameKind.None, 0, null);
    }

    const payload_len = Head.parsePayloadLen(buf);
    if (payload_len > (fr.max_frame_size as usize)) {
        return emptyDecodedFrame(
            DecodedFrameKind.None,
            0,
            protoErrConn(REASON_FRAME_SIZE_ERROR, "frame payload exceeds SETTINGS_MAX_FRAME_SIZE"),
        );
    }

    const total_len = HEADER_LEN + payload_len;
    if (buf.len < total_len) {
        return emptyDecodedFrame(DecodedFrameKind.None, 0, null);
    }

    const frame_head = Head.parse(buf[0..HEADER_LEN]);
    const payload = buf[HEADER_LEN..total_len];

    // If a CONTINUATION sequence is in progress, only CONTINUATION on the same stream is legal.
    if (fr.partial.isActive()) {
        match (frame_head.kind()) {
            Kind.Continuation => {
                if (!frame_head.streamId().eq(fr.partial.head.streamId())) {
                    fr.partial.reset();
                    return emptyDecodedFrame(
                        DecodedFrameKind.None,
                        total_len,
                        protoErrConn(REASON_PROTOCOL_ERROR, "CONTINUATION stream ID mismatch"),
                    );
                }
                fr.partial.continuations_count += 1;
                if (fr.partial.continuations_count > fr.max_continuations) {
                    fr.partial.reset();
                    return emptyDecodedFrame(
                        DecodedFrameKind.None,
                        total_len,
                        protoErrConn(REASON_PROTOCOL_ERROR, "too many CONTINUATION frames"),
                    );
                }
                if (!fr.partial.appendBytes(payload)) {
                    fr.partial.reset();
                    return emptyDecodedFrame(
                        DecodedFrameKind.None,
                        total_len,
                        protoErrConn(REASON_COMPRESSION_ERROR, "header block reassembly buffer exceeded"),
                    );
                }
                const cfl = ContinuationFlag.load(frame_head.flag());
                if (!cfl.isEndHeaders()) {
                    return emptyDecodedFrame(DecodedFrameKind.None, total_len, null);
                }
                const is_pp = match (fr.partial.kind) {
                    ContinuableKind.PushPromise => true,
                    else => false,
                };
                const saved_head = fr.partial.head;
                const saved_len = fr.partial.buf_len;
                const result = decodeHeaderBlock(
                    is_pp,
                    saved_head,
                    fr.partial.buf[0..saved_len],
                    fr.max_header_list_size,
                    &fr.hpack,
                    total_len,
                );
                fr.partial.reset();
                return result;
            }
            else => {
                fr.partial.reset();
                return emptyDecodedFrame(
                    DecodedFrameKind.None,
                    total_len,
                    protoErrConn(REASON_PROTOCOL_ERROR, "expected CONTINUATION frame"),
                );
            }
        }
    }

    // Dispatch normal top-level frames.
    match (frame_head.kind()) {
        Kind.Data => {
            const res = Data.load(frame_head, payload);
            if (!res.ok) {
                return emptyDecodedFrame(DecodedFrameKind.None, total_len, mapFrameError(frame_head, res.err));
            }
            let out = emptyDecodedFrame(DecodedFrameKind.Data, total_len, null);
            out.data_frame = res.frame;
            return out;
        }
        Kind.Headers => {
            const hfl = HeadersFlag.load(frame_head.flag());
            if (!hfl.isEndHeaders()) {
                fr.partial.reset();
                fr.partial.kind = ContinuableKind.Headers;
                fr.partial.head = frame_head;
                if (!fr.partial.appendBytes(payload)) {
                    fr.partial.reset();
                    return emptyDecodedFrame(
                        DecodedFrameKind.None,
                        total_len,
                        protoErrConn(REASON_COMPRESSION_ERROR, "HEADERS fragment exceeds buffer"),
                    );
                }
                return emptyDecodedFrame(DecodedFrameKind.None, total_len, null);
            }
            return decodeHeaderBlock(false, frame_head, payload, fr.max_header_list_size, &fr.hpack, total_len);
        }
        Kind.Priority => {
            if (frame_head.streamId().isZero()) {
                return emptyDecodedFrame(
                    DecodedFrameKind.None,
                    total_len,
                    protoErrConn(REASON_PROTOCOL_ERROR, "PRIORITY frame on stream 0"),
                );
            }
            const res = Priority.load(frame_head, payload);
            if (!res.ok) {
                return emptyDecodedFrame(DecodedFrameKind.None, total_len, mapFrameError(frame_head, res.err));
            }
            let out = emptyDecodedFrame(DecodedFrameKind.Priority, total_len, null);
            out.priority_frame = res.frame;
            return out;
        }
        Kind.Reset => {
            const res = Reset.load(frame_head, payload);
            if (!res.ok) {
                return emptyDecodedFrame(DecodedFrameKind.None, total_len, mapFrameError(frame_head, res.err));
            }
            let out = emptyDecodedFrame(DecodedFrameKind.Reset, total_len, null);
            out.reset_frame = res.frame;
            return out;
        }
        Kind.Settings => {
            const res = Settings.load(frame_head, payload);
            if (!res.ok) {
                return emptyDecodedFrame(DecodedFrameKind.None, total_len, mapFrameError(frame_head, res.err));
            }
            let out = emptyDecodedFrame(DecodedFrameKind.Settings, total_len, null);
            out.settings_frame = res.frame;
            return out;
        }
        Kind.PushPromise => {
            const pfl = PushPromiseFlag.load(frame_head.flag());
            if (!pfl.isEndHeaders()) {
                fr.partial.reset();
                fr.partial.kind = ContinuableKind.PushPromise;
                fr.partial.head = frame_head;
                if (!fr.partial.appendBytes(payload)) {
                    fr.partial.reset();
                    return emptyDecodedFrame(
                        DecodedFrameKind.None,
                        total_len,
                        protoErrConn(REASON_COMPRESSION_ERROR, "PUSH_PROMISE fragment exceeds buffer"),
                    );
                }
                return emptyDecodedFrame(DecodedFrameKind.None, total_len, null);
            }
            return decodeHeaderBlock(true, frame_head, payload, fr.max_header_list_size, &fr.hpack, total_len);
        }
        Kind.Ping => {
            const res = Ping.load(frame_head, payload);
            if (!res.ok) {
                return emptyDecodedFrame(DecodedFrameKind.None, total_len, mapFrameError(frame_head, res.err));
            }
            let out = emptyDecodedFrame(DecodedFrameKind.Ping, total_len, null);
            out.ping_frame = res.frame;
            return out;
        }
        Kind.GoAway => {
            const res = GoAway.load(frame_head, payload);
            if (!res.ok) {
                return emptyDecodedFrame(DecodedFrameKind.None, total_len, mapFrameError(frame_head, res.err));
            }
            let out = emptyDecodedFrame(DecodedFrameKind.GoAway, total_len, null);
            out.go_away_frame = res.frame;
            return out;
        }
        Kind.WindowUpdate => {
            const res = WindowUpdate.load(frame_head, payload);
            if (!res.ok) {
                return emptyDecodedFrame(DecodedFrameKind.None, total_len, mapFrameError(frame_head, res.err));
            }
            let out = emptyDecodedFrame(DecodedFrameKind.WindowUpdate, total_len, null);
            out.window_update_frame = res.frame;
            return out;
        }
        Kind.Continuation => {
            return emptyDecodedFrame(
                DecodedFrameKind.None,
                total_len,
                protoErrConn(REASON_PROTOCOL_ERROR, "unexpected CONTINUATION frame"),
            );
        }
        Kind.Unknown => {
            return emptyDecodedFrame(DecodedFrameKind.Ignored, total_len, null);
        }
    }
}
