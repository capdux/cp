# ouroboros@0.18.5 (Agent Quickref)

> Safe self-referencing struct runtime (AliasableBox, SelfCell) and #[self_referencing] borrow-graph validator & API generator (CP port of crates.io/ouroboros) | License: MIT OR Apache-2.0
> Import: `import { ... } from "ouroboros";` | Full types: `src/index.d.cp`

## Types & Constants
- `export class BorrowEdge`
- `export enum FieldRole`
- `export class SelfRefField`
- `export class SelfRefStructSpec`
- `export class FieldBorrowSummary`

## Functions
- `export fn AliasableBox(comptime T: type): type;`
- `export fn SelfCell(comptime Head: type, comptime Dependent: type): type;`
- `export fn validateBorrowGraph(allocator: std.mem.Allocator, spec: SelfRefStructSpec): ![]FieldBorrowSummary;`
- `export fn generateSelfReferencingApi(allocator: std.mem.Allocator, spec: SelfRefStructSpec): ![]u8;`
- `export fn isStdHeapPointerType(ty: &[]u8): bool;`
- `export fn parseBorrowsAttr(allocator: std.mem.Allocator, inner: &[]u8): ![]BorrowEdge;`
- `export fn countHeadFields(spec: SelfRefStructSpec): usize;`
