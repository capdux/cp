// Type definitions for CP

import { encodeUtf8, isValidScalar } from "./char_utf8.cp";
export class Utf8Range {
    start: u8,
    end: u8,
    fn new(start: u8, end: u8): Utf8Range;
    fn matches(b: u8): bool;
    fn eql(other: Utf8Range): bool;
    fn format(buf: []u8): !&[]u8;
}

export enum Utf8SequenceKind {
    One,
    Two,
    Three,
    Four
}

export class Utf8Sequence {
    kind: Utf8SequenceKind,
    ranges: [4]Utf8Range,
    fn one(r0: Utf8Range): Utf8Sequence;
    fn two(r0: Utf8Range, r1: Utf8Range): Utf8Sequence;
    fn three(r0: Utf8Range, r1: Utf8Range, r2: Utf8Range): Utf8Sequence;
    fn four(r0: Utf8Range, r1: Utf8Range, r2: Utf8Range, r3: Utf8Range): Utf8Sequence;
    fn fromEncodedRange(start: &[]u8, end: &[]u8): Utf8Sequence;
    fn len(): usize;
    fn asSlice(_: auto): &[]Utf8Range;
    fn matches(bytes: &[]u8): bool;
    fn matchesExact(bytes: &[]u8): bool;
    fn eql(other: Utf8Sequence): bool;
    fn format(buf: []u8): !&[]u8;
}

export class ScalarRange {
    start: u32,
    end: u32,
    fn new(start: u32, end: u32): ScalarRange;
    fn split(): struct { r1: ScalarRange, r2: ScalarRange }?;
    fn isValid(): bool;
    fn isAscii(): bool;
    fn asAscii(): Utf8Range?;
    fn encode(start_buf: []u8, end_buf: []u8): usize;
}

export fn maxScalarValue(nbytes: usize): u32;
export class Utf8Sequences {
    stack: [STACK_CAP]ScalarRange,
    stack_len: usize,
    fn new(start: u32, end: u32): Utf8Sequences;
    fn reset(_: auto, start: u32, end: u32);
    fn push(_: auto, start: u32, end: u32);
    fn pop(_: auto): ScalarRange?;
    fn next(_: auto): Utf8Sequence?;
    fn collect(_: auto, allocator: std.mem.Allocator): ![]Utf8Sequence;
}

export fn matchesAny(seqs: &[]Utf8Sequence, bytes: &[]u8): bool;
export fn matchesAnyExact(seqs: &[]Utf8Sequence, bytes: &[]u8): bool;
