[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# parse-srcset

> Version: `1.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

WHATWG HTML srcset attribute parser in pure CP (1:1 port of albell/parse-srcset)

## Install & Import

```bash
cap add parse-srcset
```

```cp
import { isSpace } from "parse-srcset";
```

## Core Exported API

- `export class SrcsetCandidate`
- `export class SrcsetParser`
- `export fn isSpace(c: u8): bool;`
- `export fn isValidNonNegativeInteger(s: &[]u8): bool;`
- `export fn isValidFloatingPoint(s: &[]u8): bool;`
- `export fn stripTrailingCommas(s: &[]u8): &[]u8;`
- `export fn parseSrcset(alloc: std.mem.Allocator, input: &[]u8): ![]SrcsetCandidate;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`parse-srcset@1.0.2`) (https://github.com/albell/parse-srcset), License: MIT
