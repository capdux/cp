// Type definitions for CP

export enum HashErrorKind {
    None,
    InvalidLength,
    InvalidHexChar,
    InvalidKind,
    InvalidKindByte,
    PrefixTooShort,
    PrefixTooLong,
    HashMismatch,
    Interrupted,
    IoFailure
}

export enum Ordering {
    Less,
    Equal,
    Greater
}

export fn compareBytes(a: &[]u8, b: &[]u8): Ordering;
export fn hashDigestBytes(bytes: &[]u8): u64;
export fn hexCharToNibble(ch: u8): u8?;
export fn hexEncode(src: &[]u8, dst: []u8): []u8;
export fn hexDecode(src: &[]u8, dst: []u8): bool;
export fn reverseHexToHex(reverse_hex: &[]u8, hex_out: []u8): bool;
export fn encodeReverseHex(raw_bytes: &[]u8, buf: []u8): []u8;
export enum Kind {
    Sha1,
    Sha256
}

export class HexDisplay {
    inner: Oid,
    hex_len: usize,
    fn formatToBuf(buf: []u8): []u8;
    fn formatDisplay(out: &mut []u8);
    fn toVec(): []u8;
    fn eqStr(other: &[]u8): bool;
    fn eql(other: HexDisplay): bool;
}

export class Oid {
    bytes: &[]u8,
    fn tryFromBytes(digest: &[]u8): Oid?;
    fn fromBytesUnchecked(value: &[]u8): Oid;
    fn nullSha1(): Oid;
    fn nullSha256(): Oid;
    fn nullRef(kind_val: Kind): Oid;
    fn emptyBlobSha1(): Oid;
    fn emptyBlobSha256(): Oid;
    fn emptyTreeSha1(): Oid;
    fn emptyTreeSha256(): Oid;
    fn kind(): Kind;
    fn firstByte(): u8;
    fn asBytes(): &[]u8;
    fn toHexWithLen(hex_len: usize): HexDisplay;
    fn toHex(): HexDisplay;
    fn hexToBuf(buf: []u8): []u8;
    fn writeHexTo(out: &mut []u8);
    fn eqStr(other: &[]u8): bool;
    fn isNull(): bool;
    fn isEmptyBlob(): bool;
    fn isEmptyTree(): bool;
    fn verify(expected: Oid): HashErrorKind;
    fn eql(other: Oid): bool;
    fn cmp(other: Oid): Ordering;
    fn hash(): u64;
    fn formatDebug(out: &mut []u8);
    fn formatDisplay(out: &mut []u8);
}

export class DecodeObjectIdResult {
    ok: bool,
    value: ObjectId,
    err_kind: HashErrorKind,
}

export class ObjectId {
    kind_val: Kind,
    buf: [32]u8,
    fn newSha1(digest: [20]u8): ObjectId;
    fn newSha256(digest: [32]u8): ObjectId;
    fn from20Bytes(b: &[]u8): ObjectId;
    fn from32Bytes(b: &[]u8): ObjectId;
    fn tryFromBytes(bytes: &[]u8): ObjectId?;
    fn fromOid(v: Oid): ObjectId;
    fn fromHex(buffer: &[]u8): DecodeObjectIdResult;
    fn fromStr(s: &[]u8): DecodeObjectIdResult;
    fn emptyBlob(hash_kind: Kind): ObjectId;
    fn emptyTree(hash_kind: Kind): ObjectId;
    fn nullSha1(): ObjectId;
    fn nullSha256(): ObjectId;
    fn nullId(hash_kind: Kind): ObjectId;
    fn kind(): Kind;
    fn asSlice(): &[]u8;
    fn asBytes(): &[]u8;
    fn asMutSlice(_: auto): []u8;
    fn asOid(): Oid;
    fn firstByte(): u8;
    fn isNull(): bool;
    fn isEmptyBlob(): bool;
    fn isEmptyTree(): bool;
    fn hexToBuf(dst: []u8): []u8;
    fn writeHexTo(out: &mut []u8);
    fn toHexVec(): []u8;
    fn eqStr(other: &[]u8): bool;
    fn verify(expected: ObjectId): HashErrorKind;
    fn eql(other: ObjectId): bool;
    fn eqlOid(other: Oid): bool;
    fn cmp(other: ObjectId): Ordering;
    fn hash(): u64;
    fn formatDebug(out: &mut []u8);
    fn formatDisplay(out: &mut []u8);
}

export class DecodeChangeIdResult {
    ok: bool,
    value: ChangeId,
    err_kind: HashErrorKind,
}

export class ReverseHexDisplay {
    inner: ObjectId,
    hex_len: usize,
    fn new(inner: ObjectId, hex_len: usize): ReverseHexDisplay;
    fn formatToBuf(buf: []u8): []u8;
    fn formatDisplay(out: &mut []u8);
    fn toVec(): []u8;
    fn eqStr(other: &[]u8): bool;
    fn eql(other: ReverseHexDisplay): bool;
}

export class ChangeId {
    inner: ObjectId,
    fn fromObjectId(id: ObjectId): ChangeId;
    fn fromOid(v: Oid): ChangeId;
    fn fromReverseHex(buffer: &[]u8): DecodeChangeIdResult;
    fn fromStr(s: &[]u8): DecodeChangeIdResult;
    fn intoObjectId(): ObjectId;
    fn kind(): Kind;
    fn asBytes(): &[]u8;
    fn toReverseHex(): ReverseHexDisplay;
    fn toReverseHexWithLen(len: usize): ReverseHexDisplay;
    fn eqStr(other: &[]u8): bool;
    fn eql(other: ChangeId): bool;
    fn cmp(other: ChangeId): Ordering;
    fn hash(): u64;
    fn formatDisplay(out: &mut []u8);
}

export class PrefixResult {
    ok: bool,
    value: Prefix,
    err_kind: HashErrorKind,
}

export class Prefix {
    bytes: ObjectId,
    hex_len: usize,
    fn new(id: ObjectId, hex_len: usize): PrefixResult;
    fn fromOid(id: Oid, hex_len: usize): PrefixResult;
    fn fromObjectId(id: ObjectId): Prefix;
    fn fromChangeId(cid: ChangeId): Prefix;
    fn fromByteRange(id: ObjectId, start: usize, end: usize): Prefix;
    fn fromHex(value: &[]u8): PrefixResult;
    fn fromHexNonempty(value: &[]u8): PrefixResult;
    fn fromReverseHex(value: &[]u8): PrefixResult;
    fn fromReverseHexNonempty(value: &[]u8): PrefixResult;
    fn hexToBuf(buf: []u8): []u8;
    fn writeHexTo(out: &mut []u8);
    fn toHexVec(): []u8;
    fn asObjectId(): ObjectId;
    fn hexLen(): usize;
    fn cmpObjectId(candidate: ObjectId): Ordering;
    fn cmpOid(candidate: Oid): Ordering;
    fn toReverseHex(): ReverseHexDisplay;
    fn eqStr(other: &[]u8): bool;
    fn eql(other: Prefix): bool;
    fn hash(): u64;
    fn formatDisplay(out: &mut []u8);
}

export class Hasher {
    kind_val: Kind,
    sha1: std.crypto.hash.Sha1,
    sha256: std.crypto.hash.sha2.Sha256,
    fn newSha1(): Hasher;
    fn newSha256(): Hasher;
    fn kind(): Kind;
    fn update(_: auto, data: &[]u8);
    fn tryFinalize(_: auto): ObjectId;
    fn finalize(_: auto): ObjectId;
}

export fn hasher(kind_val: Kind): Hasher;
export class HashProgress {
    total_bytes: u64,
    processed_bytes: u64,
    should_interrupt: bool,
    fn new(): HashProgress;
    fn initTotal(_: auto, total: u64);
    fn incBy(_: auto, delta: u64);
    fn interrupt(_: auto);
}

export class IoHashResult {
    ok: bool,
    id: ObjectId,
    err_kind: HashErrorKind,
}

export fn bytesWithHasher(input: &[]u8, num_bytes_from_start: u64, h: &mut Hasher, progress: &mut HashProgress): IoHashResult;
export fn bytes(input: &[]u8, num_bytes_from_start: u64, kind_val: Kind, progress: &mut HashProgress): IoHashResult;
export class HashWriter {
    hash: Hasher,
    inner: []u8,
    fn new(object_hash: Kind): HashWriter;
    fn write(_: auto, data: &[]u8): usize;
    fn writtenBytes(): &[]u8;
    fn finalize(_: auto): ObjectId;
    fn deinit(_: auto);
}

