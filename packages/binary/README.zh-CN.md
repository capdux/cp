[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# binary

> 版本：`0.3.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unpack multibyte binary values from buffers and streams declaratively

## 安装与导入

```bash
cap add binary
```

```cp
import { decodeLEu } from "binary";
```

## 核心导出 API

- `export fn decodeLEu(bytes: &[]u8): u64;`
- `export fn decodeBEu(bytes: &[]u8): u64;`
- `export fn decodeLEs(bytes: &[]u8): i64;`
- `export fn decodeBEs(bytes: &[]u8): i64;`
- `export fn parse(alloc: std.mem.Allocator, data: &[]u8): !BinaryParser;`
- `export fn stream(alloc: std.mem.Allocator): BinaryStream;`
