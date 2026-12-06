[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# socket.io-parser

> 版本：`4.2.7` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

socket.io protocol parser (npm socket.io-parser 1:1 port in pure CP)

## 安装与导入

```bash
cap add socket.io-parser
```

```cp
import { isReservedEvent } from "socket.io-parser";
```

## 核心导出 API

- `export fn isReservedEvent(name: &[]u8): bool;`
- `export fn writeJsonString(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;`
- `export fn writeJsonValue(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), val: PayloadValue): !void;`
- `export fn isBinary(obj: PayloadValue): bool;`
- `export fn hasBinary(obj: PayloadValue): bool;`
- `export fn deconstructValue(allocator: std.mem.Allocator, data: PayloadValue, buffers: &mut std.ArrayList([]const u8)): !PayloadValue;`
- `export fn deconstructPacket(allocator: std.mem.Allocator, packet: Packet): !DeconstructedPacket;`
- `export fn reconstructValue(allocator: std.mem.Allocator, data: PayloadValue, buffers: &[]&[]u8): PayloadValue ! ParserError;`
- `export fn reconstructPacket(allocator: std.mem.Allocator, packet: Packet, buffers: &[]&[]u8): Packet ! ParserError;`
- `export fn parseJsonPayload(allocator: std.mem.Allocator, str: &[]u8): PayloadValue ! ParserError;`
- `export fn isPacketValid(packet: Packet): bool;`
