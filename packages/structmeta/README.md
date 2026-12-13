[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# structmeta

> Version: `0.4.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Parse Rust attribute arguments into typed structs (Flag, NameValue, NameArgs, Name, ToTokens delimiter groups) (migrated from crates.io/structmeta)

## Install & Import

```bash
cap add structmeta
```

```cp
import { renderToTokens } from "structmeta";
```

## Core Exported API

- `export class TokenField`
- `export class FieldSchema`
- `export class StructMetaSchema`
- `export fn renderToTokens(allocator: std.mem.Allocator, fields: &[]TokenField): ![]u8;`
- `export fn needsSpaceBefore(prev: u8): bool;`
- `export fn needsSpaceBetween(prev: u8, next: u8): bool;`
- `export fn extractAttributeInner(attr_src: &[]u8): !&[]u8;`
- `export fn formatMetaArgs(allocator: std.mem.Allocator, args: MetaArgs): ![]u8;`
- `export fn countFlags(args: MetaArgs): usize;`
- `export fn countNameValues(args: MetaArgs): usize;`
- `export fn countNameArgs(args: MetaArgs): usize;`
- `export fn parseAttribute(allocator: std.mem.Allocator, attr_src: &[]u8): !MetaArgs;`
- `export fn generateToTokensImpl(allocator: std.mem.Allocator, struct_name: &[]u8, field_names: &[]&[]u8): ![]u8;`
- `export fn generateParseSkeleton(allocator: std.mem.Allocator, struct_name: &[]u8): ![]u8;`
- `export fn parseNestedArgs(allocator: std.mem.Allocator, args: MetaArgs, key: &[]u8): !MetaArgs?;`
- `export fn getRequiredPositionalString(args: MetaArgs, index: usize): !&[]u8;`
- `export fn getRequiredPositionalInt(args: MetaArgs, index: usize): !i64;`
- `export fn hasParameter(args: MetaArgs, key: &[]u8): bool;`
- `export fn isEmptyArgs(args: MetaArgs): bool;`
- `export fn formatError(err_code: StructMetaError): &[]u8;`
- `export fn extractAttributeName(attr_src: &[]u8): !&[]u8;`
- `export fn getNameOrValue(args: MetaArgs, key: &[]u8): !Name([]const u8)?;`
- `export fn formatFullAttribute(allocator: std.mem.Allocator, attr_name: &[]u8, args: MetaArgs): ![]u8;`
- `export fn validateTokenFields(fields: &[]TokenField): bool;`
- `export fn collectPositionals(allocator: std.mem.Allocator, args: MetaArgs): !std.ArrayListUnmanaged(ParsedArg);`
- `export fn collectNamed(allocator: std.mem.Allocator, args: MetaArgs): !std.ArrayListUnmanaged(ParsedArg);`
- `export fn isEnabled(args: MetaArgs, key: &[]u8): bool;`
- `export fn schemaHasField(schema: StructMetaSchema, field_name: &[]u8): bool;`
- `export fn schemaRequiredCount(schema: StructMetaSchema): usize;`
- `export fn schemaDefaultFor(schema: StructMetaSchema, field_name: &[]u8): (&[]u8)?;`
- `export fn parseNameArgsList(allocator: std.mem.Allocator, args: MetaArgs, key: &[]u8): !std.ArrayListUnmanaged([]const u8);`
- `export fn formatSpan(allocator: std.mem.Allocator, sp: Span): ![]u8;`
- `export fn hasPositionals(args: MetaArgs): bool;`
- `export fn namedCount(args: MetaArgs): usize;`
- `export fn getStringOr(args: MetaArgs, key: &[]u8, fallback: &[]u8): !&[]u8;`
- `export fn getIntOr(args: MetaArgs, key: &[]u8, fallback: i64): !i64;`
- `export fn getBoolOr(args: MetaArgs, key: &[]u8, fallback: bool): !bool;`
- `export fn sameArgKey(a: ParsedArg, b: ParsedArg): bool;`
- `export fn countKeyOccurrences(args: MetaArgs, key: &[]u8): usize;`
- `export fn isMarkerAttribute(attr_src: &[]u8): bool;`
- `export fn wrapAttribute(allocator: std.mem.Allocator, name: &[]u8, inner: &[]u8): ![]u8;`
- `export fn getIdentValue(args: MetaArgs, key: &[]u8): !(&[]u8)?;`
- `export fn hasDelimiterGroups(fields: &[]TokenField): bool;`
- See [src/index.d.cp](./src/index.d.cp) for full signatures.
