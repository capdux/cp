[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# prosemirror-changeset

> Version: `2.4.7` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

ProseMirror changeset computation, Myers token diffing, span merging, and word-boundary change simplification

## Install & Import

```bash
cap add prosemirror-changeset
```

```cp
import { createChangeSet } from "prosemirror-changeset";
```

## Core Exported API

- `export class RangePair`
- `export class TouchedRange`
- `export class ChangeSet`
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
## Upstream Source & License

- **Upstream**: `npm` (`prosemirror-changeset@2.4.7`) (https://code.haverbeke.berlin/prosemirror/prosemirror-changeset), License: MIT
