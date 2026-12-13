[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ouroboros

> Version: `0.18.5` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Safe self-referencing struct runtime (AliasableBox, SelfCell) and #[self_referencing] borrow-graph validator & API generator (CP port of crates.io/ouroboros)

## Install & Import

```bash
cap add ouroboros
```

```cp
import { AliasableBox } from "ouroboros";
```

## Core Exported API

- `export class BorrowEdge`
- `export enum FieldRole`
- `export class SelfRefField`
- `export class SelfRefStructSpec`
- `export class FieldBorrowSummary`
- `export fn AliasableBox(comptime T: type): type;`
- `export fn SelfCell(comptime Head: type, comptime Dependent: type): type;`
- `export fn validateBorrowGraph(allocator: std.mem.Allocator, spec: SelfRefStructSpec): ![]FieldBorrowSummary;`
- `export fn generateSelfReferencingApi(allocator: std.mem.Allocator, spec: SelfRefStructSpec): ![]u8;`
- `export fn isStdHeapPointerType(ty: &[]u8): bool;`
- `export fn parseBorrowsAttr(allocator: std.mem.Allocator, inner: &[]u8): ![]BorrowEdge;`
- `export fn countHeadFields(spec: SelfRefStructSpec): usize;`
