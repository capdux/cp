[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# inherent

> Version: `1.0.14` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Attribute macro expander making trait impl methods callable inherently on Self without importing the trait (migrated from crates.io/inherent)

## Install & Import

```bash
cap add inherent
```

```cp
import { expandInherent } from "inherent";
```

## Core Exported API

- `export enum ReceiverKind`
- `export class MethodParam`
- `export class TraitMethod`
- `export class TraitImpl`
- `export fn expandInherent(allocator: std.mem.Allocator, trait_impl: TraitImpl): ![]u8;`
- `export fn formatForwardingMethod(allocator: std.mem.Allocator, trait_path: &[]u8, m: TraitMethod): ![]u8;`
- `export fn formatTraitImplMethod(allocator: std.mem.Allocator, m: TraitMethod): ![]u8;`
- `export fn appendMethodSignature(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), m: TraitMethod): !void;`
- `export fn formatImplHeader(allocator: std.mem.Allocator, generics: &[]u8, trait_path: (&[]u8)?, self_ty: &[]u8, where_clause: &[]u8): ![]u8;`
- `export fn validateEmptyArgs(raw_args: &[]u8): !void;`
