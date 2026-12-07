// Type definitions for CP

import { memchr, memrchr, countByte, find } from "../../memchr/src/index.cp";
import { numChars } from "../../bytecount/src/index.cp";
export class Location {
    offset: usize,
    line: u32,
    column: usize,
    utf8_column: usize,
    fn eql(other: Location): bool;
}

export class ColumnInfo {
    column: usize,
    bytes_before: &[]u8,
}

export class ElementIter {
    data: &[]u8,
    index: usize,
    fn init(data: &[]u8): ElementIter;
    fn next(_: auto): u8?;
    fn peek(): u8?;
    fn remaining(): usize;
    fn reset(_: auto);
}

export class IndexedByte {
    index: usize,
    byte: u8,
}

export class IndexIter {
    data: &[]u8,
    index: usize,
    fn init(data: &[]u8): IndexIter;
    fn next(_: auto): IndexedByte?;
    fn remaining(): usize;
}

export class SpanBuilder {
    allocator: std.mem.Allocator,
    buffer: std.ArrayList(u8),
    fn init(allocator: std.mem.Allocator): SpanBuilder;
    fn deinit(_: auto);
    fn appendBytes(_: auto, bytes: &[]u8): !void;
    fn slice(): &[]u8;
    fn len(): usize;
    fn clear(_: auto);
}

export fn SplitResult(comptime X: type): type;
export fn naiveNumChars(bytes: &[]u8): usize;
export fn asciiEqIgnoreCase(a: u8, b: u8): bool;
export fn LocatedSpan(comptime X: type): type;
export fn newSpan(program: &[]u8): Span;
export fn position(comptime X: type, s: LocatedSpan(X)): SplitResult(X);
export fn tag(comptime X: type, s: LocatedSpan(X), tag_str: &[]u8): SplitResult(X)?;
export fn tagNoCase(comptime X: type, s: LocatedSpan(X), tag_str: &[]u8): SplitResult(X)?;
export fn takeUntil(comptime X: type, s: LocatedSpan(X), needle: &[]u8): SplitResult(X)?;
export fn take(comptime X: type, s: LocatedSpan(X), count: usize): SplitResult(X)?;
export fn takeWhile(comptime X: type, s: LocatedSpan(X), predicate: (u8) => bool): SplitResult(X);
export fn takeWhile1(comptime X: type, s: LocatedSpan(X), predicate: (u8) => bool): SplitResult(X)?;
export fn takeWhileMN(comptime X: type, s: LocatedSpan(X), m: usize, n: usize, predicate: (u8) => bool): SplitResult(X)?;
export fn takeTill(comptime X: type, s: LocatedSpan(X), predicate: (u8) => bool): SplitResult(X);
export fn rest(comptime X: type, s: LocatedSpan(X)): SplitResult(X);
export fn recognize(comptime X: type, start: LocatedSpan(X), end: LocatedSpan(X)): LocatedSpan(X);
