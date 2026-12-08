const std = @import("std");

pub const MAX_SPANS: usize = 32;
pub const MAX_CHANGES: usize = 64;
pub const MAX_STEP_RANGES: usize = 32;

pub struct Span {
    length: usize = 0,
    data: i64 = 0,
}

pub struct SpanList {
    items: [MAX_SPANS]Span = [Span {}; MAX_SPANS],
    len: usize = 0,
}

pub fn spanCut(s: Span, length: usize): Span {
    return if (length == s.length) s else Span { length: length, data: s.data };
}

pub fn spanListLen(list: SpanList): usize {
    let total: usize = 0;
    let i: usize = 0;
    while (i < list.len) : (i += 1) { total += list.items[i].length; }
    return total;
}

pub fn spanListPush(list: *SpanList, s: Span) {
    if (s.length == 0 || list.len >= MAX_SPANS) return;
    list.items[list.len] = s;
    list.len += 1;
}

pub fn spanListSlice(spans: SpanList, fromPos: usize, toPos: usize): SpanList {
    if (fromPos >= toPos) return SpanList {};
    if (fromPos == 0 && toPos == spanListLen(spans)) return spans;
    let res = SpanList {};
    let i: usize = 0;
    let off: usize = 0;
    while (i < spans.len && off < toPos) : (i += 1) {
        const sp = spans.items[i];
        const end = off + sp.length;
        const lo = if (fromPos > off) fromPos else off;
        const hi = if (toPos < end) toPos else end;
        if (hi > lo) spanListPush(&res, spanCut(sp, hi - lo));
        off = end;
    }
    return res;
}

pub fn defaultCombine(a: i64, b: i64): i64? {
    return if (a == b) a else null;
}

pub fn spanListJoin(a: SpanList, b: SpanList, combine: *const fn (a: i64, b: i64) i64?): SpanList {
    if (a.len == 0) return b;
    if (b.len == 0) return a;
    let res = SpanList { items: a.items, len: a.len };
    if (combined := combine(res.items[res.len - 1].data, b.items[0].data)) {
        res.items[res.len - 1] = Span {
            length: res.items[res.len - 1].length + b.items[0].length,
            data: combined,
        };
        let i: usize = 1;
        while (i < b.len) : (i += 1) { spanListPush(&res, b.items[i]); }
        return res;
    }
    let i: usize = 0;
    while (i < b.len) : (i += 1) { spanListPush(&res, b.items[i]); }
    return res;
}

pub struct Change {
    fromA: usize = 0,
    toA: usize = 0,
    fromB: usize = 0,
    toB: usize = 0,
    deleted: SpanList = SpanList {},
    inserted: SpanList = SpanList {},
}

pub struct ChangeList {
    items: [MAX_CHANGES]Change = [Change {}; MAX_CHANGES],
    len: usize = 0,
}

pub fn changePush(list: *ChangeList, ch: Change) {
    if (list.len < MAX_CHANGES) {
        list.items[list.len] = ch;
        list.len += 1;
    }
}

pub fn changeLenA(ch: Change): usize { return ch.toA - ch.fromA; }
pub fn changeLenB(ch: Change): usize { return ch.toB - ch.fromB; }

pub fn changeSlice(ch: Change, startA: usize, endA: usize, startB: usize, endB: usize): Change {
    if (startA == 0 && startB == 0 && endA == changeLenA(ch) && endB == changeLenB(ch)) return ch;
    return Change {
        fromA: ch.fromA + startA,
        toA: ch.fromA + endA,
        fromB: ch.fromB + startB,
        toB: ch.fromB + endB,
        deleted: spanListSlice(ch.deleted, startA, endA),
        inserted: spanListSlice(ch.inserted, startB, endB),
    };
}

fn shiftOffset(prev: Change): i64 {
    return (prev.toB as i64) - (prev.toA as i64);
}

fn addOffset(val: usize, off: i64): usize {
    const res = (val as i64) + off;
    return if (res < 0) 0 else (res as usize);
}

pub fn mergeChanges(x: ChangeList, y: ChangeList, combine: *const fn (a: i64, b: i64) i64?): ChangeList {
    if (x.len == 0) return y;
    if (y.len == 0) return x;
    let result = ChangeList {};
    let iX: usize = 0;
    let iY: usize = 0;

    while (iX < x.len || iY < y.len) {
        const hasX = iX < x.len;
        const hasY = iY < y.len;
        if (hasX && (!hasY || x.items[iX].toB < y.items[iY].fromA)) {
            const curX = x.items[iX];
            const off: i64 = if (iY > 0) shiftOffset(y.items[iY - 1]) else 0;
            if (off == 0) {
                changePush(&result, curX);
            } else {
                changePush(&result, Change {
                    fromA: curX.fromA,
                    toA: curX.toA,
                    fromB: addOffset(curX.fromB, off),
                    toB: addOffset(curX.toB, off),
                    deleted: curX.deleted,
                    inserted: curX.inserted,
                });
            }
            iX += 1;
        } else if (hasY && (!hasX || y.items[iY].toA < x.items[iX].fromB)) {
            const curY = y.items[iY];
            const off: i64 = if (iX > 0) shiftOffset(x.items[iX - 1]) else 0;
            if (off == 0) {
                changePush(&result, curY);
            } else {
                changePush(&result, Change {
                    fromA: addOffset(curY.fromA, -off),
                    toA: addOffset(curY.toA, -off),
                    fromB: curY.fromB,
                    toB: curY.toB,
                    deleted: curY.deleted,
                    inserted: curY.inserted,
                });
            }
            iY += 1;
        } else {
            const cX0 = x.items[iX];
            const cY0 = y.items[iY];
            let pos = if (cX0.fromB < cY0.fromA) cX0.fromB else cY0.fromA;
            const offX: i64 = if (iX > 0) shiftOffset(x.items[iX - 1]) else 0;
            const offY: i64 = if (iY > 0) shiftOffset(y.items[iY - 1]) else 0;
            const candA = addOffset(cY0.fromA, -offX);
            const fromA = if (cX0.fromA < candA) cX0.fromA else candA;
            let toA = fromA;
            const candB = addOffset(cX0.fromB, offY);
            const fromB = if (cY0.fromB < candB) cY0.fromB else candB;
            let toB = fromB;
            let deleted = SpanList {};
            let inserted = SpanList {};
            let enteredX = false;
            let enteredY = false;

            while (true) {
                const inf: usize = 200000000;
                const nextX = if (iX >= x.len) inf else (if (pos >= x.items[iX].fromB) x.items[iX].toB else x.items[iX].fromB);
                const nextY = if (iY >= y.len) inf else (if (pos >= y.items[iY].fromA) y.items[iY].toA else y.items[iY].fromA);
                const next = if (nextX < nextY) nextX else nextY;
                const inX = iX < x.len && pos >= x.items[iX].fromB;
                const inY = iY < y.len && pos >= y.items[iY].fromA;
                if (!inX && !inY) break;

                if (inX && pos == x.items[iX].fromB && !enteredX) {
                    deleted = spanListJoin(deleted, x.items[iX].deleted, combine);
                    toA += changeLenA(x.items[iX]);
                    enteredX = true;
                }
                if (inX && !inY) {
                    const sl = spanListSlice(x.items[iX].inserted, pos - x.items[iX].fromB, next - x.items[iX].fromB);
                    inserted = spanListJoin(inserted, sl, combine);
                    toB += next - pos;
                }
                if (inY && pos == y.items[iY].fromA && !enteredY) {
                    inserted = spanListJoin(inserted, y.items[iY].inserted, combine);
                    toB += changeLenB(y.items[iY]);
                    enteredY = true;
                }
                if (inY && !inX) {
                    const sl = spanListSlice(y.items[iY].deleted, pos - y.items[iY].fromA, next - y.items[iY].fromA);
                    deleted = spanListJoin(deleted, sl, combine);
                    toA += next - pos;
                }
                if (inX && next == x.items[iX].toB) { iX += 1; enteredX = false; }
                if (inY && next == y.items[iY].toA) { iY += 1; enteredY = false; }
                pos = next;
            }
            if (fromA < toA || fromB < toB) {
                changePush(&result, Change {
                    fromA: fromA, toA: toA, fromB: fromB, toB: toB,
                    deleted: deleted, inserted: inserted,
                });
            }
        }
    }
    return result;
}

pub struct StepRange {
    fromA: usize = 0,
    toA: usize = 0,
    fromB: usize = 0,
    toB: usize = 0,
}

pub struct StepMap {
    ranges: [MAX_STEP_RANGES]StepRange = [StepRange {}; MAX_STEP_RANGES],
    len: usize = 0,
}

pub fn stepMapSingle(pos: usize, oldSize: usize, newSize: usize): StepMap {
    let m = StepMap { len: 1 };
    m.ranges[0] = StepRange { fromA: pos, toA: pos + oldSize, fromB: pos, toB: pos + newSize };
    return m;
}

pub fn stepMapInvert(m: StepMap): StepMap {
    let inv = StepMap { len: m.len };
    let i: usize = 0;
    while (i < m.len) : (i += 1) {
        const r = m.ranges[i];
        inv.ranges[i] = StepRange { fromA: r.fromB, toA: r.toB, fromB: r.fromA, toB: r.toA };
    }
    return inv;
}

pub fn stepMapPos(m: StepMap, pos: usize, assoc: i8): usize {
    let diff: i64 = 0;
    let i: usize = 0;
    while (i < m.len) : (i += 1) {
        const r = m.ranges[i];
        if (r.fromA > pos) break;
        const delta = ((r.toB - r.fromB) as i64) - ((r.toA - r.fromA) as i64);
        if (pos < r.toA || (pos == r.toA && r.fromA < r.toA)) {
            return if (assoc < 0) r.fromB else r.toB;
        }
        if (pos == r.fromA && r.fromA == r.toA) {
            return if (assoc < 0) r.fromB else r.toB;
        }
        diff += delta;
    }
    return addOffset(pos, diff);
}
