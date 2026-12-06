// Source: npm/engine.io-parser@5.2.3 (https://github.com/socketio/socket.io, MIT) | Upstream LOC: 258 -> CP LOC: 575 (222.9%)

const std = @import("std");

/// Engine.IO protocol version (`4`).
pub const protocol: u8 = 4;

/// ASCII Record Separator (`0x1e`, `String.fromCharCode(30)`) used to delimit
/// packets in an Engine.IO v4 HTTP long-polling payload.
pub const SEPARATOR: u8 = 30;

/// Maximum safe integer high-32-bit bound matching JavaScript `2^(53 - 32) - 1`.
const MAX_SAFE_HIGH32: u32 = (1 << 21) - 1;

/// Engine.IO packet types corresponding to `PACKET_TYPES` and `PACKET_TYPES_REVERSE`.
pub const PacketType = enum(u8) {
    open = 0,
    close = 1,
    ping = 2,
    pong = 3,
    message = 4,
    upgrade = 5,
    noop = 6,
    error_type = 7,

    /// Returns the single-byte ASCII wire code for this packet type, or `null` for `error_type`.
    pub fn toCode(): u8? {
        return switch (_) {
            .open => '0',
            .close => '1',
            .ping => '2',
            .pong => '3',
            .message => '4',
            .upgrade => '5',
            .noop => '6',
            .error_type => null,
        };
    }

    /// Returns the canonical Engine.IO packet type string name.
    pub fn toName(): []const u8 {
        return switch (_) {
            .open => "open",
            .close => "close",
            .ping => "ping",
            .pong => "pong",
            .message => "message",
            .upgrade => "upgrade",
            .noop => "noop",
            .error_type => "error",
        };
    }

    /// Parses a wire code byte (`'0'`..`'6'`) into a `PacketType` (`PACKET_TYPES_REVERSE`).
    pub static fn fromCode(code: u8): PacketType? {
        return switch (code) {
            '0' => .open,
            '1' => .close,
            '2' => .ping,
            '3' => .pong,
            '4' => .message,
            '5' => .upgrade,
            '6' => .noop,
            else => null,
        };
    }

    /// Parses a packet type name (`"open"`, `"message"`, etc.) into a `PacketType`.
    pub static fn fromName(name: []const u8): PacketType? {
        if (std.mem.eql(u8, name, "open")) return .open;
        if (std.mem.eql(u8, name, "close")) return .close;
        if (std.mem.eql(u8, name, "ping")) return .ping;
        if (std.mem.eql(u8, name, "pong")) return .pong;
        if (std.mem.eql(u8, name, "message")) return .message;
        if (std.mem.eql(u8, name, "upgrade")) return .upgrade;
        if (std.mem.eql(u8, name, "noop")) return .noop;
        if (std.mem.eql(u8, name, "error")) return .error_type;
        return null;
    }
};

/// Binary representation mode matching `BinaryType` in `engine.io-parser`.
pub const BinaryType = enum {
    nodebuffer,
    arraybuffer,
    blob,
};

/// Payload data carried by an Engine.IO `Packet`.
pub const PacketData = union(enum) {
    none,
    text: []const u8,
    binary: []const u8,
};

/// An Engine.IO protocol packet (`{ type, data }`).
pub struct Packet {
    packetType: PacketType,
    data: PacketData = .none,
    owned: bool = false,

    /// Creates a packet with no payload data.
    pub static fn initEmpty(pt: PacketType): Packet {
        return Packet{
            packetType: pt,
            data: .none,
            owned: false,
        };
    }

    /// Creates a packet carrying UTF-8 text payload.
    pub static fn initText(pt: PacketType, text: []const u8): Packet {
        return Packet{
            packetType: pt,
            data: .{ .text = text },
            owned: false,
        };
    }

    /// Creates a packet carrying raw binary payload.
    pub static fn initBinary(pt: PacketType, bytes: []const u8): Packet {
        return Packet{
            packetType: pt,
            data: .{ .binary = bytes },
            owned: false,
        };
    }

    /// Returns `true` if this packet is an Engine.IO parser error packet.
    pub fn isError(): bool {
        return _.packetType == .error_type;
    }

    /// Returns `true` if this packet carries binary data.
    pub fn isBinary(): bool {
        return switch (_.data) {
            .binary => true,
            else => false,
        };
    }

    /// Returns the text payload slice if this packet carries text, otherwise `null`.
    pub fn textData(): ([]const u8)? {
        return switch (_.data) {
            .text => |t| t,
            else => null,
        };
    }

    /// Returns the binary payload slice if this packet carries binary data, otherwise `null`.
    pub fn binaryData(): ([]const u8)? {
        return switch (_.data) {
            .binary => |b| b,
            else => null,
        };
    }

    /// Frees owned payload memory if this packet was allocated by a decoder.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (!_.owned) {
            return;
        }
        switch (_.data) {
            .text => |t| allocator.free(t),
            .binary => |b| allocator.free(b),
            .none => {},
        }
        _.data = .none;
        _.owned = false;
    }
}

/// Sentinel error packet returned when decoding fails (`{ type: "error", data: "parser error" }`).
pub const ERROR_PACKET = Packet{
    packetType: .error_type,
    data: .{ .text = "parser error" },
    owned: false,
};

/// Result of `encodePacket`: either a UTF-8 text string or raw binary bytes.
pub const EncodedPacket = union(enum) {
    text: []u8,
    binary: []u8,

    /// Frees the allocated buffer inside this `EncodedPacket`.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .text => |buf| allocator.free(buf),
            .binary => |buf| allocator.free(buf),
        }
    }
};

/// Input to `decodePacket`: either a UTF-8 text frame or raw binary bytes.
pub const EncodedInput = union(enum) {
    text: []const u8,
    binary: []const u8,
};

/// Encodes a single Engine.IO `Packet`.
///
/// If `packet.data` is binary:
/// - When `supportsBinary` is `true`, returns `.binary` containing a copy of the raw bytes.
/// - When `supportsBinary` is `false`, returns `.text` prefixed with `'b'` followed by standard base64.
///
/// For text or empty packets, returns `.text` with the single-digit type code followed by the text data.
pub fn encodePacket(allocator: std.mem.Allocator, packet: Packet, supportsBinary: bool): !EncodedPacket {
    switch (packet.data) {
        .binary => |bytes| {
            if (supportsBinary) {
                const copy = try allocator.dupe(u8, bytes);
                return EncodedPacket{ .binary = copy };
            }
            const b64Len = std.base64.standard.Encoder.calcSize(bytes.len);
            let out = try allocator.alloc(u8, 1 + b64Len);
            out[0] = 'b';
            * = std.base64.standard.Encoder.encode(out[1..], bytes);
            return EncodedPacket{ .text = out };
        },
        .text => |text| {
            const code = packet.packetType.toCode() ?? '4';
            let out = try allocator.alloc(u8, 1 + text.len);
            out[0] = code;
            @memcpy(out[1..], text);
            return EncodedPacket{ .text = out };
        },
        .none => {
            const code = packet.packetType.toCode() ?? '4';
            let out = try allocator.alloc(u8, 1);
            out[0] = code;
            return EncodedPacket{ .text = out };
        },
    }
}

/// Encodes a packet directly into a binary `[]u8` buffer (used by WebTransport framing).
///
/// Mirrors `encodePacketToBinary(packet, callback)` in upstream `engine.io-parser`.
pub fn encodePacketToBinary(allocator: std.mem.Allocator, packet: Packet): ![]u8 {
    switch (packet.data) {
        .binary => |bytes| {
            return try allocator.dupe(u8, bytes);
        },
        else => {
            let encoded = try encodePacket(allocator, packet, true);
            return switch (encoded) {
                .text => |buf| buf,
                .binary => |buf| buf,
            };
        },
    }
}

/// Decodes a binary frame into a `.message` `Packet` with owned binary data.
pub fn decodeBinaryPacket(allocator: std.mem.Allocator, encodedBytes: []const u8, _binaryType: BinaryType): !Packet {
    const copy = try allocator.dupe(u8, encodedBytes);
    return Packet{
        packetType: .message,
        data: .{ .binary = copy },
        owned: true,
    };
}

/// Decodes a UTF-8 text frame into an Engine.IO `Packet`.
///
/// - Frames starting with `'b'` are decoded from base64 into a binary `.message` packet.
/// - Frames starting with `'0'`..`'6'` produce the corresponding `PacketType` with optional text payload.
/// - Empty frames or unknown type prefixes return `ERROR_PACKET`.
pub fn decodeTextPacket(allocator: std.mem.Allocator, encodedText: []const u8, _binaryType: BinaryType): !Packet {
    if (encodedText.len == 0) {
        return ERROR_PACKET;
    }

    const first = encodedText[0];
    if (first == 'b') {
        const b64Part = encodedText[1..];
        const decodedLen = std.base64.standard.Decoder.calcSizeForSlice(b64Part) catch return ERROR_PACKET;
        const buf = try allocator.alloc(u8, decodedLen);
        errdefer allocator.free(buf);
        std.base64.standard.Decoder.decode(buf, b64Part) catch {
            allocator.free(buf);
            return ERROR_PACKET;
        };
        return Packet{
            packetType: .message,
            data: .{ .binary = buf },
            owned: true,
        };
    }

    const pt = PacketType.fromCode(first) ?? return ERROR_PACKET;
    if (encodedText.len > 1) {
        const textCopy = try allocator.dupe(u8, encodedText[1..]);
        return Packet{
            packetType: pt,
            data: .{ .text = textCopy },
            owned: true,
        };
    }
    return Packet{
        packetType: pt,
        data: .none,
        owned: false,
    };
}

/// Decodes either a text or binary `EncodedInput` into a `Packet`.
///
/// Mirrors `decodePacket(encodedPacket, binaryType)` in upstream `engine.io-parser`.
pub fn decodePacket(allocator: std.mem.Allocator, encodedPacket: EncodedInput, binaryType: BinaryType): !Packet {
    return switch (encodedPacket) {
        .binary => |bytes| try decodeBinaryPacket(allocator, bytes, binaryType),
        .text => |text| try decodeTextPacket(allocator, text, binaryType),
    };
}

/// Encodes a slice of packets into a single HTTP long-polling payload string
/// separated by ASCII Record Separator (`0x1e`), forcing base64 for binary packets.
///
/// Mirrors `encodePayload(packets, callback)` in upstream `engine.io-parser`.
pub fn encodePayload(allocator: std.mem.Allocator, packets: []const Packet): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < packets.len) {
        if (i > 0) {
            try out.append(allocator, SEPARATOR);
        }
        let encoded = try encodePacket(allocator, packets[i], false);
        defer encoded.deinit(allocator);
        switch (encoded) {
            .text => |buf| try out.appendSlice(allocator, buf),
            .binary => |buf| try out.appendSlice(allocator, buf),
        }
        i += 1;
    }

    return try out.toOwnedSlice(allocator);
}

/// Decodes a `SEPARATOR`-delimited Engine.IO v4 payload string into a slice of `Packet`s.
/// Stops immediately after appending `ERROR_PACKET` if any segment fails to decode.
///
/// Mirrors `decodePayload(encodedPayload, binaryType)` in upstream `engine.io-parser`.
pub fn decodePayload(allocator: std.mem.Allocator, encodedPayload: []const u8, binaryType: BinaryType): ![]Packet {
    let packets: std.ArrayListUnmanaged(Packet) = .empty;
    errdefer {
        for (*pkt of packets.items) {
            pkt.deinit(allocator);
        }
        packets.deinit(allocator);
    }

    let it = std.mem.splitScalar(u8, encodedPayload, SEPARATOR);
    while (segment := it.next()) {
        const decoded = try decodeTextPacket(allocator, segment, binaryType);
        try packets.append(allocator, decoded);
        if (decoded.packetType == .error_type) {
            break;
        }
    }

    return try packets.toOwnedSlice(allocator);
}

/// Frees a slice of `Packet`s and all owned payload buffers inside them.
pub fn freePackets(allocator: std.mem.Allocator, packets: []Packet) {
    let i: usize = 0;
    while (i < packets.len) {
        packets[i].deinit(allocator);
        i += 1;
    }
    allocator.free(packets);
}

/// WebSocket-inspired binary framing encoder stream for Engine.IO packets
/// (used over WebTransport).
///
/// Mirrors `createPacketEncoderStream()` in upstream `engine.io-parser`.
pub struct PacketEncoderStream {
    /// Creates a new `PacketEncoderStream`.
    pub static fn init(): PacketEncoderStream {
        return PacketEncoderStream{};
    }

    /// Encodes `packet` with a 1-, 3-, or 9-byte length header whose high bit
    /// (`0x80`) indicates binary (`1`) vs UTF-8 text (`0`).
    pub fn transform(allocator: std.mem.Allocator, packet: Packet): ![]u8 {
        const encodedPacket = try encodePacketToBinary(allocator, packet);
        defer allocator.free(encodedPacket);

        const payloadLength = encodedPacket.len;
        let headerBuf: [9]u8 = undefined;
        let headerLen: usize = 0;

        if (payloadLength < 126) {
            headerBuf[0] = @as(u8, @intCast(payloadLength));
            headerLen = 1;
        } else if (payloadLength < 65536) {
            headerBuf[0] = 126;
            std.mem.writeInt(u16, headerBuf[1..3], @as(u16, @intCast(payloadLength)), .big);
            headerLen = 3;
        } else {
            headerBuf[0] = 127;
            std.mem.writeInt(u64, headerBuf[1..9], @as(u64, @intCast(payloadLength)), .big);
            headerLen = 9;
        }

        // First bit indicates whether the payload is plain text (0) or binary (1).
        if (packet.isBinary()) {
            headerBuf[0] |= 0x80;
        }

        let out = try allocator.alloc(u8, headerLen + payloadLength);
        @memcpy(out[0..headerLen], headerBuf[0..headerLen]);
        @memcpy(out[headerLen..], encodedPacket);
        return out;
    }
}

/// Convenience factory matching `createPacketEncoderStream()`.
pub fn createPacketEncoderStream(): PacketEncoderStream {
    return PacketEncoderStream.init();
}

/// Internal state of `PacketDecoderStream`.
const DecoderState = enum(u8) {
    read_header = 0,
    read_extended_length_16 = 1,
    read_extended_length_64 = 2,
    read_payload = 3,
};

/// WebSocket-inspired binary framing decoder stream for Engine.IO packets
/// (used over WebTransport).
///
/// Mirrors `createPacketDecoderStream(maxPayload, binaryType)` in upstream `engine.io-parser`.
pub struct PacketDecoderStream {
    allocator: std.mem.Allocator,
    maxPayload: usize,
    binaryType: BinaryType,
    buffer: std.ArrayListUnmanaged(u8) = .empty,
    readPos: usize = 0,
    state: DecoderState = .read_header,
    expectedLength: usize = 0,
    isBinary: bool = false,

    /// Creates a new `PacketDecoderStream` with the given `maxPayload` limit and `binaryType`.
    pub static fn init(allocator: std.mem.Allocator, maxPayload: usize, binaryType: BinaryType): PacketDecoderStream {
        return PacketDecoderStream{
            allocator: allocator,
            maxPayload: maxPayload,
            binaryType: binaryType,
        };
    }

    /// Releases internal chunk buffer memory.
    pub fn deinit(*_) {
        _.buffer.deinit(_.allocator);
    }

    /// Returns the number of unread bytes currently buffered.
    pub fn bufferedLength(): usize {
        return _.buffer.items.len - _.readPos;
    }

    /// Consumes `size` bytes from the internal buffer and returns a slice pointing to them.
    fn takeBytes(*_, size: usize): []const u8 {
        const start = _.readPos;
        _.readPos += size;
        return _.buffer.items[start .. start + size];
    }

    /// Compacts already-consumed prefix bytes to keep memory bounded.
    fn compact(*_) {
        if (_.readPos == 0) {
            return;
        }
        const rem = _.buffer.items.len - _.readPos;
        if (rem == 0) {
            _.buffer.clearRetainingCapacity();
            _.readPos = 0;
        } else if (_.readPos >= 4096) {
            std.mem.copyForwards(u8, _.buffer.items[0..rem], _.buffer.items[_.readPos..]);
            _.buffer.items.len = rem;
            _.readPos = 0;
        }
    }

    /// Feeds an incoming byte `chunk` into the decoder state machine and returns
    /// all packets decoded from the accumulated stream.
    pub fn push(*_, chunk: []const u8): ![]Packet {
        try _.buffer.appendSlice(_.allocator, chunk);

        let out: std.ArrayListUnmanaged(Packet) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) {
                out.items[k].deinit(_.allocator);
                k += 1;
            }
            out.deinit(_.allocator);
        }

        while (true) {
            if (_.state == .read_header) {
                if (_.bufferedLength() < 1) {
                    break;
                }
                const header = _.takeBytes(1);
                _.isBinary = (header[0] & 0x80) == 0x80;
                _.expectedLength = @as(usize, header[0] & 0x7f);
                if (_.expectedLength < 126) {
                    _.state = .read_payload;
                } else if (_.expectedLength == 126) {
                    _.state = .read_extended_length_16;
                } else {
                    _.state = .read_extended_length_64;
                }
            } else if (_.state == .read_extended_length_16) {
                if (_.bufferedLength() < 2) {
                    break;
                }
                const ext16 = _.takeBytes(2);
                const len16 = std.mem.readInt(u16, ext16[0..2], .big);
                _.expectedLength = @as(usize, len16);
                _.state = .read_payload;
            } else if (_.state == .read_extended_length_64) {
                if (_.bufferedLength() < 8) {
                    break;
                }
                const ext64 = _.takeBytes(8);
                const high32 = std.mem.readInt(u32, ext64[0..4], .big);
                if (high32 > MAX_SAFE_HIGH32) {
                    // Maximum safe integer in JavaScript is 2^53 - 1
                    try out.append(_.allocator, ERROR_PACKET);
                    break;
                }
                const low32 = std.mem.readInt(u32, ext64[4..8], .big);
                const combined: u64 = (@as(u64, high32) << 32) | @as(u64, low32);
                _.expectedLength = @as(usize, @intCast(combined));
                _.state = .read_payload;
            } else {
                if (_.bufferedLength() < _.expectedLength) {
                    break;
                }
                const payload = _.takeBytes(_.expectedLength);
                const pkt = if (_.isBinary)
                    try decodeBinaryPacket(_.allocator, payload, _.binaryType)
                else
                    try decodeTextPacket(_.allocator, payload, _.binaryType);
                try out.append(_.allocator, pkt);
                _.state = .read_header;
            }

            if (_.expectedLength == 0 || _.expectedLength > _.maxPayload) {
                try out.append(_.allocator, ERROR_PACKET);
                break;
            }
        }

        _.compact();
        return try out.toOwnedSlice(_.allocator);
    }
}

/// Convenience factory matching `createPacketDecoderStream(maxPayload, binaryType)`.
pub fn createPacketDecoderStream(
    allocator: std.mem.Allocator,
    maxPayload: usize,
    binaryType: BinaryType,
): PacketDecoderStream {
    return PacketDecoderStream.init(allocator, maxPayload, binaryType);
}
