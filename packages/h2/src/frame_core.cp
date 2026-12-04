// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 frame core primitives: StreamId, Reason, Head, Kind, FrameError, padding helpers,
// and the migrated `unpack_octets_4!` macro.

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;
/// Compile-time feature gate mirroring Cargo `stream` feature.
const FEATURE_STREAM: bool = true;

/// Length in bytes of an HTTP/2 frame header (RFC 9113 Section 4.1).
pub const HEADER_LEN: usize = 9;

/// Unsigned 32-bit frame payload size type (`FrameSize`).
pub type FrameSize = u32;

/// Reserved most-significant bit mask for 31-bit stream identifiers.
pub const STREAM_ID_MASK: u32 = 1 << 31;

/// Maximum valid 31-bit HTTP/2 stream identifier (`(1 << 31) - 1`).
pub const MAX_STREAM_ID: u32 = 0x7FFF_FFFF;

/// Trait for converting a value from type `T` into `Self`.
pub trait From<T> {
    /// Performs the conversion.
    fn from(value: T): Self;
}

/// Trait for converting a value into an unsigned 32-bit wire code.
pub trait IntoWireU32 {
    /// Returns the big-endian 32-bit wire representation.
    fn intoWireU32(): u32;
}

/// Trait for describing an HTTP/2 protocol value as a human-readable string.
pub trait Describe {
    /// Returns a static human-readable description.
    fn description(): string;
}

/// Trait for encoding an HTTP/2 frame header or primitive into a byte buffer.
pub trait FrameEncode {
    /// Returns the exact number of bytes produced by `encodeTo`.
    fn encodedLen(): usize;
    /// Encodes `self` into `dst` starting at `offset`, returning bytes written.
    fn encodeTo(dst: []u8, offset: usize): usize;
}

/// Migrated from Rust `macro_rules! unpack_octets_4!` (`src/frame/mod.rs:19`).
///
/// Unpacks a sequence of 4 big-endian bytes found in `buf`, starting at `offset`,
/// into a `u32`. Returns `0` if `offset + 4 > buf.len`.
pub fn unpackOctets4(buf: []const u8, offset: usize): u32 {
    if (offset + 4 > buf.len) {
        return 0;
    }
    return ((buf[offset + 0] as u32) << 24)
        | ((buf[offset + 1] as u32) << 16)
        | ((buf[offset + 2] as u32) << 8)
        | (buf[offset + 3] as u32);
}

/// Unpacks a sequence of 4 big-endian bytes into a `usize` (variant of `unpack_octets_4!`).
pub fn unpackOctets4Usize(buf: []const u8, offset: usize): usize {
    return unpackOctets4(buf, offset) as usize;
}

/// Unpacks a big-endian 16-bit unsigned integer from `buf` at `offset`.
pub fn unpackOctets2(buf: []const u8, offset: usize): u16 {
    if (offset + 2 > buf.len) {
        return 0;
    }
    return ((buf[offset + 0] as u16) << 8) | (buf[offset + 1] as u16);
}

/// Unpacks a big-endian 24-bit unsigned integer (HTTP/2 frame payload length) from `buf`.
pub fn unpackOctets3(buf: []const u8, offset: usize): u32 {
    if (offset + 3 > buf.len) {
        return 0;
    }
    return ((buf[offset + 0] as u32) << 16)
        | ((buf[offset + 1] as u32) << 8)
        | (buf[offset + 2] as u32);
}

/// Writes a big-endian 16-bit unsigned integer into `dst` at `offset`.
pub fn putBeU16(dst: []u8, offset: usize, val: u16): usize {
    if (offset + 2 > dst.len) {
        return 0;
    }
    dst[offset + 0] = ((val >> 8) & 0xFF) as u8;
    dst[offset + 1] = (val & 0xFF) as u8;
    return 2;
}

/// Writes a big-endian 24-bit unsigned integer into `dst` at `offset`.
pub fn putBeU24(dst: []u8, offset: usize, val: u32): usize {
    if (offset + 3 > dst.len) {
        return 0;
    }
    dst[offset + 0] = ((val >> 16) & 0xFF) as u8;
    dst[offset + 1] = ((val >> 8) & 0xFF) as u8;
    dst[offset + 2] = (val & 0xFF) as u8;
    return 3;
}

/// Writes a big-endian 32-bit unsigned integer into `dst` at `offset`.
pub fn putBeU32(dst: []u8, offset: usize, val: u32): usize {
    if (offset + 4 > dst.len) {
        return 0;
    }
    dst[offset + 0] = ((val >> 24) & 0xFF) as u8;
    dst[offset + 1] = ((val >> 16) & 0xFF) as u8;
    dst[offset + 2] = ((val >> 8) & 0xFF) as u8;
    dst[offset + 3] = (val & 0xFF) as u8;
    return 4;
}

/// Error returned when incrementing a [`StreamId`] would exceed [`StreamId::MAX`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StreamIdOverflow {
    /// Marker flag indicating stream identifier exhaustion.
    pub overflowed: bool = true;
}

/// Result of parsing a 32-bit stream identifier field, including the reserved MSB flag.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParsedStreamId {
    /// Parsed 31-bit stream identifier with reserved bit cleared.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Value of the most-significant reserved/exclusive bit.
    pub flag: bool = false;
}

/// Result of calling `StreamId.nextId()`, representing either the next ID or overflow.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NextStreamIdResult {
    /// Next stream identifier when `ok` is true.
    pub stream_id: StreamId = StreamId{ raw: 0 };
    /// Whether the increment succeeded without overflowing `MAX_STREAM_ID`.
    pub ok: bool = false;
}

/// A stream identifier, as described in Section 5.1.1 of RFC 9113 (RFC 7540).
///
/// Streams are identified with an unsigned 31-bit integer. Streams initiated by a client
/// MUST use odd-numbered stream identifiers; those initiated by the server MUST use
/// even-numbered stream identifiers. A stream identifier of zero (`0x0`) is used for
/// connection control messages; stream zero cannot be used to establish a new stream.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StreamId {
    /// Underlying 31-bit stream identifier value (MSB is always 0).
    pub raw: u32 = 0;

    /// Stream ID 0 (connection control stream).
    pub static fn zero(): StreamId {
        return StreamId{ raw: 0 };
    }

    /// The maximum allowed 31-bit stream ID (`0x7FFF_FFFF`).
    pub static fn max(): StreamId {
        return StreamId{ raw: MAX_STREAM_ID };
    }

    /// Creates a `StreamId` from a raw `u32`, clearing the reserved MSB.
    pub static fn fromU32(src: u32): StreamId {
        return StreamId{ raw: src & MAX_STREAM_ID };
    }

    /// Creates a `StreamId` from a raw `u32` only if the MSB is clear.
    pub static fn tryFromU32(src: u32): StreamId? {
        if ((src & STREAM_ID_MASK) != 0) {
            return null;
        }
        return StreamId{ raw: src };
    }

    /// Parses a 4-byte big-endian stream ID and its reserved/exclusive MSB flag.
    pub static fn parse(buf: []const u8): ParsedStreamId {
        const unpacked = unpackOctets4(buf, 0);
        const flag = (unpacked & STREAM_ID_MASK) == STREAM_ID_MASK;
        return ParsedStreamId{
            stream_id: StreamId{ raw: unpacked & MAX_STREAM_ID },
            flag: flag,
        };
    }

    /// Parses a 4-byte big-endian stream ID starting at `offset` in `buf`.
    pub static fn parseAt(buf: []const u8, offset: usize): ParsedStreamId {
        const unpacked = unpackOctets4(buf, offset);
        const flag = (unpacked & STREAM_ID_MASK) == STREAM_ID_MASK;
        return ParsedStreamId{
            stream_id: StreamId{ raw: unpacked & MAX_STREAM_ID },
            flag: flag,
        };
    }

    /// Returns the underlying `u32` value.
    pub fn asU32(): u32 {
        return _.raw;
    }

    /// Returns true if this stream ID corresponds to a client-initiated stream (odd, non-zero).
    pub fn isClientInitiated(): bool {
        return _.raw != 0 && (_.raw % 2) == 1;
    }

    /// Returns true if this stream ID corresponds to a server-initiated stream (even, non-zero).
    pub fn isServerInitiated(): bool {
        return _.raw != 0 && (_.raw % 2) == 0;
    }

    /// Returns true if this stream ID is zero.
    pub fn isZero(): bool {
        return _.raw == 0;
    }

    /// Returns the next stream ID initiated by the same peer (`+ 2`), or overflow if exceeded.
    pub fn nextId(): NextStreamIdResult {
        if (_.raw > MAX_STREAM_ID - 2) {
            return NextStreamIdResult{
                stream_id: StreamId.zero(),
                ok: false,
            };
        }
        return NextStreamIdResult{
            stream_id: StreamId{ raw: _.raw + 2 },
            ok: true,
        };
    }

    /// Compares two stream IDs numerically (`-1`, `0`, or `1`).
    pub fn cmp(other: StreamId): i32 {
        if (_.raw < other.raw) {
            return -1;
        }
        if (_.raw > other.raw) {
            return 1;
        }
        return 0;
    }

    /// Returns true if `self` equals `other`.
    pub fn eq(other: StreamId): bool {
        return _.raw == other.raw;
    }

    /// Returns true if `self` equals raw `u32`.
    pub fn eqU32(other: u32): bool {
        return _.raw == other;
    }

    /// Returns true if `self < other`.
    pub fn lt(other: StreamId): bool {
        return _.raw < other.raw;
    }

    /// Returns true if `self <= other`.
    pub fn le(other: StreamId): bool {
        return _.raw <= other.raw;
    }

    /// Returns true if `self > other`.
    pub fn gt(other: StreamId): bool {
        return _.raw > other.raw;
    }

    /// Returns true if `self >= other`.
    pub fn ge(other: StreamId): bool {
        return _.raw >= other.raw;
    }
}

impl From<u32> for StreamId {
    fn from(value: u32): StreamId {
        return StreamId.fromU32(value);
    }
}

impl IntoWireU32 for StreamId {
    fn intoWireU32(): u32 {
        return _.raw;
    }
}

/// HTTP/2 error codes (RFC 9113 Section 7).
///
/// Error codes are used in `RST_STREAM` and `GOAWAY` frames to convey the reasons
/// for stream or connection errors.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Reason {
    /// Raw 32-bit HTTP/2 error code.
    pub code: u32 = 0;

    /// Creates a `Reason` from a raw 32-bit error code.
    pub static fn fromU32(src: u32): Reason {
        return Reason{ code: src };
    }

    /// Returns the raw 32-bit error code.
    pub fn asU32(): u32 {
        return _.code;
    }

    /// Returns true if this reason is `NO_ERROR`.
    pub fn isNoError(): bool {
        return _.code == 0;
    }

    /// Returns true if two reasons have the same error code.
    pub fn eq(other: Reason): bool {
        return _.code == other.code;
    }

    /// Returns the canonical RFC 9113 symbolic name of the error code.
    pub fn name(): string {
        match (_.code) {
            0 => return "NO_ERROR";
            1 => return "PROTOCOL_ERROR";
            2 => return "INTERNAL_ERROR";
            3 => return "FLOW_CONTROL_ERROR";
            4 => return "SETTINGS_TIMEOUT";
            5 => return "STREAM_CLOSED";
            6 => return "FRAME_SIZE_ERROR";
            7 => return "REFUSED_STREAM";
            8 => return "CANCEL";
            9 => return "COMPRESSION_ERROR";
            10 => return "CONNECT_ERROR";
            11 => return "ENHANCE_YOUR_CALM";
            12 => return "INADEQUATE_SECURITY";
            13 => return "HTTP_1_1_REQUIRED";
            else => return "UNKNOWN_REASON";
        }
    }

    /// Returns a human-readable description of the HTTP/2 error code.
    pub fn description(): string {
        match (_.code) {
            0 => return "not a result of an error";
            1 => return "unspecific protocol error detected";
            2 => return "unexpected internal error encountered";
            3 => return "flow-control protocol violated";
            4 => return "settings ACK not received in timely manner";
            5 => return "received frame when stream half-closed";
            6 => return "frame with invalid size";
            7 => return "refused stream before processing any application logic";
            8 => return "stream no longer needed";
            9 => return "unable to maintain the header compression context";
            10 => return "connection established in response to a CONNECT request was reset or abnormally closed";
            11 => return "detected excessive load generating behavior";
            12 => return "security properties do not meet minimum requirements";
            13 => return "endpoint requires HTTP/1.1";
            else => return "unknown reason";
        }
    }
}

/// Constant HTTP/2 error code: graceful shutdown / no error (`0x0`).
pub const REASON_NO_ERROR: Reason = Reason{ code: 0 };
/// Constant HTTP/2 error code: unspecific protocol error (`0x1`).
pub const REASON_PROTOCOL_ERROR: Reason = Reason{ code: 1 };
/// Constant HTTP/2 error code: unexpected internal error (`0x2`).
pub const REASON_INTERNAL_ERROR: Reason = Reason{ code: 2 };
/// Constant HTTP/2 error code: flow-control protocol violated (`0x3`).
pub const REASON_FLOW_CONTROL_ERROR: Reason = Reason{ code: 3 };
/// Constant HTTP/2 error code: SETTINGS ACK timeout (`0x4`).
pub const REASON_SETTINGS_TIMEOUT: Reason = Reason{ code: 4 };
/// Constant HTTP/2 error code: frame received on closed stream (`0x5`).
pub const REASON_STREAM_CLOSED: Reason = Reason{ code: 5 };
/// Constant HTTP/2 error code: invalid frame size (`0x6`).
pub const REASON_FRAME_SIZE_ERROR: Reason = Reason{ code: 6 };
/// Constant HTTP/2 error code: stream refused prior to processing (`0x7`).
pub const REASON_REFUSED_STREAM: Reason = Reason{ code: 7 };
/// Constant HTTP/2 error code: stream cancelled (`0x8`).
pub const REASON_CANCEL: Reason = Reason{ code: 8 };
/// Constant HTTP/2 error code: HPACK compression context error (`0x9`).
pub const REASON_COMPRESSION_ERROR: Reason = Reason{ code: 9 };
/// Constant HTTP/2 error code: CONNECT tunnel error (`0xa`).
pub const REASON_CONNECT_ERROR: Reason = Reason{ code: 10 };
/// Constant HTTP/2 error code: excessive load detected (`0xb`).
pub const REASON_ENHANCE_YOUR_CALM: Reason = Reason{ code: 11 };
/// Constant HTTP/2 error code: inadequate transport security (`0xc`).
pub const REASON_INADEQUATE_SECURITY: Reason = Reason{ code: 12 };
/// Constant HTTP/2 error code: HTTP/1.1 required (`0xd`).
pub const REASON_HTTP_1_1_REQUIRED: Reason = Reason{ code: 13 };

impl From<u32> for Reason {
    fn from(value: u32): Reason {
        return Reason{ code: value };
    }
}

impl IntoWireU32 for Reason {
    fn intoWireU32(): u32 {
        return _.code;
    }
}

impl Describe for Reason {
    fn description(): string {
        return _.description();
    }
}

/// HTTP/2 frame type byte (RFC 9113 Section 6).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Kind {
    /// DATA frame (`0x0`).
    Data = 0,
    /// HEADERS frame (`0x1`).
    Headers = 1,
    /// PRIORITY frame (`0x2`).
    Priority = 2,
    /// RST_STREAM frame (`0x3`).
    Reset = 3,
    /// SETTINGS frame (`0x4`).
    Settings = 4,
    /// PUSH_PROMISE frame (`0x5`).
    PushPromise = 5,
    /// PING frame (`0x6`).
    Ping = 6,
    /// GOAWAY frame (`0x7`).
    GoAway = 7,
    /// WINDOW_UPDATE frame (`0x8`).
    WindowUpdate = 8,
    /// CONTINUATION frame (`0x9`).
    Continuation = 9,
    /// Unknown / extension frame type (`>= 0xA`).
    Unknown = 255,
}

/// Converts a raw frame type byte into a [`Kind`].
pub fn kindFromByte(byte: u8): Kind {
    match (byte) {
        0 => return Kind.Data;
        1 => return Kind.Headers;
        2 => return Kind.Priority;
        3 => return Kind.Reset;
        4 => return Kind.Settings;
        5 => return Kind.PushPromise;
        6 => return Kind.Ping;
        7 => return Kind.GoAway;
        8 => return Kind.WindowUpdate;
        9 => return Kind.Continuation;
        else => return Kind.Unknown;
    }
}

/// Converts a [`Kind`] into its wire byte representation.
pub fn kindToByte(k: Kind): u8 {
    match (k) {
        Kind.Data => return 0;
        Kind.Headers => return 1;
        Kind.Priority => return 2;
        Kind.Reset => return 3;
        Kind.Settings => return 4;
        Kind.PushPromise => return 5;
        Kind.Ping => return 6;
        Kind.GoAway => return 7;
        Kind.WindowUpdate => return 8;
        Kind.Continuation => return 9;
        Kind.Unknown => return 255;
    }
}

/// Returns the RFC 9113 name for a [`Kind`].
pub fn kindName(k: Kind): string {
    match (k) {
        Kind.Data => return "DATA";
        Kind.Headers => return "HEADERS";
        Kind.Priority => return "PRIORITY";
        Kind.Reset => return "RST_STREAM";
        Kind.Settings => return "SETTINGS";
        Kind.PushPromise => return "PUSH_PROMISE";
        Kind.Ping => return "PING";
        Kind.GoAway => return "GOAWAY";
        Kind.WindowUpdate => return "WINDOW_UPDATE";
        Kind.Continuation => return "CONTINUATION";
        Kind.Unknown => return "UNKNOWN";
    }
}

/// Parsed 9-byte HTTP/2 frame header (`Head`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Head {
    /// Frame type identifier.
    pub frame_kind: Kind = Kind.Unknown;
    /// Frame flags byte.
    pub flag_bits: u8 = 0;
    /// Associated 31-bit stream identifier.
    pub stream_id: StreamId = StreamId{ raw: 0 };

    /// Constructs a new `Head` from kind, flags, and stream identifier.
    pub static fn new(frame_kind: Kind, flag_bits: u8, sid: StreamId): Head {
        return Head{
            frame_kind: frame_kind,
            flag_bits: flag_bits,
            stream_id: sid,
        };
    }

    /// Parses a 9-byte HTTP/2 frame header from `header` (`header.len >= 9`).
    pub static fn parse(header: []const u8): Head {
        if (header.len < HEADER_LEN) {
            return Head.new(Kind.Unknown, 0, StreamId.zero());
        }
        const parsed = StreamId.parseAt(header, 5);
        return Head{
            frame_kind: kindFromByte(header[3]),
            flag_bits: header[4],
            stream_id: parsed.stream_id,
        };
    }

    /// Parses the 24-bit payload length from a 9-byte HTTP/2 frame header.
    pub static fn parsePayloadLen(header: []const u8): usize {
        if (header.len < 3) {
            return 0;
        }
        return unpackOctets3(header, 0) as usize;
    }

    /// Returns the stream identifier for this frame header.
    pub fn streamId(): StreamId {
        return _.stream_id;
    }

    /// Returns the frame [`Kind`].
    pub fn kind(): Kind {
        return _.frame_kind;
    }

    /// Returns the raw flags byte.
    pub fn flag(): u8 {
        return _.flag_bits;
    }

    /// Returns the fixed encoded frame header length (`9`).
    pub fn encodeLen(): usize {
        return HEADER_LEN;
    }

    /// Encodes the 9-byte frame header with `payload_len` into `dst` at `offset`.
    /// Returns `9` on success, or `0` if `dst` has fewer than 9 bytes remaining.
    pub fn encode(payload_len: usize, dst: []u8, offset: usize): usize {
        if (offset + HEADER_LEN > dst.len) {
            return 0;
        }
        * = putBeU24(dst, offset, payload_len as u32);
        dst[offset + 3] = kindToByte(_.frame_kind);
        dst[offset + 4] = _.flag_bits;
        * = putBeU32(dst, offset + 5, _.stream_id.raw);
        return HEADER_LEN;
    }
}

/// Errors that can occur while decoding an HTTP/2 frame (`frame::Error`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FrameError {
    /// A length value other than 8 was set on a PING message.
    BadFrameSize,
    /// The padding length was larger than or equal to the payload length.
    TooMuchPadding,
    /// An invalid setting value was provided in a SETTINGS frame.
    InvalidSettingValue,
    /// An invalid window update increment (e.g. `0`) was provided.
    InvalidWindowUpdateValue,
    /// The payload length did not match the requirement for the frame type.
    InvalidPayloadLength,
    /// Received a non-empty payload with a SETTINGS ACK frame or non-multiple of 6.
    InvalidPayloadAckSettings,
    /// An invalid stream identifier was provided (zero when non-zero required, or vice versa).
    InvalidStreamId,
    /// A request or response is malformed.
    MalformedMessage,
    /// The decoded header list exceeded the maximum allowed size.
    HeaderListWayTooLarge,
    /// An invalid stream dependency ID was provided (e.g. self-dependency).
    InvalidDependencyId,
    /// Failed to perform HPACK decoding.
    HpackError,
}

/// Maps a [`FrameError`] to its corresponding HTTP/2 [`Reason`] code.
pub fn frameErrorReason(err: FrameError): Reason {
    match (err) {
        FrameError.BadFrameSize => return REASON_FRAME_SIZE_ERROR;
        FrameError.TooMuchPadding => return REASON_PROTOCOL_ERROR;
        FrameError.InvalidSettingValue => return REASON_PROTOCOL_ERROR;
        FrameError.InvalidWindowUpdateValue => return REASON_PROTOCOL_ERROR;
        FrameError.InvalidPayloadLength => return REASON_FRAME_SIZE_ERROR;
        FrameError.InvalidPayloadAckSettings => return REASON_FRAME_SIZE_ERROR;
        FrameError.InvalidStreamId => return REASON_PROTOCOL_ERROR;
        FrameError.MalformedMessage => return REASON_PROTOCOL_ERROR;
        FrameError.HeaderListWayTooLarge => return REASON_PROTOCOL_ERROR;
        FrameError.InvalidDependencyId => return REASON_PROTOCOL_ERROR;
        FrameError.HpackError => return REASON_COMPRESSION_ERROR;
    }
}

/// Result of stripping RFC 9113 frame padding from a payload slice.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StripPaddingResult {
    /// Start offset of unpadded payload data within the original payload.
    pub data_start: usize = 0;
    /// Exclusive end offset of unpadded payload data within the original payload.
    pub data_end: usize = 0;
    /// Extracted padding length byte.
    pub pad_len: u8 = 0;
    /// True if padding was valid; false if `TooMuchPadding`.
    pub ok: bool = false;
    /// Error code when `ok` is false.
    pub err: FrameError = FrameError.TooMuchPadding;
}

/// Strips RFC 9113 padding from a frame payload slice.
///
/// Assumes the `PADDED` flag was set: the first byte gives the padding length,
/// which MUST be strictly less than `payload.len`.
pub fn stripPadding(payload: []const u8): StripPaddingResult {
    const payload_len = payload.len;
    if (payload_len == 0) {
        return StripPaddingResult{
            data_start: 0,
            data_end: 0,
            pad_len: 0,
            ok: false,
            err: FrameError.TooMuchPadding,
        };
    }
    const pad_len = payload[0] as usize;
    if (pad_len >= payload_len) {
        return StripPaddingResult{
            data_start: 0,
            data_end: 0,
            pad_len: 0,
            ok: false,
            err: FrameError.TooMuchPadding,
        };
    }
    return StripPaddingResult{
        data_start: 1,
        data_end: payload_len - pad_len,
        pad_len: pad_len as u8,
        ok: true,
        err: FrameError.TooMuchPadding,
    };
}

/// Helper for formatting HTTP/2 frame flags into human-readable debug strings.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DebugFlags {
    /// Raw flag bitmask.
    pub bits: u8 = 0;
    /// Count of enabled named flags recorded.
    pub count: u8 = 0;

    /// Creates a new `DebugFlags` tracker for `bits`.
    pub static fn new(bits: u8): DebugFlags {
        return DebugFlags{ bits: bits, count: 0 };
    }

    /// Records a named flag if `enabled` is true.
    pub fn flagIf(*_, enabled: bool): bool {
        if (enabled) {
            _.count += 1;
            return true;
        }
        return false;
    }

    /// Returns whether any named flag was recorded.
    pub fn hasFlags(): bool {
        return _.count > 0;
    }
}

/// Unstable feature-gated helper returning whether `unstable` APIs are enabled.
@cfg(FEATURE_UNSTABLE)
pub fn isUnstableEnabled(): bool {
    return true;
}

/// Stream feature-gated helper returning whether `stream` APIs are enabled.
@cfg(FEATURE_STREAM)
pub fn isStreamFeatureEnabled(): bool {
    return true;
}
