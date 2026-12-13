[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# blake3-wasm

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

BLAKE3 hashing, keyed MAC, and key derivation with streaming API (npm/blake3-wasm@3.0.0)

## Install & Import

```bash
cap add blake3-wasm
```

```cp
import { load } from "blake3-wasm";
```

## Core Exported API

- `export enum DigestEncoding`
- `export error Blake3Error { InvalidKeyLength, HasherDisposed }`
- `export class DigestOptions`
- `export class NodeHash`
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
