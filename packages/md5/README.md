[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# md5

> Version: `2.3.0` | License: `BSD-3-Clause` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

MD5 hex, bytes, and binary string hashing for strings and buffers backed by cap:crypto

## Install & Import

```bash
cap add md5
```

```cp
import { bytesToHex } from "md5";
```

## Core Exported API

- `export enum Encoding`
- `export class Md5Options`
- `export enum Md5Error`
- `export class Md5Hasher`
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
## Upstream Source & License

- **Upstream**: `npm` (`md5@2.3.0`) (https://github.com/pvorb/node-md5), License: BSD-3-Clause
