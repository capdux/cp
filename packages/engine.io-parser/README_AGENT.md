# engine.io-parser@5.2.3 (Agent Quickref)

> Parser for the client for the realtime Engine. (npm engine.io-parser 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "engine.io-parser";` | Full types: `src/index.d.cp`

## Functions
- `export fn encodePacket(allocator: std.mem.Allocator, packet: Packet, supportsBinary: bool): !EncodedPacket;`
- `export fn encodePacketToBinary(allocator: std.mem.Allocator, packet: Packet): ![]u8;`
- `export fn decodeBinaryPacket(allocator: std.mem.Allocator, encodedBytes: &[]u8, _binaryType: BinaryType): !Packet;`
- `export fn decodeTextPacket(allocator: std.mem.Allocator, encodedText: &[]u8, _binaryType: BinaryType): !Packet;`
- `export fn decodePacket(allocator: std.mem.Allocator, encodedPacket: EncodedInput, binaryType: BinaryType): !Packet;`
- `export fn encodePayload(allocator: std.mem.Allocator, packets: &[]Packet): ![]u8;`
- `export fn decodePayload(allocator: std.mem.Allocator, encodedPayload: &[]u8, binaryType: BinaryType): ![]Packet;`
- `export fn freePackets(allocator: std.mem.Allocator, packets: []Packet);`
- `export fn createPacketEncoderStream(): PacketEncoderStream;`
- `export fn createPacketDecoderStream(allocator: std.mem.Allocator, maxPayload: usize, binaryType: BinaryType): PacketDecoderStream;`
