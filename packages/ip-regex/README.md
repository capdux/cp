[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ip-regex

> Version: `5.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Regular expression for matching IP addresses

## Install & Import

```bash
cap add ip-regex
```

```cp
import { bnd } from "ip-regex";
```

## Core Exported API

- `export class Options`
- `export fn bnd(options: Options): &[]u8;`
- `export fn ipPattern(allocator: std.mem.Allocator, options: Options): ![]u8;`
- `export fn v4Pattern(allocator: std.mem.Allocator, options: Options): ![]u8;`
- `export fn v6Pattern(allocator: std.mem.Allocator, options: Options): ![]u8;`
