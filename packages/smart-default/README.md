[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# smart-default

> Version: `0.7.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Custom derive for SmartDefault generating impl Default with #[default = ...] field and enum variant attributes (CP port of crates.io/smart-default)

## Install & Import

```bash
cap add smart-default
```

```cp
import { isStrOrByteStrLiteral } from "smart-default";
```

## Core Exported API

- `export enum ConversionStrategy`
- `export enum DefaultAttrKind`
- `export class DefaultAttr`
- `export enum FieldsKind`
- `export class FieldDef`
- `export class VariantDef`
- `export enum DataKind`
- `export class DeriveInput`
- `export class FieldDefault`
- `export class BodyTokens`
- `export fn isStrOrByteStrLiteral(s: &[]u8): bool;`
- `export fn parseDefaultList(inner: &[]u8): !DefaultAttr;`
- `export fn parseAttribute(raw_attr: &[]u8): !DefaultAttr?;`
- `export fn findOnlyDefaultAttr(attrs: &[]&[]u8): !DefaultAttr?;`
- `export fn fieldDefaultExprAndDoc(allocator: std.mem.Allocator, field: FieldDef): !FieldDefault;`
- `export fn defaultBody(allocator: std.mem.Allocator, kind: FieldsKind, fields: &[]FieldDef): !BodyTokens;`
- `export fn deriveSmartDefault(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
