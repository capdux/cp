[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ouroboros

> 版本：`0.18.5` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Safe self-referencing struct runtime (AliasableBox, SelfCell) and #[self_referencing] borrow-graph validator & API generator (CP port of crates.io/ouroboros)

## 安装与导入

```bash
cap add ouroboros
```

```cp
import { AliasableBox } from "ouroboros";
```

## 核心导出 API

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
