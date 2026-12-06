// Type definitions for CP

export class Packet {
    packetType: PacketType,
    data: PacketData,
    owned: bool,
    fn initEmpty(pt: PacketType): Packet;
    fn initText(pt: PacketType, text: &[]u8): Packet;
    fn initBinary(pt: PacketType, bytes: &[]u8): Packet;
    fn isError(): bool;
    fn isBinary(): bool;
    fn textData(): (&[]u8)?;
    fn binaryData(): (&[]u8)?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn encodePacket(allocator: std.mem.Allocator, packet: Packet, supportsBinary: bool): !EncodedPacket;
export fn encodePacketToBinary(allocator: std.mem.Allocator, packet: Packet): ![]u8;
export fn decodeBinaryPacket(allocator: std.mem.Allocator, encodedBytes: &[]u8, _binaryType: BinaryType): !Packet;
export fn decodeTextPacket(allocator: std.mem.Allocator, encodedText: &[]u8, _binaryType: BinaryType): !Packet;
export fn decodePacket(allocator: std.mem.Allocator, encodedPacket: EncodedInput, binaryType: BinaryType): !Packet;
export fn encodePayload(allocator: std.mem.Allocator, packets: &[]Packet): ![]u8;
export fn decodePayload(allocator: std.mem.Allocator, encodedPayload: &[]u8, binaryType: BinaryType): ![]Packet;
export fn freePackets(allocator: std.mem.Allocator, packets: []Packet);
export class PacketEncoderStream {
    fn init(): PacketEncoderStream;
    fn transform(allocator: std.mem.Allocator, packet: Packet): ![]u8;
}

export fn createPacketEncoderStream(): PacketEncoderStream;
export class PacketDecoderStream {
    allocator: std.mem.Allocator,
    maxPayload: usize,
    binaryType: BinaryType,
    buffer: std.ArrayListUnmanaged(u8),
    readPos: usize,
    state: DecoderState,
    expectedLength: usize,
    isBinary: bool,
    fn init(allocator: std.mem.Allocator, maxPayload: usize, binaryType: BinaryType): PacketDecoderStream;
    fn deinit(_: auto);
    fn bufferedLength(): usize;
    fn takeBytes(_: auto, size: usize): &[]u8;
    fn compact(_: auto);
    fn push(_: auto, chunk: &[]u8): ![]Packet;
}

export fn createPacketDecoderStream(allocator: std.mem.Allocator, maxPayload: usize, binaryType: BinaryType): PacketDecoderStream;
