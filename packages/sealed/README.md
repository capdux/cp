[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sealed

> Version: `0.7.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Sealed trait pattern attribute expander (#[sealed], #[sealed(erase)], #[sealed(pub(crate))]) (migrated from crates.io/sealed)

## Install & Import

```bash
cap add sealed
```

```cp
import { sealModuleName } from "sealed";
```

## Core Exported API

- `export enum SealVisibility`
- `export class TraitArguments`
- `export class TraitDecl`
- `export class ImplDecl`
- `export fn sealModuleName(allocator: std.mem.Allocator, trait_ident: &[]u8): ![]u8;`
- `export fn expandSealedTrait(allocator: std.mem.Allocator, decl: TraitDecl, args: TraitArguments): ![]u8;`
- `export fn expandSealedImpl(allocator: std.mem.Allocator, decl: ImplDecl): ![]u8;`
- `export fn lastDoubleColon(s: &[]u8): usize?;`
- `export fn findTopLevelComma(s: &[]u8, start: usize): usize?;`
