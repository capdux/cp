[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# zune-inflate

> Version: `0.2.54` | License: `MIT OR Apache-2.0 OR Zlib` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A heavily optimized pure-CP Deflate, Zlib, and Gzip decompressor (DeflateDecoder, DeflateOptions, DeflateEncoder) — 1:1 port of crates.io/zune-inflate

## Install & Import

```bash
cap add zune-inflate
```

```cp
import { inflateDeflate } from "zune-inflate";
```

## Core Exported API

- `export fn inflateDeflate(data: &[]u8): InflateResult;`
- `export fn inflateZlib(data: &[]u8): InflateResult;`
- `export fn inflateGzip(data: &[]u8): InflateResult;`
- `export fn inflateZlibWithOptions(data: &[]u8, options: DeflateOptions): InflateResult;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`zune-inflate@0.2.54`) (https://github.com/etemesi254/zune-image/tree/main/zune-inflate), License: MIT OR Apache-2.0 OR Zlib
