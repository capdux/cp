[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ena

> Version: `0.14.4` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Union-find (InPlaceUnificationTable, PersistentUnificationTable), SnapshotVec, UndoLogs, BitVector, and BitMatrix — 1:1 port of crates.io/ena

## Install & Import

```bash
cap add ena
```

```cp
import { u64sForBits } from "ena";
```

## Core Exported API

- `export trait UndoLogs`
- `export trait Snapshots`
- `export trait Rollback`
- `export class NoUndo`
- `export class UndoSnapshot`
- `export enum UndoLogKind`
- `export class UndoLogEntry`
- `export class VecLog`
- `export class SnapshotVecSnapshot`
- `export trait SnapshotVecDelegate`
- `export class SnapshotVec`
- `export class BitVectorIter`
- `export class BitVector`
- `export class BitMatrix`
- `export trait UnifyKey`
- `export trait UnifyValue`
- `export trait EqUnifyValue`
- `export class NoError`
- `export class UnitKey`
- `export class IntKey`
- `export class KeyRange`
- `export class VarValue`
- `export class UnifyVal`
- `export class UnifyResult`
- `export class KeyValuePair`
- `export fn u64sForBits(elements: usize): usize;`
- `export fn bitWordIndex(bit: usize): usize;`
- `export fn bitWordMask(bit: usize): u64;`
- `export fn trailingZerosU64(v: u64): usize;`
- `export fn popcountU64(v: u64): usize;`
- `export fn mergeUnifyValues(policy: MergePolicy, a: UnifyVal, b: UnifyVal): MergeOutcome;`
- See [src/index.d.cp](./src/index.d.cp) for full signatures.

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`ena@0.14.4`) (https://github.com/rust-lang/ena), License: MIT OR Apache-2.0
