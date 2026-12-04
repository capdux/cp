// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// gRPC Length-Prefixed Message framing, EncodeBody, DecodeBody, Streaming<T>,
// ProstCodec / ProstEncoder / ProstDecoder, and Protobuf wire encoding primitives.

import { MetadataMap } from "./metadata_map.cp";
import { Body, Code, Status, inferGrpcStatus } from "./status.cp";
import {
    BufferSettings,
    Codec,
    CompressionEncoding,
    DEFAULT_MAX_RECV_MESSAGE_SIZE,
    DEFAULT_MAX_SEND_MESSAGE_SIZE,
    DecodeBuf,
    Decoder,
    EncodeBuf,
    Encoder,
    GRPC_FRAME_HEADER_SIZE,
    SingleMessageCompressionOverride,
    compressMessage,
    decompressMessage,
} from "./codec_compression.cp";

const FEATURE_PROST: bool = true;
const FEATURE_GZIP: bool = true;
const FEATURE_DEFLATE: bool = true;
const FEATURE_ZSTD: bool = true;

/// Frame decode result: complete frame available.
pub const GRPC_FRAME_OK: i32 = 0;

/// Frame decode result: more bytes are required to complete the frame.
pub const GRPC_FRAME_INCOMPLETE: i32 = 1;

/// Frame decode result: illegal compression flag or malformed header.
pub const GRPC_FRAME_INVALID: i32 = -1;

/// Decoded 5-byte gRPC Length-Prefixed Message header.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GrpcFrameHeader {
    /// True if the payload is compressed (`flag == 1`).
    pub compressed: bool,
    /// Big-endian 32-bit payload byte length.
    pub payload_len: u32,
    /// Total frame length including the 5-byte header (`5 + payload_len`).
    pub total_len: usize,
}

/// Encodes a gRPC Length-Prefixed Message: 1-byte compressed flag + 4-byte BE length + payload.
/// Returns total bytes written (`5 + payload.len`), or `0` if `out` is too small.
pub fn encodeGrpcFrame(compressed: bool, payload: []const u8, out: []u8): usize {
    const total: usize = payload.len + GRPC_FRAME_HEADER_SIZE;
    if (total > out.len) {
        return 0;
    }
    out[0] = if (compressed) 1 else 0;
    const plen: u32 = payload.len as u32;
    out[1] = ((plen >> 24) & 255) as u8;
    out[2] = ((plen >> 16) & 255) as u8;
    out[3] = ((plen >> 8) & 255) as u8;
    out[4] = (plen & 255) as u8;
    let i: usize = 0;
    while (i < payload.len) {
        out[5 + i] = payload[i];
        i += 1;
    }
    return total;
}

/// Decodes a 5-byte gRPC Length-Prefixed Message header from `data` into `out`.
/// Returns `GRPC_FRAME_OK (0)`, `GRPC_FRAME_INCOMPLETE (1)`, or `GRPC_FRAME_INVALID (-1)`.
pub fn decodeGrpcFrameHeader(data: []const u8, out: *GrpcFrameHeader): i32 {
    if (data.len < GRPC_FRAME_HEADER_SIZE) {
        return GRPC_FRAME_INCOMPLETE;
    }
    const flag = data[0];
    if (flag != 0 && flag != 1) {
        return GRPC_FRAME_INVALID;
    }
    const len_be: u32 = ((data[1] as u32) << 24)
        | ((data[2] as u32) << 16)
        | ((data[3] as u32) << 8)
        | (data[4] as u32);
    const total: usize = (len_be as usize) + GRPC_FRAME_HEADER_SIZE;
    out.compressed = (flag == 1);
    out.payload_len = len_be;
    out.total_len = total;
    if (data.len < total) {
        return GRPC_FRAME_INCOMPLETE;
    }
    return GRPC_FRAME_OK;
}

/// Direction of a gRPC message stream (mirrors `tonic::codec::decode::Direction`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum Direction {
    /// Incoming request stream on the server.
    Request,
    /// Incoming response stream on the client (with HTTP status code).
    Response,
    /// Empty response stream carrying only status/trailers.
    EmptyResponse,
}

/// Internal state of a `Streaming` decoder (mirrors `tonic::codec::decode::State`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum DecodeState {
    /// Waiting for the 5-byte gRPC frame header.
    ReadHeader,
    /// Reading the length-prefixed payload body.
    ReadBody,
    /// Encountered a fatal gRPC error; further reads return `null`.
    Error,
}

/// Role of an `EncodeBody` (client request vs server response).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum EncodeRole {
    Client,
    Server,
}

/// Streaming gRPC message encoder body (mirrors `tonic::codec::EncodeBody`).
@[Clone, Debug]
pub struct EncodeBody {
    /// Whether this encoder is producing a client request or server response.
    pub role: EncodeRole,
    /// Optional compression encoding to apply to outgoing frames.
    pub compression_encoding: CompressionEncoding?,
    /// Per-message compression override (`Inherit` or `Disable`).
    pub compression_override: SingleMessageCompressionOverride,
    /// Maximum allowed encoded message size in bytes.
    pub max_message_size: usize,
    /// Buffer settings for framing.
    pub buffer_settings: BufferSettings,
    /// Accumulated framed wire bytes ready for transmission.
    pub wire_buf: [8192]u8,
    pub wire_len: usize,
    /// Optional terminal gRPC `Status` for server trailers.
    pub terminal_status: Status?,
    /// Whether end-of-stream has been reached.
    pub finished: bool,

    /// Creates a new client-side `EncodeBody`.
    pub static fn newClient(
        encoding: CompressionEncoding?,
        override_mode: SingleMessageCompressionOverride,
        max_size: usize?,
    ): EncodeBody {
        const buf: [8192]u8 = [0; 8192];
        return EncodeBody {
            role: EncodeRole.Client,
            compression_encoding: encoding,
            compression_override: override_mode,
            max_message_size: max_size ?? DEFAULT_MAX_SEND_MESSAGE_SIZE,
            buffer_settings: BufferSettings.default(),
            wire_buf: buf,
            wire_len: 0,
            terminal_status: null,
            finished: false,
        };
    }

    /// Creates a new server-side `EncodeBody`.
    pub static fn newServer(
        encoding: CompressionEncoding?,
        override_mode: SingleMessageCompressionOverride,
        max_size: usize?,
    ): EncodeBody {
        const buf: [8192]u8 = [0; 8192];
        return EncodeBody {
            role: EncodeRole.Server,
            compression_encoding: encoding,
            compression_override: override_mode,
            max_message_size: max_size ?? DEFAULT_MAX_SEND_MESSAGE_SIZE,
            buffer_settings: BufferSettings.default(),
            wire_buf: buf,
            wire_len: 0,
            terminal_status: null,
            finished: false,
        };
    }

    /// Encodes a single serialized message payload into the wire buffer, applying compression
    /// and enforcing `max_message_size`. Returns `null` on success or a gRPC `Status` error.
    pub fn pushMessage(*_, payload: []const u8): Status? {
        if (payload.len > _.max_message_size) {
            const st = Status.outOfRange("Error, message length too large for encoding limit");
            _.terminal_status = st;
            return st;
        }
        let use_comp = false;
        let active_enc = CompressionEncoding.Identity;
        if (_.compression_override == SingleMessageCompressionOverride.Inherit) {
            if (enc := _.compression_encoding) {
                if (enc != CompressionEncoding.Identity) {
                    use_comp = true;
                    active_enc = enc;
                }
            }
        }
        if (use_comp) {
            let comp_buf: [8192]u8 = [0; 8192];
            const comp_len = compressMessage(active_enc, payload, comp_buf[0..8192]);
            if (comp_len == 0) {
                const st = Status.internal("Error compressing gRPC message");
                _.terminal_status = st;
                return st;
            }
            const written = encodeGrpcFrame(true, comp_buf[0..comp_len], _.wire_buf[_.wire_len..8192]);
            if (written == 0) {
                const st = Status.resourceExhausted("EncodeBody wire buffer full");
                _.terminal_status = st;
                return st;
            }
            _.wire_len += written;
            return null;
        }
        const written = encodeGrpcFrame(false, payload, _.wire_buf[_.wire_len..8192]);
        if (written == 0) {
            const st = Status.resourceExhausted("EncodeBody wire buffer full");
            _.terminal_status = st;
            return st;
        }
        _.wire_len += written;
        return null;
    }

    /// Finalizes the stream with a server gRPC `Status` trailer map.
    pub fn finishWithStatus(*_, st: Status): MetadataMap {
        _.terminal_status = st;
        _.finished = true;
        return st.toHeaderMap();
    }

    /// Returns all encoded length-prefixed wire bytes currently buffered.
    pub fn encodedBytes(): []const u8 {
        return _.wire_buf[0.._.wire_len];
    }

    /// Converts the buffered wire bytes into a `Body`.
    pub fn intoBody(): Body {
        let body = Body.fromBytes(_.wire_buf[0.._.wire_len]);
        if (st := _.terminal_status) {
            body.setTrailers(st.toHeaderMap());
        }
        return body;
    }
}

/// Result of polling the next message from a `Streaming` decoder.
@[Clone, Debug]
pub struct StreamMessageResult {
    /// True if a complete message was decoded into `payload_buf[0..payload_len]`.
    pub has_message: bool,
    /// Decoded message bytes.
    pub payload_buf: [4096]u8,
    pub payload_len: usize,
    /// Optional gRPC `Status` error encountered during decoding or from trailers.
    pub err: Status?,

    /// Creates an empty EOF result (no message, no error).
    pub static fn eof(): StreamMessageResult {
        const buf: [4096]u8 = [0; 4096];
        return StreamMessageResult {
            has_message: false,
            payload_buf: buf,
            payload_len: 0,
            err: null,
        };
    }

    /// Creates an error result carrying a `Status`.
    pub static fn errorStatus(st: Status): StreamMessageResult {
        const buf: [4096]u8 = [0; 4096];
        return StreamMessageResult {
            has_message: false,
            payload_buf: buf,
            payload_len: 0,
            err: st,
        };
    }

    /// Returns the decoded message payload slice if present.
    pub fn payload(): ([]const u8)? {
        if (!_.has_message) {
            return null;
        }
        return _.payload_buf[0.._.payload_len];
    }
}

/// A stream of inbound gRPC messages (mirrors `tonic::Streaming<T>`).
///
/// Decodes length-prefixed gRPC frames, enforces `max_message_size`, decompresses
/// compressed frames when `encoding` is negotiated, and extracts HTTP/2 trailers.
@[Clone, Debug]
pub struct Streaming {
    /// Stream direction (`Request`, `Response`, or `EmptyResponse`).
    pub direction: Direction,
    /// HTTP status code associated with a `Response` stream (default `200`).
    pub http_status: u16,
    /// Current decoder state machine state.
    pub state: DecodeState,
    /// Incoming raw wire byte buffer.
    pub buf: [8192]u8,
    pub buf_len: usize,
    pub read_pos: usize,
    /// Negotiated decompression encoding (from `grpc-encoding` header).
    pub encoding: CompressionEncoding?,
    /// Maximum allowed decoded message size in bytes (default 4 MiB).
    pub max_message_size: usize,
    /// Captured HTTP/2 trailers received at end-of-stream.
    pub trail: MetadataMap?,
    /// Whether the underlying transport body has reached EOF.
    pub body_eof: bool,

    /// Creates a new `Streaming` decoder for an incoming server request.
    pub static fn newRequest(
        enc: CompressionEncoding?,
        max_size: usize?,
    ): Streaming {
        const empty: [8192]u8 = [0; 8192];
        return Streaming {
            direction: Direction.Request,
            http_status: 200,
            state: DecodeState.ReadHeader,
            buf: empty,
            buf_len: 0,
            read_pos: 0,
            encoding: enc,
            max_message_size: max_size ?? DEFAULT_MAX_RECV_MESSAGE_SIZE,
            trail: null,
            body_eof: false,
        };
    }

    /// Creates a new `Streaming` decoder for an incoming client response.
    pub static fn newResponse(
        status_code: u16,
        enc: CompressionEncoding?,
        max_size: usize?,
    ): Streaming {
        const empty: [8192]u8 = [0; 8192];
        return Streaming {
            direction: Direction.Response,
            http_status: status_code,
            state: DecodeState.ReadHeader,
            buf: empty,
            buf_len: 0,
            read_pos: 0,
            encoding: enc,
            max_message_size: max_size ?? DEFAULT_MAX_RECV_MESSAGE_SIZE,
            trail: null,
            body_eof: false,
        };
    }

    /// Creates an empty `Streaming` response decoder.
    pub static fn newEmpty(): Streaming {
        const empty: [8192]u8 = [0; 8192];
        return Streaming {
            direction: Direction.EmptyResponse,
            http_status: 200,
            state: DecodeState.ReadHeader,
            buf: empty,
            buf_len: 0,
            read_pos: 0,
            encoding: null,
            max_message_size: DEFAULT_MAX_RECV_MESSAGE_SIZE,
            trail: null,
            body_eof: true,
        };
    }

    /// Appends raw wire bytes received from HTTP/2 DATA frames into the decoder buffer.
    pub fn feedBytes(*_, chunk: []const u8): bool {
        if (_.buf_len + chunk.len > 8192) {
            return false;
        }
        let i: usize = 0;
        while (i < chunk.len) {
            _.buf[_.buf_len + i] = chunk[i];
            i += 1;
        }
        _.buf_len += chunk.len;
        return true;
    }

    /// Feeds HTTP/2 trailers and marks end-of-stream.
    pub fn feedTrailers(*_, md: MetadataMap) {
        _.trail = md;
        _.body_eof = true;
    }

    /// Marks end-of-stream without trailers.
    pub fn markEof(*_) {
        _.body_eof = true;
    }

    /// Fetches the next decoded gRPC message from the stream.
    /// Mirrors `Streaming::message(&mut self)`.
    pub fn message(*_): StreamMessageResult {
        if (_.state == DecodeState.Error) {
            return StreamMessageResult.eof();
        }
        const avail = _.buf_len - _.read_pos;
        if (avail == 0) {
            if (_.body_eof && _.direction == Direction.Response) {
                if (st := inferGrpcStatus(_.trail, _.http_status)) {
                    _.state = DecodeState.Error;
                    return StreamMessageResult.errorStatus(st);
                }
            }
            return StreamMessageResult.eof();
        }
        let hdr = GrpcFrameHeader { compressed: false, payload_len: 0, total_len: 0 };
        const rc = decodeGrpcFrameHeader(_.buf[_.read_pos.._.buf_len], &hdr);
        if (rc == GRPC_FRAME_INVALID) {
            _.state = DecodeState.Error;
            return StreamMessageResult.errorStatus(
                Status.internal("protocol error: received message with invalid compression flag"),
            );
        }
        if (rc == GRPC_FRAME_INCOMPLETE) {
            if (_.body_eof) {
                _.state = DecodeState.Error;
                return StreamMessageResult.errorStatus(
                    Status.internal("protocol error: incomplete gRPC frame at EOF"),
                );
            }
            return StreamMessageResult.eof();
        }
        if ((hdr.payload_len as usize) > _.max_message_size) {
            _.state = DecodeState.Error;
            return StreamMessageResult.errorStatus(
                Status.outOfRange("Error, decoded message length too large"),
            );
        }
        const payload_start = _.read_pos + GRPC_FRAME_HEADER_SIZE;
        const payload_end = _.read_pos + hdr.total_len;
        _.read_pos = payload_end;

        let res = StreamMessageResult.eof();
        if (hdr.compressed) {
            if (enc := _.encoding) {
                const dlen = decompressMessage(enc, _.buf[payload_start..payload_end], res.payload_buf[0..4096]);
                if (dlen < 0) {
                    _.state = DecodeState.Error;
                    return StreamMessageResult.errorStatus(
                        Status.internal("Error decompressing gRPC message"),
                    );
                }
                res.payload_len = dlen as usize;
                res.has_message = true;
                return res;
            } else {
                _.state = DecodeState.Error;
                return StreamMessageResult.errorStatus(
                    Status.internal("protocol error: received compressed message without grpc-encoding header"),
                );
            }
        }
        const raw_len = payload_end - payload_start;
        if (raw_len > 4096) {
            _.state = DecodeState.Error;
            return StreamMessageResult.errorStatus(
                Status.outOfRange("Message exceeds inline frame buffer"),
            );
        }
        let i: usize = 0;
        while (i < raw_len) {
            res.payload_buf[i] = _.buf[payload_start + i];
            i += 1;
        }
        res.payload_len = raw_len;
        res.has_message = true;
        return res;
    }

    /// Returns the HTTP/2 trailers received on this stream, if any.
    pub fn trailers(): MetadataMap? {
        return _.trail;
    }

    /// Returns the number of unread wire bytes remaining in the buffer.
    pub fn remainingBytes(): usize {
        return _.buf_len - _.read_pos;
    }
}

/// Protobuf wire types (Protocol Buffers Encoding Guide).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum WireType {
    Varint = 0,
    SixtyFourBit = 1,
    LengthDelimited = 2,
    StartGroup = 3,
    EndGroup = 4,
    ThirtyTwoBit = 5,
}

/// Encodes an unsigned 64-bit integer as a Protobuf LEB128 varint into `out`.
/// Returns bytes written, or `0` if `out` is too small.
@cfg(FEATURE_PROST)
pub fn encodeVarint(val: u64, out: []u8): usize {
    let v = val;
    let i: usize = 0;
    while (true) {
        if (i >= out.len) {
            return 0;
        }
        let byte: u8 = (v & 127) as u8;
        v = v >> 7;
        if (v == 0) {
            out[i] = byte;
            return i + 1;
        }
        out[i] = byte | 128;
        i += 1;
    }
    return i;
}

/// Result of decoding a Protobuf LEB128 varint.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct VarintDecodeResult {
    pub value: u64,
    pub bytes_read: usize,
}

/// Decodes a Protobuf LEB128 varint from `src`. Returns `null` if truncated or overflowing (>10 bytes).
@cfg(FEATURE_PROST)
pub fn decodeVarint(src: []const u8): VarintDecodeResult? {
    let acc: u64 = 0;
    let shift: u6 = 0;
    let i: usize = 0;
    while (i < src.len && i < 10) {
        const b = src[i];
        acc = acc | (((b & 127) as u64) << shift);
        i += 1;
        if ((b & 128) == 0) {
            return VarintDecodeResult { value: acc, bytes_read: i };
        }
        if (shift >= 63) {
            return null;
        }
        shift = shift + 7;
    }
    return null;
}

/// ZigZag-encodes a signed 32-bit integer into `u32`.
@cfg(FEATURE_PROST)
pub fn zigzagEncode32(v: i32): u32 {
    return ((v << 1) ^ (v >> 31)) as u32;
}

/// ZigZag-decodes a `u32` back into a signed 32-bit integer.
@cfg(FEATURE_PROST)
pub fn zigzagDecode32(v: u32): i32 {
    return ((v >> 1) as i32) ^ (0 - ((v & 1) as i32));
}

/// ZigZag-encodes a signed 64-bit integer into `u64`.
@cfg(FEATURE_PROST)
pub fn zigzagEncode64(v: i64): u64 {
    return ((v << 1) ^ (v >> 63)) as u64;
}

/// ZigZag-decodes a `u64` back into a signed 64-bit integer.
@cfg(FEATURE_PROST)
pub fn zigzagDecode64(v: u64): i64 {
    return ((v >> 1) as i64) ^ (0 - ((v & 1) as i64));
}

/// Encodes a Protobuf field tag `(field_number << 3) | wire_type` into `out`.
@cfg(FEATURE_PROST)
pub fn encodeProtoTag(field_number: u32, wire_type: WireType, out: []u8): usize {
    const tag: u64 = ((field_number as u64) << 3) | ((wire_type as u8) as u64);
    return encodeVarint(tag, out);
}

/// A `Encoder` that knows how to encode Protobuf messages (`tonic::codec::ProstEncoder`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ProstEncoder {
    pub settings: BufferSettings,

    /// Creates a new `ProstEncoder` with the given `BufferSettings`.
    pub static fn new(buf_settings: BufferSettings): ProstEncoder {
        return ProstEncoder { settings: buf_settings };
    }
}

impl Encoder for ProstEncoder {
    fn encodeInto(payload: []const u8, dst: *EncodeBuf): i64 {
        if (!dst.putSlice(payload)) {
            return -1;
        }
        return payload.len as i64;
    }

    fn encoderBufferSettings(): BufferSettings {
        return _.settings;
    }
}

/// A `Decoder` that knows how to decode Protobuf messages (`tonic::codec::ProstDecoder`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ProstDecoder {
    pub settings: BufferSettings,

    /// Creates a new `ProstDecoder` with the given `BufferSettings`.
    pub static fn new(buf_settings: BufferSettings): ProstDecoder {
        return ProstDecoder { settings: buf_settings };
    }
}

impl Decoder for ProstDecoder {
    fn decodeFrom(src: *DecodeBuf, out: []u8): i64 {
        const rem = src.remaining();
        if (rem > out.len) {
            return -1;
        }
        const n = src.copyToSlice(out[0..rem]);
        return n as i64;
    }

    fn decoderBufferSettings(): BufferSettings {
        return _.settings;
    }
}

/// A `Codec` that implements `application/grpc+proto` encoding/decoding.
/// Mirrors `tonic::codec::ProstCodec<T, U>`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ProstCodec {
    pub settings: BufferSettings,

    /// Creates a new `ProstCodec` with default `BufferSettings`.
    pub static fn new(): ProstCodec {
        return ProstCodec { settings: BufferSettings.default() };
    }

    /// Creates a new `ProstCodec` with custom `BufferSettings`.
    pub static fn withBufferSettings(buf_settings: BufferSettings): ProstCodec {
        return ProstCodec { settings: buf_settings };
    }

    /// Creates a `ProstEncoder` with the given `BufferSettings`.
    pub static fn rawEncoder(buf_settings: BufferSettings): ProstEncoder {
        return ProstEncoder.new(buf_settings);
    }

    /// Creates a `ProstDecoder` with the given `BufferSettings`.
    pub static fn rawDecoder(buf_settings: BufferSettings): ProstDecoder {
        return ProstDecoder.new(buf_settings);
    }

    /// Returns a `ProstEncoder` using this codec's settings.
    pub fn encoder(): ProstEncoder {
        return ProstEncoder.new(_.settings);
    }

    /// Returns a `ProstDecoder` using this codec's settings.
    pub fn decoder(): ProstDecoder {
        return ProstDecoder.new(_.settings);
    }
}

impl Codec for ProstCodec {
    fn formatName(): string {
        return "proto";
    }

    fn bufferSettings(): BufferSettings {
        return _.settings;
    }
}

/// Decoded Protobuf field tag `(field_number, wire_type)`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ProtoTag {
    pub field_number: u32,
    pub wire_type: WireType,
    pub bytes_read: usize,
}

/// Decodes a Protobuf field tag from `src`. Returns `null` on invalid varint or wire type.
@cfg(FEATURE_PROST)
pub fn decodeProtoTag(src: []const u8): ProtoTag? {
    const v = decodeVarint(src) ?? return null;
    const wt_raw: u8 = (v.value & 7) as u8;
    const fnum: u32 = (v.value >> 3) as u32;
    if (fnum == 0) {
        return null;
    }
    let wt = WireType.Varint;
    if (wt_raw == 0) { wt = WireType.Varint; }
    else if (wt_raw == 1) { wt = WireType.SixtyFourBit; }
    else if (wt_raw == 2) { wt = WireType.LengthDelimited; }
    else if (wt_raw == 3) { wt = WireType.StartGroup; }
    else if (wt_raw == 4) { wt = WireType.EndGroup; }
    else if (wt_raw == 5) { wt = WireType.ThirtyTwoBit; }
    else { return null; }
    return ProtoTag { field_number: fnum, wire_type: wt, bytes_read: v.bytes_read };
}

/// Streaming Protobuf wire-format writer backed by an inline 4 KiB buffer.
@cfg(FEATURE_PROST)
@[Clone, Debug]
pub struct ProtoWriter {
    pub buf: [4096]u8,
    pub len: usize,

    /// Creates an empty `ProtoWriter`.
    pub static fn new(): ProtoWriter {
        const empty: [4096]u8 = [0; 4096];
        return ProtoWriter { buf: empty, len: 0 };
    }

    /// Writes a varint field (`int32`/`int64`/`uint32`/`uint64`/`bool`/`enum`).
    pub fn writeVarintField(*_, field_num: u32, val: u64): bool {
        const t = encodeProtoTag(field_num, WireType.Varint, _.buf[_.len..4096]);
        if (t == 0) { return false; }
        _.len += t;
        const w = encodeVarint(val, _.buf[_.len..4096]);
        if (w == 0) { return false; }
        _.len += w;
        return true;
    }

    /// Writes a ZigZag-encoded `sint32` field.
    pub fn writeSint32Field(*_, field_num: u32, val: i32): bool {
        return _.writeVarintField(field_num, zigzagEncode32(val) as u64);
    }

    /// Writes a ZigZag-encoded `sint64` field.
    pub fn writeSint64Field(*_, field_num: u32, val: i64): bool {
        return _.writeVarintField(field_num, zigzagEncode64(val));
    }

    /// Writes a `bool` field.
    pub fn writeBoolField(*_, field_num: u32, val: bool): bool {
        return _.writeVarintField(field_num, if (val) 1 else 0);
    }

    /// Writes a little-endian 32-bit fixed field (`fixed32`/`sfixed32`/`float`).
    pub fn writeFixed32Field(*_, field_num: u32, val: u32): bool {
        const t = encodeProtoTag(field_num, WireType.ThirtyTwoBit, _.buf[_.len..4096]);
        if (t == 0 || _.len + t + 4 > 4096) { return false; }
        _.len += t;
        _.buf[_.len] = (val & 255) as u8;
        _.buf[_.len + 1] = ((val >> 8) & 255) as u8;
        _.buf[_.len + 2] = ((val >> 16) & 255) as u8;
        _.buf[_.len + 3] = ((val >> 24) & 255) as u8;
        _.len += 4;
        return true;
    }

    /// Writes a little-endian 64-bit fixed field (`fixed64`/`sfixed64`/`double`).
    pub fn writeFixed64Field(*_, field_num: u32, val: u64): bool {
        const t = encodeProtoTag(field_num, WireType.SixtyFourBit, _.buf[_.len..4096]);
        if (t == 0 || _.len + t + 8 > 4096) { return false; }
        _.len += t;
        let i: usize = 0;
        while (i < 8) {
            _.buf[_.len + i] = ((val >> ((i * 8) as u6)) & 255) as u8;
            i += 1;
        }
        _.len += 8;
        return true;
    }

    /// Writes a length-delimited field (`bytes`, `string`, or embedded message).
    pub fn writeBytesField(*_, field_num: u32, payload: []const u8): bool {
        const t = encodeProtoTag(field_num, WireType.LengthDelimited, _.buf[_.len..4096]);
        if (t == 0) { return false; }
        _.len += t;
        const l = encodeVarint(payload.len as u64, _.buf[_.len..4096]);
        if (l == 0 || _.len + l + payload.len > 4096) { return false; }
        _.len += l;
        let i: usize = 0;
        while (i < payload.len) {
            _.buf[_.len + i] = payload[i];
            i += 1;
        }
        _.len += payload.len;
        return true;
    }

    /// Writes a UTF-8 `string` field.
    pub fn writeStringField(*_, field_num: u32, s: string): bool {
        return _.writeBytesField(field_num, s);
    }

    /// Returns the encoded Protobuf bytes.
    pub fn asBytes(): []const u8 {
        return _.buf[0.._.len];
    }

    /// Clears the writer buffer.
    pub fn clear(*_) {
        _.len = 0;
    }
}

/// Streaming Protobuf wire-format reader over a byte buffer.
@cfg(FEATURE_PROST)
@[Clone, Debug]
pub struct ProtoReader {
    pub data: [4096]u8,
    pub total_len: usize,
    pub pos: usize,

    /// Creates a `ProtoReader` initialized with `src` bytes.
    pub static fn fromBytes(src: []const u8): ProtoReader {
        let buf: [4096]u8 = [0; 4096];
        let lim = src.len;
        if (lim > 4096) { lim = 4096; }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = src[i];
            i += 1;
        }
        return ProtoReader { data: buf, total_len: lim, pos: 0 };
    }

    /// Returns true if unread bytes remain.
    pub fn hasRemaining(): bool {
        return _.pos < _.total_len;
    }

    /// Reads the next Protobuf field tag and advances the cursor.
    pub fn readTag(*_): ProtoTag? {
        if (_.pos >= _.total_len) { return null; }
        const tag = decodeProtoTag(_.data[_.pos.._.total_len]) ?? return null;
        _.pos += tag.bytes_read;
        return tag;
    }

    /// Reads a varint value and advances the cursor.
    pub fn readVarint(*_): u64? {
        if (_.pos >= _.total_len) { return null; }
        const v = decodeVarint(_.data[_.pos.._.total_len]) ?? return null;
        _.pos += v.bytes_read;
        return v.value;
    }

    /// Reads a little-endian 32-bit fixed value.
    pub fn readFixed32(*_): u32? {
        if (_.pos + 4 > _.total_len) { return null; }
        const val: u32 = (_.data[_.pos] as u32)
            | ((_.data[_.pos + 1] as u32) << 8)
            | ((_.data[_.pos + 2] as u32) << 16)
            | ((_.data[_.pos + 3] as u32) << 24);
        _.pos += 4;
        return val;
    }

    /// Reads a little-endian 64-bit fixed value.
    pub fn readFixed64(*_): u64? {
        if (_.pos + 8 > _.total_len) { return null; }
        let val: u64 = 0;
        let i: usize = 0;
        while (i < 8) {
            val = val | ((_.data[_.pos + i] as u64) << ((i * 8) as u6));
            i += 1;
        }
        _.pos += 8;
        return val;
    }

    /// Reads a length-delimited byte slice and advances the cursor.
    pub fn readBytes(*_): ([]const u8)? {
        const len_u64 = _.readVarint() ?? return null;
        const slen = len_u64 as usize;
        if (_.pos + slen > _.total_len) { return null; }
        const start = _.pos;
        _.pos += slen;
        return _.data[start.._.pos];
    }

    /// Skips an unknown field according to its `WireType`.
    pub fn skipField(*_, wt: WireType): bool {
        if (wt == WireType.Varint) {
            return _.readVarint() != null;
        }
        if (wt == WireType.SixtyFourBit) {
            return _.readFixed64() != null;
        }
        if (wt == WireType.ThirtyTwoBit) {
            return _.readFixed32() != null;
        }
        if (wt == WireType.LengthDelimited) {
            return _.readBytes() != null;
        }
        return false;
    }
}

/// Encodes a `google.rpc.Status` protobuf wire payload (used in `grpc-status-details-bin`):
/// field 1 = `int32 code`, field 2 = `string message`, field 3 = `bytes detail_any`.
@cfg(FEATURE_PROST)
pub fn encodeGoogleRpcStatus(code: Code, msg: string, detail_any: []const u8, out: []u8): usize {
    let w = ProtoWriter.new();
    * = w.writeVarintField(1, code.asI32() as u64);
    if (msg.len > 0) {
        * = w.writeStringField(2, msg);
    }
    if (detail_any.len > 0) {
        * = w.writeBytesField(3, detail_any);
    }
    const encoded = w.asBytes();
    if (encoded.len > out.len) {
        return 0;
    }
    let i: usize = 0;
    while (i < encoded.len) {
        out[i] = encoded[i];
        i += 1;
    }
    return encoded.len;
}

/// Zero-copy raw passthrough codec for gRPC proxies (`RawCodec`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RawCodec {
    pub settings: BufferSettings,

    pub static fn new(): RawCodec {
        return RawCodec { settings: BufferSettings.default() };
    }
}

impl Codec for RawCodec {
    fn formatName(): string {
        return "raw";
    }

    fn bufferSettings(): BufferSettings {
        return _.settings;
    }
}
