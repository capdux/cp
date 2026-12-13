[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# derive-new

> Version: `0.7.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

#[derive(new)] constructor generator for structs and enums with #[new(default|into|into_iter|value|visibility)] (CP port of crates.io/derive-new)

## Install & Import

```bash
cap add derive-new
```

```cp
import { extractNewParenBody } from "derive-new";
```

## Core Exported API

- `export enum FieldAttrKind`
- `export class FieldAttr`
- `export class NewOptions`
- `export enum FieldsKind`
- `export enum DataKind`
- `export class FieldDef`
- `export class VariantDef`
- `export class DeriveInput`
- `export class FieldExt`
- `export fn extractNewParenBody(raw_attr: &[]u8): (&[]u8)?;`
- `export fn unquoteStringLiteral(s: &[]u8): (&[]u8)?;`
- `export fn parseFieldAttr(attrs: &[]&[]u8): !FieldAttr;`
- `export fn isLintAttr(raw_attr: &[]u8): bool;`
- `export fn collectParentLintAttrs(allocator: std.mem.Allocator, attrs: &[]&[]u8): ![]&[]u8;`
- `export fn isPhantomDataType(ty: &[]u8): bool;`
- `export fn toSnakeCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn generateConstructorImpl(allocator: std.mem.Allocator, input: DeriveInput, fields_kind: FieldsKind, fields: &[]FieldDef, variant_name: (&[]u8)?, options: NewOptions): ![]u8;`
- `export fn deriveNew(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
