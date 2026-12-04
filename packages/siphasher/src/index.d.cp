// Type definitions for CP

export class SipKey {
    k0: u64,
    k1: u64,
    fn new(k0: u64, k1: u64): SipKey;
    fn fromBytes(key: [16]u8): SipKey;
    fn toBytes(): [16]u8;
}

export class SipState {
    v0: u64,
    v1: u64,
    v2: u64,
    v3: u64,
    fn zero(): SipState;
    fn init64(k0: u64, k1: u64): SipState;
    fn init128(k0: u64, k1: u64): SipState;
    fn xorFold(): u64;
}

export fn rotl64(x: u64, n: u6): u64;
export fn sipRound(s: SipState): SipState;
export fn sipCompressState(state: &mut SipState);
export fn sipCompress4(v0_in: u64, v1_in: u64, v2_in: u64, v3_in: u64): SipState;
export fn loadU16Le(buf: &[]u8, offset: usize): u16;
export fn loadU32Le(buf: &[]u8, offset: usize): u32;
export fn loadU64Le(buf: &[]u8, offset: usize): u64;
export fn loadLe64(buf: &[]u8, offset: usize): u64;
export fn storeU64Le(buf: []u8, offset: usize, val: u64);
export fn u8to64Le(buf: &[]u8, start: usize, len: usize): u64;
export fn u8to64Le8(buf: &[]u8, start: usize): u64;
export trait SipRounds {
    fn cRounds(state: &mut SipState);
    fn dRounds(state: &mut SipState);
}

export class Sip13Rounds {
    _tag: u8,
}

export class Sip24Rounds {
    _tag: u8,
}

export class SipHasher24 {
    v0: u64,
    v1: u64,
    v2: u64,
    v3: u64,
    buf: [8]u8,
    buf_len: usize,
    total_len: u64,
    k0: u64,
    k1: u64,
    fn init(k0: u64, k1: u64): SipHasher24;
    fn new(): SipHasher24;
    fn newWithKeys(key0: u64, key1: u64): SipHasher24;
    fn newWithKey(key_bytes: [16]u8): SipHasher24;
    fn keys(): SipKey;
    fn key(): [16]u8;
    fn reset(_: auto);
    fn compress(_: auto, m: u64);
    fn write(_: auto, data: string);
    fn writeU8(_: auto, val: u8);
    fn writeU16(_: auto, val: u16);
    fn writeU32(_: auto, val: u32);
    fn writeU64(_: auto, val: u64);
    fn writeU128(_: auto, val: u128);
    fn writeUsize(_: auto, val: usize);
    fn writeI8(_: auto, val: i8);
    fn writeI16(_: auto, val: i16);
    fn writeI32(_: auto, val: i32);
    fn writeI64(_: auto, val: i64);
    fn writeI128(_: auto, val: i128);
    fn writeIsize(_: auto, val: isize);
    fn writeLengthPrefix(_: auto, len: usize);
    fn writeStr(_: auto, s: string);
    fn finish(): u64;
    fn hash(bytes: string): u64;
}

export fn siphash24(k0: u64, k1: u64, data: string): u64;
export fn siphash24WithKey(key: [16]u8, data: string): u64;
export class SipHasher13 {
    v0: u64,
    v1: u64,
    v2: u64,
    v3: u64,
    buf: [8]u8,
    buf_len: usize,
    total_len: u64,
    k0: u64,
    k1: u64,
    fn init(k0: u64, k1: u64): SipHasher13;
    fn new(): SipHasher13;
    fn newWithKeys(key0: u64, key1: u64): SipHasher13;
    fn newWithKey(key_bytes: [16]u8): SipHasher13;
    fn keys(): SipKey;
    fn key(): [16]u8;
    fn reset(_: auto);
    fn compress(_: auto, m: u64);
    fn write(_: auto, data: string);
    fn writeU8(_: auto, val: u8);
    fn writeU16(_: auto, val: u16);
    fn writeU32(_: auto, val: u32);
    fn writeU64(_: auto, val: u64);
    fn writeU128(_: auto, val: u128);
    fn writeUsize(_: auto, val: usize);
    fn writeI8(_: auto, val: i8);
    fn writeI16(_: auto, val: i16);
    fn writeI32(_: auto, val: i32);
    fn writeI64(_: auto, val: i64);
    fn writeI128(_: auto, val: i128);
    fn writeIsize(_: auto, val: isize);
    fn writeLengthPrefix(_: auto, len: usize);
    fn writeStr(_: auto, s: string);
    fn finish(): u64;
    fn hash(bytes: string): u64;
}

export fn siphash13(k0: u64, k1: u64, data: string): u64;
export fn siphash13WithKey(key: [16]u8, data: string): u64;
export class SipHasher {
    inner: SipHasher24,
    fn new(): SipHasher;
    fn newWithKeys(key0: u64, key1: u64): SipHasher;
    fn newWithKey(key_bytes: [16]u8): SipHasher;
    fn keys(): SipKey;
    fn key(): [16]u8;
    fn reset(_: auto);
    fn hash(bytes: string): u64;
    fn write(_: auto, data: string);
    fn writeU8(_: auto, val: u8);
    fn writeU16(_: auto, val: u16);
    fn writeU32(_: auto, val: u32);
    fn writeU64(_: auto, val: u64);
    fn writeU128(_: auto, val: u128);
    fn writeUsize(_: auto, val: usize);
    fn writeStr(_: auto, s: string);
    fn finish(): u64;
}

export class Hash128 {
    h1: u64,
    h2: u64,
    fn new(h1: u64, h2: u64): Hash128;
    fn fromU128(v: u128): Hash128;
    fn fromBytes(bytes: [16]u8): Hash128;
    fn ctEq(other: Hash128): bool;
    fn asBytes(): [16]u8;
    fn asU128(): u128;
    fn asU64Pair(): SipKey;
    fn toHex(out: []u8): usize;
}

export trait Hasher128 {
    fn finish128(): Hash128;
}

export trait FromU128 {
    fn fromRawU128(v: u128): Self;
}

export class SipHasher24_128 {
    v0: u64,
    v1: u64,
    v2: u64,
    v3: u64,
    buf: [8]u8,
    buf_len: usize,
    total_len: u64,
    k0: u64,
    k1: u64,
    fn init(k0: u64, k1: u64): SipHasher24_128;
    fn new(): SipHasher24_128;
    fn newWithKeys(key0: u64, key1: u64): SipHasher24_128;
    fn newWithKey(key_bytes: [16]u8): SipHasher24_128;
    fn keys(): SipKey;
    fn key(): [16]u8;
    fn reset(_: auto);
    fn compress(_: auto, m: u64);
    fn write(_: auto, data: string);
    fn writeU8(_: auto, val: u8);
    fn writeU16(_: auto, val: u16);
    fn writeU32(_: auto, val: u32);
    fn writeU64(_: auto, val: u64);
    fn writeUsize(_: auto, val: usize);
    fn finalize128(): Hash128;
    fn finish(): u64;
    fn hash(bytes: string): Hash128;
}

export class SipHasher13_128 {
    v0: u64,
    v1: u64,
    v2: u64,
    v3: u64,
    buf: [8]u8,
    buf_len: usize,
    total_len: u64,
    k0: u64,
    k1: u64,
    fn init(k0: u64, k1: u64): SipHasher13_128;
    fn new(): SipHasher13_128;
    fn newWithKeys(key0: u64, key1: u64): SipHasher13_128;
    fn newWithKey(key_bytes: [16]u8): SipHasher13_128;
    fn keys(): SipKey;
    fn key(): [16]u8;
    fn reset(_: auto);
    fn compress(_: auto, m: u64);
    fn write(_: auto, data: string);
    fn writeU8(_: auto, val: u8);
    fn writeU16(_: auto, val: u16);
    fn writeU32(_: auto, val: u32);
    fn writeU64(_: auto, val: u64);
    fn writeUsize(_: auto, val: usize);
    fn finalize128(): Hash128;
    fn finish(): u64;
    fn hash(bytes: string): Hash128;
}

export class SipHasher128 {
    inner: SipHasher24_128,
    fn new(): SipHasher128;
    fn newWithKeys(key0: u64, key1: u64): SipHasher128;
    fn newWithKey(key_bytes: [16]u8): SipHasher128;
    fn keys(): SipKey;
    fn key(): [16]u8;
    fn reset(_: auto);
    fn hash(bytes: string): Hash128;
    fn write(_: auto, data: string);
    fn writeU8(_: auto, val: u8);
    fn writeU16(_: auto, val: u16);
    fn writeU32(_: auto, val: u32);
    fn writeU64(_: auto, val: u64);
    fn writeUsize(_: auto, val: usize);
    fn finish(): u64;
}

export fn siphash24_128(k0: u64, k1: u64, data: string): Hash128;
export fn siphash24_128WithKey(key: [16]u8, data: string): Hash128;
export fn siphash13_128(k0: u64, k1: u64, data: string): Hash128;
export fn siphash13_128WithKey(key: [16]u8, data: string): Hash128;
export fn serializeSipState(state: SipState): [32]u8;
export fn deserializeSipState(buf: [32]u8): SipState;
export fn serializeHash128(h: Hash128): [16]u8;
export fn deserializeHash128(buf: [16]u8): Hash128;
export fn verifySipHash13Vectors(): bool;
export fn verifySipHash24Vectors(): bool;
export fn verifySipHash128Vectors(): bool;
export fn verifyNoBytesDropped64(): bool;
export fn verifyNoBytesDropped32(): bool;
export fn verifyShortWriteEquivalence(): bool;
