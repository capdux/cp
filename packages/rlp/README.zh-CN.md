[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# rlp

> 版本：`0.6.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Ethereum Recursive Length Prefix (RLP) binary encoder and decoder — pure CP port of crates.io/rlp

## 安装与导入

```bash
cap add rlp
```

```cp
import { encodeBytes } from "rlp";
```

## 核心导出 API

- `export fn encodeBytes(alloc: std.mem.Allocator, data: &[]u8): []u8 ! EncoderError;`
- `export fn encodeString(alloc: std.mem.Allocator, text: &[]u8): []u8 ! EncoderError;`
- `export fn encodeBool(alloc: std.mem.Allocator, value: bool): []u8 ! EncoderError;`
- `export fn encodeUint(alloc: std.mem.Allocator, comptime T: type, value: T): []u8 ! EncoderError;`
- `export fn encodeU64(alloc: std.mem.Allocator, value: u64): []u8 ! EncoderError;`
- `export fn encodeListBytes(alloc: std.mem.Allocator, items: &[]&[]u8): []u8 ! EncoderError;`
- `export fn encodeListU64(alloc: std.mem.Allocator, items: &[]u64): []u8 ! EncoderError;`
- `export fn decodeBytes(bytes: &[]u8): &[]u8 ! DecoderError;`
- `export fn decodeBool(bytes: &[]u8): bool ! DecoderError;`
- `export fn decodeUint(comptime T: type, bytes: &[]u8): T ! DecoderError;`
- `export fn decodeU64(bytes: &[]u8): u64 ! DecoderError;`
- `export fn decodeListBytes(alloc: std.mem.Allocator, bytes: &[]u8): std.ArrayList([]const u8) ! DecoderError;`
- `export fn decodeListU64(alloc: std.mem.Allocator, bytes: &[]u8): std.ArrayList(u64) ! DecoderError;`
- `export fn validateRlp(bytes: &[]u8): void ! DecoderError;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`rlp@0.6.1`)，许可证：MIT OR Apache-2.0
