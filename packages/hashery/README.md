[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# hashery

> Version: `3.0.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fast, extensible hashing with FIFO caching, fuzzy provider lookup, WebCrypto (SHA-256/384/512), CRC32, DJB2, FNV-1, and MurmurHash3 (npm hashery 1:1 port in pure CP)

## Install & Import

```bash
cap add hashery
```

```cp
import { mapHexHashToRange } from "hashery";
```

## Core Exported API

- `export class ToHashContext`
- `export class ToHashResult`
- `export class HasheryOptions`
- `export class ToHashOptions`
- `export class ToNumberOptions`
- `export class LoadProvidersOptions`
- `export class Hashery`
- `export fn mapHexHashToRange(hash: &[]u8, min_val: i64, max_val: i64): !i64;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`hashery@3.0.6`) (https://github.com/jaredwray/hashery), License: MIT
