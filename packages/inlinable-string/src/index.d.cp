// Type definitions for CP

import { INLINE_STRING_CAPACITY, InlineString, hashStrBytes, isUtf8CharBoundary } from "./inline_string.cp";
import { OwnedString, StringExtError, decodeUtf16Lossy, decodeUtf16Strict, decodeUtf8Lossy } from "./string_ext.cp";
import { SerdeStringError, deserializeJsonStr, serializeJsonStr } from "./serde_impl.cp";
export enum StorageKind {
    Inline,
    Heap
}

export class InlinableString {
    alloc: std.mem.Allocator,
    kind: StorageKind,
    inline_buf: InlineString,
    heap_buf: OwnedString,
    fn new(alloc: std.mem.Allocator): InlinableString;
    fn default(alloc: std.mem.Allocator): InlinableString;
    fn withCapacity(alloc: std.mem.Allocator, cap: usize): !InlinableString;
    fn fromStr(alloc: std.mem.Allocator, s: &[]u8): InlinableString ! StringExtError;
    fn fromInline(alloc: std.mem.Allocator, inl: InlineString): InlinableString;
    fn fromOwned(alloc: std.mem.Allocator, owned: OwnedString): InlinableString;
    fn fromUtf8(alloc: std.mem.Allocator, raw: &[]u8): InlinableString ! StringExtError;
    fn fromUtf8Lossy(alloc: std.mem.Allocator, raw: &[]u8): !InlinableString;
    fn fromUtf16(alloc: std.mem.Allocator, units: &[]u16): InlinableString ! StringExtError;
    fn fromUtf16Lossy(alloc: std.mem.Allocator, units: &[]u16): !InlinableString;
    fn fromChars(alloc: std.mem.Allocator, chars: &[]u21): InlinableString ! StringExtError;
    fn fromSlices(alloc: std.mem.Allocator, slices: &[]&[]u8): InlinableString ! StringExtError;
    fn fromJson(alloc: std.mem.Allocator, json: &[]u8): InlinableString ! SerdeStringError;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !InlinableString;
    fn intoBytes(_: auto): ![]u8;
    fn isInline(): bool;
    fn isHeap(): bool;
    fn asStr(): &[]u8;
    fn asBytes(): &[]u8;
    fn asMutBytes(_: auto): []u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn clear(_: auto);
    fn promoteToHeap(_: auto, min_cap: usize): void ! StringExtError;
    fn reserve(_: auto, additional: usize): void ! StringExtError;
    fn reserveExact(_: auto, additional: usize): void ! StringExtError;
    fn shrinkToFit(_: auto);
    fn pushStr(_: auto, s: &[]u8): void ! StringExtError;
    fn push(_: auto, ch: u21): void ! StringExtError;
    fn extendChars(_: auto, chars: &[]u21): void ! StringExtError;
    fn extendSlices(_: auto, slices: &[]&[]u8): void ! StringExtError;
    fn truncate(_: auto, new_len: usize): void ! StringExtError;
    fn pop(_: auto): u21?;
    fn remove(_: auto, idx: usize): u21 ! StringExtError;
    fn insert(_: auto, idx: usize, ch: u21): void ! StringExtError;
    fn insertStr(_: auto, idx: usize, s: &[]u8): void ! StringExtError;
    fn retain(_: auto, predicate: (u21) => bool);
    fn sliceRange(start: usize, end: usize): &[]u8 ! StringExtError;
    fn sliceTo(end: usize): &[]u8 ! StringExtError;
    fn sliceFrom(start: usize): &[]u8 ! StringExtError;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn eql(other: InlinableString): bool;
    fn eqlStr(other: &[]u8): bool;
    fn order(other: InlinableString): std.math.Order;
    fn orderStr(other: &[]u8): std.math.Order;
    fn hash(): u64;
    fn startsWith(prefix: &[]u8): bool;
    fn endsWith(suffix: &[]u8): bool;
    fn contains(needle: &[]u8): bool;
    fn find(needle: &[]u8): usize?;
    fn rfind(needle: &[]u8): usize?;
    fn trim(): &[]u8;
    fn writeStr(_: auto, s: &[]u8): void ! StringExtError;
    fn writeChar(_: auto, ch: u21): void ! StringExtError;
    fn concat(alloc: std.mem.Allocator, other: &[]u8): InlinableString ! StringExtError;
    fn splitOff(_: auto, at: usize): InlinableString ! StringExtError;
    fn drainRange(_: auto, start: usize, end: usize): InlinableString ! StringExtError;
    fn repeat(alloc: std.mem.Allocator, n: usize): InlinableString ! StringExtError;
    fn replace(alloc: std.mem.Allocator, needle: &[]u8, replacement: &[]u8): InlinableString ! StringExtError;
    fn charCount(): usize;
    fn intoOwnedString(_: auto): OwnedString ! StringExtError;
}

export class CharsIter {
    bytes: &[]u8,
    pos: usize,
    fn init(s: &[]u8): CharsIter;
    fn next(_: auto): u21?;
}

