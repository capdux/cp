// Type definitions for CP

import { Ordering, Poll, Infallible, hasCustomSequence, cardinality, first, last, next, previous, nextCycle, previousCycle, next as seqNext, previous as seqPrevious } from "./sequence";
export fn All(comptime T: type): type;
export fn ReverseAll(comptime T: type): type;
export fn RangeIter(comptime T: type): type;
export fn CycleIter(comptime T: type): type;
export fn all(comptime T: type): All(T);
export fn reverseAll(comptime T: type): ReverseAll(T);
export fn range(comptime T: type, start: T, end_inclusive: T): RangeIter(T);
export fn cycle(comptime T: type): CycleIter(T);
export fn nth(comptime T: type, index: usize): T?;
export fn indexOf(comptime T: type, target: T): usize?;
export fn collectAll(comptime T: type, alloc: std.mem.Allocator): ![]T;
export fn collectReverseAll(comptime T: type, alloc: std.mem.Allocator): ![]T;
export class LawReport {
    passed: bool,
    expected_cardinality: usize,
    forward_count: usize,
    reverse_count: usize,
}

export fn verifyLaws(comptime T: type): LawReport;
