[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# tmpl

> Version: `1.0.5` | License: `BSD-3-Clause` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

JavaScript micro-templating function ({key} interpolation) (npm tmpl 1:1 port in pure CP)

## Install & Import

```bash
cap add tmpl
```

```cp
import { compile } from "tmpl";
```

## Core Exported API

- `export class Entry`
- `export class CompiledTmpl`
- `export fn compile(str: &[]u8): CompiledTmpl;`
- `export fn tmpl(alloc: std.mem.Allocator, str: &[]u8, data: &[]Entry): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`tmpl@1.0.5`) (https://github.com/daaku/nodejs-tmpl), License: BSD-3-Clause
