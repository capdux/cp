[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# graphql-tag

> Version: `2.12.7` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

GraphQL query template tag with document caching, fragment deduplication, and loader query extraction.

## Install & Import

```bash
cap add graphql-tag
```

```cp
import { isNormSep } from "graphql-tag";
```

## Core Exported API

- `export class DefinitionNode`
- `export class DocumentNode`
- `export class GqlTagContext`
- `export fn isNormSep(c: u8): bool;`
- `export fn normalize(allocator: std.mem.Allocator, src: &[]u8): ![]u8;`
- `export fn extractImports(allocator: std.mem.Allocator, source: &[]u8): ![]&[]u8;`
- `export fn containsStr(list: &[]&[]u8, needle: &[]u8): bool;`
- `export fn parseDefinitions(allocator: std.mem.Allocator, body: &[]u8): ![]DefinitionNode;`
