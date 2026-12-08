// Source: npm/prosemirror-changeset@2.4.7 (https://code.haverbeke.berlin/prosemirror/prosemirror-changeset, MIT) | Upstream LOC: 703 -> CP LOC: 750 (106.7%)
export {
    MAX_SPANS,
    MAX_CHANGES,
    MAX_STEP_RANGES,
    Span,
    SpanList,
    spanCut,
    spanListLen,
    spanListPush,
    spanListSlice,
    defaultCombine,
    spanListJoin,
    Change,
    ChangeList,
    changePush,
    changeLenA,
    changeLenB,
    changeSlice,
    mergeChanges,
    StepRange,
    StepMap,
    stepMapSingle,
    stepMapInvert,
    stepMapPos,
} from "./change";
export { MAX_DIFF_TOKENS, MAX_DIFF_STEPS, minUnchanged, computeDiff, diffBytes } from "./diff";
export { MAX_SIMPLIFY_DISTANCE, isLetter, simplifyChanges } from "./simplify";

import {
    Span,
    SpanList,
    Change,
    ChangeList,
    StepMap,
    spanListPush,
    defaultCombine,
    changePush,
    mergeChanges,
    stepMapInvert,
    stepMapPos,
} from "./change";
import { computeDiff } from "./diff";

pub struct RangePair {
    from: usize = 0,
    to: usize = 0,
}

pub struct TouchedRange {
    fromA: usize = 0,
    toA: usize = 0,
    fromB: usize = 0,
    toB: usize = 0,
}

pub struct ChangeSet {
    startDoc: string = "",
    combine: *const fn (a: i64, b: i64) i64? = defaultCombine,
    changes: ChangeList = ChangeList {},
}

pub fn createChangeSet(doc: string, combine: (*const fn (a: i64, b: i64) i64?)?, initial: ChangeList): ChangeSet {
    return ChangeSet {
        startDoc: doc,
        combine: combine orelse defaultCombine,
        changes: initial,
    };
}

fn mergeAll(ranges: ChangeList, combine: *const fn (a: i64, b: i64) i64?, start: usize, end: usize): ChangeList {
    if (end <= start) return ChangeList {};
    if (end == start + 1) {
        let single = ChangeList {};
        changePush(&single, ranges.items[start]);
        return single;
    }
    const mid = (start + end) / 2;
    return mergeChanges(mergeAll(ranges, combine, start, mid), mergeAll(ranges, combine, mid, end), combine);
}

fn touchesNew(ch: Change, newChanges: ChangeList): bool {
    let i: usize = 0;
    while (i < newChanges.len) : (i += 1) {
        if (newChanges.items[i].toB > ch.fromB && newChanges.items[i].fromB < ch.toB) return true;
    }
    return false;
}

pub fn addSteps(set: ChangeSet, newDoc: string, maps: []const StepMap, data: []const i64): ChangeSet {
    let stepChanges = ChangeList {};
    let i: usize = 0;
    while (i < maps.len) : (i += 1) {
        const d: i64 = if (i < data.len) data[i] else (if (data.len > 0) data[0] else 0);
        let off: i64 = 0;
        let j: usize = 0;
        while (j < maps[i].len) : (j += 1) {
            const r = maps[i].ranges[j];
            let del = SpanList {};
            let ins = SpanList {};
            if (r.toA > r.fromA) spanListPush(&del, Span { length: r.toA - r.fromA, data: d });
            if (r.toB > r.fromB) spanListPush(&ins, Span { length: r.toB - r.fromB, data: d });
            const fA = ((r.fromA as i64) + off) as usize;
            const tA = ((r.toA as i64) + off) as usize;
            changePush(&stepChanges, Change {
                fromA: fA, toA: tA, fromB: r.fromB, toB: r.toB,
                deleted: del, inserted: ins,
            });
            off = ((r.toB - r.fromB) as i64) - ((r.toA - r.fromA) as i64);
        }
    }
    if (stepChanges.len == 0) return set;

    const newChanges = mergeAll(stepChanges, set.combine, 0, stepChanges.len);
    const merged = mergeChanges(set.changes, newChanges, set.combine);
    let updated = ChangeList {};

    let k: usize = 0;
    while (k < merged.len) : (k += 1) {
        const ch = merged.items[k];
        if (ch.fromA == ch.toA || ch.fromB == ch.toB || !touchesNew(ch, newChanges)) {
            changePush(&updated, ch);
            continue;
        }
        const diff = computeDiff(set.startDoc, newDoc, ch);
        if (diff.len == 1 && diff.items[0].fromB == ch.fromB && diff.items[0].toB == ch.toB) {
            changePush(&updated, ch);
        } else {
            let dIdx: usize = 0;
            while (dIdx < diff.len) : (dIdx += 1) { changePush(&updated, diff.items[dIdx]); }
        }
    }
    return ChangeSet { startDoc: set.startDoc, combine: set.combine, changes: updated };
}

pub fn mapChangeSetData(set: ChangeSet, mapper: *const fn (s: Span) i64): ChangeSet {
    let next = ChangeList {};
    let i: usize = 0;
    while (i < set.changes.len) : (i += 1) {
        let ch = set.changes.items[i];
        let j: usize = 0;
        while (j < ch.deleted.len) : (j += 1) { ch.deleted.items[j].data = mapper(ch.deleted.items[j]); }
        j = 0;
        while (j < ch.inserted.len) : (j += 1) { ch.inserted.items[j].data = mapper(ch.inserted.items[j]); }
        changePush(&next, ch);
    }
    return ChangeSet { startDoc: set.startDoc, combine: set.combine, changes: next };
}

fn sameSpans(a: SpanList, b: SpanList): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a.items[i].length != b.items[i].length || a.items[i].data != b.items[i].data) return false;
    }
    return true;
}

fn endRange(maps: []const StepMap): RangePair? {
    const inf: usize = 200000000;
    let lo = inf;
    let hi: usize = 0;
    let found = false;
    let i: usize = 0;
    while (i < maps.len) : (i += 1) {
        if (found) {
            lo = stepMapPos(maps[i], lo, -1);
            hi = stepMapPos(maps[i], hi, 1);
        }
        let j: usize = 0;
        while (j < maps[i].len) : (j += 1) {
            const r = maps[i].ranges[j];
            if (!found || r.fromB < lo) lo = r.fromB;
            if (!found || r.toB > hi) hi = r.toB;
            found = true;
        }
    }
    if (!found) return null;
    return RangePair { from: lo, to: hi };
}

pub fn touchedRange(maps: []const StepMap): TouchedRange? {
    const b = endRange(maps) orelse return null;
    let invMaps: [32]StepMap = [StepMap {}; 32];
    const n = if (maps.len > 32) 32 else maps.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { invMaps[i] = stepMapInvert(maps[n - 1 - i]); }
    const a = endRange(invMaps[0..n]) orelse return null;
    return TouchedRange { fromA: a.from, toA: a.to, fromB: b.from, toB: b.to };
}

pub fn changedRange(a: ChangeSet, b: ChangeSet, maps: []const StepMap): RangePair? {
    const touched = if (maps.len > 0) touchedRange(maps) else null;
    const moved: i64 = if (t := touched) (((t.toB - t.fromB) as i64) - ((t.toA - t.fromA) as i64)) else 0;
    const inf: usize = 200000000;
    let lo = if (t := touched) t.fromB else inf;
    let hi = if (t := touched) t.toB else 0;
    let hasRange = touched != null;

    let iA: usize = 0;
    let iB: usize = 0;
    while (iA < a.changes.len || iB < b.changes.len) {
        const hasA = iA < a.changes.len;
        const hasB = iB < b.changes.len;
        const mFromA = if (hasA) (if (t := touched) (if (a.changes.items[iA].fromB <= t.fromA) a.changes.items[iA].fromB else (((a.changes.items[iA].fromB as i64) + moved) as usize)) else a.changes.items[iA].fromB) else 0;
        const mToA = if (hasA) (if (t := touched) (if (a.changes.items[iA].toB <= t.fromA) a.changes.items[iA].toB else (((a.changes.items[iA].toB as i64) + moved) as usize)) else a.changes.items[iA].toB) else 0;

        if (hasA && hasB && mFromA == b.changes.items[iB].fromB && mToA == b.changes.items[iB].toB &&
            sameSpans(a.changes.items[iA].deleted, b.changes.items[iB].deleted) &&
            sameSpans(a.changes.items[iA].inserted, b.changes.items[iB].inserted))
        {
            iA += 1;
            iB += 1;
        } else if (hasB && (!hasA || mFromA >= b.changes.items[iB].fromB)) {
            if (!hasRange || b.changes.items[iB].fromB < lo) lo = b.changes.items[iB].fromB;
            if (!hasRange || b.changes.items[iB].toB > hi) hi = b.changes.items[iB].toB;
            hasRange = true;
            iB += 1;
        } else {
            if (!hasRange || mFromA < lo) lo = mFromA;
            if (!hasRange || mToA > hi) hi = mToA;
            hasRange = true;
            iA += 1;
        }
    }
    if (!hasRange || lo > hi) return null;
    return RangePair { from: lo, to: hi };
}
