[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/rolldown

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Rolldown native Rust ES/CJS bundler C-ABI bindings for CP (zero Node.js required)

## Install & Import

```bash
cap add @cap/rolldown
```

```cp
import { version } from "@cap/rolldown";
```

## Core Exported API

- `export error RolldownError { BundleFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn bundle(alloc: std.mem.Allocator, config_json: &[]u8): ![]u8;`
- `export fn bundleEntry(alloc: std.mem.Allocator, cwd: &[]u8, input: &[]u8, out_dir: &[]u8, minify: bool): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`rolldown@1.0.0`) (https://github.com/rolldown/rolldown), License: MIT
