// Type definitions for CP

import { Vec } from "cap:collections";
import { find as findChars, charsSliceEqual } from "./find.cp";
import { Range, RangeBounds, RangeBoundsKind, RangePair, IndexSpan, slice, utf8CharLen, decodeUtf8Chars } from "./range.cp";
export enum ChunkKind {
    Equal,
    Delete,
    Insert
}

export class Chunk {
    kind: ChunkKind,
    text: &[]u8,
    fn equal(text: &[]u8): Chunk;
    fn delete(text: &[]u8): Chunk;
    fn insert(text: &[]u8): Chunk;
    fn isEqual(): bool;
    fn isDelete(): bool;
    fn isInsert(): bool;
    fn eql(other: Chunk): bool;
    fn formatDebug(out: &mut []u8);
}

export enum DiffKind {
    Equal,
    Delete,
    Insert
}

export class Diff {
    kind: DiffKind,
    range1: Range,
    range2: Range,
    fn equal(r1: Range, r2: Range): Diff;
    fn delete(r: Range): Diff;
    fn insert(r: Range): Diff;
    fn text(): Range;
    fn growLeft(_: auto, increment: usize);
    fn growRight(_: auto, increment: usize);
    fn shiftLeft(_: auto, increment: usize);
    fn shiftRight(_: auto, increment: usize);
}

export class Solution {
    text1: Range,
    text2: Range,
    diffs: []Diff,
    fn deinit(_: auto);
}

export fn pushBytes(out: &mut []u8, bytes: &[]u8);
export fn pushEscapedBytes(out: &mut []u8, bytes: &[]u8);
export fn vecInsertDiff(vec: &mut []Diff, index: usize, item: Diff);
export fn vecRemoveDiff(vec: &mut []Diff, index: usize): Diff;
export fn vecDrainDiff(vec: &mut []Diff, start: usize, end: usize);
export fn vecTruncateDiff(vec: &mut []Diff, new_len: usize);
export fn vecExtendDiff(dst: &mut []Diff, src: []Diff);
export fn diff(text1: &[]u8, text2: &[]u8): []Chunk;
export fn diffMain(input1: Range, input2: Range): Solution;
export fn compute(text1: Range, text2: Range): []Diff;
export fn bisect(text1: Range, text2: Range): []Diff;
export fn bisectSplit(text1: Range, text2: Range, x: usize, y: usize): []Diff;
export fn commonPrefix(text1: Range, text2: Range): usize;
export fn commonSuffix(text1: Range, text2: Range): usize;
export fn commonOverlap(input1: Range, input2: Range): usize;
export fn isSegmentationBoundary(doc: &[]u32, pos: usize): bool;
export fn boundaryDown(doc: &[]u32, pos: usize): usize;
export fn boundaryUp(doc: &[]u32, pos: usize): usize;
export fn skipOverlap(prev: Range, range: &mut Range);
export fn cleanupCharBoundary(solution: &mut Solution);
export fn cleanupSemantic(solution: &mut Solution);
export fn cleanupSemanticLossless(solution: &mut Solution);
export fn isAsciiAlphanumeric(ch: u32): bool;
export fn isAsciiWhitespace(ch: u32): bool;
export fn isControl(ch: u32): bool;
export fn cleanupSemanticScore(one: Range, two: Range): usize;
export fn cleanupMerge(solution: &mut Solution);
