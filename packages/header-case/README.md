[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# header-case

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Transform into a dash separated string of capitalized words (npm header-case 1:1 port in pure CP)

## Install & Import

```bash
cap add header-case
```

```cp
import { headerCaseWithOptions } from "header-case";
```

## Core Exported API

- `export fn headerCaseWithOptions(alloc: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
- `export fn headerCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`header-case@3.0.0`) (https://github.com/blakeembrey/change-case), License: MIT
