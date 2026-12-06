# ena@0.14.4 (Agent Quickref)

> Union-find (InPlaceUnificationTable, PersistentUnificationTable), SnapshotVec, UndoLogs, BitVector, and BitMatrix — 1:1 port of crates.io/ena | License: MIT OR Apache-2.0
> Import: `import { ... } from "ena";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum UndoLogKind`
- `export enum MergePolicy`
- `export enum RootOrderPolicy`

## Functions
- `export fn u64sForBits(elements: usize): usize;`
- `export fn bitWordIndex(bit: usize): usize;`
- `export fn bitWordMask(bit: usize): u64;`
- `export fn trailingZerosU64(v: u64): usize;`
- `export fn popcountU64(v: u64): usize;`
- `export fn mergeUnifyValues(policy: MergePolicy, a: UnifyVal, b: UnifyVal): MergeOutcome;`
