[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# interpolate-name

> Version: `0.2.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Procedural macro expanders for #[interpolate_name] and #[interpolate_test] (CP port of crates.io/interpolate_name)

## Install & Import

```bash
cap add interpolate-name
```

```cp
import { isIdentChar } from "interpolate-name";
```

## Core Exported API

- `export class ParsedFnHeader`
- `export class PartitionedAttrs`
- `export fn isIdentChar(c: u8): bool;`
- `export fn parseFnAttrsAndName(item: &[]u8): !ParsedFnHeader;`
- `export fn fnName(item: &[]u8): !&[]u8;`
- `export fn partitionFnAttributes(allocator: std.mem.Allocator, item: &[]u8): !PartitionedAttrs;`
- `export fn interpolateName(allocator: std.mem.Allocator, attr: &[]u8, item: &[]u8): ![]u8;`
- `export fn interpolateTest(allocator: std.mem.Allocator, attr: &[]u8, item: &[]u8): ![]u8;`
