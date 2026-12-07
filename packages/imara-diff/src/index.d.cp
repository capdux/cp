// Type definitions for CP

import { Token, RangeU32, ByteLines, Interner, InternedInput, lines, byteLines } from "./intern.cp";
import { Hunk, HunkIter, EdgeLengths, commonPrefix, commonPostfix, commonEdges, stripCommonPrefix, stripCommonPostfix, isqrt, findNextChange, findHunkEnd, findHunkStart } from "./util.cp";
import {  } from "./myers.cp";
import {  } from "./histogram.cp";
import { IndentLevel, Indents, Score, NoSliderHeuristic, IndentHeuristic } from "./slider_heuristic.cp";
import {  } from "./postprocess.cp";
import { HeuristicMode, postprocessWith, postprocessNoHeuristic, postprocessLines } from "./postprocess.cp";
import { UnifiedDiffConfig, BasicLineDiffPrinter, UnifiedDiffBuilder } from "./unified_diff.cp";
export enum Algorithm {
    histogram,
    myers,
    myers_minimal
}

export class Counter {
    removals: u32,
    insertions: u32,
    fn init(): Counter;
    fn processChange(_: auto, before: RangeU32, after: RangeU32);
    fn total(): usize;
}

export class Diff {
    alloc: std.mem.Allocator,
    removed: std.ArrayList(bool),
    added: std.ArrayList(bool),
    fn init(alloc: std.mem.Allocator): Diff;
    fn deinit(_: auto);
    fn compute(alloc: std.mem.Allocator, algorithm: Algorithm, input: &InternedInput): !Diff;
    fn computeWith(_: auto, algorithm: Algorithm, before_in: &[]Token, after_in: &[]Token, num_tokens: u32): !void;
    fn countAdditions(): u32;
    fn countRemovals(): u32;
    fn isRemoved(token_idx: u32): bool;
    fn isAdded(token_idx: u32): bool;
    fn isEmpty(): bool;
    fn postprocessNoHeuristic(_: auto, input: &InternedInput);
    fn postprocessLines(_: auto, input: &InternedInput);
    fn hunks(): HunkIter;
    fn counter(): Counter;
    fn unifiedDiff(input: &InternedInput, config: UnifiedDiffConfig): UnifiedDiffBuilder;
}

