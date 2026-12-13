// Type definitions for CP

export fn fixedTimeEq(a: &[]u8, b: &[]u8): bool;
export fn ctEq16(a: &[16]u8, b: &[16]u8): bool;
export fn ctEq20(a: &[20]u8, b: &[20]u8): bool;
export fn ctEq32(a: &[32]u8, b: &[32]u8): bool;
export fn ctEq48(a: &[48]u8, b: &[48]u8): bool;
export fn ctEq64(a: &[64]u8, b: &[64]u8): bool;
export fn ctSelectByte(cond: bool, a: u8, b: u8): u8;
export fn bytesAllZero(buf: &[]u8): bool;
export fn cmpBytes(a: &[]u8, b: &[]u8): std.math.Order;
export fn cmpBytesReversed(a: &[]u8, b: &[]u8): std.math.Order;
export fn secureZero(buf: []u8);
export fn hexNibble(c: u8): u8?;
export fn encodeHexLower(src: &[]u8, dst: []u8): &[]u8 ! HashError;
export fn encodeHexUpper(src: &[]u8, dst: []u8): &[]u8 ! HashError;
export fn encodeHexReversedLower(src: &[]u8, dst: []u8): &[]u8 ! HashError;
export fn encodeHexReversedUpper(src: &[]u8, dst: []u8): &[]u8 ! HashError;
export fn decodeHexExact(hex: &[]u8, dst: []u8): void ! HashError;
export fn decodeHexReversedExact(hex: &[]u8, dst: []u8): void ! HashError;
export fn decodeHexOptionalPrefix(hex: &[]u8, dst: []u8, reversed: bool): void ! HashError;
export fn isValidHexOfLen(hex: &[]u8, expected_bytes: usize): bool;
export fn reverseBytesInPlace(buf: []u8);
export fn sha256CompressBlock(state: &mut [8]u32, block: &[]u8);
export class Midstate {
    bytes: [SHA256_LEN]u8,
    bytes_hashed: u64,
    fn fromByteArray(bytes: [SHA256_LEN]u8, bytes_hashed: u64): Midstate;
    fn fromSlice(slice: &[]u8, bytes_hashed: u64): Midstate ! HashError;
    fn hashTag(tag: &[]u8): Midstate;
    fn toByteArray(): [SHA256_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn toHex(): [64]u8;
    fn eql(other: Midstate): bool;
}

export class Sha256Engine {
    state: [8]u32,
    buf: [SHA256_BLOCK_SIZE]u8,
    buf_len: usize,
    total_bytes: u64,
    fn init(): Sha256Engine;
    fn fromMidstate(ms: Midstate): Sha256Engine;
    fn input(_: auto, data: &[]u8);
    fn inputByte(_: auto, b: u8);
    fn inputU32Le(_: auto, v: u32);
    fn inputU64Le(_: auto, v: u64);
    fn nBytesHashed(): u64;
    fn midstate(): Midstate;
    fn finalize(): Sha256Hash;
    fn reset(_: auto);
}

export class Sha256Hash {
    bytes: [SHA256_LEN]u8,
    fn hash(data: &[]u8): Sha256Hash;
    fn hashTwo(a: &[]u8, b: &[]u8): Sha256Hash;
    fn engine(): Sha256Engine;
    fn fromEngine(eng: Sha256Engine): Sha256Hash;
    fn fromByteArray(bytes: [SHA256_LEN]u8): Sha256Hash;
    fn fromSlice(slice: &[]u8): Sha256Hash ! HashError;
    fn fromHex(hex: &[]u8): Sha256Hash ! HashError;
    fn allZeros(): Sha256Hash;
    fn toByteArray(): [SHA256_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn toHex(): [64]u8;
    fn toUpperHex(): [64]u8;
    fn isAllZeros(): bool;
    fn eql(other: Sha256Hash): bool;
    fn cmp(other: Sha256Hash): std.math.Order;
    fn leadingZeroBits(): u16;
    fn bitXor(other: Sha256Hash): Sha256Hash;
}

export class Sha256dEngine {
    inner: Sha256Engine,
    fn init(): Sha256dEngine;
    fn input(_: auto, data: &[]u8);
    fn inputByte(_: auto, b: u8);
    fn inputU32Le(_: auto, v: u32);
    fn inputU64Le(_: auto, v: u64);
    fn nBytesHashed(): u64;
    fn finalize(): Sha256dHash;
    fn reset(_: auto);
}

export class Sha256dHash {
    bytes: [SHA256D_LEN]u8,
    fn hash(data: &[]u8): Sha256dHash;
    fn hashPair(a: &[]u8, b: &[]u8): Sha256dHash;
    fn engine(): Sha256dEngine;
    fn fromEngine(eng: Sha256dEngine): Sha256dHash;
    fn fromByteArray(bytes: [SHA256D_LEN]u8): Sha256dHash;
    fn fromSlice(slice: &[]u8): Sha256dHash ! HashError;
    fn fromHex(hex: &[]u8): Sha256dHash ! HashError;
    fn fromForwardHex(hex: &[]u8): Sha256dHash ! HashError;
    fn allZeros(): Sha256dHash;
    fn toByteArray(): [SHA256D_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn asSha256(): Sha256Hash;
    fn toHex(): [64]u8;
    fn toUpperHex(): [64]u8;
    fn toForwardHex(): [64]u8;
    fn isAllZeros(): bool;
    fn eql(other: Sha256dHash): bool;
    fn cmp(other: Sha256dHash): std.math.Order;
    fn cmpTargetOrder(other: Sha256dHash): std.math.Order;
    fn powLeadingZeroBits(): u16;
}

export class Sha256tEngine {
    inner: Sha256Engine,
    fn fromTag(tag: &[]u8): Sha256tEngine;
    fn fromMidstate(ms: Midstate): Sha256tEngine;
    fn input(_: auto, data: &[]u8);
    fn inputByte(_: auto, b: u8);
    fn inputU32Le(_: auto, v: u32);
    fn inputU64Le(_: auto, v: u64);
    fn nBytesHashed(): u64;
    fn finalize(): Sha256tHash;
}

export class Sha256tHash {
    bytes: [SHA256T_LEN]u8,
    fn hashWithTag(tag: &[]u8, data: &[]u8): Sha256tHash;
    fn hashWithMidstate(ms: Midstate, data: &[]u8): Sha256tHash;
    fn hashTwoWithTag(tag: &[]u8, a: &[]u8, b: &[]u8): Sha256tHash;
    fn hashThreeWithTag(tag: &[]u8, a: &[]u8, b: &[]u8, c: &[]u8): Sha256tHash;
    fn fromByteArray(bytes: [SHA256T_LEN]u8): Sha256tHash;
    fn fromSlice(slice: &[]u8): Sha256tHash ! HashError;
    fn fromHex(hex: &[]u8): Sha256tHash ! HashError;
    fn allZeros(): Sha256tHash;
    fn toByteArray(): [SHA256T_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn asSha256(): Sha256Hash;
    fn toHex(): [64]u8;
    fn toUpperHex(): [64]u8;
    fn isAllZeros(): bool;
    fn eql(other: Sha256tHash): bool;
    fn cmp(other: Sha256tHash): std.math.Order;
}

export fn bip340Challenge(rx: &[]u8, pk: &[]u8, msg: &[]u8): Sha256tHash;
export fn tapLeafHash(leaf_version: u8, script: &[]u8): Sha256tHash;
export fn tapBranchHash(a: Sha256tHash, b: Sha256tHash): Sha256tHash;
export fn tapTweakHash(internal_key: &[]u8, merkle_root: (&[]u8)?): Sha256tHash;
export class Sha512Engine {
    inner: std.crypto.hash.sha2.Sha512,
    total_bytes: u64,
    fn init(): Sha512Engine;
    fn input(_: auto, data: &[]u8);
    fn inputByte(_: auto, b: u8);
    fn nBytesHashed(): u64;
    fn finalize(): Sha512Hash;
    fn reset(_: auto);
}

export class Sha512Hash {
    bytes: [SHA512_LEN]u8,
    fn hash(data: &[]u8): Sha512Hash;
    fn hashTwo(a: &[]u8, b: &[]u8): Sha512Hash;
    fn engine(): Sha512Engine;
    fn fromEngine(eng: Sha512Engine): Sha512Hash;
    fn fromByteArray(bytes: [SHA512_LEN]u8): Sha512Hash;
    fn fromSlice(slice: &[]u8): Sha512Hash ! HashError;
    fn fromHex(hex: &[]u8): Sha512Hash ! HashError;
    fn allZeros(): Sha512Hash;
    fn toByteArray(): [SHA512_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn toHex(): [128]u8;
    fn toUpperHex(): [128]u8;
    fn isAllZeros(): bool;
    fn eql(other: Sha512Hash): bool;
    fn cmp(other: Sha512Hash): std.math.Order;
}

export class Sha512_256Engine {
    inner: std.crypto.hash.sha2.Sha512256,
    total_bytes: u64,
    fn init(): Sha512_256Engine;
    fn input(_: auto, data: &[]u8);
    fn nBytesHashed(): u64;
    fn finalize(): Sha512_256Hash;
    fn reset(_: auto);
}

export class Sha512_256Hash {
    bytes: [SHA512_256_LEN]u8,
    fn hash(data: &[]u8): Sha512_256Hash;
    fn engine(): Sha512_256Engine;
    fn fromEngine(eng: Sha512_256Engine): Sha512_256Hash;
    fn fromByteArray(bytes: [SHA512_256_LEN]u8): Sha512_256Hash;
    fn fromSlice(slice: &[]u8): Sha512_256Hash ! HashError;
    fn fromHex(hex: &[]u8): Sha512_256Hash ! HashError;
    fn allZeros(): Sha512_256Hash;
    fn toByteArray(): [SHA512_256_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn toHex(): [64]u8;
    fn eql(other: Sha512_256Hash): bool;
    fn cmp(other: Sha512_256Hash): std.math.Order;
}

export class Sha384Engine {
    inner: std.crypto.hash.sha2.Sha384,
    total_bytes: u64,
    fn init(): Sha384Engine;
    fn input(_: auto, data: &[]u8);
    fn nBytesHashed(): u64;
    fn finalize(): Sha384Hash;
    fn reset(_: auto);
}

export class Sha384Hash {
    bytes: [SHA384_LEN]u8,
    fn hash(data: &[]u8): Sha384Hash;
    fn engine(): Sha384Engine;
    fn fromEngine(eng: Sha384Engine): Sha384Hash;
    fn fromByteArray(bytes: [SHA384_LEN]u8): Sha384Hash;
    fn fromSlice(slice: &[]u8): Sha384Hash ! HashError;
    fn fromHex(hex: &[]u8): Sha384Hash ! HashError;
    fn allZeros(): Sha384Hash;
    fn toByteArray(): [SHA384_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn toHex(): [96]u8;
    fn eql(other: Sha384Hash): bool;
    fn cmp(other: Sha384Hash): std.math.Order;
}

export class Sha3_256Engine {
    inner: std.crypto.hash.sha3.Sha3_256,
    total_bytes: u64,
    fn init(): Sha3_256Engine;
    fn input(_: auto, data: &[]u8);
    fn inputByte(_: auto, b: u8);
    fn nBytesHashed(): u64;
    fn finalize(): Sha3_256Hash;
    fn reset(_: auto);
}

export class Sha3_256Hash {
    bytes: [SHA3_256_LEN]u8,
    fn hash(data: &[]u8): Sha3_256Hash;
    fn engine(): Sha3_256Engine;
    fn fromEngine(eng: Sha3_256Engine): Sha3_256Hash;
    fn fromByteArray(bytes: [SHA3_256_LEN]u8): Sha3_256Hash;
    fn fromSlice(slice: &[]u8): Sha3_256Hash ! HashError;
    fn fromHex(hex: &[]u8): Sha3_256Hash ! HashError;
    fn allZeros(): Sha3_256Hash;
    fn toByteArray(): [SHA3_256_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn toHex(): [64]u8;
    fn toUpperHex(): [64]u8;
    fn isAllZeros(): bool;
    fn eql(other: Sha3_256Hash): bool;
    fn cmp(other: Sha3_256Hash): std.math.Order;
}

export class Sha1Engine {
    inner: std.crypto.hash.Sha1,
    total_bytes: u64,
    fn init(): Sha1Engine;
    fn input(_: auto, data: &[]u8);
    fn inputByte(_: auto, b: u8);
    fn nBytesHashed(): u64;
    fn finalize(): Sha1Hash;
    fn reset(_: auto);
}

export class Sha1Hash {
    bytes: [SHA1_LEN]u8,
    fn hash(data: &[]u8): Sha1Hash;
    fn engine(): Sha1Engine;
    fn fromEngine(eng: Sha1Engine): Sha1Hash;
    fn fromByteArray(bytes: [SHA1_LEN]u8): Sha1Hash;
    fn fromSlice(slice: &[]u8): Sha1Hash ! HashError;
    fn fromHex(hex: &[]u8): Sha1Hash ! HashError;
    fn allZeros(): Sha1Hash;
    fn toByteArray(): [SHA1_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn toHex(): [40]u8;
    fn toUpperHex(): [40]u8;
    fn isAllZeros(): bool;
    fn eql(other: Sha1Hash): bool;
    fn cmp(other: Sha1Hash): std.math.Order;
}

export class Ripemd160Engine {
    inner: Ripemd160,
    fn init(): Ripemd160Engine;
    fn input(_: auto, data: &[]u8);
    fn inputByte(_: auto, b: u8);
    fn nBytesHashed(): u64;
    fn finalize(): Ripemd160Hash;
    fn reset(_: auto);
}

export class Ripemd160Hash {
    bytes: [RIPEMD160_LEN]u8,
    fn hash(data: &[]u8): Ripemd160Hash;
    fn engine(): Ripemd160Engine;
    fn fromEngine(eng: Ripemd160Engine): Ripemd160Hash;
    fn fromByteArray(bytes: [RIPEMD160_LEN]u8): Ripemd160Hash;
    fn fromSlice(slice: &[]u8): Ripemd160Hash ! HashError;
    fn fromHex(hex: &[]u8): Ripemd160Hash ! HashError;
    fn allZeros(): Ripemd160Hash;
    fn toByteArray(): [RIPEMD160_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn toHex(): [40]u8;
    fn toUpperHex(): [40]u8;
    fn isAllZeros(): bool;
    fn eql(other: Ripemd160Hash): bool;
    fn cmp(other: Ripemd160Hash): std.math.Order;
}

export class Hash160Engine {
    inner: Sha256Engine,
    fn init(): Hash160Engine;
    fn input(_: auto, data: &[]u8);
    fn inputByte(_: auto, b: u8);
    fn nBytesHashed(): u64;
    fn finalize(): Hash160;
    fn reset(_: auto);
}

export class Hash160 {
    bytes: [HASH160_LEN]u8,
    fn hash(data: &[]u8): Hash160;
    fn engine(): Hash160Engine;
    fn fromEngine(eng: Hash160Engine): Hash160;
    fn fromByteArray(bytes: [HASH160_LEN]u8): Hash160;
    fn fromSlice(slice: &[]u8): Hash160 ! HashError;
    fn fromHex(hex: &[]u8): Hash160 ! HashError;
    fn allZeros(): Hash160;
    fn toByteArray(): [HASH160_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn toHex(): [40]u8;
    fn toUpperHex(): [40]u8;
    fn isAllZeros(): bool;
    fn eql(other: Hash160): bool;
    fn cmp(other: Hash160): std.math.Order;
}

export class HmacSha256Engine {
    inner: Sha256Engine,
    outer: Sha256Engine,
    fn init(key: &[]u8): HmacSha256Engine;
    fn input(_: auto, data: &[]u8);
    fn inputByte(_: auto, b: u8);
    fn finalize(): HmacSha256;
}

export class HmacSha256 {
    bytes: [SHA256_LEN]u8,
    fn compute(key: &[]u8, data: &[]u8): HmacSha256;
    fn engine(key: &[]u8): HmacSha256Engine;
    fn fromEngine(eng: HmacSha256Engine): HmacSha256;
    fn fromByteArray(bytes: [SHA256_LEN]u8): HmacSha256;
    fn fromSlice(slice: &[]u8): HmacSha256 ! HashError;
    fn fromHex(hex: &[]u8): HmacSha256 ! HashError;
    fn toByteArray(): [SHA256_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn toHex(): [64]u8;
    fn eql(other: HmacSha256): bool;
    fn verify(key: &[]u8, data: &[]u8): bool;
}

export class HmacSha512Engine {
    inner: Sha512Engine,
    outer: Sha512Engine,
    fn init(key: &[]u8): HmacSha512Engine;
    fn input(_: auto, data: &[]u8);
    fn inputByte(_: auto, b: u8);
    fn finalize(): HmacSha512;
}

export class HmacSha512 {
    bytes: [SHA512_LEN]u8,
    fn compute(key: &[]u8, data: &[]u8): HmacSha512;
    fn engine(key: &[]u8): HmacSha512Engine;
    fn fromEngine(eng: HmacSha512Engine): HmacSha512;
    fn fromByteArray(bytes: [SHA512_LEN]u8): HmacSha512;
    fn fromSlice(slice: &[]u8): HmacSha512 ! HashError;
    fn fromHex(hex: &[]u8): HmacSha512 ! HashError;
    fn toByteArray(): [SHA512_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn toHex(): [128]u8;
    fn eql(other: HmacSha512): bool;
    fn verify(key: &[]u8, data: &[]u8): bool;
}

export class HmacSha1Engine {
    inner: Sha1Engine,
    outer: Sha1Engine,
    fn init(key: &[]u8): HmacSha1Engine;
    fn input(_: auto, data: &[]u8);
    fn finalize(): HmacSha1;
}

export class HmacSha1 {
    bytes: [SHA1_LEN]u8,
    fn compute(key: &[]u8, data: &[]u8): HmacSha1;
    fn toHex(): [40]u8;
    fn eql(other: HmacSha1): bool;
}

export class HmacRipemd160Engine {
    inner: Ripemd160Engine,
    outer: Ripemd160Engine,
    fn init(key: &[]u8): HmacRipemd160Engine;
    fn input(_: auto, data: &[]u8);
    fn finalize(): HmacRipemd160;
}

export class HmacRipemd160 {
    bytes: [RIPEMD160_LEN]u8,
    fn compute(key: &[]u8, data: &[]u8): HmacRipemd160;
    fn toHex(): [40]u8;
    fn eql(other: HmacRipemd160): bool;
}

export class HkdfSha256 {
    prk: [SHA256_LEN]u8,
    fn init(salt: &[]u8, ikm: &[]u8): HkdfSha256;
    fn fromPrk(prk: [SHA256_LEN]u8): HkdfSha256;
    fn prkBytes(): [SHA256_LEN]u8;
    fn expand(info: &[]u8, okm: []u8): void ! HkdfError;
    fn derive(salt: &[]u8, ikm: &[]u8, info: &[]u8, okm: []u8): void ! HkdfError;
}

export class HkdfSha512 {
    prk: [SHA512_LEN]u8,
    fn init(salt: &[]u8, ikm: &[]u8): HkdfSha512;
    fn fromPrk(prk: [SHA512_LEN]u8): HkdfSha512;
    fn prkBytes(): [SHA512_LEN]u8;
    fn expand(info: &[]u8, okm: []u8): void ! HkdfError;
    fn derive(salt: &[]u8, ikm: &[]u8, info: &[]u8, okm: []u8): void ! HkdfError;
}

export class SipHash24Engine {
    v0: u64,
    v1: u64,
    v2: u64,
    v3: u64,
    buf: [8]u8,
    buf_len: usize,
    total_len: u64,
    fn withKeys(k0: u64, k1: u64): SipHash24Engine;
    fn withKeyBytes(key: [16]u8): SipHash24Engine;
    fn init(): SipHash24Engine;
    fn sipRound(_: auto);
    fn compressWord(_: auto, m: u64);
    fn input(_: auto, data: &[]u8);
    fn inputByte(_: auto, b: u8);
    fn nBytesHashed(): u64;
    fn finalize(): SipHash24;
}

export class SipHash24 {
    bytes: [SIPHASH24_LEN]u8,
    fn hashWithKeys(k0: u64, k1: u64, data: &[]u8): SipHash24;
    fn hash(data: &[]u8): SipHash24;
    fn fromU64(v: u64): SipHash24;
    fn fromByteArray(bytes: [SIPHASH24_LEN]u8): SipHash24;
    fn fromSlice(slice: &[]u8): SipHash24 ! HashError;
    fn fromHex(hex: &[]u8): SipHash24 ! HashError;
    fn asU64(): u64;
    fn toByteArray(): [SIPHASH24_LEN]u8;
    fn asSlice(_: auto): &[]u8;
    fn toHex(): [16]u8;
    fn toUpperHex(): [16]u8;
    fn eql(other: SipHash24): bool;
    fn cmp(other: SipHash24): std.math.Order;
}

export class Num3072 {
    limbs: [MUHASH_LIMBS]u64,
    fn one(): Num3072;
    fn zero(): Num3072;
    fn fromBytes(buf: &[MUHASH_BYTES]u8): Num3072;
    fn toBytes(): [MUHASH_BYTES]u8;
    fn isOverflow(): bool;
    fn fullReduce(_: auto);
    fn multiply(_: auto, other: Num3072);
    fn square(_: auto);
    fn inverse(): Num3072;
    fn eql(other: Num3072): bool;
}

export fn elementToNum3072(data: &[]u8): Num3072;
export class MuHash3072 {
    numerator: Num3072,
    denominator: Num3072,
    fn init(): MuHash3072;
    fn insert(_: auto, data: &[]u8);
    fn remove(_: auto, data: &[]u8);
    fn combine(_: auto, other: MuHash3072);
    fn removeAcc(_: auto, other: MuHash3072);
    fn finalize(): Sha256Hash;
}

export fn merkleParent(left: Sha256dHash, right: Sha256dHash): Sha256dHash;
export fn computeMerkleRoot(alloc: std.mem.Allocator, leaves: &[]Sha256dHash): !Sha256dHash?;
export class MerkleRootResult {
    root: Sha256dHash?,
    mutated: bool,
}

export fn computeMerkleRootWithMutationFlag(alloc: std.mem.Allocator, leaves: &[]Sha256dHash): !MerkleRootResult;
export fn verifyMerkleProof(leaf: Sha256dHash, index: usize, branch: &[]Sha256dHash, expected_root: Sha256dHash): bool;
export fn computeWitnessCommitment(witness_root: Sha256dHash, witness_reserved_value: &[32]u8): Sha256dHash;
export fn sha256Compress4Way(state: &mut [8]Vec4, blocks: &[4][SHA256_BLOCK_SIZE]u8);
export fn sha256Compress8Way(state: &mut [8]Vec8, blocks: &[8][SHA256_BLOCK_SIZE]u8);
export fn sha256Batch4(inputs: [4]&[]u8): [4]Sha256Hash;
export fn sha256dBatch4(inputs: [4]&[]u8): [4]Sha256dHash;
export fn sha256Batch8(inputs: [8]&[]u8): [8]Sha256Hash;
export fn sha256dBatch8(inputs: [8]&[]u8): [8]Sha256dHash;
export fn merkleParentBatch4(lefts: [4]Sha256dHash, rights: [4]Sha256dHash): [4]Sha256dHash;
export fn sha512CompressBlock(state: &mut [8]u64, block: &[]u8);
export fn sha512Compress2Way(state: &mut [8]Vec2u64, blocks: &[2][SHA512_BLOCK_SIZE]u8);
export fn sha512Batch2(inputs: [2]&[]u8): [2]Sha512Hash;
export fn sha512_256Batch2(inputs: [2]&[]u8): [2]Sha512_256Hash;
export class Sha512Midstate {
    bytes: [SHA512_LEN]u8,
    bytes_hashed: u64,
    fn fromState(st: [8]u64, bytes_hashed: u64): Sha512Midstate;
    fn toHex(): [128]u8;
    fn eql(other: Sha512Midstate): bool;
}

export class Txid {
    inner: Sha256dHash,
    fn hash(raw_tx: &[]u8): Txid;
    fn fromByteArray(bytes: [32]u8): Txid;
    fn fromSlice(slice: &[]u8): Txid ! HashError;
    fn fromHex(hex: &[]u8): Txid ! HashError;
    fn allZeros(): Txid;
    fn toByteArray(): [32]u8;
    fn toHex(): [64]u8;
    fn isAllZeros(): bool;
    fn eql(other: Txid): bool;
    fn cmp(other: Txid): std.math.Order;
}

export class Wtxid {
    inner: Sha256dHash,
    fn hash(raw_wtx: &[]u8): Wtxid;
    fn fromByteArray(bytes: [32]u8): Wtxid;
    fn fromSlice(slice: &[]u8): Wtxid ! HashError;
    fn fromHex(hex: &[]u8): Wtxid ! HashError;
    fn allZeros(): Wtxid;
    fn toByteArray(): [32]u8;
    fn toHex(): [64]u8;
    fn isAllZeros(): bool;
    fn eql(other: Wtxid): bool;
    fn cmp(other: Wtxid): std.math.Order;
}

export class BlockHash {
    inner: Sha256dHash,
    fn hash(header80: &[]u8): BlockHash;
    fn fromByteArray(bytes: [32]u8): BlockHash;
    fn fromSlice(slice: &[]u8): BlockHash ! HashError;
    fn fromHex(hex: &[]u8): BlockHash ! HashError;
    fn allZeros(): BlockHash;
    fn toByteArray(): [32]u8;
    fn toHex(): [64]u8;
    fn powLeadingZeroBits(): u16;
    fn cmpTargetOrder(target: BlockHash): std.math.Order;
    fn isAllZeros(): bool;
    fn eql(other: BlockHash): bool;
}

export class TxMerkleNode {
    inner: Sha256dHash,
    fn fromByteArray(bytes: [32]u8): TxMerkleNode;
    fn fromHex(hex: &[]u8): TxMerkleNode ! HashError;
    fn fromTxid(txid: Txid): TxMerkleNode;
    fn combine(left: TxMerkleNode, right: TxMerkleNode): TxMerkleNode;
    fn toHex(): [64]u8;
    fn eql(other: TxMerkleNode): bool;
}

export class WitnessMerkleNode {
    inner: Sha256dHash,
    fn fromWtxid(wtxid: Wtxid): WitnessMerkleNode;
    fn combine(left: WitnessMerkleNode, right: WitnessMerkleNode): WitnessMerkleNode;
    fn toHex(): [64]u8;
    fn eql(other: WitnessMerkleNode): bool;
}

export class WitnessCommitment {
    inner: Sha256dHash,
    fn compute(root: WitnessMerkleNode, reserved: &[32]u8): WitnessCommitment;
    fn toHex(): [64]u8;
    fn eql(other: WitnessCommitment): bool;
}

export class FilterHash {
    inner: Sha256dHash,
    fn hash(filter_bytes: &[]u8): FilterHash;
    fn fromHex(hex: &[]u8): FilterHash ! HashError;
    fn toHex(): [64]u8;
    fn eql(other: FilterHash): bool;
}

export class FilterHeader {
    inner: Sha256dHash,
    fn compute(filter_hash: FilterHash, prev_header: FilterHeader): FilterHeader;
    fn allZeros(): FilterHeader;
    fn toHex(): [64]u8;
    fn eql(other: FilterHeader): bool;
}

export class PubkeyHash {
    inner: Hash160,
    fn hash(pubkey: &[]u8): PubkeyHash;
    fn fromSlice(slice: &[]u8): PubkeyHash ! HashError;
    fn fromHex(hex: &[]u8): PubkeyHash ! HashError;
    fn toByteArray(): [20]u8;
    fn toHex(): [40]u8;
    fn eql(other: PubkeyHash): bool;
}

export class ScriptHash {
    inner: Hash160,
    fn hash(script: &[]u8): ScriptHash;
    fn fromSlice(slice: &[]u8): ScriptHash ! HashError;
    fn fromHex(hex: &[]u8): ScriptHash ! HashError;
    fn toByteArray(): [20]u8;
    fn toHex(): [40]u8;
    fn eql(other: ScriptHash): bool;
}

export class WPubkeyHash {
    inner: Hash160,
    fn hash(compressed_pubkey: &[]u8): WPubkeyHash;
    fn fromSlice(slice: &[]u8): WPubkeyHash ! HashError;
    fn fromHex(hex: &[]u8): WPubkeyHash ! HashError;
    fn toByteArray(): [20]u8;
    fn toHex(): [40]u8;
    fn eql(other: WPubkeyHash): bool;
}

export class WScriptHash {
    inner: Sha256Hash,
    fn hash(witness_script: &[]u8): WScriptHash;
    fn fromSlice(slice: &[]u8): WScriptHash ! HashError;
    fn fromHex(hex: &[]u8): WScriptHash ! HashError;
    fn toByteArray(): [32]u8;
    fn toHex(): [64]u8;
    fn eql(other: WScriptHash): bool;
}

export class TapLeafHash {
    inner: Sha256tHash,
    fn fromScript(leaf_version: u8, script: &[]u8): TapLeafHash;
    fn fromByteArray(bytes: [32]u8): TapLeafHash;
    fn toHex(): [64]u8;
    fn eql(other: TapLeafHash): bool;
}

export class TapBranchHash {
    inner: Sha256tHash,
    fn fromChildren(a: Sha256tHash, b: Sha256tHash): TapBranchHash;
    fn fromLeaves(a: TapLeafHash, b: TapLeafHash): TapBranchHash;
    fn toHex(): [64]u8;
    fn eql(other: TapBranchHash): bool;
}

export class TapTweakHash {
    inner: Sha256tHash,
    fn compute(internal_key: &[]u8, merkle_root: (&[]u8)?): TapTweakHash;
    fn toHex(): [64]u8;
    fn eql(other: TapTweakHash): bool;
}

export class ShortTxidKey {
    k0: u64,
    k1: u64,
    fn fromHeaderAndNonce(header: &[]u8, nonce: u64): ShortTxidKey;
    fn fromBytes(b: &[]u8): ShortTxidKey;
    fn shortId(wtxid: Wtxid): [6]u8;
    fn shortIdRaw(hash32: &[32]u8): [6]u8;
}

export fn bip158HashToRange(block_hash: BlockHash, element: &[]u8, range_f: u64): u64;
export fn bip157NextFilterHeader(filter_bytes: &[]u8, prev_header: FilterHeader): FilterHeader;
export class Bip32HashSplit {
    left: [32]u8,
    right: [32]u8,
    fn fromHmac(mac: HmacSha512): Bip32HashSplit;
}

export fn bip32MasterHash(seed: &[]u8): Bip32HashSplit;
export fn bip32HardenedChildHash(chain_code: &[32]u8, parent_privkey: &[32]u8, index: u32): Bip32HashSplit;
export fn bip32NormalChildHash(chain_code: &[32]u8, parent_pubkey33: &[33]u8, index: u32): Bip32HashSplit;
export class Bip324SessionKeys {
    initiator_l: [32]u8,
    initiator_p: [32]u8,
    responder_l: [32]u8,
    responder_p: [32]u8,
    garbage_terminators: [32]u8,
    session_id: [32]u8,
}

export fn bip324DeriveSessionKeys(network_magic: [4]u8, ecdh_secret: &[32]u8): Bip324SessionKeys ! HkdfError;
export class SegwitV0SighashEngine {
    inner: Sha256dEngine,
    fn init(): SegwitV0SighashEngine;
    fn writeVersion(_: auto, version: u32);
    fn writeHashPrevouts(_: auto, hash_prevouts: Sha256dHash);
    fn writeHashSequence(_: auto, hash_sequence: Sha256dHash);
    fn writeOutpoint(_: auto, txid: Txid, vout: u32);
    fn writeScriptCode(_: auto, script_code: &[]u8);
    fn writeValue(_: auto, sats: u64);
    fn writeSequence(_: auto, seq: u32);
    fn writeHashOutputs(_: auto, hash_outputs: Sha256dHash);
    fn writeLocktime(_: auto, locktime: u32);
    fn writeSighashType(_: auto, sighash_type: u32);
    fn finalize(): Sha256dHash;
}

export class TaprootSighashEngine {
    inner: Sha256tEngine,
    fn init(epoch: u8, hash_type: u8): TaprootSighashEngine;
    fn writeVersion(_: auto, version: u32);
    fn writeLocktime(_: auto, locktime: u32);
    fn writeSha256(_: auto, h: Sha256Hash);
    fn writeSpendType(_: auto, spend_type: u8);
    fn writeInputIndex(_: auto, idx: u32);
    fn writeBytes(_: auto, data: &[]u8);
    fn finalize(): Sha256tHash;
}

export enum HashAlg {
    Sha256,
    Sha256d,
    Sha512,
    Sha512_256,
    Sha384,
    Sha3_256,
    Sha1,
    Ripemd160,
    Hash160,
    SipHash24
}

export class DynamicDigest {
    alg: HashAlg,
    buf: [64]u8,
    len: usize,
    fn compute(alg: HashAlg, data: &[]u8): DynamicDigest;
    fn asSlice(_: auto): &[]u8;
    fn eql(other: DynamicDigest): bool;
    fn toHexBuf(dst: []u8): &[]u8 ! HashError;
    fn verifyHex(alg: HashAlg, data: &[]u8, expected_hex: &[]u8): bool;
}

export class MultiDigest {
    sha256: Sha256Hash,
    sha256d: Sha256dHash,
    sha1: Sha1Hash,
    ripemd160: Ripemd160Hash,
    hash160: Hash160,
}

export class MultiHasher {
    sha256_eng: Sha256Engine,
    sha1_eng: Sha1Engine,
    rmd_eng: Ripemd160Engine,
    fn init(): MultiHasher;
    fn input(_: auto, data: &[]u8);
    fn nBytesHashed(): u64;
    fn finalize(): MultiDigest;
    fn reset(_: auto);
}

export class CompactSizeDecoded {
    value: u64,
    bytes_read: usize,
}

export fn encodeCompactSize(value: u64, dst: []u8): &[]u8 ! HashError;
export fn decodeCompactSize(src: &[]u8): CompactSizeDecoded ! HashError;
export fn sha256Chain(seed: &[]u8, rounds: usize): Sha256Hash;
export class MerkleProof {
    leaf_index: usize,
    siblings: []Sha256dHash,
    allocator: std.mem.Allocator,
    fn verify(leaf: Sha256dHash, expected_root: Sha256dHash): bool;
    fn depth(): usize;
    fn deinit(_: auto);
}

export class BitcoinMerkleTree {
    allocator: std.mem.Allocator,
    levels: std.ArrayList([]Sha256dHash),
    leaf_count: usize,
    fn build(alloc: std.mem.Allocator, leaves: &[]Sha256dHash): !BitcoinMerkleTree;
    fn root(): Sha256dHash?;
    fn leafCount(): usize;
    fn height(): usize;
    fn generateProof(alloc: std.mem.Allocator, index: usize): !MerkleProof;
    fn deinit(_: auto);
}

export class TapLeafSpec {
    leaf_version: u8,
    script: &[]u8,
}

export fn verifyTaprootMerklePath(leaf_hash: Sha256tHash, path: &[]Sha256tHash, expected_root: Sha256tHash): bool;
export fn computeTaprootTreeRoot(alloc: std.mem.Allocator, specs: &[]TapLeafSpec): !Sha256tHash?;
export class Target256 {
    bytes: [32]u8,
    fn zero(): Target256;
    fn maxMainnet(): Target256;
    fn maxRegtest(): Target256;
    fn isMetBy(block_hash: BlockHash): bool;
    fn toHex(): [64]u8;
    fn eql(other: Target256): bool;
}

export class CompactTarget {
    bits: u32,
    fn fromBits(bits: u32): CompactTarget;
    fn toTarget(): Target256;
    fn fromTarget(target: Target256): CompactTarget;
}

export class BlockHeader {
    version: i32,
    prev_blockhash: BlockHash,
    merkle_root: TxMerkleNode,
    time: u32,
    bits: CompactTarget,
    nonce: u32,
    fn serialize(): [80]u8;
    fn deserialize(raw: &[]u8): BlockHeader ! HashError;
    fn blockHash(): BlockHash;
    fn validatePow(): bool;
    fn mineNonceRange(_: auto, max_attempts: u32): BlockHash?;
}

export fn base58Encode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn base58Decode(alloc: std.mem.Allocator, encoded: &[]u8): ![]u8;
export fn base58CheckEncode(alloc: std.mem.Allocator, payload: &[]u8): ![]u8;
export fn base58CheckDecode(alloc: std.mem.Allocator, encoded: &[]u8): ![]u8;
export fn encodeP2pkhAddress(alloc: std.mem.Allocator, version: u8, pubkey: &[]u8): ![]u8;
export fn bech32Polymod(values: &[]u8): u32;
export fn bech32HrpExpand(alloc: std.mem.Allocator, hrp: &[]u8): ![]u8;
export fn bech32CreateChecksum(alloc: std.mem.Allocator, hrp: &[]u8, data_5bit: &[]u8, spec_const: u32): ![6]u8;
export fn bech32VerifyChecksum(alloc: std.mem.Allocator, hrp: &[]u8, data_with_checksum: &[]u8, spec_const: u32): !bool;
export fn keccakF1600(st: &mut [25]u64);
export class KeccakSponge {
    state: [25]u64,
    rate: usize,
    pos: usize,
    domain_sep: u8,
    finalized: bool,
    fn init(rate: usize, domain_sep: u8): KeccakSponge;
    fn sha3_256(): KeccakSponge;
    fn keccak256(): KeccakSponge;
    fn shake128(): KeccakSponge;
    fn shake256(): KeccakSponge;
    fn xorByte(_: auto, byte_idx: usize, val: u8);
    fn getByte(byte_idx: usize): u8;
    fn absorb(_: auto, data: &[]u8);
    fn squeeze(_: auto, out: []u8);
}

export fn sha3_256Pure(data: &[]u8): Sha3_256Hash;
export fn keccak256(data: &[]u8): [32]u8;
export fn shake128(data: &[]u8, out: []u8);
export fn shake256(data: &[]u8, out: []u8);
export class HmacDrbgSha256 {
    k: [32]u8,
    v: [32]u8,
    reseed_counter: u64,
    fn init(entropy: &[]u8, nonce: &[]u8, extra: &[]u8): HmacDrbgSha256;
    fn rfc6979(privkey32: &[32]u8, msg_hash32: &[32]u8): HmacDrbgSha256;
    fn updateThree(_: auto, a: &[]u8, b: &[]u8, c: &[]u8);
    fn reseed(_: auto, entropy: &[]u8, additional_input: &[]u8);
    fn generate(_: auto, out: []u8);
    fn generate32(_: auto): [32]u8;
    fn reseedCount(): u64;
    fn zeroize(_: auto);
}

export fn rfc6979NonceForMessage(privkey32: &[32]u8, message: &[]u8): [32]u8;
export fn pbkdf2HmacSha512(password: &[]u8, salt: &[]u8, iterations: u32, out: []u8): void ! Pbkdf2Error;
export fn pbkdf2HmacSha256(password: &[]u8, salt: &[]u8, iterations: u32, out: []u8): void ! Pbkdf2Error;
export fn bip39MnemonicToSeed(alloc: std.mem.Allocator, mnemonic: &[]u8, passphrase: &[]u8): [BIP39_SEED_LEN]u8 ! Pbkdf2Error;
