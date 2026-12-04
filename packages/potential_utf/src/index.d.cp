// Type definitions for CP

export fn putfBuildLeadLut(): [256]u8;
export fn putfSkipAscii(bytes: &[]u8, start: usize): usize;
export fn putfIsCont(b: u8): bool;
export fn putfValidSeqLen(bytes: &[]u8, pos: usize): usize;
export fn putfMaximalSubpart(bytes: &[]u8, pos: usize): usize;
export fn putfEncodeScalar(scalar: u32, out: []u8, w: usize): usize;
export fn putfWriteReplacement(out: []u8, w: usize): usize;
export fn putfWriteHexU16(val: u16, out: []u8, w: usize): usize;
export fn putfWriteDecU8(val: u8, out: []u8, w: usize): usize;
export enum Ordering {
    Less,
    Equal,
    Greater
}

export class Utf8Error {
    valid_up_to: usize,
    error_len: usize,
    has_error_len: bool,
    fn validUpTo(): usize;
    fn errorLen(): usize?;
}

export class DecodeUtf16Error {
    code: u16,
    fn unpairedSurrogate(): u16;
}

export class CharTryFromError {
    raw: u32,
}

export class RawBytesULE3 {
    bytes: [3]u8,
    fn fromBytes(b: [3]u8): RawBytesULE3;
}

export class LengthHint {
    lower: usize,
    upper: usize,
    has_upper: bool,
    fn between(lower: usize, upper: usize): LengthHint;
    fn exact(n: usize): LengthHint;
    fn atLeast(n: usize): LengthHint;
    fn lowerBound(): usize;
    fn upperBound(): usize?;
}

export class Part {
    category: string,
    value: string,
}

export class WriteableSink {
    buf: []u8,
    pos: usize,
    error_parts: usize,
    overflow: bool,
    fn init(out: []u8): WriteableSink;
    fn writeBytes(_: auto, s: &[]u8): bool;
    fn writeChar(_: auto, scalar: u32): bool;
    fn writeErrorReplacement(_: auto): bool;
    fn written(): &[]u8;
}

export class TryWriteResult {
    fmt_ok: bool,
    valid: bool,
    bytes_written: usize,
    first_error_offset: usize,
    error_count: usize,
}

export trait Writeable {
    fn tryWriteToParts(sink: &mut WriteableSink): TryWriteResult;
    fn writeableLengthHint(): LengthHint;
}

export trait Display {
    fn fmtDisplay(out: []u8): usize;
}

export trait DebugFmt {
    fn fmtDebug(out: []u8): usize;
}

export trait From {
    fn from(val: T): Self;
}

export trait AsULE3 {
    fn toUnaligned(): RawBytesULE3;
    fn fromUnaligned(ule: RawBytesULE3): Self;
}

export class PotentialUtf8 {
    bytes: &[]u8,
    fn fromBytes(b: &[]u8): PotentialUtf8;
    fn fromStr(s: string): PotentialUtf8;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isValidUtf8(): bool;
    fn validateUtf8(): Utf8Error?;
    fn tryAsStr(): string?;
    fn toValidPrefix(): &[]u8;
    fn decodeLossy(out: []u8): usize;
    fn eqStr(other: string): bool;
    fn cmpBytes(other: PotentialUtf8): Ordering;
    fn cmpStr(other: string): Ordering;
}

export class DecodeUtf16Item {
    scalar: u32,
    is_err: bool,
    unpaired: u16,
}

export class PotentialUtf16Chars {
    units: &[]u16,
    pos: usize,
    fn nextChecked(_: auto): DecodeUtf16Item?;
    fn next(_: auto): u32?;
    fn remaining(): usize;
}

export class PotentialUtf16 {
    units: &[]u16,
    fn fromSlice(u: &[]u16): PotentialUtf16;
    fn asSlice(): &[]u16;
    fn len(): usize;
    fn isEmpty(): bool;
    fn chars(): PotentialUtf16Chars;
    fn isValidUtf16(): bool;
    fn toUtf8Lossy(out: []u8): usize;
    fn cmpUnits(other: PotentialUtf16): Ordering;
}

export class PotentialCodePoint {
    raw: u32,
    fn fromU32(v: u32): PotentialCodePoint;
    fn fromChar(c: u32): PotentialCodePoint;
    fn fromU24(c: u32): PotentialCodePoint;
    fn fromLeBytes(b: [3]u8): PotentialCodePoint;
    fn tryFromU32(v: u32): PotentialCodePoint?;
    fn toU32(): u32;
    fn toLeBytes(): [3]u8;
    fn isValidScalar(): bool;
    fn tryToChar(): u32?;
    fn toCharLossy(): u32;
    fn toCharUnchecked(): u32;
    fn toCharOrReplacement(): u32;
    fn encodeUtf8Lossy(out: []u8): usize;
    fn cmpCodePoint(other: PotentialCodePoint): Ordering;
    fn eqChar(c: u32): bool;
}

