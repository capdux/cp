[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# parse-display

> Version: `0.11.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Format-template Display/FromStr parser and formatter with case-style conversion and FromStrRegex type inference (migrated from crates.io/parse-display)

## Install & Import

```bash
cap add parse-display
```

```cp
import { formatTemplate } from "parse-display";
```

## Core Exported API

- `export class ParseError`
- `export enum SegmentKind`
- `export class TemplateSegment`
- `export class FieldBinding`
- `export class DisplayTemplate`
- `export fn formatTemplate(allocator: std.mem.Allocator, fmt_str: &[]u8, bindings: &[]FieldBinding): ![]u8;`
- `export fn parseTemplate(allocator: std.mem.Allocator, fmt_str: &[]u8, input: &[]u8): !std.ArrayListUnmanaged(FieldBinding);`
- `export fn parseBindingInt(comptime T: type, bindings: &[]FieldBinding, field_name: &[]u8): !T;`
- `export fn parseBindingFloat(comptime T: type, bindings: &[]FieldBinding, field_name: &[]u8): !T;`
- `export fn parseBindingBool(bindings: &[]FieldBinding, field_name: &[]u8): !bool;`
- `export fn lookupBindingByName(bindings: &[]FieldBinding, name: &[]u8): (&[]u8)?;`
- `export fn lookupBinding(bindings: &[]FieldBinding, key: &[]u8, pos_idx: usize): (&[]u8)?;`
