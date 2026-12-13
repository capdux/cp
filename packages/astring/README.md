[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# astring

> Version: `1.9.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fast ESTree JavaScript AST code generator with indent, lineEnd, comments, operator precedence, and sourceMap hooks for CP (clean-room parity with npm astring)

## Install & Import

```bash
cap add astring
```

```cp
import { generate } from "astring";
```

## Core Exported API

- `export fn generate(alloc: std.mem.Allocator, arena: &AstArena, root_idx: usize, opts: GenerateOptions): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`astring@1.9.0`) (https://github.com/davidbonnet/astring), License: MIT
