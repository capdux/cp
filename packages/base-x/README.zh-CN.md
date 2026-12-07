[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# base-x

> 版本：`0.3.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Encode/decode any base

## 安装与导入

```bash
cap add base-x
```

```cp
import { isAscii } from "base-x";
```

## 核心导出 API

- `export fn isAscii(bytes: &[]u8): bool;`
- `export fn validateUniqueBytes(alphabet: &[]u8): !void;`
- `export fn validateUniqueChars(alphabet: &[]u21): !void;`
- `export fn utf8ToCodepoints(allocator: std.mem.Allocator, s: &[]u8): ![]u21;`
- `export fn codepointsRevToUtf8(allocator: std.mem.Allocator, cps: &[]u21): ![]u8;`
- `export fn powU32(base: u32, exp: u32): u32;`
- `export fn encodeRawBytes(allocator: std.mem.Allocator, alpha: &[]u8, input: &[]u8): ![]u8;`
- `export fn encodeRawChars(allocator: std.mem.Allocator, alpha: &[]u21, input: &[]u8): ![]u21;`
- `export fn encodeBytes(allocator: std.mem.Allocator, alphabet: &[]u8, input: &[]u8): ![]u8;`
- `export fn decodeBytes(allocator: std.mem.Allocator, alphabet: &[]u8, input: &[]u8): ![]u8;`
- `export fn encode(allocator: std.mem.Allocator, alphabet: &[]u8, input: &[]u8): ![]u8;`
- `export fn decode(allocator: std.mem.Allocator, alphabet: &[]u8, input: &[]u8): ![]u8;`
