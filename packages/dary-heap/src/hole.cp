// hole.cp — Ordering, SizeHint, TryReserveError, D-ary index math, and Hole<T>
// 1:1 port of internal `Hole` and supporting types from `crates.io/dary_heap@0.3.9/src/lib.rs`.

const std = @import("std");

/// Three-way comparison ordering matching `core::cmp::Ordering`.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Iterator remaining-length bounds `(lower, upper)` matching `Iterator::size_hint`.
pub struct SizeHint {
    pub lower: usize,
    pub upper: usize?,

    pub static fn exact(n: usize): SizeHint {
        return SizeHint { lower: n, upper: n };
    }

    pub static fn unbounded(lower: usize): SizeHint {
        return SizeHint { lower: lower, upper: null };
    }

    pub static fn new(lower: usize, upper: usize?): SizeHint {
        return SizeHint { lower: lower, upper: upper };
    }

    pub fn isExact(): bool {
        if (u := _.upper) {
            return _.lower == u;
        }
        return false;
    }

    pub fn eql(other: SizeHint): bool {
        if (_.lower != other.lower) { return false; }
        if (_.upper == null && other.upper == null) { return true; }
        if (_.upper == null || other.upper == null) { return false; }
        return _.upper.? == other.upper.?;
    }
}

/// Error kind for fallible capacity reservation (`tryReserve` / `tryReserveExact`).
pub enum TryReserveErrorKind {
    None,
    CapacityOverflow,
    AllocError,
}

/// Result of `tryReserve` / `tryReserveExact`, mirroring `std::collections::TryReserveError`.
pub struct TryReserveError {
    pub kind: TryReserveErrorKind,
    pub requested: usize,

    pub static fn ok(): TryReserveError {
        return TryReserveError { kind: TryReserveErrorKind.None, requested: 0 };
    }

    pub static fn capacityOverflow(requested: usize): TryReserveError {
        return TryReserveError { kind: TryReserveErrorKind.CapacityOverflow, requested: requested };
    }

    pub static fn allocError(requested: usize): TryReserveError {
        return TryReserveError { kind: TryReserveErrorKind.AllocError, requested: requested };
    }

    pub fn isOk(): bool {
        return _.kind == TryReserveErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != TryReserveErrorKind.None;
    }
}

/// Result of validating the D-ary max-heap invariant across all parent-child pairs.
pub struct HeapValidationResult {
    pub valid: bool,
    pub parent_index: usize,
    pub child_index: usize,

    pub static fn ok(): HeapValidationResult {
        return HeapValidationResult {
            valid: true,
            parent_index: 0,
            child_index: 0,
        };
    }

    pub static fn violation(parent_idx: usize, child_idx: usize): HeapValidationResult {
        return HeapValidationResult {
            valid: false,
            parent_index: parent_idx,
            child_index: child_idx,
        };
    }
}

/// Fast integer `floor(log2(x))` for `x > 0`, matching `dary_heap`'s `log2_fast`.
pub fn log2Fast(x: usize): usize {
    if (x == 0) { return 0; }
    const bits: usize = @bitSizeOf(usize);
    const lz: usize = @as(usize, @intCast(@clz(x)));
    return bits - lz - 1;
}

/// Return the parent index of node `idx` (`idx > 0`) in a `d`-ary heap (`d >= 1`).
pub fn parentIndex(idx: usize, d: usize): usize {
    if (idx == 0 || d == 0) { return 0; }
    return (idx - 1) / d;
}

/// Return the index of the first child of node `idx` in a `d`-ary heap.
pub fn firstChildIndex(idx: usize, d: usize): usize {
    return d * idx + 1;
}

/// Return the exclusive upper bound index of the children of node `idx` clamped to `len`.
pub fn lastChildIndex(idx: usize, d: usize, heap_len: usize): usize {
    const start = d * idx + 1;
    if (start >= heap_len) { return heap_len; }
    const end = start + d;
    return if (end < heap_len) end else heap_len;
}

/// Compute the height (number of levels) of a `d`-ary heap with `n` elements.
pub fn heapHeight(n: usize, d: usize): usize {
    if (n == 0) { return 0; }
    if (d <= 1) { return n; }
    let mut_levels: usize = 1;
    let mut_cap: usize = 1;
    let mut_total: usize = 1;
    while (mut_total < n) {
        mut_cap = mut_cap *| d;
        mut_total = mut_total +| mut_cap;
        mut_levels += 1;
        if (mut_total == std.math.maxInt(usize)) { break; }
    }
    return mut_levels;
}

/// Default comparator for numeric/ordered primitive types or structs with a `.cmp(other)` method.
pub fn defaultCompare(comptime T: type): fn (a: T, b: T) Ordering {
    return struct {
        pub static fn compare(a: T, b: T): Ordering {
            const info = @typeInfo(T);
            if (info == .int || info == .float || info == .comptime_int || info == .comptime_float) {
                if (a < b) { return Ordering.Less; }
                if (a > b) { return Ordering.Greater; }
                return Ordering.Equal;
            }
            if (info == .@"struct" && @hasDecl(T, "cmp")) {
                return a.cmp(b);
            }
            @compileError("DaryHeap requires a primitive ordered type or a struct with pub fn cmp(other: Self) Ordering; use DaryHeapWith for custom comparators.");
        }
    }.compare;
}

/// Hole represents a vacated slot in a slice during sift-up / sift-down.
///
/// Moving an element out into `elt`, shifting larger/smaller elements into the hole,
/// and writing `elt` back once via `fill()` halves element moves compared to repeated swaps.
pub fn Hole(comptime T: type, comptime D: usize, comptime cmp: fn (a: T, b: T) Ordering): type {
    return struct {
        const Self = @This();

        data: []T,
        elt: T,
        hole_pos: usize,
        filled: bool,

        /// Create a new `Hole` by removing the element at `pos`.
        /// Caller guarantees `pos < data.len`.
        pub static fn init(data: []T, pos_idx: usize): Self {
            return Self {
                data: data,
                elt: data[pos_idx],
                hole_pos: pos_idx,
                filled: false,
            };
        }

        /// Return the current index of the hole.
        pub fn pos(): usize {
            return _.hole_pos;
        }

        /// Return the element temporarily removed from the heap.
        pub fn element(): T {
            return _.elt;
        }

        /// Read the element at `index` (caller guarantees `index != pos` and `index < data.len`).
        pub fn get(index: usize): T {
            return _.data[index];
        }

        /// Move the hole to `index` by copying `data[index]` into `data[hole_pos]`.
        pub fn moveTo(*_, index: usize) {
            _.data[_.hole_pos] = _.data[index];
            _.hole_pos = index;
        }

        /// Write the held element back into the current hole position.
        pub fn fill(*_) {
            if (!_.filled) {
                _.data[_.hole_pos] = _.elt;
                _.filled = true;
            }
        }

        /// Return true if `a <= b` according to `cmp`.
        pub static fn isLessOrEqual(a: T, b: T): bool {
            return cmp(a, b) != Ordering.Greater;
        }

        /// Return true if `a >= b` according to `cmp`.
        pub static fn isGreaterOrEqual(a: T, b: T): bool {
            return cmp(a, b) != Ordering.Less;
        }

        /// Return true if `a < b` according to `cmp`.
        pub static fn isLess(a: T, b: T): bool {
            return cmp(a, b) == Ordering.Less;
        }

        /// Return the index of the larger of `elem1` and `elem2` (preferring `elem2` on tie).
        pub fn maxPair(elem1: usize, elem2: usize): usize {
            if (Self.isLessOrEqual(_.get(elem1), _.get(elem2))) {
                return elem2;
            }
            return elem1;
        }

        /// Return the index of the greatest sibling among `first_sibling .. first_sibling + D`.
        /// Mirrors upstream's specialized unrolling for D = 2, 3, 4 and loop for general D.
        pub fn maxSibling(first_sibling: usize): usize {
            let mut_sibling = first_sibling;
            if (D == 2) {
                if (Self.isLessOrEqual(_.get(mut_sibling), _.get(mut_sibling + 1))) {
                    mut_sibling += 1;
                }
                return mut_sibling;
            }
            if (D == 3) {
                let sibling_a = _.maxPair(mut_sibling, mut_sibling + 1);
                let sibling_b = mut_sibling + 2;
                return _.maxPair(sibling_a, sibling_b);
            }
            if (D == 4) {
                let sibling_a = _.maxPair(mut_sibling, mut_sibling + 1);
                let sibling_b = _.maxPair(mut_sibling + 2, mut_sibling + 3);
                return _.maxPair(sibling_a, sibling_b);
            }
            let mut_other = mut_sibling + 1;
            const limit = mut_sibling + D;
            while (mut_other < limit) {
                if (Self.isLessOrEqual(_.get(mut_sibling), _.get(mut_other))) {
                    mut_sibling = mut_other;
                }
                mut_other += 1;
            }
            return mut_sibling;
        }

        /// Return the index of the greatest sibling in `first_sibling .. end`.
        /// Allows `first_sibling >= end` (in which case `first_sibling` is returned unchanged).
        pub fn maxSiblingTo(first_sibling: usize, end: usize): usize {
            let mut_sibling = first_sibling;
            if (D == 2) {
                return mut_sibling;
            }
            if (D == 3) {
                if (mut_sibling + 1 < end) {
                    return _.maxPair(mut_sibling, mut_sibling + 1);
                }
                return mut_sibling;
            }
            let mut_other = mut_sibling + 1;
            while (mut_other < end) {
                if (Self.isLessOrEqual(_.get(mut_sibling), _.get(mut_other))) {
                    mut_sibling = mut_other;
                }
                mut_other += 1;
            }
            return mut_sibling;
        }
    };
}
