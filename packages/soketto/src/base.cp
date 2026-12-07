// RFC 6455 WebSocket base framing codec: OpCode, Header, Masking, and BaseCodec.
// Mirrors soketto/src/base.rs.
const std = @import("std");

pub const TWO_EXT: u8 = 126;
pub const EIGHT_EXT: u8 = 127;
pub const MAX_CONTROL_PAYLOAD: usize = 125;
pub const DEFAULT_MAX_DATA_SIZE: usize = 256 * 1024 * 1024;

pub error BaseError {
    InvalidOpCode,
    UnexpectedEof,
    InvalidLength,
    ReservedBitsSet,
    ControlFrameTooLarge,
    FragmentedControlFrame,
    PayloadTooLarge,
    MissingMask,
    UnexpectedMask,
    BufferTooSmall,
    InvalidUtf8,
}

/// WebSocket frame opcode (4 bits, RFC 6455 Section 5.2).
pub enum OpCode {
    Continue,
    Text,
    Binary,
    Reserved3,
    Reserved4,
    Reserved5,
    Reserved6,
    Reserved7,
    Close,
    Ping,
    Pong,
    Reserved11,
    Reserved12,
    Reserved13,
    Reserved14,
    Reserved15,

    pub static fn fromU8(val: u8): BaseError!OpCode {
        if (val == 0) return .Continue;
        if (val == 1) return .Text;
        if (val == 2) return .Binary;
        if (val == 3) return .Reserved3;
        if (val == 4) return .Reserved4;
        if (val == 5) return .Reserved5;
        if (val == 6) return .Reserved6;
        if (val == 7) return .Reserved7;
        if (val == 8) return .Close;
        if (val == 9) return .Ping;
        if (val == 10) return .Pong;
        if (val == 11) return .Reserved11;
        if (val == 12) return .Reserved12;
        if (val == 13) return .Reserved13;
        if (val == 14) return .Reserved14;
        if (val == 15) return .Reserved15;
        return BaseError.InvalidOpCode;
    }

    pub fn toU8(): u8 {
        return switch (_) {
            .Continue => 0,
            .Text => 1,
            .Binary => 2,
            .Reserved3 => 3,
            .Reserved4 => 4,
            .Reserved5 => 5,
            .Reserved6 => 6,
            .Reserved7 => 7,
            .Close => 8,
            .Ping => 9,
            .Pong => 10,
            .Reserved11 => 11,
            .Reserved12 => 12,
            .Reserved13 => 13,
            .Reserved14 => 14,
            .Reserved15 => 15,
        };
    }

    /// True for Close (8), Ping (9), Pong (10), and reserved control opcodes (11..15).
    pub fn isControl(): bool {
        return _.toU8() >= 8;
    }

    /// True for non-standard reserved opcodes (3..7, 11..15).
    pub fn isReserved(): bool {
        const v = _.toU8();
        return (v >= 3 && v <= 7) || (v >= 11 && v <= 15);
    }

    /// True for Text (1) or Binary (2).
    pub fn isData(): bool {
        return _ == .Text || _ == .Binary;
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .Continue => "Continue",
            .Text => "Text",
            .Binary => "Binary",
            .Close => "Close",
            .Ping => "Ping",
            .Pong => "Pong",
            else => "Reserved",
        };
    }
}

/// RFC 6455 WebSocket frame header.
pub struct Header {
    pub fin: bool,
    pub rsv1: bool,
    pub rsv2: bool,
    pub rsv3: bool,
    pub masked: bool,
    pub opcode: OpCode,
    pub mask: u32,
    pub payload_len: usize,

    pub static fn new(opcode: OpCode): Header {
        return Header {
            fin: true,
            rsv1: false,
            rsv2: false,
            rsv3: false,
            masked: false,
            opcode: opcode,
            mask: 0,
            payload_len: 0,
        };
    }

    pub fn isFin(): bool { return _.fin; }
    pub fn setFin(*_, v: bool) { _.fin = v; }

    pub fn isRsv1(): bool { return _.rsv1; }
    pub fn setRsv1(*_, v: bool) { _.rsv1 = v; }

    pub fn isRsv2(): bool { return _.rsv2; }
    pub fn setRsv2(*_, v: bool) { _.rsv2 = v; }

    pub fn isRsv3(): bool { return _.rsv3; }
    pub fn setRsv3(*_, v: bool) { _.rsv3 = v; }

    pub fn isMasked(): bool { return _.masked; }
    pub fn setMasked(*_, v: bool) { _.masked = v; }

    pub fn getMask(): u32 { return _.mask; }
    pub fn setMask(*_, m: u32) {
        _.mask = m;
        _.masked = true;
    }

    pub fn maskBytes(): [4]u8 {
        let out: [4]u8 = undefined;
        std.mem.writeInt(u32, &out, _.mask, .big);
        return out;
    }

    pub fn setMaskBytes(*_, bytes: [4]u8) {
        _.mask = std.mem.readInt(u32, &bytes, .big);
        _.masked = true;
    }

    pub fn getOpcode(): OpCode { return _.opcode; }
    pub fn setOpcode(*_, op: OpCode) { _.opcode = op; }

    pub fn getLen(): usize { return _.payload_len; }
    pub fn setLen(*_, n: usize) { _.payload_len = n; }

    pub fn isContinuation(): bool { return _.opcode == .Continue; }
    pub fn isText(): bool { return _.opcode == .Text; }
    pub fn isBinary(): bool { return _.opcode == .Binary; }
    pub fn isClose(): bool { return _.opcode == .Close; }
    pub fn isPing(): bool { return _.opcode == .Ping; }
    pub fn isPong(): bool { return _.opcode == .Pong; }
    pub fn isControl(): bool { return _.opcode.isControl(); }

    /// Returns total wire size (header + payload).
    pub fn totalFrameLen(): usize {
        return _.encodedLen() + _.payload_len;
    }

    /// Returns a copy of this header with `payload_len` set to `new_len`.
    pub fn withLen(new_len: usize): Header {
        return Header {
            fin: _.fin,
            rsv1: _.rsv1,
            rsv2: _.rsv2,
            rsv3: _.rsv3,
            masked: _.masked,
            opcode: _.opcode,
            mask: _.mask,
            payload_len: new_len,
        };
    }

    /// Returns a copy of this header with `fin` updated.
    pub fn withFin(v: bool): Header {
        return Header {
            fin: v,
            rsv1: _.rsv1,
            rsv2: _.rsv2,
            rsv3: _.rsv3,
            masked: _.masked,
            opcode: _.opcode,
            mask: _.mask,
            payload_len: _.payload_len,
        };
    }

    /// Returns the exact wire byte length of this header (2..14 bytes).
    pub fn encodedLen(): usize {
        let n: usize = 2;
        if (_.payload_len >= 65536) {
            n += 8;
        } else if (_.payload_len >= 126) {
            n += 2;
        }
        if (_.masked) {
            n += 4;
        }
        return n;
    }

    pub fn eql(other: Header): bool {
        return _.fin == other.fin &&
            _.rsv1 == other.rsv1 &&
            _.rsv2 == other.rsv2 &&
            _.rsv3 == other.rsv3 &&
            _.masked == other.masked &&
            _.opcode == other.opcode &&
            _.mask == other.mask &&
            _.payload_len == other.payload_len;
    }
}

/// Applies the RFC 6455 32-bit XOR masking key to `buf` in place.
/// Processes 4 bytes per iteration before handling remaining tail bytes.
pub fn applyMaskInPlace(buf: []u8, mask_key: [4]u8) {
    if (mask_key[0] == 0 && mask_key[1] == 0 && mask_key[2] == 0 && mask_key[3] == 0) {
        return;
    }
    let i: usize = 0;
    while (i + 4 <= buf.len) {
        buf[i] ^= mask_key[0];
        buf[i + 1] ^= mask_key[1];
        buf[i + 2] ^= mask_key[2];
        buf[i + 3] ^= mask_key[3];
        i += 4;
    }
    while (i < buf.len) {
        buf[i] ^= mask_key[i & 3];
        i += 1;
    }
}

/// Applies a big-endian u32 masking key to `buf` in place.
pub fn applyMaskU32(buf: []u8, mask: u32) {
    let key: [4]u8 = undefined;
    std.mem.writeInt(u32, &key, mask, .big);
    applyMaskInPlace(buf, key);
}

/// Result of decoding a WebSocket frame header from a byte slice.
pub struct DecodedHeader {
    pub header: Header,
    pub bytes_consumed: usize,
}

/// Result of decoding a complete WebSocket frame (header + payload slice).
pub struct DecodedFrame {
    pub header: Header,
    pub payload_start: usize,
    pub payload_len: usize,
    pub total_bytes: usize,
}

/// RFC 6455 base frame header & payload encoder/decoder.
pub struct BaseCodec {
    pub max_data_size: usize,
    pub allow_rsv1: bool,
    pub allow_rsv2: bool,
    pub allow_rsv3: bool,

    pub static fn init(): BaseCodec {
        return BaseCodec {
            max_data_size: DEFAULT_MAX_DATA_SIZE,
            allow_rsv1: false,
            allow_rsv2: false,
            allow_rsv3: false,
        };
    }

    pub fn maxDataSize(): usize {
        return _.max_data_size;
    }

    pub fn setMaxDataSize(*_, max: usize) {
        _.max_data_size = max;
    }

    pub fn addReservedBits(*_, rsv1: bool, rsv2: bool, rsv3: bool) {
        if (rsv1) _.allow_rsv1 = true;
        if (rsv2) _.allow_rsv2 = true;
        if (rsv3) _.allow_rsv3 = true;
    }

    /// Validates a decoded header against RFC 6455 framing rules and codec limits.
    pub fn validateHeader(hdr: Header): BaseError!void {
        if (hdr.opcode.isReserved()) return BaseError.InvalidOpCode;
        if (hdr.rsv1 && !_.allow_rsv1) return BaseError.ReservedBitsSet;
        if (hdr.rsv2 && !_.allow_rsv2) return BaseError.ReservedBitsSet;
        if (hdr.rsv3 && !_.allow_rsv3) return BaseError.ReservedBitsSet;
        if (hdr.opcode.isControl()) {
            if (!hdr.fin) return BaseError.FragmentedControlFrame;
            if (hdr.payload_len > MAX_CONTROL_PAYLOAD) return BaseError.ControlFrameTooLarge;
        }
        if (hdr.payload_len > _.max_data_size) return BaseError.PayloadTooLarge;
    }

    /// Encodes `hdr` into `dst` (must be at least `hdr.encodedLen()` bytes).
    /// Returns the number of bytes written.
    pub fn encodeHeader(hdr: Header, dst: []u8): BaseError!usize {
        const needed = hdr.encodedLen();
        if (dst.len < needed) return BaseError.BufferTooSmall;

        let b0: u8 = hdr.opcode.toU8();
        if (hdr.fin) b0 |= 0x80;
        if (hdr.rsv1) b0 |= 0x40;
        if (hdr.rsv2) b0 |= 0x20;
        if (hdr.rsv3) b0 |= 0x10;
        dst[0] = b0;

        let b1: u8 = if (hdr.masked) 0x80 else 0x00;
        let offset: usize = 2;
        if (hdr.payload_len < 126) {
            b1 |= @as(u8, @intCast(hdr.payload_len));
            dst[1] = b1;
        } else if (hdr.payload_len <= 0xFFFF) {
            b1 |= TWO_EXT;
            dst[1] = b1;
            std.mem.writeInt(u16, dst[2..4], @intCast(hdr.payload_len), .big);
            offset = 4;
        } else {
            b1 |= EIGHT_EXT;
            dst[1] = b1;
            std.mem.writeInt(u64, dst[2..10], @intCast(hdr.payload_len), .big);
            offset = 10;
        }

        if (hdr.masked) {
            std.mem.writeInt(u32, dst[offset .. offset + 4][0..4], hdr.mask, .big);
            offset += 4;
        }
        return offset;
    }

    /// Decodes a WebSocket frame header from `src`.
    /// Returns `BaseError.UnexpectedEof` if `src` does not contain a full header yet.
    pub fn decodeHeader(src: []const u8): BaseError!DecodedHeader {
        if (src.len < 2) return BaseError.UnexpectedEof;

        const b0 = src[0];
        const b1 = src[1];
        const opcode = try OpCode.fromU8(b0 & 0x0F);

        let hdr = Header {
            fin: (b0 & 0x80) != 0,
            rsv1: (b0 & 0x40) != 0,
            rsv2: (b0 & 0x20) != 0,
            rsv3: (b0 & 0x10) != 0,
            masked: (b1 & 0x80) != 0,
            opcode: opcode,
            mask: 0,
            payload_len: 0,
        };

        const len7: u8 = b1 & 0x7F;
        let offset: usize = 2;
        if (len7 < 126) {
            hdr.payload_len = @as(usize, len7);
        } else if (len7 == TWO_EXT) {
            if (src.len < 4) return BaseError.UnexpectedEof;
            const len16 = std.mem.readInt(u16, src[2..4], .big);
            if (len16 < 126) return BaseError.InvalidLength;
            hdr.payload_len = @as(usize, len16);
            offset = 4;
        } else {
            if (src.len < 10) return BaseError.UnexpectedEof;
            const len64 = std.mem.readInt(u64, src[2..10], .big);
            if ((len64 & (@as(u64, 1) << 63)) != 0) return BaseError.InvalidLength;
            if (len64 <= 0xFFFF) return BaseError.InvalidLength;
            hdr.payload_len = @intCast(len64);
            offset = 10;
        }

        if (hdr.masked) {
            if (src.len < offset + 4) return BaseError.UnexpectedEof;
            hdr.mask = std.mem.readInt(u32, src[offset .. offset + 4][0..4], .big);
            offset += 4;
        }

        try _.validateHeader(hdr);
        return DecodedHeader {
            header: hdr,
            bytes_consumed: offset,
        };
    }

    /// Encodes a complete frame (header + optionally masked payload) into `out`.
    pub fn encodeFrame(hdr_in: Header, payload: []const u8, out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !usize {
        const hdr = hdr_in.withLen(payload.len);
        let hbuf: [14]u8 = undefined;
        const hlen = try _.encodeHeader(hdr, &hbuf);
        const start = out.items.len;
        try out.appendSlice(alloc, hbuf[0..hlen]);
        const payload_start = out.items.len;
        try out.appendSlice(alloc, payload);
        if (hdr.masked && payload.len > 0) {
            applyMaskU32(out.items[payload_start .. payload_start + payload.len], hdr.mask);
        }
        return out.items.len - start;
    }

    /// Decodes a complete frame header and verifies that the full payload is available in `buf`.
    /// Unmasks the payload in place if `hdr.masked` is true.
    pub fn decodeFrameInPlace(buf: []u8): BaseError!DecodedFrame {
        const dh = try _.decodeHeader(buf);
        const total = dh.bytes_consumed + dh.header.payload_len;
        if (buf.len < total) return BaseError.UnexpectedEof;
        if (dh.header.masked && dh.header.payload_len > 0) {
            applyMaskU32(buf[dh.bytes_consumed..total], dh.header.mask);
        }
        return DecodedFrame {
            header: dh.header,
            payload_start: dh.bytes_consumed,
            payload_len: dh.header.payload_len,
            total_bytes: total,
        };
    }
}
