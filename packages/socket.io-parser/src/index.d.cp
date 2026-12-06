// Type definitions for CP

export fn isReservedEvent(name: &[]u8): bool;
export class PayloadEntry {
    key: &[]u8,
    value: PayloadValue,
}

export fn writeJsonString(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export fn writeJsonValue(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), val: PayloadValue): !void;
export fn isBinary(obj: PayloadValue): bool;
export fn hasBinary(obj: PayloadValue): bool;
export class Packet {
    packet_type: PacketType,
    nsp: &[]u8,
    data: PayloadValue?,
    id: i64?,
    attachments: usize?,
}

export class DeconstructedPacket {
    allocator: std.mem.Allocator,
    packet: Packet,
    buffers: []&[]u8,
    fn deinit(_: auto);
}

export fn deconstructValue(allocator: std.mem.Allocator, data: PayloadValue, buffers: &mut std.ArrayList([]const u8)): !PayloadValue;
export fn deconstructPacket(allocator: std.mem.Allocator, packet: Packet): !DeconstructedPacket;
export fn reconstructValue(allocator: std.mem.Allocator, data: PayloadValue, buffers: &[]&[]u8): PayloadValue ! ParserError;
export fn reconstructPacket(allocator: std.mem.Allocator, packet: Packet, buffers: &[]&[]u8): Packet ! ParserError;
export class EncodedOutput {
    allocator: std.mem.Allocator,
    items: []EncodedItem,
    fn deinit(_: auto);
}

export class Encoder {
    fn init(): Encoder;
    fn encode(allocator: std.mem.Allocator, obj: Packet): !EncodedOutput;
    fn encodeAsString(allocator: std.mem.Allocator, obj: Packet): ![]u8;
    fn encodeAsBinary(allocator: std.mem.Allocator, obj: Packet): !EncodedOutput;
}

export fn parseJsonPayload(allocator: std.mem.Allocator, str: &[]u8): PayloadValue ! ParserError;
export class DecoderOptions {
    maxAttachments: usize,
}

export class BinaryReconstructor {
    allocator: std.mem.Allocator,
    recon_pack: Packet?,
    buffers: std.ArrayList([]const u8),
    fn init(allocator: std.mem.Allocator, packet: Packet): BinaryReconstructor;
    fn takeBinaryData(_: auto, bin_data: &[]u8): Packet? ! ParserError;
    fn finishedReconstruction(_: auto);
    fn deinit(_: auto);
}

export class Decoder {
    allocator: std.mem.Allocator,
    opts: DecoderOptions,
    reconstructor: BinaryReconstructor?,
    callback: DecodedCallback?,
    callback_ctx: (&mut anyopaque)?,
    last_decoded: Packet?,
    fn init(allocator: std.mem.Allocator, opts: DecoderOptions): Decoder;
    fn onDecoded(_: auto, ctx: (&mut anyopaque)?, cb: DecodedCallback);
    fn offDecoded(_: auto);
    fn emitDecoded(_: auto, packet: Packet);
    fn add(_: auto, input: DecoderInput): void ! ParserError;
    fn addString(_: auto, obj: &[]u8): void ! ParserError;
    fn addBinary(_: auto, bin_data: &[]u8): void ! ParserError;
    fn decodeString(str: &[]u8): Packet ! ParserError;
    fn tryParse(str: &[]u8): PayloadValue?;
    fn isPayloadValid(ptype: PacketType, payload: PayloadValue?): bool;
    fn destroy(_: auto);
    fn deinit(_: auto);
}

export fn isPacketValid(packet: Packet): bool;
