// Origin: Ported from _ref/blood/pkg/ui/slab/fenwick.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Virtual list row-height Fenwick (Binary Indexed) Tree and VList scroll anchor engine.
// Heights are exact 1/64 pt fixed-point i64 units (`Pt64`), providing O(log N) prefix-sum,
// binary-lifting `seek`/`findRow`, single-row updates, O(log N) prepend, and sticky headers.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";

pub const UNITS_PER_PT: f32 = 64.0;
pub const PT64_SCALE: i64 = 64;
const PT64_F64_MIN_BOUND: f64 = -9.223372036854774e18;
const PT64_F64_MAX_BOUND: f64 = 9.223372036854774e18;
const PT64_I64_MIN_SAT: i64 = -9223372036854774784;
const PT64_I64_MAX_SAT: i64 = 9223372036854774784;

/// Signed fixed-point coordinate/dimension in units of 1/64 logical point.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Pt64 {
    pub raw: i64 = 0,

    pub static fn zero(): Pt64 { return Pt64{ raw: 0 }; }
    pub static fn fromRaw(raw: i64): Pt64 { return Pt64{ raw: raw }; }
    pub static fn fromPt(pt: i32): Pt64 { return Pt64{ raw: (pt as i64) * PT64_SCALE }; }

    pub static fn fromF32(pt: f32): Pt64 {
        if (!(pt == pt)) return Pt64{ raw: 0 };
        const scaled: f64 = (pt as f64) * 64.0;
        const rounded: f64 = if (scaled < 0.0) (scaled - 0.5) else (scaled + 0.5);
        if (rounded <= PT64_F64_MIN_BOUND) return Pt64{ raw: PT64_I64_MIN_SAT };
        if (rounded >= PT64_F64_MAX_BOUND) return Pt64{ raw: PT64_I64_MAX_SAT };
        return Pt64{ raw: rounded as i64 };
    }

    pub fn toF32(): f32 { return (_.raw as f32) / 64.0; }
    pub fn toF64(): f64 { return (_.raw as f64) / 64.0; }
    pub fn add(other: Pt64): Pt64 { return Pt64{ raw: _.raw +| other.raw }; }
    pub fn sub(other: Pt64): Pt64 { return Pt64{ raw: _.raw -| other.raw }; }
}

pub err FenwickError { OutOfMemory, InvalidCapacity, IndexOutOfBounds, LengthMismatch }

fn clampHeight(h: i64): i64 { return if (h > 0) h else 0; }
pub fn units(pt: f32): i64 { return Pt64.fromF32(pt).raw; }
pub fn heightUnits(pt: f32): i64 { return if (!std.math.isFinite(pt) || !(pt > 0.0)) 0 else units(pt); }
pub fn points(u: i64): f32 { return (u as f32) / UNITS_PER_PT; }

fn lowBit(k: u64): u64 {
    if (k == 0) return 0;
    const tz: u6 = @intCast(@ctz(k));
    return (1 as u64) << tz;
}

fn highestBit(slot_cap: u64): u64 {
    if (slot_cap == 0) return 0;
    const lz: u6 = @intCast(63 - @clz(slot_cap));
    return (1 as u64) << lz;
}

/// The row an offset falls in, that row's top, and the tree levels walked.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Seek {
    pub row: u64 = 0,
    pub top: i64 = 0,
    pub steps: u64 = 0,
}

enum SeekBound: u8 { Lower = 0, Upper = 1 }
struct WalkResult { pos: u64 = 0, acc: i64 = 0, steps: u64 = 0 }

/// Variable-height virtual list Fenwick (binary indexed) tree with `lo..hi` prepend/append window.
pub struct Fenwick {
    pub sum: ManagedVec<i64>,
    pub each: ManagedVec<i64>,
    pub lo: u64 = 0,
    pub hi: u64 = 0,
    pub top_bit: u64 = 0,

    pub static fn empty(alloc: std.mem.Allocator): Fenwick {
        return Fenwick{ sum: ManagedVec<i64>.init(alloc), each: ManagedVec<i64>.init(alloc) };
    }

    /// Builds a Fenwick tree of `slot_cap` slots holding non-negative `heights` from `front` in O(slot_cap).
    pub static fn create(alloc: std.mem.Allocator, slot_cap: u64, front: u64, heights: []const i64): Fenwick ! FenwickError {
        let tree = Fenwick.empty(alloc);
        let ok = false;
        defer if (!ok) tree.~init();
        tree.rebuildInternal(slot_cap, front, heights)?;
        ok = true;
        return tree;
    }

    fn rebuildInternal(*_, slot_cap: u64, front: u64, heights: []const i64): void ! FenwickError {
        const n: u64 = heights.len as u64;
        if (slot_cap == std.math.maxInt(u64) || front > slot_cap || n > slot_cap - front) {
            return FenwickError.InvalidCapacity;
        }
        const cap_usize: usize = slot_cap as usize;
        _.each.clearRetainingCapacity();
        _.sum.clearRetainingCapacity();
        _.each.reserve(cap_usize) catch return FenwickError.OutOfMemory;
        _.sum.reserve(cap_usize + 1) catch return FenwickError.OutOfMemory;
        let idx: usize = 0;
        while (idx < cap_usize) : (idx += 1) { _.each.appendAssumeCapacity(0); }
        let r: usize = 0;
        while (r < heights.len) : (r += 1) { _.each.buf[(front as usize) + r] = clampHeight(heights[r]); }
        let s_idx: usize = 0;
        while (s_idx <= cap_usize) : (s_idx += 1) { _.sum.appendAssumeCapacity(0); }
        let k: u64 = 1;
        while (k <= slot_cap) : (k += 1) {
            const ku: usize = k as usize;
            _.sum.buf[ku] = _.sum.buf[ku] +| _.each.buf[ku - 1];
            const up: u64 = k + lowBit(k);
            if (up <= slot_cap) { _.sum.buf[up as usize] = _.sum.buf[up as usize] +| _.sum.buf[ku]; }
        }
        _.lo = front;
        _.hi = front + n;
        _.top_bit = highestBit(slot_cap);
    }

    pub fn rebuild(*_, slot_cap: u64, front: u64, heights: []const i64): void ! FenwickError {
        _.rebuildInternal(slot_cap, front, heights)?;
    }

    pub fn len(): u64 { return _.hi - _.lo; }
    pub fn cap(): u64 { return _.each.len as u64; }
    pub fn frontRoom(): u64 { return _.lo; }
    pub fn backRoom(): u64 { const c = _.cap(); return if (c >= _.hi) (c - _.hi) else 0; }

    /// Recomputes `sum[k]` from disjoint Fenwick children when shrinking out of i64.max saturation.
    fn recomputeNode(k: u64): i64 {
        const span = lowBit(k);
        let acc: i64 = _.each.buf[(k - 1) as usize];
        let b: u64 = 1;
        while (b < span) {
            acc = acc +| _.sum.buf[(k - b) as usize];
            b = b << 1;
        }
        return acc;
    }

    fn addSlot(*_, slot: u64, delta: i64) {
        const c = _.cap();
        let k: u64 = slot + 1;
        while (k <= c) {
            const ku: usize = k as usize;
            if (_.sum.buf[ku] == std.math.maxInt(i64) && delta < 0) {
                _.sum.buf[ku] = _.recomputeNode(k);
            } else {
                _.sum.buf[ku] = _.sum.buf[ku] +| delta;
            }
            k = k + lowBit(k);
        }
    }

    fn before(slot: u64): i64 {
        let acc: i64 = 0;
        let k: u64 = slot;
        while (k > 0) {
            acc = acc +| _.sum.buf[k as usize];
            k = k - lowBit(k);
        }
        return acc;
    }

    pub fn top(row: u64): i64 {
        const n = _.len();
        return _.before(_.lo + (if (row > n) n else row));
    }

    pub fn total(): i64 { return _.before(_.hi); }
    pub fn height(row: u64): i64 { return if (row >= _.len()) 0 else _.each.buf[(_.lo + row) as usize]; }

    /// Sets `row`'s height (clamped non-negative); returns true when it changed.
    pub fn set(*_, row: u64, h: i64): bool {
        if (row >= _.len()) return false;
        const clamped = clampHeight(h);
        const slot = _.lo + row;
        const old = _.each.buf[slot as usize];
        const delta = clamped -| old;
        if (delta == 0) return false;
        _.each.buf[slot as usize] = clamped;
        _.addSlot(slot, delta);
        return true;
    }

    pub fn push(*_, h: i64): bool {
        if (_.hi >= _.cap()) return false;
        _.hi += 1;
        * = _.set(_.hi - _.lo - 1, h);
        return true;
    }

    pub fn prepend(*_, h: i64): bool {
        if (_.lo == 0) return false;
        _.lo -= 1;
        * = _.set(0, h);
        return true;
    }

    fn seekWalk(y: i64, bound: SeekBound): WalkResult {
        const c = _.cap();
        let pos: u64 = 0;
        let acc: i64 = 0;
        let steps: u64 = 0;
        let bit: u64 = _.top_bit;
        while (bit != 0) {
            const k = pos + bit;
            if (k <= c) {
                const next = acc +| _.sum.buf[k as usize];
                if (if (bound == .Lower) (next < y) else (next <= y)) { pos = k; acc = next; }
            }
            steps += 1;
            bit = bit >> 1;
        }
        return WalkResult{ pos: pos, acc: acc, steps: steps };
    }

    /// Upper-bound walk skipping zero-weight slots (`prefix <= y`).
    pub fn seekUpper(y: i64): Seek {
        const w = _.seekWalk(y, .Upper);
        if (_.hi == _.lo || w.pos < _.lo) return Seek{ row: 0, top: 0, steps: w.steps };
        if (w.pos >= _.hi) {
            const last = _.len() - 1;
            return Seek{ row: last, top: _.top(last), steps: w.steps };
        }
        return Seek{ row: w.pos - _.lo, top: w.acc, steps: w.steps };
    }

    /// Lower-bound binary-lifting search: first row containing `y` without skipping zero-height rows.
    pub fn seek(y: i64): Seek {
        if (_.hi == _.lo || y <= 0) return Seek{ row: 0, top: 0, steps: 0 };
        const w = _.seekWalk(y, .Lower);
        if (w.pos < _.lo) return Seek{ row: 0, top: 0, steps: w.steps };
        if (w.pos >= _.hi) {
            const last = _.len() - 1;
            return Seek{ row: last, top: _.top(last), steps: w.steps };
        }
        if ((w.acc +| _.each.buf[w.pos as usize]) == y) {
            if (w.pos + 1 >= _.hi) {
                const last = _.len() - 1;
                return Seek{ row: last, top: _.top(last), steps: w.steps };
            }
            return Seek{ row: w.pos + 1 - _.lo, top: y, steps: w.steps };
        }
        return Seek{ row: w.pos - _.lo, top: w.acc, steps: w.steps };
    }

    pub fn findRow(y: i64): Seek { return _.seek(y); }
    pub fn deinit(*_) { _.~init(); }
    ~init() { _.sum.~init(); _.each.~init(); _.lo = 0; _.hi = 0; _.top_bit = 0; }
}

/// Viewport scroll anchor `(row, within)` so inserts/resizes above the viewport stay visually still.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Anchor {
    pub row: u64 = 0,
    pub within: i64 = 0,
    pub fn eql(other: Anchor): bool { return _.row == other.row && _.within == other.within; }
}

/// Pinned sticky group header and its viewport-relative y offset (negative while pushed out).
@[Copy, Clone, PartialEq, Debug]
pub struct Sticky { pub row: u64 = 0, pub y: f32 = 0.0 }

/// Visible + overscan row window `[first, end)`, anchor placement, sticky header, and set size.
@[Copy, Clone, PartialEq, Debug]
pub struct ListAt {
    pub first: u64 = 0,
    pub end: u64 = 0,
    pub anchor: u64 = 0,
    pub top: f32 = 0.0,
    pub sticky: Sticky? = null,
    pub count: u64 = 0,
    pub static fn none(): ListAt { return ListAt{}; }
}

/// Virtual list backed by dual Fenwick trees for row heights and sticky group headers.
pub struct VList {
    pub rows: Fenwick,
    pub heads: Fenwick,
    pub anchor: Anchor = Anchor{},
    pub view: i64 = 0,
    pub over: i64 = 0,

    pub static fn create(
        alloc: std.mem.Allocator,
        slot_cap: u64,
        front: u64,
        heights: []const i64,
        heads: []const bool,
        view: f32,
        over: f32,
    ): VList ! FenwickError {
        if (heights.len != heads.len) return FenwickError.LengthMismatch;
        let marks = ManagedVec<i64>.init(alloc);
        defer marks.~init();
        marks.reserve(heads.len) catch return FenwickError.OutOfMemory;
        let i: usize = 0;
        while (i < heads.len) : (i += 1) { marks.appendAssumeCapacity(if (heads[i]) 1 else 0); }
        let rows_tree = Fenwick.create(alloc, slot_cap, front, heights)?;
        let ok = false;
        defer if (!ok) rows_tree.~init();
        let heads_tree = Fenwick.create(alloc, slot_cap, front, marks.asSlice())?;
        ok = true;
        return VList{
            rows: move rows_tree,
            heads: move heads_tree,
            anchor: Anchor{ row: 0, within: 0 },
            view: heightUnits(view),
            over: heightUnits(over),
        };
    }

    pub fn len(): u64 { return _.rows.len(); }
    pub fn totalUnits(): i64 { return _.rows.total(); }
    pub fn totalPt(): f32 { return points(_.rows.total()); }
    pub fn offset(): i64 { return if (_.len() == 0) 0 else (_.rows.top(_.anchor.row) +| _.anchor.within); }
    pub fn offsetPt(): f32 { return points(_.offset()); }
    pub fn maxOffset(): i64 { const most = _.rows.total() -| _.view; return if (most < 0) 0 else most; }

    pub fn setViewport(*_, view: f32, over: f32): bool {
        _.view = heightUnits(view);
        _.over = heightUnits(over);
        const limit = _.maxOffset();
        return if (_.offset() > limit) _.scrollTo(limit) else false;
    }

    pub fn scrollTo(*_, y: i64): bool {
        const most = _.maxOffset();
        const clamped = if (y > most) most else if (y < 0) 0 else y;
        const s = _.rows.seek(clamped);
        const next = Anchor{ row: s.row, within: clamped -| s.top };
        const moved = !next.eql(_.anchor);
        _.anchor = next;
        return moved;
    }

    pub fn scrollToPt(*_, pt: f32): bool { return if (!std.math.isFinite(pt)) false else _.scrollTo(units(pt)); }
    pub fn scrollBy(*_, dy: f32): bool { return if (!std.math.isFinite(dy)) false else _.scrollTo(_.offset() +| units(dy)); }

    pub fn push(*_, h: f32, head: bool): bool {
        if (_.rows.hi >= _.rows.cap() || _.heads.hi >= _.heads.cap()) return false;
        * = _.rows.push(heightUnits(h));
        * = _.heads.push(if (head) 1 else 0);
        return true;
    }

    pub fn prepend(*_, h: f32, head: bool): bool {
        if (_.rows.lo == 0 || _.heads.lo == 0) return false;
        const had = _.rows.len();
        * = _.rows.prepend(heightUnits(h));
        * = _.heads.prepend(if (head) 1 else 0);
        if (had > 0) {
            _.anchor.row += 1;
            const limit = _.maxOffset();
            if (_.offset() > limit) { * = _.scrollTo(limit); }
        }
        return true;
    }

    pub fn resize(*_, row: u64, h: f32): bool {
        const changed = _.rows.set(row, heightUnits(h));
        if (changed) {
            const shrunk_anchor = row == _.anchor.row && _.anchor.within >= _.rows.height(row);
            if (shrunk_anchor || _.offset() > _.maxOffset()) { * = _.scrollTo(_.offset()); }
        }
        return changed;
    }

    pub fn sticky(): Sticky? {
        const k: i64 = if (_.len() == 0) 0 else _.heads.top(_.anchor.row + 1);
        if (k == 0) return null;
        const head = _.heads.seekUpper(k - 1).row;
        let pushed: i64 = 0;
        if (k < _.heads.total()) {
            const next_head = _.heads.seekUpper(k).row;
            pushed = (_.rows.top(next_head) -| _.offset()) -| _.rows.height(head);
        }
        return Sticky{ row: head, y: points(if (pushed < 0) pushed else 0) };
    }

    pub fn shown(): ListAt {
        const off = _.offset();
        const first = _.rows.seek(off -| _.over).row;
        const end: u64 = if (_.len() == 0) 0 else (_.rows.seekUpper((off +| _.view) +| _.over).row + 1);
        return ListAt{
            first: first,
            end: end,
            anchor: _.anchor.row,
            top: points((0 as i64) -| _.anchor.within),
            sticky: _.sticky(),
            count: _.len(),
        };
    }

    pub fn applyMeasured(*_, list_at: ListAt, row_heights: []const f32, sticky_height: f32?): bool {
        let changed = false;
        let idx: usize = 0;
        let row = list_at.first;
        while (idx < row_heights.len && row < list_at.end && row < _.len()) {
            if (_.resize(row, row_heights[idx])) changed = true;
            idx += 1;
            row += 1;
        }
        if (st := list_at.sticky) {
            if (sh := sticky_height) {
                if (!(st.row >= list_at.first && st.row < list_at.end) && st.row < _.len()) {
                    if (_.resize(st.row, sh)) changed = true;
                }
            }
        }
        return changed;
    }

    pub fn deinit(*_) { _.~init(); }
    ~init() { _.rows.~init(); _.heads.~init(); _.anchor = Anchor{}; _.view = 0; _.over = 0; }
}
