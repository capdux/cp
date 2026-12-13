[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# invariant

> Version: `2.2.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A way to provide descriptive errors in development but generic errors in production with sprintf-style %s formatting (npm invariant 1:1 port in pure CP)

## Install & Import

```bash
cap add invariant
```

```cp
import { setProduction } from "invariant";
```

## Core Exported API

- `export class Violation`
- `export fn setProduction(prod: bool);`
- `export fn isProduction(): bool;`
- `export fn formatMessage(allocator: std.mem.Allocator, format: string, args: &[]string): ![]u8;`
- `export fn formatMessageBuf(buf: []u8, format: string, args: &[]string): usize;`
- `export fn checkWithEnv(allocator: std.mem.Allocator, condition: bool, format: string?, args: &[]string, is_prod: bool): !Violation?;`
- `export fn check(allocator: std.mem.Allocator, condition: bool, format: string?, args: &[]string): !Violation?;`
- `export fn invariant(condition: bool, format: string?, args: &[]string): !void;`
- `export fn check6(allocator: std.mem.Allocator, condition: bool, format: string?, a: string?, b: string?, c: string?, d: string?, e: string?, f: string?): !Violation?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`invariant@2.2.4`) (https://github.com/zertosh/invariant), License: MIT
