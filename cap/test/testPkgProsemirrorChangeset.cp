import {
    Span,
    SpanList,
    Change,
    ChangeList,
    StepMap,
    spanListPush,
    spanListSlice,
    spanListJoin,
    spanListLen,
    defaultCombine,
    changePush,
    changeLenA,
    changeLenB,
    mergeChanges,
    stepMapSingle,
    computeDiff,
    simplifyChanges,
    createChangeSet,
    addSteps,
    mapChangeSetData,
    changedRange,
} from "prosemirror-changeset";

fn doubleData(s: Span): i64 { return s.data * 2; }

fn main(): !void {
    // 1. Span slice & join
    let s1 = SpanList {};
    spanListPush(&s1, Span { length: 3, data: 1 });
    spanListPush(&s1, Span { length: 4, data: 2 });
    if (spanListLen(s1) != 7) return error.BadSpanLen;

    const sliced = spanListSlice(s1, 2, 5);
    if (sliced.len != 2 || sliced.items[0].length != 1 || sliced.items[1].length != 2) return error.BadSpanSlice;

    let s2 = SpanList {};
    spanListPush(&s2, Span { length: 2, data: 2 });
    const joined = spanListJoin(s1, s2, defaultCombine);
    if (joined.len != 2 || joined.items[1].length != 6) return error.BadSpanJoin;

    // 2. ChangeSet addSteps + Myers diff minimization
    let set = createChangeSet("hello world", null, ChangeList {});
    const m1: [1]StepMap = [stepMapSingle(6, 5, 5)];
    const d1: [1]i64 = [1];
    set = addSteps(set, "hello brave", &m1, &d1);
    if (set.changes.len == 0) return error.ExpectedChanges;
    // 'world' -> 'brave' has 'r' matching or full replacement; verify spans valid
    const ch0 = set.changes.items[0];
    if (ch0.fromA < 6 || ch0.toB > 11) return error.BadDiffBounds;

    // Undo back to original 'hello world' -> Myers diff should cancel out completely!
    const m2: [1]StepMap = [stepMapSingle(6, 5, 5)];
    const d2: [1]i64 = [2];
    const undone = addSteps(set, "hello world", &m2, &d2);
    if (undone.changes.len != 0) return error.ExpectedUndoEmpty;

    // 3. mapChangeSetData
    const mapped = mapChangeSetData(set, doubleData);
    if (mapped.changes.items[0].inserted.items[0].data != 2) return error.BadMappedData;

    // 4. changedRange
    const emptySet = createChangeSet("hello world", null, ChangeList {});
    const cr = changedRange(emptySet, set, &m1);
    if (cr == null) return error.ExpectedChangedRange;
    if (cr.?.from > 6 || cr.?.to < 11) return error.BadChangedRangeBounds;

    // 5. simplifyChanges expands partial word replacement to full word
    let wordChanges = ChangeList {};
    let del = SpanList {};
    spanListPush(&del, Span { length: 2, data: 1 });
    let ins = SpanList {};
    spanListPush(&ins, Span { length: 2, data: 1 });
    changePush(&wordChanges, Change { fromA: 1, toA: 3, fromB: 1, toB: 3, deleted: del, inserted: ins });
    const simp = simplifyChanges(wordChanges, "testing here");
    if (simp.len != 1) return error.BadSimplifyLen;
    if (simp.items[0].fromB != 0 || simp.items[0].toB != 7) return error.BadWordExpansion;

    // 6. Direct mergeChanges
    let xList = ChangeList {};
    changePush(&xList, Change { fromA: 0, toA: 2, fromB: 0, toB: 3, deleted: del, inserted: ins });
    let yList = ChangeList {};
    changePush(&yList, Change { fromA: 5, toA: 6, fromB: 5, toB: 7, deleted: del, inserted: ins });
    const merged = mergeChanges(xList, yList, defaultCombine);
    if (merged.len != 2 || merged.items[1].fromA != 4 || merged.items[1].toA != 5) return error.BadMergeOffset;

    // 7. Direct computeDiff
    let fullDel = SpanList {};
    spanListPush(&fullDel, Span { length: 7, data: 1 });
    let fullIns = SpanList {};
    spanListPush(&fullIns, Span { length: 7, data: 1 });
    const diffRes = computeDiff("ab_cd_ef", "ab_XY_ef", Change { fromA: 0, toA: 8, fromB: 0, toB: 8, deleted: fullDel, inserted: fullIns });
    if (diffRes.len != 1 || diffRes.items[0].fromA != 3 || diffRes.items[0].toA != 5) return error.BadDirectDiff;
    if (changeLenA(diffRes.items[0]) != 2 || changeLenB(diffRes.items[0]) != 2) return error.BadDirectDiffLen;
}
