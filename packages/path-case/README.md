[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# path-case

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Transform into a lower case string with slashes between words (npm path-case 1:1 port in pure CP)

## Install & Import

```bash
cap add path-case
```

```cp
import { pathCase } from "path-case";
```

## Core Exported API

- `export fn pathCase(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn pathCaseWithOptions(alloc: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`path-case@4.0.0`) (https://github.com/blakeembrey/change-case), License: MIT
