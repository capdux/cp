[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# format

> Version: `1.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

printf-like string formatting (%s, %d, %i, %f, %j, %o, %b, %c, %x, %X, %%) with precision and extra args

## Install & Import

```bash
cap add format
```

```cp
import { argAsInt } from "format";
```

## Core Exported API

- `export fn argAsInt(arg: FormatArg): i64;`
- `export fn argAsFloat(arg: FormatArg): f64;`
- `export fn appendArgStr(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: FormatArg): !void;`
- `export fn appendArgJson(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: FormatArg): !void;`
- `export fn appendFixedFloat(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), raw: f64, prec: usize, leading_zero: bool): !void;`
- `export fn format(alloc: std.mem.Allocator, fmt: &[]u8, args: &[]FormatArg): ![]u8;`
- `export fn vsprintf(alloc: std.mem.Allocator, fmt: &[]u8, args: &[]FormatArg): ![]u8;`
