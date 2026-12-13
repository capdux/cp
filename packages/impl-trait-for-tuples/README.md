[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# impl-trait-for-tuples

> Version: `0.2.3` | License: `Apache-2.0/MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Attribute macro engine to implement traits for tuples in full-automatic and semi-automatic modes (CP port of crates.io/impl-trait-for-tuples)

## Install & Import

```bash
cap add impl-trait-for-tuples
```

```cp
import { implForTuplesFull } from "impl-trait-for-tuples";
```

## Core Exported API

- `export fn implForTuplesFull(allocator: std.mem.Allocator, args: &[]u8, def: TraitDef): ![]u8;`
- `export fn implForTuplesSemi(allocator: std.mem.Allocator, args: &[]u8, def: SemiImplDef): ![]u8;`
