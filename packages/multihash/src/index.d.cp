// Type definitions for CP

export enum IoErrorKind {
    None,
    WriteZero,
    Interrupted,
    UnexpectedEof
}

export class IoError {
    kind: IoErrorKind,
    message: &[]u8,
    fn ok(): IoError;
    fn new(kind: IoErrorKind, msg: &[]u8): IoError;
    fn isOk(): bool;
    fn eql(other: IoError): bool;
}

export class IoCountResult {
    ok: bool,
    count: usize,
    err: IoError,
}

export class SliceReader {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): SliceReader;
    fn remaining(): &[]u8;
    fn remainingLen(): usize;
    fn isEmpty(): bool;
    fn read(_: auto, buf: []u8): IoCountResult;
    fn readExact(_: auto, buf: []u8): IoError;
    fn readByte(_: auto): u8?;
}

export class SliceWriter {
    buf: []u8,
    pos: usize,
    fn new(buf: []u8): SliceWriter;
    fn remainingLen(): usize;
    fn written(): &[]u8;
    fn write(_: auto, src: &[]u8): IoCountResult;
    fn writeAll(_: auto, src: &[]u8): IoError;
}

export class VecWriter {
    out: &mut []u8,
    fn new(out: &mut []u8): VecWriter;
    fn writeAll(_: auto, src: &[]u8): IoError;
}

export enum VarintErrorKind {
    None,
    Insufficient,
    Overflow,
    NotMinimal
}

export enum ErrorKind {
    None,
    Io,
    InvalidSize,
    Varint
}

export class MultihashError {
    kind: ErrorKind,
    invalid_size: u64,
    io_kind: IoErrorKind,
    varint_kind: VarintErrorKind,
    fn ok(): MultihashError;
    fn invalidSize(size: u64): MultihashError;
    fn insufficientVarintBytes(): MultihashError;
    fn varintOverflow(): MultihashError;
    fn varintNotMinimal(): MultihashError;
    fn fromIo(err: IoError): MultihashError;
    fn isOk(): bool;
    fn eql(other: MultihashError): bool;
    fn formatDisplay(out: &mut []u8);
}

export class MultihashResult {
    ok: bool,
    value: Multihash,
    err: MultihashError,
}

export class WriteResult {
    ok: bool,
    written: usize,
    err: MultihashError,
}

export class VarintReadResult {
    ok: bool,
    value: u64,
    err: MultihashError,
}

export class MultihashInner {
    code: u64,
    digest: [255]u8,
    size: u8,
}

export fn readVarintU64(reader: &mut SliceReader): VarintReadResult;
export class Multihash {
    code_val: u64,
    size_val: u8,
    cap_val: usize,
    digest_buf: [255]u8,
    fn defaultWithCap(cap: usize): Multihash;
    fn wrapWithCap(cap: usize, hash_code: u64, input_digest: &[]u8): MultihashResult;
    fn wrap(hash_code: u64, input_digest: &[]u8): MultihashResult;
    fn wrap32(hash_code: u64, input_digest: &[]u8): MultihashResult;
    fn code(): u64;
    fn size(): u8;
    fn capacity(): usize;
    fn digest(): &[]u8;
    fn read(reader: &mut SliceReader, cap: usize): MultihashResult;
    fn fromBytesWithCap(cap: usize, bytes: &[]u8): MultihashResult;
    fn fromBytes(bytes: &[]u8): MultihashResult;
    fn fromBytes32(bytes: &[]u8): MultihashResult;
    fn encodedLen(): usize;
    fn writeToSlice(writer: &mut SliceWriter): WriteResult;
    fn writeToVec(out: &mut []u8): usize;
    fn toBytes(): []u8;
    fn truncate(new_size: u8): Multihash;
    fn resize(new_cap: usize): MultihashResult;
    fn intoInner(): MultihashInner;
    fn eql(other: Multihash): bool;
    fn hash(): u64;
    fn encodeScale(out: &mut []u8);
    fn decodeScale(reader: &mut SliceReader, cap: usize): MultihashResult;
}

export fn serializeBytes(mh: Multihash, out: &mut []u8): bool;
export fn deserializeBytes(cap: usize, bytes: &[]u8): MultihashResult;
export fn deserializeSeq(cap: usize, seq: &[]u8): MultihashResult;
export fn arbitraryFromSeed(cap: usize, seed_in: u64): Multihash;
export fn arbitraryFromUnstructured(cap: usize, raw: &[]u8): MultihashResult;
