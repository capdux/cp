// Type definitions for CP

export class Header {
    list: bool,
    payload_length: usize,
    fn defaultValue(): Header;
    fn create(list: bool, payload_length: usize): Header;
    fn eq(other: Header): bool;
}

export class BufMut {
    data: []u8,
    fn create(): BufMut;
    fn putU8(_: auto, byte: u8);
    fn putSlice(_: auto, src: &[]u8);
    fn len(): usize;
    fn isEmpty(): bool;
    fn asSlice(): &[]u8;
    fn clear(_: auto);
    fn deinit(_: auto);
}

export class BufCursor {
    data: &[]u8,
    pos: usize,
    fn create(data: &[]u8): BufCursor;
    fn remaining(): usize;
    fn hasRemaining(): bool;
    fn peek(): u8;
    fn remainingSlice(): &[]u8;
    fn takeSlice(_: auto, n: usize): &[]u8;
    fn advance(_: auto, n: usize);
}

export enum DecodeErrorKind {
    None,
    Overflow,
    LeadingZero,
    InputTooShort,
    NonCanonicalSingleByte,
    NonCanonicalSize,
    UnexpectedLength,
    UnexpectedString,
    UnexpectedList,
    ListLengthMismatch,
    Custom
}

export class DecodeError {
    kind: DecodeErrorKind,
    needed: usize?,
    expected: usize,
    got: usize,
    message: string,
    fn make(kind: DecodeErrorKind, message: string): DecodeError;
    fn none(): DecodeError;
    fn overflow(): DecodeError;
    fn leadingZero(): DecodeError;
    fn nonCanonicalSingleByte(): DecodeError;
    fn nonCanonicalSize(): DecodeError;
    fn unexpectedLength(): DecodeError;
    fn unexpectedString(): DecodeError;
    fn unexpectedList(): DecodeError;
    fn custom(msg: string): DecodeError;
    fn inputTooShort(needed: usize?): DecodeError;
    fn listLengthMismatch(expected: usize, got: usize): DecodeError;
    fn display(): string;
    fn eq(other: DecodeError): bool;
}

export class DecodeResult {
    ok: bool,
    value: T,
    err: DecodeError,
    fn fromOk(val: T): DecodeResult<T>;
    fn fromErr(err: DecodeError, fallback: T): DecodeResult<T>;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn zerolessView(v: &[]u8): &[]u8;
export fn zeroless_view(v: &[]u8): &[]u8;
export fn lengthOfLength(payload_length: usize): usize;
export fn length_of_length(payload_length: usize): usize;
export fn constAdd(a: usize, b: usize): usize;
export fn const_add(a: usize, b: usize): usize;
export fn encodeHeader(h: Header, out: &mut BufMut);
export fn lengthBytes(bytes: &[]u8): usize;
export fn encodeBytes(bytes: &[]u8, out: &mut BufMut);
export fn lengthString(s: string): usize;
export fn encodeString(s: string, out: &mut BufMut);
export fn lengthU8(v: u8): usize;
export fn encodeU8(v: u8, out: &mut BufMut);
export fn lengthBool(v: bool): usize;
export fn encodeBool(v: bool, out: &mut BufMut);
export fn lengthU64(v: u64): usize;
export fn encodeU64(v: u64, out: &mut BufMut);
export fn lengthU16(v: u16): usize;
export fn encodeU16(v: u16, out: &mut BufMut);
export fn lengthU32(v: u32): usize;
export fn encodeU32(v: u32, out: &mut BufMut);
export fn lengthUsize(v: usize): usize;
export fn encodeUsize(v: usize, out: &mut BufMut);
export fn lengthU128(v: u128): usize;
export fn encodeU128(v: u128, out: &mut BufMut);
export fn lengthU256Be(beBytes: &[]u8): usize;
export fn encodeU256Be(beBytes: &[]u8, out: &mut BufMut);
export fn listLengthBytes(items: &[]&[]u8): usize;
export fn encodeListBytes(items: &[]&[]u8, out: &mut BufMut);
export fn listLengthU64(items: &[]u64): usize;
export fn encodeListU64(items: &[]u64, out: &mut BufMut);
export fn encodeListRaw(encodedPayload: &[]u8, out: &mut BufMut);
export fn decodeHeader(cursor: &mut BufCursor): DecodeResult<Header>;
export fn decodeBytes(cursor: &mut BufCursor): DecodeResult<ByteSlice>;
export fn decodeBytesExact(cursor: &mut BufCursor, expectedLen: usize): DecodeResult<ByteSlice>;
export fn decodeString(cursor: &mut BufCursor): DecodeResult<ByteSlice>;
export fn decodeU8(cursor: &mut BufCursor): DecodeResult<u8>;
export fn decodeU16(cursor: &mut BufCursor): DecodeResult<u16>;
export fn decodeU32(cursor: &mut BufCursor): DecodeResult<u32>;
export fn decodeU64(cursor: &mut BufCursor): DecodeResult<u64>;
export fn decodeUsize(cursor: &mut BufCursor): DecodeResult<usize>;
export fn decodeU128(cursor: &mut BufCursor): DecodeResult<u128>;
export fn decodeBool(cursor: &mut BufCursor): DecodeResult<bool>;
export fn decodeU256Be(cursor: &mut BufCursor): DecodeResult<ByteVec>;
export fn decodeListU64(cursor: &mut BufCursor): DecodeResult<U64Vec>;
export class Rlp {
    payload_view: BufCursor,
    fn create(payload: &[]u8): DecodeResult<Rlp>;
    fn isEmpty(): bool;
    fn remaining(): usize;
    fn getNextBytes(_: auto): DecodeResult<OptBytes>;
    fn getNextU64(_: auto): DecodeResult<OptU64>;
    fn getNextU32(_: auto): DecodeResult<OptU32>;
    fn getNextU16(_: auto): DecodeResult<OptU16>;
    fn getNextU8(_: auto): DecodeResult<OptU8>;
    fn getNextBool(_: auto): DecodeResult<OptBool>;
    fn getNextString(_: auto): DecodeResult<OptBytes>;
}

