[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# camelcase-css

> Version: `2.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Convert a kebab-cased CSS property into a camelCased DOM property (npm camelcase-css 1:1 port in pure CP)

## Install & Import

```bash
cap add camelcase-css
```

```cp
import { isWordChar } from "camelcase-css";
```

## Core Exported API

- `export fn isWordChar(ch: u8): bool;`
- `export fn toLowerAscii(ch: u8): u8;`
- `export fn toUpperAscii(ch: u8): u8;`
- `export fn eqlLowerAscii(input: &[]u8, lower_literal: &[]u8): bool;`
- `export fn startsWithLowerAscii(input: &[]u8, lower_prefix: &[]u8): bool;`
- `export fn camelCaseCssBuf(property: &[]u8, out: []u8): &[]u8;`
- `export fn camelCaseCss(allocator: std.mem.Allocator, property: &[]u8): ![]u8;`
- `export fn camelCaseCSS(allocator: std.mem.Allocator, property: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`camelcase-css@2.0.1`) (https://github.com/stevenvachon/camelcase-css), License: MIT
