[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ena

> 版本：`0.14.4` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Union-find (InPlaceUnificationTable, PersistentUnificationTable), SnapshotVec, UndoLogs, BitVector, and BitMatrix — 1:1 port of crates.io/ena

## 安装与导入

```bash
cap add ena
```

```cp
import { u64sForBits } from "ena";
```

## 核心导出 API

- `export enum UndoLogKind`
- `export enum MergePolicy`
- `export enum RootOrderPolicy`
- `export fn u64sForBits(elements: usize): usize;`
- `export fn bitWordIndex(bit: usize): usize;`
- `export fn bitWordMask(bit: usize): u64;`
- `export fn trailingZerosU64(v: u64): usize;`
- `export fn popcountU64(v: u64): usize;`
- `export fn mergeUnifyValues(policy: MergePolicy, a: UnifyVal, b: UnifyVal): MergeOutcome;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`ena@0.14.4`)，许可证：MIT OR Apache-2.0
