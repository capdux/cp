// packages/im/src/vector/sort.cp
// Tree-friendly 3-way randomized quicksort over `FocusMut<A>` using Xoshiro256Plus PRNG.
// Ported 1:1 from `im/src/sort.rs`.
const std = @import("std");
import { Ordering } from "sized-chunks";
import { KeyOps } from "../util.cp";
import { Focus, FocusMut } from "./focus.cp";

/// Deterministic Xoshiro256+ pseudo-random generator matching `rand_xoshiro::Xoshiro256Plus`
/// used for randomized pivot selection in `im::sort::quicksort`.
pub struct Xoshiro256Plus {
    pub s: [4]u64,

    /// Seed the generator from a 64-bit seed via SplitMix64 expansion.
    pub static fn seedFromU64(seed: u64): Xoshiro256Plus {
        let state = seed;
        let out: [4]u64 = [0, 0, 0, 0];
        let i: usize = 0;
        while (i < 4) {
            state +%= 0x9e3779b97f4a7c15;
            let z = state;
            z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
            z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
            out[i] = z ^ (z >> 31);
            i += 1;
        }
        return Xoshiro256Plus { s: out };
    }

    /// Produce the next 64-bit pseudo-random unsigned integer.
    pub fn nextU64(*_): u64 {
        const result = _.s[0] +% _.s[3];
        const t = _.s[1] << 17;

        _.s[2] ^= _.s[0];
        _.s[3] ^= _.s[1];
        _.s[1] ^= _.s[2];
        _.s[0] ^= _.s[3];
        _.s[2] ^= t;
        _.s[3] = std.math.rotl(u64, _.s[3], 45);
        return result;
    }

    /// Generate a uniform index in `[min, max)`.
    pub fn genRange(*_, min: usize, max: usize): usize {
        if (max <= min) return min;
        const span = max - min;
        return min + (@as(usize, @intCast(_.nextU64())) % span);
    }
}

/// Generic sorter parameterized on element type `A` (ensures `comptime A: type` in Zig).
pub struct VectorSorter<A> {
    /// Sort a `FocusMut<A>` in ascending order using `KeyOps<A>.cmp`.
    pub static fn quicksort(focus: *FocusMut<A>): !void {
        try VectorSorter<A>.quicksortBy(focus, KeyOps<A>.cmp);
    }

    /// Sort a `FocusMut<A>` using a custom comparator `cmp_fn`.
    /// Implements Bentley-McIlroy 3-way partitioning adapted for RRB-tree `FocusMut`
    /// as in `im/src/sort.rs`.
    pub static fn quicksortBy(focus: *FocusMut<A>, cmp_fn: fn(A, A): Ordering): !void {
        let rng = Xoshiro256Plus.seedFromU64(0);
        try VectorSorter<A>.doQuicksort(focus, cmp_fn, &rng);
    }

    /// Check whether a `Focus<A>` is sorted according to `KeyOps<A>.cmp`.
    pub static fn isSorted(focus: *Focus<A>): bool {
        return VectorSorter<A>.isSortedBy(focus, KeyOps<A>.cmp);
    }

    /// Check whether a `Focus<A>` is sorted according to `cmp_fn`.
    pub static fn isSortedBy(focus: *Focus<A>, cmp_fn: fn(A, A): Ordering): bool {
        const n = focus.len();
        if (n <= 1) return true;
        let prev = focus.index(0) catch return true;
        let i: usize = 1;
        while (i < n) {
            const cur = focus.index(i) catch return true;
            if (cmp_fn(prev, cur) == Ordering.Greater) {
                return false;
            }
            prev = cur;
            i += 1;
        }
        return true;
    }

    /// Insertion sort for small slices (`<= 16` elements) to minimize recursive split overhead.
    static fn insertionSort(focus: *FocusMut<A>, cmp_fn: fn(A, A): Ordering): !void {
        const n = focus.len();
        let i: usize = 1;
        while (i < n) {
            const key = try focus.index(i);
            let j = i;
            while (j > 0) {
                const prev = try focus.index(j - 1);
                if (cmp_fn(prev, key) == Ordering.Greater) {
                    * = try focus.set(j, prev);
                    j -= 1;
                } else {
                    break;
                }
            }
            * = try focus.set(j, key);
            i += 1;
        }
    }

    /// Core 3-way randomized quicksort over `FocusMut<A>`.
    static fn doQuicksort(vec: *FocusMut<A>, cmp_fn: fn(A, A): Ordering, rng: *Xoshiro256Plus): !void {
        const n = vec.len();
        if (n <= 1) return;
        if (n <= 16) {
            try VectorSorter<A>.insertionSort(vec, cmp_fn);
            return;
        }

        const pivot_index = rng.genRange(0, n);
        if (pivot_index > 0) {
            try vec.swap(0, pivot_index);
        }
        const pivot_val = try vec.index(0);

        // Dutch National Flag 3-way partition:
        // [0..lt) < pivot, [lt..i) == pivot, (gt..n) > pivot
        let lt: usize = 0;
        let i: usize = 1;
        let gt: usize = n - 1;

        while (i <= gt) {
            const cur = try vec.index(i);
            switch (cmp_fn(cur, pivot_val)) {
                .Less => {
                    try vec.swap(lt, i);
                    lt += 1;
                    i += 1;
                },
                .Greater => {
                    try vec.swap(i, gt);
                    if (gt == 0) break;
                    gt -= 1;
                },
                .Equal => {
                    i += 1;
                },
            }
        }

        // Split into `< pivot` and `> pivot` regions and recurse
        if (lt > 1) {
            let sp_left = try vec.splitAt(lt);
            try VectorSorter<A>.doQuicksort(&sp_left.left, cmp_fn, rng);
        }
        const right_start = gt + 1;
        if (right_start < n && (n - right_start) > 1) {
            let sp_right = try vec.splitAt(right_start);
            try VectorSorter<A>.doQuicksort(&sp_right.right, cmp_fn, rng);
        }
    }
}
