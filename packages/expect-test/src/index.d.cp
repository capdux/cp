// Type definitions for CP

import { diff, Chunk, ChunkKind } from "dissimilar";
import { ExpectError, StrLitTag, StrLitKind, ByteRange, Location, LinesWithEnds, linesWithEnds, trimIndent, unindent, indentText, litKindForPatch, formatPatch, locateEnd, findStrLitLen, Indel, Patchwork } from "./patch.cp";
export fn updateExpect(): bool;
export class Position {
    file: &[]u8,
    line: u32,
    column: u32,
    fn new(file: &[]u8, line: u32, column: u32): Position;
    fn formatAlloc(alloc: std.mem.Allocator): []u8 ! ExpectError;
}

export class CheckResult {
    matched: bool,
    expected: []u8,
    actual: []u8,
    report: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Expect {
    position: Position,
    data: &[]u8,
    do_indent: bool,
    fn new(data: &[]u8): Expect;
    fn at(file: &[]u8, line: u32, column: u32, data: &[]u8): Expect;
    fn indent(_: auto, yes: bool);
    fn getData(): &[]u8;
    fn trimmed(alloc: std.mem.Allocator): []u8 ! ExpectError;
    fn checkEq(alloc: std.mem.Allocator, actual: &[]u8): CheckResult ! ExpectError;
    fn assertEq(alloc: std.mem.Allocator, actual: &[]u8): void ! ExpectError;
    fn assertDebugEq(alloc: std.mem.Allocator, value: auto): void ! ExpectError;
    fn locate(file_text: &[]u8): Location?;
}

export class ExpectFile {
    path: &[]u8,
    position: &[]u8,
    fn new(path: &[]u8): ExpectFile;
    fn at(path: &[]u8, position: &[]u8): ExpectFile;
    fn readData(alloc: std.mem.Allocator): []u8 ! ExpectError;
    fn writeData(contents: &[]u8): void ! ExpectError;
    fn checkEq(alloc: std.mem.Allocator, actual: &[]u8): CheckResult ! ExpectError;
    fn assertEq(alloc: std.mem.Allocator, actual: &[]u8): void ! ExpectError;
    fn assertDebugEq(alloc: std.mem.Allocator, value: auto): void ! ExpectError;
}

export class FileRuntime {
    path: &[]u8,
    original_text: []u8,
    patchwork: Patchwork,
    fn new(alloc: std.mem.Allocator, exp: Expect): FileRuntime ! ExpectError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn update(_: auto, alloc: std.mem.Allocator, exp: Expect, actual: &[]u8): void ! ExpectError;
}

export fn formatDiff(alloc: std.mem.Allocator, expected: &[]u8, actual: &[]u8): []u8 ! ExpectError;
export fn formatChunks(alloc: std.mem.Allocator, chunks: &[]Chunk): []u8 ! ExpectError;
export fn formatFailure(alloc: std.mem.Allocator, position: &[]u8, expected: &[]u8, actual: &[]u8, show_help: bool): []u8 ! ExpectError;
export fn normalizeCrLf(alloc: std.mem.Allocator, input: &[]u8): []u8 ! ExpectError;
