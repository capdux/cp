// Type definitions for CP

import { Bytes, BytesMut, Ordering } from "../../bytes/src/index.cp";
export class Utf8Error {
    valid_up_to: usize,
    error_len: usize?,
    fn validUpTo(): usize;
    fn errorLen(): usize?;
    fn eql(other: Utf8Error): bool;
    fn description(): &[]u8;
}

export class FromUtf8Error {
    bytes: Bytes,
    err: Utf8Error,
    fn intoBytes(): Bytes;
    fn asBytes(): &[]u8;
    fn utf8Error(): Utf8Error;
    fn eql(other: FromUtf8Error): bool;
    fn description(): &[]u8;
}

export union FromUtf8Result {
    Ok: ByteString,
    Err: FromUtf8Error,
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrap(): !ByteString;
    fn unwrapErr(): !FromUtf8Error;
}

export union Bound {
    Included: usize,
    Excluded: usize,
    Unbounded: void,
}

export class RangeBounds {
    start: Bound,
    end: Bound,
    fn range(start: usize, end: usize): RangeBounds;
    fn rangeInclusive(start: usize, end: usize): RangeBounds;
    fn rangeFrom(start: usize): RangeBounds;
    fn rangeTo(end: usize): RangeBounds;
    fn rangeToInclusive(end: usize): RangeBounds;
    fn rangeFull(): RangeBounds;
}

export class SplitPair {
    first: ByteString,
    second: ByteString,
}

export fn isAsciiSlice(slice: &[]u8): bool;
export fn validateUtf8Strict(bytes: &[]u8): Utf8Error?;
export fn validateUtf8(bytes: &[]u8): Utf8Error?;
export fn isCharBoundary(s: &[]u8, idx: usize): bool;
export fn isUtf8CharBoundary(s: &[]u8, idx: usize): bool;
export class ByteString {
    inner: Bytes,
    fn new(): ByteString;
    fn default(): ByteString;
    fn fromStatic(src: &[]u8): ByteString;
    fn fromOwner(owner: &[]u8): !ByteString;
    fn fromUtf8(bytes: Bytes): FromUtf8Result;
    fn fromBytesUnchecked(src: Bytes): ByteString;
    fn fromStr(value: &[]u8): !ByteString;
    fn tryFromSlice(value: &[]u8): !ByteString;
    fn tryFromBytes(value: Bytes): !ByteString;
    fn tryFromBytesMut(value: BytesMut): !ByteString;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asStr(): &[]u8;
    fn asBytes(): Bytes;
    fn asSlice(): &[]u8;
    fn intoBytes(): Bytes;
    fn clone(): ByteString;
    fn isCharBoundary(idx: usize): bool;
    fn slice(start: usize, end: usize): !ByteString;
    fn sliceRange(range: RangeBounds): !ByteString;
    fn sliceRef(subset: &[]u8): !ByteString;
    fn splitOff(_: auto, at: usize): !ByteString;
    fn splitTo(_: auto, at: usize): !ByteString;
    fn splitAt(mid: usize): !SplitPair;
    fn truncate(_: auto, new_len: usize): !void;
    fn advance(_: auto, cnt: usize): !void;
    fn eql(other: ByteString): bool;
    fn eqlStr(other: &[]u8): bool;
    fn cmp(other: ByteString): Ordering;
    fn cmpStr(other: &[]u8): Ordering;
    fn hash(): u64;
    fn startsWith(prefix: &[]u8): bool;
    fn endsWith(suffix: &[]u8): bool;
    fn trimSlice(): &[]u8;
    fn trim(): ByteString;
    fn contains(needle: &[]u8): bool;
    fn toOwnedString(alloc: std.mem.Allocator): ![]u8;
    fn serializeJson(alloc: std.mem.Allocator): ![]u8;
    fn deserializeJson(alloc: std.mem.Allocator, input: &[]u8): !ByteString;
}

