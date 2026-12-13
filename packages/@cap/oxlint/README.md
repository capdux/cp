[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/oxlint

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Oxlint (Oxc Rust parser + semantic + AST linter) native C-ABI bindings & cap:task plugin for CP

## Install & Import

```bash
cap add @cap/oxlint
```

```cp
import { version } from "@cap/oxlint";
```

## Core Exported API

- `export error OxlintError { InternalError, LintViolationsFound, OutOfMemory }`
- `export class LintResult`
- `export fn version(): &[]u8;`
- `export fn lint(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !LintResult;`
- `export fn oxlintVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn oxlintPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`oxc@1.0.0`) (https://github.com/oxc-project/oxc), License: MIT
