[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# md5

> 版本：`2.3.0` | 许可证：`BSD-3-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

MD5 hex, bytes, and binary string hashing for strings and buffers backed by cap:crypto

## 安装与导入

```bash
cap add md5
```

```cp
import { bytesToHex } from "md5";
```

## 核心导出 API

- `export enum Encoding`
- `export enum Md5Error`
- `export fn bytesToHex(digest: [16]u8): [32]u8;`
- `export fn hexNibble(c: u8): u8?;`
- `export fn hexToBytes(hex: &[]u8): ![16]u8;`
- `export fn digestToWords(digest: [16]u8): [4]u32;`
- `export fn md5Bytes(data: &[]u8): [16]u8;`
- `export fn md5Hex(data: &[]u8): [32]u8;`
- `export fn md5Words(data: &[]u8): [4]u32;`
- `export fn md5(allocator: std.mem.Allocator, data: &[]u8): ![]u8;`
- `export fn decodeBinaryLatin1(allocator: std.mem.Allocator, data: &[]u8): ![]u8;`
- `export fn md5WithOptions(allocator: std.mem.Allocator, data: &[]u8, options: Md5Options): ![]u8;`
- `export fn verify(data: &[]u8, expectedHex: &[]u8): bool;`
- `export fn md5Chunks(allocator: std.mem.Allocator, chunks: &[]&[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`md5@2.3.0`)，许可证：BSD-3-Clause
