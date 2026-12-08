// Type definitions for CP

import { Span, SpanList, Change, ChangeList, StepMap, spanListPush, defaultCombine, changePush, mergeChanges, stepMapInvert, stepMapPos } from "./change";
import { computeDiff } from "./diff";
export class RangePair {
    from: usize,
    to: usize,
}

export class TouchedRange {
    fromA: usize,
    toA: usize,
    fromB: usize,
    toB: usize,
}

export class ChangeSet {
    startDoc: string,
    combine: &(i64, i64) => i64?,
    changes: ChangeList,
}

export fn createChangeSet(doc: string, combine: (&(i64, i64) => i64?)?, initial: ChangeList): ChangeSet;
export fn mergeAll(ranges: ChangeList, combine: &(i64, i64) => i64?, start: usize, end: usize): ChangeList;
export fn touchesNew(ch: Change, newChanges: ChangeList): bool;
export fn addSteps(set: ChangeSet, newDoc: string, maps: &[]StepMap, data: &[]i64): ChangeSet;
export fn mapChangeSetData(set: ChangeSet, mapper: &(Span) => i64): ChangeSet;
export fn sameSpans(a: SpanList, b: SpanList): bool;
export fn endRange(maps: &[]StepMap): RangePair?;
export fn touchedRange(maps: &[]StepMap): TouchedRange?;
export fn changedRange(a: ChangeSet, b: ChangeSet, maps: &[]StepMap): RangePair?;
