[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# crypt

> 版本：`0.0.2` | 许可证：`BSD-3-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Utility functions for hashing and cryptography (rotl, rotr, endian, bytesToWords, wordsToBytes, bytesToHex, hexToBytes, bytesToBase64, base64ToBytes) — pure CP port of npm/crypt

## 安装与导入

```bash
cap add crypt
```

```cp
import { rotl } from "crypt";
```

## 核心导出 API

- `export fn rotl(n: u32, b: u5): u32;`
- `export fn rotr(n: u32, b: u5): u32;`
- `export fn endian(n: u32): u32;`
- `export fn endianWords(words: []u32);`
- `export fn randomBytes(allocator: std.mem.Allocator, n: usize): ![]u8;`
- `export fn bytesToWords(allocator: std.mem.Allocator, bytes: &[]u8): ![]u32;`
- `export fn wordsToBytes(allocator: std.mem.Allocator, words: &[]u32): ![]u8;`
- `export fn bytesToHex(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn hexToBytes(allocator: std.mem.Allocator, hex: &[]u8): ![]u8;`
- `export fn bytesToBase64(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn base64ToBytes(allocator: std.mem.Allocator, b64: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`crypt@0.0.2`)，许可证：BSD-3-Clause
