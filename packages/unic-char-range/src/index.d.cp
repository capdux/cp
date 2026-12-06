// Type definitions for CP

import { Vec } from "cap:collections";
export fn isValidScalar(cp: u32): bool;
export fn stepForward(ch: u32): u32;
export fn stepBackward(ch: u32): u32;
export enum Ordering {
    Less,
    Equal,
    Greater
}

export enum BoundKind {
    Included,
    Excluded,
    Unbounded
}

export class CharBound {
    kind: BoundKind,
    value: u32,
    fn included(ch: u32): CharBound;
    fn excluded(ch: u32): CharBound;
    fn unbounded(): CharBound;
}

export class SizeHint {
    lower: usize,
    upper: usize?,
}

export class CompactRange {
    start: u32,
    end: u32,
    fn len(): usize;
    fn isEmpty(): bool;
    fn toScalar(compact_idx: u32): u32;
    fn fromScalar(ch: u32): u32;
}

export class CharRangePair {
    left: CharRange,
    right: CharRange,
}

export class CharRange {
    low: u32,
    high: u32,
    fn closed(start: u32, stop: u32): CharRange;
    fn openRight(start: u32, stop: u32): CharRange;
    fn openLeft(start: u32, stop: u32): CharRange;
    fn open(start: u32, stop: u32): CharRange;
    fn bound(start: CharBound, stop: CharBound): CharRange;
    fn all(): CharRange;
    fn assignedNormalPlanes(): CharRange;
    fn empty(): CharRange;
    fn single(ch: u32): CharRange;
    fn contains(ch: u32): bool;
    fn tryCmpChar(ch: u32): Ordering?;
    fn cmpChar(ch: u32): Ordering;
    fn len(): usize;
    fn isEmpty(): bool;
    fn iter(): CharIter;
    fn equals(other: CharRange): bool;
    fn compactRange(): CompactRange;
    fn nth(index: usize): u32?;
    fn splitAt(mid: usize): CharRangePair;
}

export class CharIter {
    low: u32,
    high: u32,
    fn fromRange(range: CharRange): CharIter;
    fn toRange(): CharRange;
    fn stepForwardInternal(_: auto);
    fn stepBackwardInternal(_: auto);
    fn isFinished(): bool;
    fn isEmpty(): bool;
    fn next(_: auto): u32?;
    fn nextBack(_: auto): u32?;
    fn peek(): u32?;
    fn peekBack(): u32?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn last(): u32?;
    fn max(): u32?;
    fn min(_: auto): u32?;
    fn nth(_: auto, n: usize): u32?;
    fn count(_: auto): usize;
    fn rev(): RevCharIter;
    fn collect(_: auto): []u32;
}

export class RevCharIter {
    inner: CharIter,
    fn next(_: auto): u32?;
    fn nextBack(_: auto): u32?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn collect(_: auto): []u32;
}

export fn charsClosed(start: u32, stop: u32): CharRange;
export fn charsOpenRight(start: u32, stop: u32): CharRange;
export fn charsAll(): CharRange;
