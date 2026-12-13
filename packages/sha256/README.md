[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sha256

> Version: `1.6.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Ergonomic SHA-256 digest and try_digest utilities for strings, bytes, codepoints, streams, and files in pure CP (crates.io/sha256 1:1 port)

## Install & Import

```bash
cap add sha256
```

```cp
import { encodeHexString } from "sha256";
```

## Core Exported API

- `export class HexDigest`
- `export class Sha256Calculator`
- `export class SliceInput`
- `export fn encodeHexString(raw: [32]u8): string;`
- `export fn internalDigest(data: &[]u8): string;`
- `export fn digest(input: &[]u8): string;`
- `export fn digestRaw(input: &[]u8): [32]u8;`
- `export fn digestStack(input: &[]u8): HexDigest;`
- `export fn digestBytes(input: &[]u8): string;`
- `export fn digestChar(codepoint: u21): !string;`
- `export fn digestByte(b: u8): string;`
- `export fn digestAlloc(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn calc(input: &mut SliceInput, selector: &mut Sha256Calculator): !string;`
- `export fn asyncCalc(input: &mut SliceInput, selector: &mut Sha256Calculator): !string;`
- `export fn tryDigest(path: string): !string;`
- `export fn tryDigestInto(path: string, out_hex: &mut [64]u8): !void;`
- `export fn tryDigestRaw(path: string): ![32]u8;`
- `export fn digestFile(path: string): !string;`
- `export fn tryAsyncDigest(path: string): !string;`
- `export fn tryAsyncOpensslDigest(path: string): !string;`
- `export fn verifyDigest(input: &[]u8, expected_hex: &[]u8): bool;`
- `export fn tryVerifyFile(path: string, expected_hex: &[]u8): !bool;`
- `export fn formatRawHex(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`sha256@1.6.0`) (https://github.com/baoyachi/sha256-rs), License: MIT OR Apache-2.0
