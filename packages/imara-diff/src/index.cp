// Source: crates.io/imara-diff@0.2.0 (https://github.com/pascalkuthe/imara-diff, Apache-2.0) | Upstream LOC: 2933 -> CP LOC: 2603 (88.7%)
//
// Imara-diff: high-performance Myers & Histogram diff engine with token
// interning, indentation-based slider postprocessing, and unified diff builder.

const std = @import("std");
import { Token, RangeU32, ByteLines, Interner, InternedInput, lines, byteLines } from "./intern.cp";
import {
    Hunk,
    HunkIter,
    EdgeLengths,
    commonPrefix,
    commonPostfix,
    commonEdges,
    stripCommonPrefix,
    stripCommonPostfix,
    isqrt,
    findNextChange,
    findHunkEnd,
    findHunkStart,
} from "./util.cp";
import * as myers_mod from "./myers.cp";
import * as histogram_mod from "./histogram.cp";
import { IndentLevel, Indents, Score, NoSliderHeuristic, IndentHeuristic } from "./slider_heuristic.cp";
import * as postprocess_mod from "./postprocess.cp";
import { HeuristicMode, postprocessWith, postprocessNoHeuristic, postprocessLines } from "./postprocess.cp";
import { UnifiedDiffConfig, BasicLineDiffPrinter, UnifiedDiffBuilder } from "./unified_diff.cp";

pub {
    Token,
    RangeU32,
    ByteLines,
    Interner,
    InternedInput,
    lines,
    byteLines,
    Hunk,
    HunkIter,
    EdgeLengths,
    commonPrefix,
    commonPostfix,
    commonEdges,
    stripCommonPrefix,
    stripCommonPostfix,
    isqrt,
    findNextChange,
    findHunkEnd,
    findHunkStart,
    IndentLevel,
    Indents,
    Score,
    NoSliderHeuristic,
    IndentHeuristic,
    HeuristicMode,
    postprocessWith,
    postprocessNoHeuristic,
    postprocessLines,
    UnifiedDiffConfig,
    BasicLineDiffPrinter,
    UnifiedDiffBuilder,
};

/// Diff algorithm selection.
pub enum Algorithm {
    /// Histogram diff (optimized patience-diff variant). Default and fastest
    /// for human-readable source code diffs, with automatic Myers fallback.
    histogram,
    /// Linear-space Myers `O((N+M)D)` with preprocessing and gnu-diff/git
    /// early-abort heuristics.
    myers,
    /// Linear-space Myers without early-abort heuristics, guaranteeing a
    /// strictly minimal edit script.
    myers_minimal,
}

/// Counter tracking total removed and inserted tokens across a diff.
pub struct Counter {
    pub removals: u32,
    pub insertions: u32,

    pub static fn init(): Counter {
        return Counter { removals: 0, insertions: 0 };
    }

    pub fn processChange(*_, before: RangeU32, after: RangeU32) {
        _.removals += before.len();
        _.insertions += after.len();
    }

    pub fn total(): usize {
        return @as(usize, _.removals) + @as(usize, _.insertions);
    }
}

/// Computed edit script between two token sequences (`before` and `after`),
/// stored as boolean change bitmaps with hunk iteration, postprocessing,
/// and unified diff rendering.
pub struct Diff {
    alloc: std.mem.Allocator,
    removed: std.ArrayList(bool),
    added: std.ArrayList(bool),

    pub static fn init(alloc: std.mem.Allocator): Diff {
        return Diff {
            alloc: alloc,
            removed: .empty,
            added: .empty,
        };
    }

    pub fn deinit(*_) {
        _.removed.deinit(_.alloc);
        _.added.deinit(_.alloc);
    }

    /// Compute a `Diff` transforming `input.before` into `input.after` using `algorithm`.
    pub static fn compute(alloc: std.mem.Allocator, algorithm: Algorithm, input: *const InternedInput): !Diff {
        let d = Diff.init(alloc);
        errdefer d.deinit();
        try d.computeWith(algorithm, input.beforeSlice(), input.afterSlice(), input.interner.numTokens());
        return d;
    }

    /// Compute (or recompute, reusing allocations) an edit script transforming
    /// `before` into `after`.
    pub fn computeWith(
        *_,
        algorithm: Algorithm,
        before_in: []const Token,
        after_in: []const Token,
        num_tokens: u32,
    ): !void {
        _.removed.clearRetainingCapacity();
        _.added.clearRetainingCapacity();
        try _.removed.appendNTimes(_.alloc, false, before_in.len);
        try _.added.appendNTimes(_.alloc, false, after_in.len);

        const pre = stripCommonPrefix(before_in, after_in);
        const post = stripCommonPostfix(pre.first, pre.second);
        const prefix_len: usize = @as(usize, pre.count);
        const postfix_len: usize = @as(usize, post.count);
        const before = post.first;
        const after = post.second;

        const rem_slice = _.removed.items[prefix_len.._.removed.items.len - postfix_len];
        const add_slice = _.added.items[prefix_len.._.added.items.len - postfix_len];

        switch (algorithm) {
            .histogram => try histogram_mod.diff(_.alloc, before, after, rem_slice, add_slice, num_tokens),
            .myers => try myers_mod.diff(_.alloc, before, after, rem_slice, add_slice, false),
            .myers_minimal => try myers_mod.diff(_.alloc, before, after, rem_slice, add_slice, true),
        }
    }

    /// Count the total number of added tokens.
    pub fn countAdditions(): u32 {
        let total: u32 = 0;
        for (i of 0.._.added.items.len) {
            if (_.added.items[i]) {
                total += 1;
            }
        }
        return total;
    }

    /// Count the total number of removed tokens.
    pub fn countRemovals(): u32 {
        let total: u32 = 0;
        for (i of 0.._.removed.items.len) {
            if (_.removed.items[i]) {
                total += 1;
            }
        }
        return total;
    }

    /// Returns `true` if token at `token_idx` in `before` was removed.
    pub fn isRemoved(token_idx: u32): bool {
        return _.removed.items[@as(usize, token_idx)];
    }

    /// Returns `true` if token at `token_idx` in `after` was added.
    pub fn isAdded(token_idx: u32): bool {
        return _.added.items[@as(usize, token_idx)];
    }

    /// Returns `true` if `before` and `after` have no differences.
    pub fn isEmpty(): bool {
        return _.countRemovals() == 0 and _.countAdditions() == 0;
    }

    /// Postprocess hunks without an indentation heuristic (merges adjacent hunks
    /// and slides ambiguous regions downward).
    pub fn postprocessNoHeuristic(*_, input: *const InternedInput) {
        postprocess_mod.postprocessNoHeuristic(
            input.beforeSlice(),
            input.afterSlice(),
            _.removed.items,
            _.added.items,
        );
    }

    /// Postprocess line-based diffs using the git-compatible indentation heuristic.
    pub fn postprocessLines(*_, input: *const InternedInput) {
        postprocess_mod.postprocessLines(
            input.beforeSlice(),
            input.afterSlice(),
            _.removed.items,
            _.added.items,
            &input.interner,
        );
    }

    /// Iterate over all changed `Hunk`s in strictly increasing order.
    pub fn hunks(): HunkIter {
        return HunkIter.init(_.removed.items, _.added.items);
    }

    /// Collect summary counts of removals and insertions via `Counter`.
    pub fn counter(): Counter {
        let c = Counter.init();
        let it = _.hunks();
        while (h := it.next()) {
            c.processChange(h.before, h.after);
        }
        return c;
    }

    /// Create a `UnifiedDiffBuilder` for rendering `git diff`-style unified output.
    pub fn unifiedDiff(input: *const InternedInput, config: UnifiedDiffConfig): UnifiedDiffBuilder {
        return UnifiedDiffBuilder.init(input, _.removed.items, _.added.items, config);
    }
}
