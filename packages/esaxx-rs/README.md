[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# esaxx-rs

> Version: `0.1.10` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Enhanced suffix array (SA-IS + Kasai/Karkkainen PLCP + suffix tree) for frequent substring extraction — 1:1 pure CP port of crates.io/esaxx-rs

## Install & Import

```bash
cap add esaxx-rs
```

```cp
import { decodeUtf8Codepoints } from "esaxx-rs";
```

## Core Exported API

- `export class Suffix`
- `export class SuffixIterator`
- `export fn decodeUtf8Codepoints(allocator: std.mem.Allocator, input: &[]u8): ![]u32;`
- `export fn encodeUtf8Codepoints(allocator: std.mem.Allocator, chars: &[]u32): ![]u8;`
- `export fn suffixFromCodepoints(allocator: std.mem.Allocator, input_chars: &[]u32): !Suffix;`
- `export fn suffixRs(allocator: std.mem.Allocator, text: &[]u8): !Suffix;`
- `export fn suffix(allocator: std.mem.Allocator, text: &[]u8): !Suffix;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`esaxx-rs@0.1.10`) (https://github.com/Narsil/esaxx-rs), License: Apache-2.0
