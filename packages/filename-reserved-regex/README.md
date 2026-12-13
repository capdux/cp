[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# filename-reserved-regex

> Version: `4.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Regular expression and matchers for reserved filename characters and Windows device names (npm filename-reserved-regex 1:1 port in pure CP)

## Install & Import

```bash
cap add filename-reserved-regex
```

```cp
import { isReservedChar } from "filename-reserved-regex";
```

## Core Exported API

- `export fn isReservedChar(c: u8): bool;`
- `export fn hasFilenameReserved(input: &[]u8): bool;`
- `export fn replaceFilenameReserved(alloc: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn isWindowsReservedName(input: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`filename-reserved-regex@4.1.0`) (https://github.com/sindresorhus/filename-reserved-regex), License: MIT
