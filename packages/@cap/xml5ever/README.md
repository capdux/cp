[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/xml5ever

> Version: `1.0.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

xml5ever native Rust Servo XML5 streaming parser C-ABI bindings for CP

## Install & Import

```bash
cap add @cap/xml5ever
```

```cp
import { version } from "@cap/xml5ever";
```

## Core Exported API

- `export error Xml5everError { ParseFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn tokenize(alloc: std.mem.Allocator, xml: &[]u8): ![]u8;`
- `export fn extractText(alloc: std.mem.Allocator, xml: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`xml5ever@0.40.0`) (https://github.com/servo/html5ever), License: MIT OR Apache-2.0
