[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# prosemirror-changeset

> 版本：`2.4.7` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

ProseMirror changeset computation, Myers token diffing, span merging, and word-boundary change simplification

## 安装与导入

```bash
cap add prosemirror-changeset
```

```cp
import { createChangeSet } from "prosemirror-changeset";
```

## 核心导出 API

- `export fn createChangeSet(doc: string, combine: (&(i64, i64) => i64?)?, initial: ChangeList): ChangeSet;`
- `export fn mergeAll(ranges: ChangeList, combine: &(i64, i64) => i64?, start: usize, end: usize): ChangeList;`
- `export fn touchesNew(ch: Change, newChanges: ChangeList): bool;`
- `export fn addSteps(set: ChangeSet, newDoc: string, maps: &[]StepMap, data: &[]i64): ChangeSet;`
- `export fn mapChangeSetData(set: ChangeSet, mapper: &(Span) => i64): ChangeSet;`
- `export fn sameSpans(a: SpanList, b: SpanList): bool;`
- `export fn endRange(maps: &[]StepMap): RangePair?;`
- `export fn touchedRange(maps: &[]StepMap): TouchedRange?;`
- `export fn changedRange(a: ChangeSet, b: ChangeSet, maps: &[]StepMap): RangePair?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`prosemirror-changeset@2.4.7`)，许可证：MIT
