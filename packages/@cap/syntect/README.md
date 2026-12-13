[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/syntect

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

syntect native Rust TextMate syntax highlighting engine C-ABI bindings for CP

## Install & Import

```bash
cap add @cap/syntect
```

```cp
import { version } from "@cap/syntect";
```

## Core Exported API

- `export error SyntectError { HighlightFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn highlightHtml(alloc: std.mem.Allocator, code: &[]u8, ext: &[]u8, theme: &[]u8): ![]u8;`
- `export fn listThemes(alloc: std.mem.Allocator): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`syntect@5.3.0`) (https://github.com/trishume/syntect), License: MIT
