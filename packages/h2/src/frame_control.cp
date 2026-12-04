// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 data & control frames: Data, DataFlags, Priority, StreamDependency,
// Reset, Ping, GoAway, and WindowUpdate.

import {
    HEADER_LEN,
    FrameError,
    Head,
    Kind,
    Reason,
    StreamId,
    putBeU32,
    stripPadding,
    unpackOctets4,
} from "./frame_core.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// DATA frame `END_STREAM` flag bit (`0x1`).
pub const DATA_FLAG_END_STREAM: u8 = 0x1;
/// DATA frame `PADDED` flag bit (`0x8`).
pub const DATA_FLAG_PADDED: u8 = 0x8;
/// Mask of all defined DATA frame flags.
pub const DATA_FLAG_ALL: u8 = DATA_FLAG_END_STREAM | DATA_FLAG_PADDED;

/// PING frame `ACK` flag bit (`0x1`).
pub const PING_FLAG_ACK: u8 = 0x1;
/// Fixed payload length of a PING frame (8 octets).
pub const PING_PAYLOAD_LEN: usize = 8;

/// Reserved MSB mask for WINDOW_UPDATE size increment.
pub const SIZE_INCREMENT_MASK: u32 = 1 << 31;
/// Maximum valid 31-bit WINDOW_UPDATE increment.
pub const MAX_WINDOW_INCREMENT: u32 = 0x7FFF_FFFF;

/// Opaque 8-byte PING payload array.
pub type PingPayload = [8]u8;

/// Shutdown PING sentinel payload matching upstream `h2::frame::Ping::SHUTDOWN`.
pub const PING_SHUTDOWN_PAYLOAD: [8]u8 = [0x0b, 0x7b, 0xa2, 0xf0, 0x8b, 0x9b, 0xfe, 0x54];
/// User PING sentinel payload matching upstream `h2::frame::Ping::USER`.
pub const PING_USER_PAYLOAD: [8]u8 = [0x3b, 0x7c, 0xdb, 0x7a, 0x0b, 0x87, 0x16, 0xb4];

/// Flags bitfield for HTTP/2 `DATA` frames.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DataFlags {
    /// Masked flag bits.
    pub bits: u8 = 0;

    /// Returns an empty `DataFlags` (`0`).
    pub static fn empty(): DataFlags {
        return DataFlags{ bits: 0 };
    }

    /// Loads `DataFlags` from a raw wire flags byte, masking undefined bits.
    pub static fn load(raw: u8): DataFlags {
        return DataFlags{ bits: raw & DATA_FLAG_ALL };
    }

    /// Returns true if no flags are set.
    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    /// Returns true if `END_STREAM` is set.
    pub fn isEndStream(): bool {
        return (_.bits & DATA_FLAG_END_STREAM) == DATA_FLAG_END_STREAM;
    }

    /// Sets the `END_STREAM` flag.
    pub fn setEndStream(*_) {
        _.bits = _.bits | DATA_FLAG_END_STREAM;
    }

    /// Clears the `END_STREAM` flag.
    pub fn unsetEndStream(*_) {
        _.bits = _.bits & (0xFF ^ DATA_FLAG_END_STREAM);
    }

    /// Returns true if `PADDED` is set.
    pub fn isPadded(): bool {
        return (_.bits & DATA_FLAG_PADDED) == DATA_FLAG_PADDED;
    }

    /// Sets the `PADDED` flag (available when `FEATURE_UNSTABLE` is enabled).
    @cfg(FEATURE_UNSTABLE)
    pub fn setPadded(*_) {
        _.bits = _.bits | DATA_FLAG_PADDED;
    }

    /// Returns the raw flags byte.
    pub fn asU8(): u8 {
        return _.bits;
    }
}

/// HTTP/2 `DATA` frame (RFC 9113 Section 6.1).
///
/// Data frames convey arbitrary, variable-length sequences of octets associated
/// with a stream.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Data {
    /// Non-zero stream identifier associated with this DATA frame.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Slice view of the unpadded payload bytes.
    pub data_payload: []const u8 = "";
    /// Frame flags (`END_STREAM`, `PADDED`).
    pub flags: DataFlags = DataFlags{ bits: 0 };
    /// Optional padding length byte present on wire.
    pub pad_len: u8? = null;

    /// Creates a new `DATA` frame for `sid` with `body`.
    pub static fn new(sid: StreamId, body: []const u8): Data {
        return Data{
            stream_id: sid,
            data_payload: body,
            flags: DataFlags.empty(),
            pad_len: null,
        };
    }

    /// Loads a `DATA` frame from a parsed [`Head`] and raw wire payload bytes.
    pub static fn load(frame_head: Head, raw_payload: []const u8): DataLoadResult {
        const parsed_flags = DataFlags.load(frame_head.flag());
        if (frame_head.streamId().isZero()) {
            return DataLoadResult{
                frame: Data.new(StreamId.zero(), ""),
                ok: false,
                err: FrameError.InvalidStreamId,
            };
        }
        if (parsed_flags.isPadded()) {
            const stripped = stripPadding(raw_payload);
            if (!stripped.ok) {
                return DataLoadResult{
                    frame: Data.new(StreamId.zero(), ""),
                    ok: false,
                    err: stripped.err,
                };
            }
            return DataLoadResult{
                frame: Data{
                    stream_id: frame_head.streamId(),
                    data_payload: raw_payload[stripped.data_start..stripped.data_end],
                    flags: parsed_flags,
                    pad_len: stripped.pad_len,
                },
                ok: true,
                err: FrameError.InvalidStreamId,
            };
        }
        return DataLoadResult{
            frame: Data{
                stream_id: frame_head.streamId(),
                data_payload: raw_payload,
                flags: parsed_flags,
                pad_len: null,
            },
            ok: true,
            err: FrameError.InvalidStreamId,
        };
    }

    /// Returns the stream identifier associated with this DATA frame.
    pub fn streamId(): StreamId {
        return _.stream_id;
    }

    /// Returns true if the `END_STREAM` flag is set.
    pub fn isEndStream(): bool {
        return _.flags.isEndStream();
    }

    /// Sets or clears the `END_STREAM` flag.
    pub fn setEndStream(*_, val: bool) {
        if (val) {
            _.flags.setEndStream();
        } else {
            _.flags.unsetEndStream();
        }
    }

    /// Returns true if the `PADDED` flag is set.
    @cfg(FEATURE_UNSTABLE)
    pub fn isPadded(): bool {
        return _.flags.isPadded();
    }

    /// Sets the `PADDED` flag.
    @cfg(FEATURE_UNSTABLE)
    pub fn setPadded(*_) {
        _.flags.setPadded();
    }

    /// Returns the unpadded payload bytes.
    pub fn payload(): []const u8 {
        return _.data_payload;
    }

    /// Returns the flow-controlled length of this frame (payload + padding + pad_len byte).
    ///
    /// Uses `usize` arithmetic so `pad_len == 255` yields `256` overhead without `u8` overflow.
    pub fn flowControlledLen(): usize {
        if (p := _.pad_len) {
            return _.data_payload.len + (p as usize) + 1;
        }
        return _.data_payload.len;
    }

    /// Builds the 9-byte [`Head`] for this DATA frame.
    pub fn head(): Head {
        return Head.new(Kind.Data, _.flags.asU8(), _.stream_id);
    }

    /// Returns the total encoded wire length (9-byte header + payload).
    pub fn encodedLen(): usize {
        return HEADER_LEN + _.data_payload.len;
    }

    /// Encodes the DATA frame (header + payload) into `dst` at `offset`.
    /// Returns total bytes written, or `0` if `dst` is too small.
    pub fn encodeChunk(dst: []u8, offset: usize): usize {
        const total = HEADER_LEN + _.data_payload.len;
        if (offset + total > dst.len) {
            return 0;
        }
        const h = _.head();
        * = h.encode(_.data_payload.len, dst, offset);
        let i: usize = 0;
        while (i < _.data_payload.len) {
            dst[offset + HEADER_LEN + i] = _.data_payload[i];
            i += 1;
        }
        return total;
    }
}

/// Result of decoding a [`Data`] frame.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DataLoadResult {
    /// Decoded DATA frame when `ok` is true.
    pub frame: Data = Data{ stream_id: StreamId{ raw: 0 }, data_payload: "", flags: DataFlags{ bits: 0 }, pad_len: null };
    /// True if decoding succeeded.
    pub ok: bool = false;
    /// Error reason when `ok` is false.
    pub err: FrameError = FrameError.InvalidStreamId;
}

/// Stream dependency specification used in `PRIORITY` and `HEADERS` frames (RFC 7540 Section 5.3.2).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StreamDependency {
    /// ID of the stream dependency target.
    pub dep_id: StreamId = StreamId{ raw: 0 };
    /// Stream weight in `[0, 255]` (representing wire weight `[1, 256]`).
    pub weight_val: u8 = 0;
    /// True if the dependency is exclusive.
    pub exclusive_flag: bool = false;

    /// Constructs a new `StreamDependency`.
    pub static fn new(dep_id: StreamId, weight_val: u8, exclusive_flag: bool): StreamDependency {
        return StreamDependency{
            dep_id: dep_id,
            weight_val: weight_val,
            exclusive_flag: exclusive_flag,
        };
    }

    /// Loads a 5-byte `StreamDependency` from `src`.
    pub static fn load(src: []const u8): StreamDependencyLoadResult {
        if (src.len != 5) {
            return StreamDependencyLoadResult{
                dep: StreamDependency.new(StreamId.zero(), 0, false),
                ok: false,
                err: FrameError.InvalidPayloadLength,
            };
        }
        const parsed = StreamId.parse(src);
        return StreamDependencyLoadResult{
            dep: StreamDependency.new(parsed.stream_id, src[4], parsed.flag),
            ok: true,
            err: FrameError.InvalidPayloadLength,
        };
    }

    /// Returns the target dependency [`StreamId`].
    pub fn dependencyId(): StreamId {
        return _.dep_id;
    }

    /// Returns the weight byte `[0, 255]`.
    pub fn weight(): u8 {
        return _.weight_val;
    }

    /// Returns true if the dependency is exclusive.
    pub fn isExclusive(): bool {
        return _.exclusive_flag;
    }

    /// Encodes the 5-byte dependency field into `dst` at `offset`.
    pub fn encode(dst: []u8, offset: usize): usize {
        if (offset + 5 > dst.len) {
            return 0;
        }
        let raw_id = _.dep_id.raw;
        if (_.exclusive_flag) {
            raw_id = raw_id | (1 << 31);
        }
        * = putBeU32(dst, offset, raw_id);
        dst[offset + 4] = _.weight_val;
        return 5;
    }
}

/// Result of decoding a [`StreamDependency`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StreamDependencyLoadResult {
    /// Decoded stream dependency when `ok` is true.
    pub dep: StreamDependency = StreamDependency{ dep_id: StreamId{ raw: 0 }, weight_val: 0, exclusive_flag: false };
    /// True if decoding succeeded.
    pub ok: bool = false;
    /// Error code when `ok` is false.
    pub err: FrameError = FrameError.InvalidPayloadLength;
}

/// HTTP/2 `PRIORITY` frame (RFC 7540 Section 6.3).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Priority {
    /// Stream identifier whose priority is being updated.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Stream dependency target, weight, and exclusivity.
    pub dependency: StreamDependency = StreamDependency{ dep_id: StreamId{ raw: 0 }, weight_val: 0, exclusive_flag: false };

    /// Creates a new `Priority` frame.
    pub static fn new(sid: StreamId, dep: StreamDependency): Priority {
        return Priority{
            stream_id: sid,
            dependency: dep,
        };
    }

    /// Loads a `PRIORITY` frame from `frame_head` and a 5-byte payload.
    pub static fn load(frame_head: Head, payload: []const u8): PriorityLoadResult {
        const dep_res = StreamDependency.load(payload);
        if (!dep_res.ok) {
            return PriorityLoadResult{
                frame: Priority.new(StreamId.zero(), dep_res.dep),
                ok: false,
                err: dep_res.err,
            };
        }
        if (dep_res.dep.dependencyId().eq(frame_head.streamId())) {
            return PriorityLoadResult{
                frame: Priority.new(StreamId.zero(), dep_res.dep),
                ok: false,
                err: FrameError.InvalidDependencyId,
            };
        }
        return PriorityLoadResult{
            frame: Priority{
                stream_id: frame_head.streamId(),
                dependency: dep_res.dep,
            },
            ok: true,
            err: FrameError.InvalidDependencyId,
        };
    }

    /// Returns the stream identifier.
    pub fn streamId(): StreamId {
        return _.stream_id;
    }

    /// Encodes the 14-byte PRIORITY frame into `dst` at `offset`.
    pub fn encode(dst: []u8, offset: usize): usize {
        if (offset + HEADER_LEN + 5 > dst.len) {
            return 0;
        }
        const h = Head.new(Kind.Priority, 0, _.stream_id);
        * = h.encode(5, dst, offset);
        * = _.dependency.encode(dst, offset + HEADER_LEN);
        return HEADER_LEN + 5;
    }
}

/// Result of decoding a [`Priority`] frame.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PriorityLoadResult {
    /// Decoded PRIORITY frame when `ok` is true.
    pub frame: Priority = Priority{ stream_id: StreamId{ raw: 0 }, dependency: StreamDependency{ dep_id: StreamId{ raw: 0 }, weight_val: 0, exclusive_flag: false } };
    /// True if decoding succeeded.
    pub ok: bool = false;
    /// Error code when `ok` is false.
    pub err: FrameError = FrameError.InvalidPayloadLength;
}

/// HTTP/2 `RST_STREAM` frame (RFC 9113 Section 6.4).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Reset {
    /// Non-zero stream identifier being terminated.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Error code indicating why the stream is being terminated.
    pub error_code: Reason = Reason{ code: 0 };

    /// Creates a new `RST_STREAM` frame.
    pub static fn new(sid: StreamId, err_code: Reason): Reset {
        return Reset{
            stream_id: sid,
            error_code: err_code,
        };
    }

    /// Loads a `RST_STREAM` frame from `frame_head` and a 4-byte payload.
    pub static fn load(frame_head: Head, payload: []const u8): ResetLoadResult {
        if (payload.len != 4) {
            return ResetLoadResult{
                frame: Reset.new(StreamId.zero(), Reason.fromU32(0)),
                ok: false,
                err: FrameError.InvalidPayloadLength,
            };
        }
        if (frame_head.streamId().isZero()) {
            return ResetLoadResult{
                frame: Reset.new(StreamId.zero(), Reason.fromU32(0)),
                ok: false,
                err: FrameError.InvalidStreamId,
            };
        }
        const code = unpackOctets4(payload, 0);
        return ResetLoadResult{
            frame: Reset{
                stream_id: frame_head.streamId(),
                error_code: Reason.fromU32(code),
            },
            ok: true,
            err: FrameError.InvalidPayloadLength,
        };
    }

    /// Returns the stream identifier being reset.
    pub fn streamId(): StreamId {
        return _.stream_id;
    }

    /// Returns the error [`Reason`] for this reset.
    pub fn reason(): Reason {
        return _.error_code;
    }

    /// Encodes the 13-byte `RST_STREAM` frame into `dst` at `offset`.
    pub fn encode(dst: []u8, offset: usize): usize {
        if (offset + HEADER_LEN + 4 > dst.len) {
            return 0;
        }
        const h = Head.new(Kind.Reset, 0, _.stream_id);
        * = h.encode(4, dst, offset);
        * = putBeU32(dst, offset + HEADER_LEN, _.error_code.code);
        return HEADER_LEN + 4;
    }
}

/// Result of decoding a [`Reset`] frame.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ResetLoadResult {
    /// Decoded RST_STREAM frame when `ok` is true.
    pub frame: Reset = Reset{ stream_id: StreamId{ raw: 0 }, error_code: Reason{ code: 0 } };
    /// True if decoding succeeded.
    pub ok: bool = false;
    /// Error code when `ok` is false.
    pub err: FrameError = FrameError.InvalidPayloadLength;
}

/// HTTP/2 `PING` frame (RFC 9113 Section 6.7).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Ping {
    /// True if this PING frame carries the `ACK` flag (i.e. a PONG).
    pub ack_flag: bool = false;
    /// Fixed 8-byte opaque payload.
    pub opaque_data: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];

    /// Creates a new outgoing `PING` frame with `data`.
    pub static fn new(data: [8]u8): Ping {
        return Ping{
            ack_flag: false,
            opaque_data: data,
        };
    }

    /// Creates a new `PING` ACK (`PONG`) frame echoing `data`.
    pub static fn pong(data: [8]u8): Ping {
        return Ping{
            ack_flag: true,
            opaque_data: data,
        };
    }

    /// Creates a shutdown `PING` frame using `PING_SHUTDOWN_PAYLOAD`.
    pub static fn shutdown(): Ping {
        return Ping.new(PING_SHUTDOWN_PAYLOAD);
    }

    /// Creates a user `PING` frame using `PING_USER_PAYLOAD`.
    pub static fn user(): Ping {
        return Ping.new(PING_USER_PAYLOAD);
    }

    /// Returns true if the `ACK` flag is set.
    pub fn isAck(): bool {
        return _.ack_flag;
    }

    /// Returns the 8-byte opaque payload.
    pub fn payload(): [8]u8 {
        return _.opaque_data;
    }

    /// Loads a `PING` frame from `frame_head` and an 8-byte payload.
    pub static fn load(frame_head: Head, bytes: []const u8): PingLoadResult {
        const zero_arr: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        if (!frame_head.streamId().isZero()) {
            return PingLoadResult{
                frame: Ping{ ack_flag: false, opaque_data: zero_arr },
                ok: false,
                err: FrameError.InvalidStreamId,
            };
        }
        if (bytes.len != PING_PAYLOAD_LEN) {
            return PingLoadResult{
                frame: Ping{ ack_flag: false, opaque_data: zero_arr },
                ok: false,
                err: FrameError.BadFrameSize,
            };
        }
        let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            buf[i] = bytes[i];
            i += 1;
        }
        const ack = (frame_head.flag() & PING_FLAG_ACK) != 0;
        return PingLoadResult{
            frame: Ping{ ack_flag: ack, opaque_data: buf },
            ok: true,
            err: FrameError.BadFrameSize,
        };
    }

    /// Encodes the 17-byte `PING` frame into `dst` at `offset`.
    pub fn encode(dst: []u8, offset: usize): usize {
        if (offset + HEADER_LEN + PING_PAYLOAD_LEN > dst.len) {
            return 0;
        }
        const flags: u8 = if (_.ack_flag) PING_FLAG_ACK else 0;
        const h = Head.new(Kind.Ping, flags, StreamId.zero());
        * = h.encode(PING_PAYLOAD_LEN, dst, offset);
        let i: usize = 0;
        while (i < 8) {
            dst[offset + HEADER_LEN + i] = _.opaque_data[i];
            i += 1;
        }
        return HEADER_LEN + PING_PAYLOAD_LEN;
    }
}

/// Result of decoding a [`Ping`] frame.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PingLoadResult {
    /// Decoded PING frame when `ok` is true.
    pub frame: Ping = Ping{ ack_flag: false, opaque_data: [0, 0, 0, 0, 0, 0, 0, 0] };
    /// True if decoding succeeded.
    pub ok: bool = false;
    /// Error code when `ok` is false.
    pub err: FrameError = FrameError.BadFrameSize;
}

/// HTTP/2 `GOAWAY` frame (RFC 9113 Section 6.8).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct GoAway {
    /// Highest peer-initiated stream ID that the sender might have processed.
    pub last_id: StreamId = StreamId{ raw: 0 };
    /// Reason code for closing the connection.
    pub error_code: Reason = Reason{ code: 0 };
    /// Optional opaque additional debug data.
    pub debug_bytes: []const u8 = "";

    /// Creates a new `GOAWAY` frame without debug data.
    pub static fn new(last_id: StreamId, err_code: Reason): GoAway {
        return GoAway{
            last_id: last_id,
            error_code: err_code,
            debug_bytes: "",
        };
    }

    /// Creates a new `GOAWAY` frame with opaque debug data.
    pub static fn withDebugData(last_id: StreamId, err_code: Reason, debug_bytes: []const u8): GoAway {
        return GoAway{
            last_id: last_id,
            error_code: err_code,
            debug_bytes: debug_bytes,
        };
    }

    /// Returns the last processed stream identifier.
    pub fn lastStreamId(): StreamId {
        return _.last_id;
    }

    /// Returns the error [`Reason`].
    pub fn reason(): Reason {
        return _.error_code;
    }

    /// Returns the optional debug data slice.
    pub fn debugData(): []const u8 {
        return _.debug_bytes;
    }

    /// Loads a `GOAWAY` frame from `frame_head` and wire payload bytes (`len >= 8`).
    pub static fn load(frame_head: Head, payload: []const u8): GoAwayLoadResult {
        if (!frame_head.streamId().isZero()) {
            return GoAwayLoadResult{
                frame: GoAway.new(StreamId.zero(), Reason.fromU32(0)),
                ok: false,
                err: FrameError.InvalidStreamId,
            };
        }
        if (payload.len < 8) {
            return GoAwayLoadResult{
                frame: GoAway.new(StreamId.zero(), Reason.fromU32(0)),
                ok: false,
                err: FrameError.BadFrameSize,
            };
        }
        const parsed = StreamId.parse(payload);
        const err_code = unpackOctets4(payload, 4);
        const debug_slice = payload[8..payload.len];
        return GoAwayLoadResult{
            frame: GoAway{
                last_id: parsed.stream_id,
                error_code: Reason.fromU32(err_code),
                debug_bytes: debug_slice,
            },
            ok: true,
            err: FrameError.BadFrameSize,
        };
    }

    /// Returns total encoded byte length of this GOAWAY frame.
    pub fn encodedLen(): usize {
        return HEADER_LEN + 8 + _.debug_bytes.len;
    }

    /// Encodes the `GOAWAY` frame into `dst` at `offset`.
    pub fn encode(dst: []u8, offset: usize): usize {
        const total = HEADER_LEN + 8 + _.debug_bytes.len;
        if (offset + total > dst.len) {
            return 0;
        }
        const h = Head.new(Kind.GoAway, 0, StreamId.zero());
        * = h.encode(8 + _.debug_bytes.len, dst, offset);
        * = putBeU32(dst, offset + HEADER_LEN, _.last_id.raw);
        * = putBeU32(dst, offset + HEADER_LEN + 4, _.error_code.code);
        let i: usize = 0;
        while (i < _.debug_bytes.len) {
            dst[offset + HEADER_LEN + 8 + i] = _.debug_bytes[i];
            i += 1;
        }
        return total;
    }
}

/// Result of decoding a [`GoAway`] frame.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct GoAwayLoadResult {
    /// Decoded GOAWAY frame when `ok` is true.
    pub frame: GoAway = GoAway{ last_id: StreamId{ raw: 0 }, error_code: Reason{ code: 0 }, debug_bytes: "" };
    /// True if decoding succeeded.
    pub ok: bool = false;
    /// Error code when `ok` is false.
    pub err: FrameError = FrameError.BadFrameSize;
}

/// HTTP/2 `WINDOW_UPDATE` frame (RFC 9113 Section 6.9).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct WindowUpdate {
    /// Stream identifier (`0` for connection-level flow control window).
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// 31-bit flow-control window size increment (`1..=2^31-1`).
    pub increment: u32 = 0;

    /// Creates a new `WINDOW_UPDATE` frame.
    pub static fn new(sid: StreamId, inc: u32): WindowUpdate {
        return WindowUpdate{
            stream_id: sid,
            increment: inc & MAX_WINDOW_INCREMENT,
        };
    }

    /// Returns the associated stream identifier.
    pub fn streamId(): StreamId {
        return _.stream_id;
    }

    /// Returns the flow-control window size increment.
    pub fn sizeIncrement(): u32 {
        return _.increment;
    }

    /// Loads a `WINDOW_UPDATE` frame from `frame_head` and a 4-byte payload.
    pub static fn load(frame_head: Head, payload: []const u8): WindowUpdateLoadResult {
        if (payload.len != 4) {
            return WindowUpdateLoadResult{
                frame: WindowUpdate.new(StreamId.zero(), 0),
                ok: false,
                err: FrameError.BadFrameSize,
            };
        }
        const inc = unpackOctets4(payload, 0) & MAX_WINDOW_INCREMENT;
        if (inc == 0) {
            return WindowUpdateLoadResult{
                frame: WindowUpdate.new(StreamId.zero(), 0),
                ok: false,
                err: FrameError.InvalidWindowUpdateValue,
            };
        }
        return WindowUpdateLoadResult{
            frame: WindowUpdate{
                stream_id: frame_head.streamId(),
                increment: inc,
            },
            ok: true,
            err: FrameError.BadFrameSize,
        };
    }

    /// Encodes the 13-byte `WINDOW_UPDATE` frame into `dst` at `offset`.
    pub fn encode(dst: []u8, offset: usize): usize {
        if (offset + HEADER_LEN + 4 > dst.len) {
            return 0;
        }
        const h = Head.new(Kind.WindowUpdate, 0, _.stream_id);
        * = h.encode(4, dst, offset);
        * = putBeU32(dst, offset + HEADER_LEN, _.increment);
        return HEADER_LEN + 4;
    }
}

/// Result of decoding a [`WindowUpdate`] frame.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct WindowUpdateLoadResult {
    /// Decoded WINDOW_UPDATE frame when `ok` is true.
    pub frame: WindowUpdate = WindowUpdate{ stream_id: StreamId{ raw: 0 }, increment: 0 };
    /// True if decoding succeeded.
    pub ok: bool = false;
    /// Error code when `ok` is false.
    pub err: FrameError = FrameError.BadFrameSize;
}
