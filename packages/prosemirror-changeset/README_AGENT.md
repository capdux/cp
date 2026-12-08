# prosemirror-changeset@2.4.7 (Agent Quickref)

> ProseMirror changeset computation, Myers token diffing, span merging, and word-boundary change simplification | License: MIT
> Import: `import { ... } from "prosemirror-changeset";` | Full types: `src/index.d.cp`

## Functions
- `export fn createChangeSet(doc: string, combine: (&(i64, i64) => i64?)?, initial: ChangeList): ChangeSet;`
- `export fn mergeAll(ranges: ChangeList, combine: &(i64, i64) => i64?, start: usize, end: usize): ChangeList;`
- `export fn touchesNew(ch: Change, newChanges: ChangeList): bool;`
- `export fn addSteps(set: ChangeSet, newDoc: string, maps: &[]StepMap, data: &[]i64): ChangeSet;`
- `export fn mapChangeSetData(set: ChangeSet, mapper: &(Span) => i64): ChangeSet;`
- `export fn sameSpans(a: SpanList, b: SpanList): bool;`
- `export fn endRange(maps: &[]StepMap): RangePair?;`
- `export fn touchedRange(maps: &[]StepMap): TouchedRange?;`
- `export fn changedRange(a: ChangeSet, b: ChangeSet, maps: &[]StepMap): RangePair?;`
