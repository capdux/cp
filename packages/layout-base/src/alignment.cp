// packages/layout-base/src/alignment.cp
// Needleman-Wunsch global sequence alignment algorithm
// Faithful port of util/alignment/NeedlemanWunsch.js

const std = @import("std");

import { ManagedVec } from "cap:col";

/// Direction flags for a traceback cell: [Diag, Up, Left]
pub struct TracebackCell {
    pub diag: bool = false,
    pub up: bool = false,
    pub left: bool = false,
}

/// A single aligned sequence pair produced by traceback
pub struct AlignmentPair {
    pub sequence1: []u8,
    pub sequence2: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.sequence1); }
        unsafe { alloc.free(_.sequence2); }
    }
}

/// Internal state used during BFS alignment traceback
struct InProcessAlignment {
    pos0: usize,
    pos1: usize,
    seq1: []u8,
    seq2: []u8,
}

/// Helper: prepend a single byte to a byte slice, returning a newly allocated slice
fn prependChar(alloc: std.mem.Allocator, ch: u8, rest: []const u8): []u8! {
    let out = try unsafe { alloc.alloc(u8, rest.len + 1) };
    out[0] = ch;
    if (rest.len > 0) {
        @memcpy(out[1..], rest);
    }
    return out;
}

/// Needleman-Wunsch optimal global alignment of two string sequences
pub struct NeedlemanWunsch {
    pub sequence1: string,
    pub sequence2: string,
    pub match_score: i32 = 1,
    pub mismatch_penalty: i32 = -1,
    pub gap_penalty: i32 = -1,
    pub iMax: usize = 0,
    pub jMax: usize = 0,
    pub grid: []i32 = &.{},
    pub tracebackGrid: []TracebackCell = &.{},
    pub alignments: std.ArrayListUnmanaged(AlignmentPair) = .empty,
    pub score: i32 = -1,

    pub static fn init(
        alloc: std.mem.Allocator,
        sequence1: string,
        sequence2: string,
        match_score: i32,
        mismatch_penalty: i32,
        gap_penalty: i32,
    ): NeedlemanWunsch! {
        const iMax = sequence1.len + 1;
        const jMax = sequence2.len + 1;
        const total = iMax * jMax;

        const grid = try unsafe { alloc.alloc(i32, total) };
        @memset(grid, 0);
        errdefer { unsafe { alloc.free(grid); } }

        let tracebackGrid = try unsafe { alloc.alloc(TracebackCell, total) };
        let idx: usize = 0;
        while (idx < total) {
            tracebackGrid[idx] = TracebackCell{};
            idx += 1;
        }
        errdefer { unsafe { alloc.free(tracebackGrid); } }

        let nw = NeedlemanWunsch{
            sequence1: sequence1,
            sequence2: sequence2,
            match_score: match_score,
            mismatch_penalty: mismatch_penalty,
            gap_penalty: gap_penalty,
            iMax: iMax,
            jMax: jMax,
            grid: grid,
            tracebackGrid: tracebackGrid,
            alignments: .empty,
            score: -1,
        };
        nw.computeGrids();
        return nw;
    }

    pub static fn initDefault(
        alloc: std.mem.Allocator,
        sequence1: string,
        sequence2: string,
    ): NeedlemanWunsch! {
        return NeedlemanWunsch.init(alloc, sequence1, sequence2, 1, -1, -1);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.grid.len > 0) {
            unsafe { alloc.free(_.grid); }
            _.grid = &.{};
        }
        if (_.tracebackGrid.len > 0) {
            unsafe { alloc.free(_.tracebackGrid); }
            _.tracebackGrid = &.{};
        }
        let i: usize = 0;
        while (i < _.alignments.items.len) {
            _.alignments.items[i].deinit(alloc);
            i += 1;
        }
        _.alignments.deinit(alloc);
    }

    pub fn getScore(): i32 {
        return _.score;
    }

    pub fn getAlignments(): []const AlignmentPair {
        return _.alignments.items;
    }

    pub fn getGridCell(i: usize, j: usize): i32 {
        return _.grid[i * _.jMax + j];
    }

    fn setGridCell(*_, i: usize, j: usize, val: i32) {
        _.grid[i * _.jMax + j] = val;
    }

    pub fn getTracebackCell(i: usize, j: usize): TracebackCell {
        return _.tracebackGrid[i * _.jMax + j];
    }

    fn setTracebackCell(*_, i: usize, j: usize, cell: TracebackCell) {
        _.tracebackGrid[i * _.jMax + j] = cell;
    }

    /// Main dynamic programming procedure filling score and traceback grids
    pub fn computeGrids(*_) {
        // Fill in the first row
        let j: usize = 1;
        while (j < _.jMax) {
            const prev = _.getGridCell(0, j - 1);
            _.setGridCell(0, j, prev + _.gap_penalty);
            _.setTracebackCell(0, j, TracebackCell{ diag: false, up: false, left: true });
            j += 1;
        }

        // Fill in the first column
        let i: usize = 1;
        while (i < _.iMax) {
            const prev = _.getGridCell(i - 1, 0);
            _.setGridCell(i, 0, prev + _.gap_penalty);
            _.setTracebackCell(i, 0, TracebackCell{ diag: false, up: true, left: false });
            i += 1;
        }

        // Fill the rest of the grid
        i = 1;
        while (i < _.iMax) {
            j = 1;
            while (j < _.jMax) {
                const diag_step: i32 = if (_.sequence1[i - 1] == _.sequence2[j - 1])
                    _.match_score
                else
                    _.mismatch_penalty;
                const diag = _.getGridCell(i - 1, j - 1) + diag_step;
                const up = _.getGridCell(i - 1, j) + _.gap_penalty;
                const left = _.getGridCell(i, j - 1) + _.gap_penalty;

                const best = @max(diag, @max(up, left));
                _.setGridCell(i, j, best);
                _.setTracebackCell(i, j, TracebackCell{
                    diag: diag == best,
                    up: up == best,
                    left: left == best,
                });
                j += 1;
            }
            i += 1;
        }

        _.score = _.getGridCell(_.iMax - 1, _.jMax - 1);
    }

    /// Computes all possible optimal global sequence alignments via traceback
    pub fn alignmentTraceback(*_, alloc: std.mem.Allocator): []const AlignmentPair! {
        // Clear any previous alignments
        let k: usize = 0;
        while (k < _.alignments.items.len) {
            _.alignments.items[k].deinit(alloc);
            k += 1;
        }
        _.alignments.clearRetainingCapacity();

        let queue = ManagedVec<InProcessAlignment>.init(alloc);
        defer {
            let q: usize = 0;
            while (q < queue.items.len) {
                unsafe { alloc.free(queue.items[q].seq1); }
                unsafe { alloc.free(queue.items[q].seq2); }
                q += 1;
            }
            queue.deinit();
        }

        const empty1 = try unsafe { alloc.alloc(u8, 0) };
        const empty2 = try unsafe { alloc.alloc(u8, 0) };
        try queue.push(InProcessAlignment{
            pos0: _.sequence1.len,
            pos1: _.sequence2.len,
            seq1: empty1,
            seq2: empty2,
        });

        let head: usize = 0;
        while (head < queue.items.len) {
            const current = queue.items[head];
            head += 1;

            const dirs = _.getTracebackCell(current.pos0, current.pos1);

            if (dirs.diag && current.pos0 > 0 && current.pos1 > 0) {
                const s1 = try prependChar(alloc, _.sequence1[current.pos0 - 1], current.seq1);
                const s2 = try prependChar(alloc, _.sequence2[current.pos1 - 1], current.seq2);
                try queue.push(InProcessAlignment{
                    pos0: current.pos0 - 1,
                    pos1: current.pos1 - 1,
                    seq1: s1,
                    seq2: s2,
                });
            }

            if (dirs.up && current.pos0 > 0) {
                const s1 = try prependChar(alloc, _.sequence1[current.pos0 - 1], current.seq1);
                const s2 = try prependChar(alloc, '-', current.seq2);
                try queue.push(InProcessAlignment{
                    pos0: current.pos0 - 1,
                    pos1: current.pos1,
                    seq1: s1,
                    seq2: s2,
                });
            }

            if (dirs.left && current.pos1 > 0) {
                const s1 = try prependChar(alloc, '-', current.seq1);
                const s2 = try prependChar(alloc, _.sequence2[current.pos1 - 1], current.seq2);
                try queue.push(InProcessAlignment{
                    pos0: current.pos0,
                    pos1: current.pos1 - 1,
                    seq1: s1,
                    seq2: s2,
                });
            }

            if (current.pos0 == 0 && current.pos1 == 0) {
                const fin1 = try unsafe { alloc.dupe(u8, current.seq1) };
                const fin2 = try unsafe { alloc.dupe(u8, current.seq2) };
                try _.alignments.append(alloc, AlignmentPair{
                    sequence1: fin1,
                    sequence2: fin2,
                });
            }
        }

        return _.alignments.items;
    }

    /// Helper: returns all indices in `arr` equal to `val`
    pub static fn getAllIndexes(alloc: std.mem.Allocator, arr: []const i32, val: i32): []usize! {
        let out: std.ArrayListUnmanaged(usize) = .empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < arr.len) {
            if (arr[i] == val) {
                try out.append(alloc, i);
            }
            i += 1;
        }
        return out.toOwnedSlice(alloc);
    }

    /// Helper: returns all indices in `arr` that hold the maximum value
    pub static fn arrayAllMaxIndexes(alloc: std.mem.Allocator, arr: []const i32): []usize! {
        if (arr.len == 0) return unsafe { alloc.alloc(usize, 0) };
        let max_val = arr[0];
        let i: usize = 1;
        while (i < arr.len) {
            if (arr[i] > max_val) max_val = arr[i];
            i += 1;
        }
        return NeedlemanWunsch.getAllIndexes(alloc, arr, max_val);
    }
}
