// Yamux wire frame header, frame payload, and streaming codec (`frame/header.rs` + `frame/io.rs`).

const std = @import("std");
import { readU16BE, readU32BE, writeU16BE, writeU32BE } from "cap:bin";
import { HeaderDecodeError, FrameDecodeError, GoAwayCode } from "./error.cp";

let EMPTY_FRAME_BUF: [0]u8 = [];

pub fn emptyFrameBody(): []u8 {
    return &EMPTY_FRAME_BUF;
}

/// Serialized Yamux frame header size in bytes (version + type + flags + stream_id + length).
pub const HEADER_SIZE: usize = 12;

/// Protocol version defined by the Yamux specification.
pub const PROTOCOL_VERSION: u8 = 0;

/// Yamux frame type tags.
pub enum Tag {
    Data,
    WindowUpdate,
    Ping,
    GoAway,

    pub fn toU8(): u8 {
        return switch (_) {
            Tag.Data => 0,
            Tag.WindowUpdate => 1,
            Tag.Ping => 2,
            Tag.GoAway => 3,
        };
    }

    pub static fn fromU8(b: u8): Tag? {
        return switch (b) {
            0 => Tag.Data,
            1 => Tag.WindowUpdate,
            2 => Tag.Ping,
            3 => Tag.GoAway,
            else => null,
        };
    }
}

/// Session-wide stream identifier (0).
pub const CONNECTION_ID = StreamId { raw: 0 };

/// Identifier of a multiplexed stream (odd = client-initiated, even = server-initiated, 0 = session).
pub struct StreamId {
    pub raw: u32,

    pub static fn init(v: u32): StreamId {
        return StreamId { raw: v };
    }

    pub fn val(): u32 {
        return _.raw;
    }

    pub fn isServer(): bool {
        return (_.raw % 2) == 0;
    }

    pub fn isClient(): bool {
        return !_.isServer();
    }

    pub fn isSession(): bool {
        return _.raw == 0;
    }

    pub fn eql(other: StreamId): bool {
        return _.raw == other.raw;
    }
}

/// Bitflags carried in a Yamux frame header.
pub struct Flags {
    pub raw: u16,

    pub static fn none(): Flags {
        return Flags { raw: 0 };
    }

    pub static fn fromU16(v: u16): Flags {
        return Flags { raw: v };
    }

    pub fn val(): u16 {
        return _.raw;
    }

    pub fn contains(other: Flags): bool {
        return (_.raw & other.raw) == other.raw;
    }

    pub fn with(other: Flags): Flags {
        return Flags { raw: _.raw | other.raw };
    }

    pub fn isSyn(): bool {
        return _.contains(SYN);
    }

    pub fn isAck(): bool {
        return _.contains(ACK);
    }

    pub fn isFin(): bool {
        return _.contains(FIN);
    }

    pub fn isRst(): bool {
        return _.contains(RST);
    }

    pub fn eql(other: Flags): bool {
        return _.raw == other.raw;
    }
}

/// Signals the start of a new stream.
pub const SYN = Flags { raw: 1 };
/// Acknowledges the start of a new stream or responds to a ping.
pub const ACK = Flags { raw: 2 };
/// Performs a half-close of a stream.
pub const FIN = Flags { raw: 4 };
/// Immediately resets a stream.
pub const RST = Flags { raw: 8 };

/// Decoded 12-byte Yamux message header.
pub struct Header {
    pub version: u8,
    pub tag: Tag,
    pub flags: Flags,
    pub stream_id: StreamId,
    pub length: u32,

    pub static fn data(id: StreamId, length: u32): Header {
        return Header {
            version: PROTOCOL_VERSION,
            tag: Tag.Data,
            flags: Flags.none(),
            stream_id: id,
            length: length,
        };
    }

    pub static fn windowUpdate(id: StreamId, win_credit: u32): Header {
        return Header {
            version: PROTOCOL_VERSION,
            tag: Tag.WindowUpdate,
            flags: Flags.none(),
            stream_id: id,
            length: win_credit,
        };
    }

    pub static fn ping(ping_id: u32): Header {
        return Header {
            version: PROTOCOL_VERSION,
            tag: Tag.Ping,
            flags: Flags.none(),
            stream_id: CONNECTION_ID,
            length: ping_id,
        };
    }

    pub static fn goAway(code: GoAwayCode): Header {
        return Header {
            version: PROTOCOL_VERSION,
            tag: Tag.GoAway,
            flags: Flags.none(),
            stream_id: CONNECTION_ID,
            length: code.toU32(),
        };
    }

    pub static fn term(): Header {
        return Header.goAway(GoAwayCode.Normal);
    }

    pub static fn protocolError(): Header {
        return Header.goAway(GoAwayCode.ProtocolError);
    }

    pub static fn internalError(): Header {
        return Header.goAway(GoAwayCode.InternalError);
    }

    pub fn setSyn(*_) {
        _.flags = _.flags.with(SYN);
    }

    pub fn setAck(*_) {
        _.flags = _.flags.with(ACK);
    }

    pub fn setFin(*_) {
        _.flags = _.flags.with(FIN);
    }

    pub fn setRst(*_) {
        _.flags = _.flags.with(RST);
    }

    pub fn credit(): u32 {
        return _.length;
    }

    pub fn pingId(): u32 {
        return _.length;
    }

    pub fn goAwayCode(): GoAwayCode {
        return GoAwayCode.fromU32(_.length);
    }

    pub fn eql(other: Header): bool {
        return _.version == other.version &&
            _.tag == other.tag &&
            _.flags.eql(other.flags) &&
            _.stream_id.eql(other.stream_id) &&
            _.length == other.length;
    }

    /// Encodes this header into a 12-byte big-endian wire array.
    pub fn encode(): [HEADER_SIZE]u8 {
        let buf: [HEADER_SIZE]u8 = undefined;
        buf[0] = _.version;
        buf[1] = _.tag.toU8();
        * = writeU16BE(&buf, 2, _.flags.raw);
        * = writeU32BE(&buf, 4, _.stream_id.raw);
        * = writeU32BE(&buf, 8, _.length);
        return buf;
    }

    /// Decodes a 12-byte big-endian wire buffer into a `Header`.
    pub static fn decode(buf: *const [HEADER_SIZE]u8): HeaderDecodeResult {
        if (buf.*[0] != PROTOCOL_VERSION) {
            return HeaderDecodeResult {
                err: HeaderDecodeError { version: buf.*[0] },
            };
        }
        const tag = Tag.fromU8(buf.*[1]) orelse {
            return HeaderDecodeResult {
                err: HeaderDecodeError { frame_type: buf.*[1] },
            };
        };
        const flags = Flags.fromU16(readU16BE(buf, 2).?);
        const sid = StreamId.init(readU32BE(buf, 4).?);
        const len = readU32BE(buf, 8).?;
        return HeaderDecodeResult {
            ok: Header {
                version: buf.*[0],
                tag: tag,
                flags: flags,
                stream_id: sid,
                length: len,
            },
        };
    }
}

pub enum HeaderDecodeResult {
    ok: Header,
    err: HeaderDecodeError,
}

/// Complete Yamux frame combining a 12-byte `Header` and an optional owned body (for `Tag.Data`).
pub struct Frame {
    pub header: Header,
    pub body: []u8,

    pub static fn init(header: Header, body: []u8): Frame {
        return Frame {
            header: header,
            body: body,
        };
    }

    pub static fn dataOwned(id: StreamId, body: []u8): Frame {
        return Frame {
            header: Header.data(id, @as(u32, @intCast(body.len))),
            body: body,
        };
    }

    pub static fn dataCopy(alloc: std.mem.Allocator, id: StreamId, payload: []const u8): !Frame {
        const dup = try unsafe { alloc.dupe(u8, payload) };
        return Frame.dataOwned(id, dup);
    }

    pub static fn windowUpdate(id: StreamId, credit: u32): Frame {
        return Frame {
            header: Header.windowUpdate(id, credit),
            body: emptyFrameBody(),
        };
    }

    pub static fn ping(ping_id: u32): Frame {
        let hdr = Header.ping(ping_id);
        hdr.setSyn();
        return Frame {
            header: hdr,
            body: emptyFrameBody(),
        };
    }

    pub static fn pong(ping_id: u32): Frame {
        let hdr = Header.ping(ping_id);
        hdr.setAck();
        return Frame {
            header: hdr,
            body: emptyFrameBody(),
        };
    }

    pub static fn goAway(code: GoAwayCode): Frame {
        return Frame {
            header: Header.goAway(code),
            body: emptyFrameBody(),
        };
    }

    pub static fn term(): Frame {
        return Frame.goAway(GoAwayCode.Normal);
    }

    pub static fn protocolError(): Frame {
        return Frame.goAway(GoAwayCode.ProtocolError);
    }

    pub static fn internalError(): Frame {
        return Frame.goAway(GoAwayCode.InternalError);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.body.len > 0) {
            unsafe { alloc.free(_.body); }
        }
        _.body = emptyFrameBody();
    }

    /// Appends the wire encoding of this frame (header + body) into `out`.
    pub fn encodeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        const hdr_bytes = _.header.encode();
        try out.appendSlice(alloc, &hdr_bytes);
        if (_.header.tag == Tag.Data && _.body.len > 0) {
            try out.appendSlice(alloc, _.body);
        }
    }
}

/// Outcome of attempting to decode one frame from `FrameCodec`.
pub enum DecodeFrameResult {
    /// A complete frame was decoded.
    frame: Frame,
    /// More input bytes are required before a complete frame is available.
    need_more: void,
    /// A wire-level decode error occurred.
    err: FrameDecodeError,
}

/// Default maximum data frame payload size accepted by `FrameCodec` (16 MiB).
pub const DEFAULT_MAX_FRAME_SIZE: usize = 16 * 1024 * 1024;

/// Incremental streaming wire decoder/encoder for Yamux frames.
pub struct FrameCodec {
    pub rx_buf: std.ArrayList(u8),
    pub rx_pos: usize,
    pub max_frame_size: usize,

    pub static fn init(max_frame_size: usize): FrameCodec {
        return FrameCodec {
            rx_buf: std.ArrayList(u8).empty,
            rx_pos: 0,
            max_frame_size: max_frame_size,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.rx_buf.deinit(alloc);
        _.rx_pos = 0;
    }

    pub fn bufferedLen(): usize {
        return _.rx_buf.items.len - _.rx_pos;
    }

    /// Appends raw wire bytes into the decoder buffer.
    pub fn feed(*_, alloc: std.mem.Allocator, bytes: []const u8): !void {
        if (bytes.len == 0) return;
        try _.rx_buf.appendSlice(alloc, bytes);
    }

    fn compact(*_) {
        if (_.rx_pos == 0) return;
        if (_.rx_pos >= _.rx_buf.items.len) {
            _.rx_buf.clearRetainingCapacity();
            _.rx_pos = 0;
            return;
        }
        if (_.rx_pos >= 4096 && _.rx_pos * 2 >= _.rx_buf.items.len) {
            const rem = _.rx_buf.items.len - _.rx_pos;
            std.mem.copyForwards(u8, _.rx_buf.items[0..rem], _.rx_buf.items[_.rx_pos..]);
            _.rx_buf.shrinkRetainingCapacity(rem);
            _.rx_pos = 0;
        }
    }

    /// Attempts to decode the next complete `Frame` from buffered bytes.
    pub fn decodeNext(*_, alloc: std.mem.Allocator): DecodeFrameResult {
        const avail = _.bufferedLen();
        if (avail < HEADER_SIZE) {
            return DecodeFrameResult.need_more;
        }

        let hdr_arr: [HEADER_SIZE]u8 = undefined;
        @memcpy(&hdr_arr, _.rx_buf.items[_.rx_pos .. _.rx_pos + HEADER_SIZE]);

        const hdr = switch (Header.decode(&hdr_arr)) {
            .ok => |h| h,
            .err => |e| return DecodeFrameResult {
                err: FrameDecodeError { header: e },
            },
        };

        if (hdr.tag == Tag.Data) {
            const body_len = @as(usize, @intCast(hdr.length));
            if (body_len > _.max_frame_size) {
                return DecodeFrameResult {
                    err: FrameDecodeError { frame_too_large: body_len },
                };
            }
            if (avail < HEADER_SIZE + body_len) {
                return DecodeFrameResult.need_more;
            }
            let body: []u8 = emptyFrameBody();
            if (body_len > 0) {
                body = alloc.dupe(
                    u8,
                    _.rx_buf.items[_.rx_pos + HEADER_SIZE .. _.rx_pos + HEADER_SIZE + body_len],
                ) catch {
                    return DecodeFrameResult { err: FrameDecodeError.out_of_memory };
                };
            }
            _.rx_pos += HEADER_SIZE + body_len;
            _.compact();
            return DecodeFrameResult { frame: Frame.init(hdr, body) };
        }

        _.rx_pos += HEADER_SIZE;
        _.compact();
        return DecodeFrameResult { frame: Frame.init(hdr, emptyFrameBody()) };
    }
}
