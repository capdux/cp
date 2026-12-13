[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ast-node

> Version: `8.0.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

SWC AST node derive and attribute macro expanders (Spanned, DeserializeEnum, Encode, Decode, ast_node, ast_serde) (CP port of crates.io/ast_node)

## Install & Import

```bash
cap add ast-node
```

```cp
import { expandAstNodeStructImpl } from "ast-node";
```

## Core Exported API

- `export class AstNodeArgs`
- `export class EnumAstNodeOptions`
- `export fn expandAstNodeStructImpl(allocator: std.mem.Allocator, args: AstNodeArgs, input: DeriveInput): ![]u8;`
- `export fn expandAstSerde(allocator: std.mem.Allocator, raw_args: &[]u8, input: DeriveInput, item_source: &[]u8): ![]u8;`
- `export fn expandAstNode(allocator: std.mem.Allocator, raw_args: &[]u8, input: DeriveInput, item_source: &[]u8): ![]u8;`
