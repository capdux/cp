// Type definitions for CP

export class DecodingError {
    code: u8,
    fn message(): string;
    fn toString(): string;
    fn debugName(): string;
}

export enum CowKind {
    Borrowed = 0,
    Owned = 1
}

export class DecodeResult {
    ok: bool,
    kind: CowKind,
    data: &[]u8,
    written: usize,
    err: DecodingError?,
    fn isOk(): bool;
    fn isErr(): bool;
    fn isBorrowed(): bool;
    fn isOwned(): bool;
    fn borrowed(slice: &[]u8): DecodeResult;
    fn owned(slice: &[]u8, n: usize): DecodeResult;
    fn fail(): DecodeResult;
}

export class EncodeResult {
    kind: CowKind,
    data: &[]u8,
    written: usize,
    required: usize,
    overflow: bool,
    fn isBorrowed(): bool;
    fn isOwned(): bool;
    fn isOk(): bool;
    fn borrowed(slice: &[]u8): EncodeResult;
    fn owned(slice: &[]u8, n: usize): EncodeResult;
    fn bufferTooSmall(need: usize): EncodeResult;
}

export enum Flavor {
    Cesu8 = 0,
    Mutf8 = 1
}

export class DecodeOptions {
    flavor: Flavor,
    lossy: bool,
}

export fn isValidUtf8(bytes: &[]u8): bool;
export fn fallbackContainsUtf84ByteCharHeader(bytes: &[]u8): bool;
export fn fallbackContainsNullOrUtf84ByteCharHeader(bytes: &[]u8): bool;
export fn u64RepeatU8(b: u8): u64;
export fn wordContainsNullByte(word: u64): bool;
export fn wordContainsUtf84ByteCharHeader(word: u64): bool;
export fn wordContainsNullOrUtf84ByteCharHeader(word: u64): bool;
export fn loadU64Le(bytes: &[]u8, offset: usize): u64;
export fn wordScanContainsUtf84ByteCharHeader(bytes: &[]u8): bool;
export fn wordScanContainsNullOrUtf84ByteCharHeader(bytes: &[]u8): bool;
export fn simdContainsUtf84ByteCharHeader(bytes: &[]u8): bool;
export fn simdContainsNullOrUtf84ByteCharHeader(bytes: &[]u8): bool;
export fn containsUtf84ByteCharHeader(bytes: &[]u8): bool;
export fn containsNullOrUtf84ByteCharHeader(bytes: &[]u8): bool;
export fn decodeSurrogate(second: u8, third: u8): u32;
export fn encodeCodePoint4(code_point: u32): [4]u8;
export fn decodeSurrogatePair(second: u8, third: u8, fifth: u8, sixth: u8): [4]u8;
export fn toSurrogatePair(code_point: u32): [2]u16;
export fn encodeSurrogate(surrogate: u16): [3]u8;
export fn internalDecodedLen(bytes: &[]u8, options: DecodeOptions): usize?;
export fn internalDecodeInto(bytes: &[]u8, options: DecodeOptions, out: []u8): DecodeResult;
export fn internalEncodedLen(value: &[]u8, flavor: Flavor): usize;
export fn internalEncodeInto(value: &[]u8, flavor: Flavor, out: []u8): EncodeResult;
export fn decodeLossyStrict(bytes: &[]u8, out: []u8): DecodeResult;
export fn decodeLossy(bytes: &[]u8, out: []u8): DecodeResult;
export fn decodeStrict(bytes: &[]u8, out: []u8): DecodeResult;
export fn decode(bytes: &[]u8, out: []u8): DecodeResult;
export fn encode(value: &[]u8, out: []u8): EncodeResult;
export fn encodeInto(value: &[]u8, out: []u8): EncodeResult;
export fn needsEncoded(value: &[]u8): bool;
export fn encodedLen(value: &[]u8): usize;
export fn isValidCesu8(bytes: &[]u8): bool;
export fn mutf8DecodeLossyStrict(bytes: &[]u8, out: []u8): DecodeResult;
export fn mutf8DecodeLossy(bytes: &[]u8, out: []u8): DecodeResult;
export fn mutf8DecodeStrict(bytes: &[]u8, out: []u8): DecodeResult;
export fn mutf8Decode(bytes: &[]u8, out: []u8): DecodeResult;
export fn mutf8Encode(value: &[]u8, out: []u8): EncodeResult;
export fn mutf8EncodeInto(value: &[]u8, out: []u8): EncodeResult;
export fn mutf8NeedsEncoded(value: &[]u8): bool;
export fn mutf8EncodedLen(value: &[]u8): usize;
export fn isValidMutf8(bytes: &[]u8): bool;
export class Mutf8 {
    _marker: u8,
    fn decodeLossyStrict(bytes: &[]u8, out: []u8): DecodeResult;
    fn decodeLossy(bytes: &[]u8, out: []u8): DecodeResult;
    fn decodeStrict(bytes: &[]u8, out: []u8): DecodeResult;
    fn decode(bytes: &[]u8, out: []u8): DecodeResult;
    fn encode(value: &[]u8, out: []u8): EncodeResult;
    fn encodeInto(value: &[]u8, out: []u8): EncodeResult;
    fn needsEncoded(value: &[]u8): bool;
    fn encodedLen(value: &[]u8): usize;
    fn isValid(bytes: &[]u8): bool;
    fn decodedLen(bytes: &[]u8): usize?;
    fn decodedLenLossy(bytes: &[]u8): usize;
}

export fn decodedLen(bytes: &[]u8): usize?;
export fn decodedLenLossy(bytes: &[]u8): usize;
export class Cesu8 {
    _marker: u8,
    fn decodeLossyStrict(bytes: &[]u8, out: []u8): DecodeResult;
    fn decodeLossy(bytes: &[]u8, out: []u8): DecodeResult;
    fn decodeStrict(bytes: &[]u8, out: []u8): DecodeResult;
    fn decode(bytes: &[]u8, out: []u8): DecodeResult;
    fn encode(value: &[]u8, out: []u8): EncodeResult;
    fn encodeInto(value: &[]u8, out: []u8): EncodeResult;
    fn needsEncoded(value: &[]u8): bool;
    fn encodedLen(value: &[]u8): usize;
    fn isValid(bytes: &[]u8): bool;
    fn decodedLen(bytes: &[]u8): usize?;
    fn decodedLenLossy(bytes: &[]u8): usize;
}

