[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# blake3-wasm

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

BLAKE3 hashing, keyed MAC, and key derivation with streaming API (npm/blake3-wasm@3.0.0)

## 安装与导入

```bash
cap add blake3-wasm
```

```cp
import { load } from "blake3-wasm";
```

## 核心导出 API

- `export enum DigestEncoding`
- `export fn load(): bool;`
- `export fn isLoaded(): bool;`
- `export fn createHash(): NodeHash;`
- `export fn createKeyed(key: &[]u8): !NodeHash;`
- `export fn createDeriveKey(context: &[]u8): NodeHash;`
- `export fn hashInto(input: &[]u8, out: []u8);`
- `export fn hash(allocator: std.mem.Allocator, input: &[]u8, opts: DigestOptions): ![]u8;`
- `export fn hashHex(input: &[]u8): string;`
- `export fn keyedHashInto(key: &[]u8, input: &[]u8, out: []u8): !void;`
- `export fn keyedHash(allocator: std.mem.Allocator, key: &[]u8, input: &[]u8, opts: DigestOptions): ![]u8;`
- `export fn keyedHashHex(key: &[]u8, input: &[]u8): string?;`
- `export fn deriveKeyInto(context: &[]u8, material: &[]u8, out: []u8);`
- `export fn deriveKey(allocator: std.mem.Allocator, context: &[]u8, material: &[]u8, opts: DigestOptions): ![]u8;`
- `export fn encodeHexAlloc(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;`
