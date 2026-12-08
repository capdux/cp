import { isAlnum } from "cap:ascii";
import { Span, SpanList, Change, ChangeList, changePush, changeLenA, changeLenB, spanListJoin, spanListPush, defaultCombine } from "./change";

pub const MAX_SIMPLIFY_DISTANCE: usize = 30;

pub fn isLetter(code: u8): bool {
    return isAlnum(code) || code == '_';
}

pub fn simplifyChanges(changes: ChangeList, doc: string): ChangeList {
    let result = ChangeList {};
    let i: usize = 0;
    while (i < changes.len) : (i += 1) {
        let end = changes.items[i].toB;
        const start = i;
        while (i + 1 < changes.len && changes.items[i + 1].fromB <= end + MAX_SIMPLIFY_DISTANCE) {
            i += 1;
            end = changes.items[i].toB;
        }
        simplifyAdjacentChanges(changes, start, i + 1, doc, &result);
    }
    return result;
}

fn simplifyAdjacentChanges(changes: ChangeList, fromIdx: usize, toIdx: usize, doc: string, target: *ChangeList) {
    const start: usize = if (changes.items[fromIdx].fromB > MAX_SIMPLIFY_DISTANCE) changes.items[fromIdx].fromB - MAX_SIMPLIFY_DISTANCE else 0;
    const endRaw = changes.items[toIdx - 1].toB + MAX_SIMPLIFY_DISTANCE;
    const end: usize = if (endRaw < doc.len) endRaw else doc.len;

    let i = fromIdx;
    while (i < toIdx) : (i += 1) {
        const startI = i;
        let last = changes.items[i];
        let deleted = changeLenA(last);
        let inserted = changeLenB(last);

        while (i + 1 < toIdx) {
            const next = changes.items[i + 1];
            let boundary = false;
            let prevLetter = if (last.toB == end || last.toB == 0) false else isLetter(doc[last.toB - 1]);
            let pos = last.toB;
            while (!boundary && pos < next.fromB) : (pos += 1) {
                const nextLetter = if (pos >= end) false else isLetter(doc[pos]);
                if ((!prevLetter || !nextLetter) && pos != changes.items[startI].fromB) boundary = true;
                prevLetter = nextLetter;
            }
            if (boundary) break;
            deleted += changeLenA(next);
            inserted += changeLenB(next);
            last = next;
            i += 1;
        }

        if (inserted > 0 && deleted > 0 && !(inserted == 1 && deleted == 1)) {
            let fromB = changes.items[startI].fromB;
            let toB = changes.items[i].toB;
            if (fromB < end && isLetter(doc[fromB])) {
                while (fromB > start && isLetter(doc[fromB - 1])) { fromB -= 1; }
            }
            if (toB > start && toB <= doc.len && isLetter(doc[toB - 1])) {
                while (toB < end && isLetter(doc[toB])) { toB += 1; }
            }
            const joined = fillChange(changes, startI, i + 1, fromB, toB);
            if (target.len > 0 && target.items[target.len - 1].toA == joined.fromA) {
                let prev = target.items[target.len - 1];
                prev.toA = joined.toA;
                prev.toB = joined.toB;
                prev.deleted = spanListJoin(prev.deleted, joined.deleted, defaultCombine);
                prev.inserted = spanListJoin(prev.inserted, joined.inserted, defaultCombine);
                target.items[target.len - 1] = prev;
            } else {
                changePush(target, joined);
            }
        } else {
            let j = startI;
            while (j <= i) : (j += 1) { changePush(target, changes.items[j]); }
        }
    }
}

fn fillChange(changes: ChangeList, startI: usize, endI: usize, fromB: usize, toB: usize): Change {
    const first = changes.items[startI];
    const last = changes.items[endI - 1];
    const fromA = first.fromA - (first.fromB - fromB);
    const toA = last.toA + (toB - last.toB);
    let deleted = SpanList {};
    let inserted = SpanList {};
    let delData: i64 = if (first.deleted.len > 0) first.deleted.items[0].data else (if (first.inserted.len > 0) first.inserted.items[0].data else 0);
    let insData: i64 = if (first.inserted.len > 0) first.inserted.items[0].data else (if (first.deleted.len > 0) first.deleted.items[0].data else 0);

    let posA = fromA;
    let posB = fromB;
    let idx = startI;
    while (true) : (idx += 1) {
        const hasNext = idx < endI;
        const endA = if (hasNext) changes.items[idx].fromA else toA;
        const endB = if (hasNext) changes.items[idx].fromB else toB;
        if (endA > posA) {
            let tmp = SpanList {};
            spanListPush(&tmp, Span { length: endA - posA, data: delData });
            deleted = spanListJoin(deleted, tmp, defaultCombine);
        }
        if (endB > posB) {
            let tmp = SpanList {};
            spanListPush(&tmp, Span { length: endB - posB, data: insData });
            inserted = spanListJoin(inserted, tmp, defaultCombine);
        }
        if (!hasNext) break;
        const next = changes.items[idx];
        deleted = spanListJoin(deleted, next.deleted, defaultCombine);
        inserted = spanListJoin(inserted, next.inserted, defaultCombine);
        if (deleted.len > 0) delData = deleted.items[deleted.len - 1].data;
        if (inserted.len > 0) insData = inserted.items[inserted.len - 1].data;
        posA = next.toA;
        posB = next.toB;
    }
    return Change { fromA: fromA, toA: toA, fromB: fromB, toB: toB, deleted: deleted, inserted: inserted };
}
