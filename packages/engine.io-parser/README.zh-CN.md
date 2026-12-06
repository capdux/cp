[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# engine.io-parser

> 版本：`5.2.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Parser for the client for the realtime Engine. (npm engine.io-parser 1:1 port in pure CP)

## 安装与导入

```bash
cap add engine.io-parser
```

```cp
import { encodePacket } from "engine.io-parser";
```

## 核心导出 API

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
