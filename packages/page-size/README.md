[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# page-size

> Version: `0.6.0` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

CP package page-size

## Install & Import

```bash
cap add page-size
```

```cp
import { get } from "page-size";
```

## Core Exported API

- `export fn get(): usize;`
- `export fn get_granularity(): usize;`
- `export fn getGranularity(): usize;`
- `export fn resetCache();`
- `export fn isPageAligned(addr: usize): bool;`
- `export fn alignUp(size: usize): usize;`
- `export fn alignDown(size: usize): usize;`
- `export fn pageCount(size: usize): usize;`
- `export fn get_helper(): usize;`
- `export fn get_granularity_helper(): usize;`
- `export fn detect_page_size(): usize;`
- `export fn detect_granularity(): usize;`
- `export fn is_unix(): bool;`
- `export fn is_wasm(): bool;`
- `export fn is_windows(): bool;`
- `export fn unix_get(): usize;`
- `export fn wasm_get(): usize;`
- `export fn wasm_get_granularity(): usize;`
- `export fn windows_get(): usize;`
- `export fn windows_get_granularity(): usize;`
- `export fn stub_get(): usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`page_size@0.6.0`) (https://github.com/Elzair/page_size_rs), License: MIT/Apache-2.0
