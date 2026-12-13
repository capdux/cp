[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/rspack

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Rspack native Rust bundler C-ABI bindings & cap:task integration for CP (zero Node.js required)

## Install & Import

```bash
cap add @cap/rspack
```

```cp
import { version } from "@cap/rspack";
```

## Core Exported API

- `export error RspackError { BuildFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn build(alloc: std.mem.Allocator, config_json: &[]u8): ![]u8;`
- `export fn bundleEntry(alloc: std.mem.Allocator, context_dir: &[]u8, entry: &[]u8, out_dir: &[]u8, out_filename: &[]u8, sourcemap: bool): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`rspack@1.0.0`) (https://github.com/web-infra-dev/rspack), License: MIT
