// Source: crates.io/retain_mut@0.1.9 (https://github.com/upsuper/retain_mut, MIT) | Upstream LOC: 207 -> CP LOC: 244 (117.9%)
//
// Provides `retainMut` operations for contiguous lists (`ArrayListUnmanaged` / slices)
// and double-ended queues (`RingDeque` / `BoundedDeque` from `cap:collections`),
// passing a mutable element pointer `*T` to the predicate function while preserving
// element order in place.

const std = @import("std");
import { BoundedDeque, RingDeque } from "cap:collections";

/// State guard tracking processed elements and deleted holes during in-place compaction.
/// Mirrors `BackshiftOnDrop` from upstream `retain_mut` (based on Rust `alloc::vec::Vec::retain_mut`).
/// Layout during execution:
///   [Kept, Kept, Hole, Hole, Unchecked, Unchecked]
///   |<- processed_len ->| ^- next to check
///         |<- deleted_cnt ->|
///   |<- original_len                      ->|
pub fn BackshiftGuard(comptime T: type): type {
    return struct {
        const Self = @This();

        items: []T,
        processed_len: usize,
        deleted_cnt: usize,
        original_len: usize,

        pub static fn init(items: []T): Self {
            return Self{
                items: items,
                processed_len: 0,
                deleted_cnt: 0,
                original_len: items.len,
            };
        }

        /// Finalizes backshifting any trailing unchecked items over holes and returns the new length.
        pub fn finish(*_): usize {
            if (_.deleted_cnt > 0 && _.processed_len < _.original_len) {
                const tail_len = _.original_len - _.processed_len;
                const dst_start = _.processed_len - _.deleted_cnt;
                for (k of 0..tail_len) {
                    _.items[dst_start + k] = _.items[_.processed_len + k];
                }
            }
            return _.original_len - _.deleted_cnt;
        }
    };
}

/// Internal two-stage processing loop parameterized by comptime `DELETED` flag.
/// Stage 1 (`DELETED == false`) avoids copying while no elements have been removed yet.
/// Stage 2 (`DELETED == true`) shifts retained elements down into the earliest hole slot.
fn processLoop(
    comptime T: type,
    comptime DELETED: bool,
    original_len: usize,
    predicate: fn(*T) bool,
    guard: *BackshiftGuard(T),
) {
    while (guard.processed_len != original_len) {
        let cur: *T = &guard.items[guard.processed_len];
        if (!predicate(cur)) {
            guard.processed_len += 1;
            guard.deleted_cnt += 1;
            if (DELETED) {
                continue;
            } else {
                break;
            }
        }
        if (DELETED) {
            const hole_idx = guard.processed_len - guard.deleted_cnt;
            guard.items[hole_idx] = cur.*;
        }
        guard.processed_len += 1;
    }
}

/// Internal two-stage processing loop with caller-supplied context pointer.
fn processLoopCtx(
    comptime T: type,
    comptime Ctx: type,
    comptime DELETED: bool,
    original_len: usize,
    ctx: *Ctx,
    predicate: fn(*Ctx, *T) bool,
    guard: *BackshiftGuard(T),
) {
    while (guard.processed_len != original_len) {
        let cur: *T = &guard.items[guard.processed_len];
        if (!predicate(ctx, cur)) {
            guard.processed_len += 1;
            guard.deleted_cnt += 1;
            if (DELETED) {
                continue;
            } else {
                break;
            }
        }
        if (DELETED) {
            const hole_idx = guard.processed_len - guard.deleted_cnt;
            guard.items[hole_idx] = cur.*;
        }
        guard.processed_len += 1;
    }
}

/// Retains only the elements in `slice` for which `predicate(&mut elem)` returns `true`.
/// Operates in place, preserves relative order, and returns the new retained length.
pub fn retainMutSlice(comptime T: type, slice: []T, predicate: fn(*T) bool): usize {
    const original_len = slice.len;
    let guard = BackshiftGuard(T).init(slice);

    // Stage 1: Nothing was deleted yet.
    processLoop(T, false, original_len, predicate, &guard);

    // Stage 2: At least one element was deleted; shift retained items left.
    processLoop(T, true, original_len, predicate, &guard);

    return guard.finish();
}

/// Context-carrying variant of `retainMutSlice` for stateful predicates.
pub fn retainMutSliceCtx(
    comptime T: type,
    comptime Ctx: type,
    slice: []T,
    ctx: *Ctx,
    predicate: fn(*Ctx, *T) bool,
): usize {
    const original_len = slice.len;
    let guard = BackshiftGuard(T).init(slice);

    processLoopCtx(T, Ctx, false, original_len, ctx, predicate, &guard);
    processLoopCtx(T, Ctx, true, original_len, ctx, predicate, &guard);

    return guard.finish();
}

/// Retains only the elements in a `std.ArrayListUnmanaged(T)` specified by `predicate`.
/// Updates `list.items.len` in place to the number of retained elements.
pub fn retainMutList(comptime T: type, list: *std.ArrayListUnmanaged(T), predicate: fn(*T) bool) {
    const new_len = retainMutSlice(T, list.items, predicate);
    list.items.len = new_len;
}

/// Context-carrying variant of `retainMutList`.
pub fn retainMutListCtx(
    comptime T: type,
    comptime Ctx: type,
    list: *std.ArrayListUnmanaged(T),
    ctx: *Ctx,
    predicate: fn(*Ctx, *T) bool,
) {
    const new_len = retainMutSliceCtx(T, Ctx, list.items, ctx, predicate);
    list.items.len = new_len;
}

/// Retains only the elements in a `RingDeque(T)` specified by `predicate`.
/// Mirrors upstream `impl<T> RetainMut<T> for VecDeque<T>` three-stage swap and truncate algorithm.
pub fn retainMutRingDeque(comptime T: type, deque: *RingDeque(T), predicate: fn(*T) bool) {
    const n = deque.count;
    if (n == 0) return;
    const cap = deque.buf.len;
    let idx: usize = 0;
    let cur: usize = 0;

    // Stage 1: All values are retained.
    while (cur < n) {
        const phys = (deque.head + cur) % cap;
        if (!predicate(&deque.buf[phys])) {
            cur += 1;
            break;
        }
        cur += 1;
        idx += 1;
    }

    // Stage 2: Swap retained value into current idx.
    while (cur < n) {
        const phys_cur = (deque.head + cur) % cap;
        if (!predicate(&deque.buf[phys_cur])) {
            cur += 1;
            continue;
        }
        const phys_idx = (deque.head + idx) % cap;
        const tmp = deque.buf[phys_idx];
        deque.buf[phys_idx] = deque.buf[phys_cur];
        deque.buf[phys_cur] = tmp;
        cur += 1;
        idx += 1;
    }

    // Stage 3: Truncate all values after idx.
    if (cur != idx) {
        deque.count = idx;
        deque.tail = (deque.head + idx) % cap;
    }
}

/// Retains only the elements in a `BoundedDeque(T, N)` specified by `predicate`.
pub fn retainMutBoundedDeque(
    comptime T: type,
    comptime N: usize,
    deque: *BoundedDeque(T, N),
    predicate: fn(*T) bool,
) {
    const n = deque.count;
    if (n == 0) return;
    let idx: usize = 0;
    let cur: usize = 0;

    // Stage 1: All values are retained.
    while (cur < n) {
        const phys = (deque.head + cur) % N;
        if (!predicate(&deque.buf[phys])) {
            cur += 1;
            break;
        }
        cur += 1;
        idx += 1;
    }

    // Stage 2: Swap retained value into current idx.
    while (cur < n) {
        const phys_cur = (deque.head + cur) % N;
        if (!predicate(&deque.buf[phys_cur])) {
            cur += 1;
            continue;
        }
        const phys_idx = (deque.head + idx) % N;
        const tmp = deque.buf[phys_idx];
        deque.buf[phys_idx] = deque.buf[phys_cur];
        deque.buf[phys_cur] = tmp;
        cur += 1;
        idx += 1;
    }

    // Stage 3: Truncate all values after idx.
    if (cur != idx) {
        deque.count = idx;
        deque.tail = (deque.head + idx) % N;
    }
}
