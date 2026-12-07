[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# hash-base

> 版本：`3.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Abstract base class for hash-streams with block buffering and 128-bit bit-length tracking

## 安装与导入

```bash
cap add hash-base
```

```cp
import { toBuffer } from "hash-base";
```

## 核心导出 API

- `export enum Encoding`
- `export fn toBuffer(alloc: std.mem.Allocator, data: &[]u8, encoding: Encoding): []u8 ! HashBaseError;`
- `export fn encodeDigest(alloc: std.mem.Allocator, raw: &[]u8, encoding: Encoding): []u8 ! HashBaseError;`
- `export fn decodeHexNibble(c: u8): u8?;`
