[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sea-bae

> Version: `0.2.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

#[derive(FromAttributes)] attribute parser codegen and runtime key-value/switch parser (CP port of crates.io/sea-bae)

## Install & Import

```bash
cap add sea-bae
```

```cp
import { toSnakeCase } from "sea-bae";
```

## Core Exported API

- `export class FieldSpec`
- `export class StructSpec`
- `export class ParsedArg`
- `export fn toSnakeCase(allocator: std.mem.Allocator, name: &[]u8): ![]u8;`
- `export fn extractOptionInnerType(ty: &[]u8): (&[]u8)?;`
- `export fn fieldIsOptional(field: FieldSpec): bool;`
- `export fn fieldIsSwitch(field: FieldSpec): bool;`
- `export fn formatSupportedArgs(allocator: std.mem.Allocator, fields: &[]FieldSpec): ![]u8;`
- `export fn deriveFromAttributes(allocator: std.mem.Allocator, spec: StructSpec): ![]u8;`
- `export fn parseAttributeBody(allocator: std.mem.Allocator, spec: StructSpec, body: &[]u8): ![]ParsedArg;`
- `export fn findArgValue(args: &[]ParsedArg, key: &[]u8): (&[]u8)?;`
- `export fn hasArg(args: &[]ParsedArg, key: &[]u8): bool;`
- `export fn tryFromAttributes(allocator: std.mem.Allocator, spec: StructSpec, attrs: &[]&[]u8): !([]ParsedArg)?;`
- `export fn fromAttributes(allocator: std.mem.Allocator, spec: StructSpec, attrs: &[]&[]u8): ![]ParsedArg;`
