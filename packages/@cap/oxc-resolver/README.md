[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/oxc-resolver

> Version: `11.25.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

oxc_resolver native Rust C-ABI bindings (ESM/CJS/TypeScript/package.json exports module resolution) for CP

## Install & Import

```bash
cap add @cap/oxc-resolver
```

```cp
import { version } from "@cap/oxc-resolver";
```

## Core Exported API

- `export error ResolverError { ResolveFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn resolve(alloc: std.mem.Allocator, dir: &[]u8, specifier: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`oxc_resolver@11.25.0`) (https://github.com/oxc-project/oxc-resolver), License: MIT
