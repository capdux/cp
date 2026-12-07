// Type definitions for CP

import { readU32LE } from "cap:bin";
import { isValidUtf8, decodeCodepoint } from "cap:utf8";
import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";
export enum PrecompiledError {
    ParseError,
    NormalizedInvalidUtf8,
    InvalidBase64,
    OutOfMemory
}

export fn unitHasLeaf(unit: ArrayUnit): bool;
export fn unitValue(unit: ArrayUnit): isize;
export fn unitLabel(unit: ArrayUnit): usize;
export fn unitOffset(unit: ArrayUnit): usize;
export class DoubleArray {
    array: []ArrayUnit,
    fn init(array: []ArrayUnit): DoubleArray;
    fn empty(): DoubleArray;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn commonPrefixSearch(alloc: std.mem.Allocator, key: &[]u8): []isize ! std.mem.Allocator.Error;
    fn firstPrefixMatch(key: &[]u8): isize?;
}

export class ParsedCharsmap {
    normalized_blob: &[]u8,
    trie_blob: []ArrayUnit,
}

export fn parseCharsmap(alloc: std.mem.Allocator, raw: &[]u8): !ParsedCharsmap;
export fn isCombiningMark(cp: u32): bool;
export fn nextGraphemeLen(s: &[]u8, offset: usize): usize;
export class Precompiled {
    precompiled_charsmap: []u8,
    normalized: []u8,
    trie: DoubleArray,
    fn fromBytes(alloc: std.mem.Allocator, precompiled_charsmap: &[]u8): !Precompiled;
    fn from(alloc: std.mem.Allocator, precompiled_charsmap: &[]u8): !Precompiled;
    fn fromBase64(alloc: std.mem.Allocator, encoded: &[]u8): !Precompiled;
    fn toBase64(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn transform(chunk: &[]u8): (&[]u8)?;
    fn normalizeString(alloc: std.mem.Allocator, original: &[]u8): []u8 ! std.mem.Allocator.Error;
}

