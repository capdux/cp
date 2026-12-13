[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# string-enum

> Version: `2.0.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Derive as_str(), FromStr, Display, Debug, and serde Serialize/Deserialize for string-backed enums with alias support (migrated from crates.io/string_enum)

## Install & Import

```bash
cap add string-enum
```

```cp
import { extractDocStrValue } from "string-enum";
```

## Core Exported API

- `export class StringVariant`
- `export class StringEnumSpec`
- `export fn extractDocStrValue(doc_lines: &[]&[]u8): !&[]u8;`
- `export fn generateAsStr(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;`
- `export fn generateFromStr(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;`
- `export fn generateFmtImpl(allocator: std.mem.Allocator, spec: StringEnumSpec, trait_path: &[]u8): ![]u8;`
- `export fn generateSerdeSerialize(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;`
- `export fn generateSerdeDeserialize(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;`
- `export fn deriveStringEnum(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;`
- `export fn formatExpectedValues(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;`
- `export fn totalMatchableStrings(spec: StringEnumSpec): usize;`
- `export fn isValidString(spec: StringEnumSpec, input: &[]u8): bool;`
- `export fn formatDebug(allocator: std.mem.Allocator, spec: StringEnumSpec, index: usize): ![]u8;`
- `export fn generateTryFromStr(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;`
- `export fn generateIntoStaticStr(allocator: std.mem.Allocator, spec: StringEnumSpec): ![]u8;`
- `export fn primaryValueForIdent(spec: StringEnumSpec, ident: &[]u8): (&[]u8)?;`
- `export fn hasDuplicateStrings(spec: StringEnumSpec): bool;`
