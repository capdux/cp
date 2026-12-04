// Type definitions for CP

export trait RngCore {
    fn next_u32(_: auto): u32;
    fn next_u64(_: auto): u64;
    fn fill_bytes(_: auto, dest: []u8);
}

export trait SeedableRng {
    fn from_seed(seed: [32]u8): Self;
    fn seed_from_u64(state: u64): Self;
}

export trait BlockRngCore {
    fn generate(_: auto, results: &mut Array64);
}

export trait CryptoRng {
    fn is_crypto_rng(): bool;
}

export trait CryptoBlockRng {
    fn is_crypto_block_rng(): bool;
}

export fn crAdd32(a: u32, b: u32): u32;
export fn crAdd64(a: u64, b: u64): u64;
export fn crSub64(a: u64, b: u64): u64;
export fn crRotl32(x: u32, bits: u32): u32;
export fn crRotr32(x: u32, bits: u32): u32;
export fn crReadLe32(data: &[]u8, offset: usize): u32;
export fn crWriteLe32(out: []u8, offset: usize, v: u32);
export fn pcg32SeedFromU64(initial_state: u64): [32]u8;
export fn legacySeedFromU64(seed: u64): [32]u8;
export fn crQuarterRound(st: []u32, a: usize, b: usize, c: usize, d: usize);
export fn chachaBlock(key: [8]u32, counter: u32, nonce: [3]u32, rounds: u32, out: []u8);
export class Vec128Storage {
    words: [4]u32,
    fn fromWords(w0: u32, w1: u32, w2: u32, w3: u32): Vec128Storage;
    fn zero(): Vec128Storage;
    fn readLe(bytes: &[]u8): Vec128Storage;
    fn writeLe(out: []u8);
    fn extract(idx: u32): u32;
    fn insert(val: u32, idx: u32): Vec128Storage;
    fn add(rhs: Vec128Storage): Vec128Storage;
    fn xor(rhs: Vec128Storage): Vec128Storage;
    fn rotateEachWordRight16(): Vec128Storage;
    fn rotateEachWordRight20(): Vec128Storage;
    fn rotateEachWordRight24(): Vec128Storage;
    fn rotateEachWordRight25(): Vec128Storage;
    fn shuffleLaneWords3012(): Vec128Storage;
    fn shuffleLaneWords2301(): Vec128Storage;
    fn shuffleLaneWords1230(): Vec128Storage;
}

export class Vec128x4 {
    lanes: [4]Vec128Storage,
    fn fromLanes(l0: Vec128Storage, l1: Vec128Storage, l2: Vec128Storage, l3: Vec128Storage): Vec128x4;
    fn splat(v: Vec128Storage): Vec128x4;
    fn add(rhs: Vec128x4): Vec128x4;
    fn xor(rhs: Vec128x4): Vec128x4;
    fn rotateEachWordRight16(): Vec128x4;
    fn rotateEachWordRight20(): Vec128x4;
    fn rotateEachWordRight24(): Vec128x4;
    fn rotateEachWordRight25(): Vec128x4;
    fn shuffleLaneWords3012(): Vec128x4;
    fn shuffleLaneWords2301(): Vec128x4;
    fn shuffleLaneWords1230(): Vec128x4;
}

export class ChaChaState {
    a: Vec128Storage,
    b: Vec128Storage,
    c: Vec128Storage,
    d: Vec128Storage,
    fn round(): ChaChaState;
    fn diagonalize(): ChaChaState;
    fn undiagonalize(): ChaChaState;
    fn doubleRound(): ChaChaState;
}

export class ChaChaState4 {
    a: Vec128x4,
    b: Vec128x4,
    c: Vec128x4,
    d: Vec128x4,
    fn round(): ChaChaState4;
    fn diagonalize(): ChaChaState4;
    fn undiagonalize(): ChaChaState4;
    fn doubleRound(): ChaChaState4;
}

export fn addPos(d0: Vec128Storage, i: u64): Vec128Storage;
export fn d0123(d0: Vec128Storage): Vec128x4;
export fn writeBlockWords(out: []u32, offset: usize, a: Vec128Storage, b: Vec128Storage, c: Vec128Storage, d: Vec128Storage);
export class ChaCha {
    b: Vec128Storage,
    c: Vec128Storage,
    d: Vec128Storage,
    fn new(key: [32]u8, nonce: &[]u8): ChaCha;
    fn newX(key: [32]u8, nonce: [24]u8, drounds: u32): ChaCha;
    fn refillNarrowRounds(drounds: u32): ChaChaState;
    fn refill4(_: auto, drounds: u32, out: []u32);
    fn setStreamParam(_: auto, param: u32, value: u64);
    fn getStreamParam(param: u32): u64;
    fn set_block_pos(_: auto, value: u64);
    fn get_block_pos(): u64;
    fn set_nonce(_: auto, value: u64);
    fn get_nonce(): u64;
    fn get_seed(): [32]u8;
}

export class Array64 {
    data: [64]u32,
    fn default(): Array64;
    fn len(): usize;
    fn get(index: usize): u32;
    fn set(_: auto, index: usize, val: u32);
}

export fn computeWordPos(buf_end_block: u64, index: usize): u128;
export fn blockRngFillBytes(state: &mut ChaCha, drounds: u32, results: &mut Array64, index: &mut usize, dest: []u8);
export fn blockRngNextU32(state: &mut ChaCha, drounds: u32, results: &mut Array64, index: &mut usize): u32;
export fn blockRngNextU64(state: &mut ChaCha, drounds: u32, results: &mut Array64, index: &mut usize): u64;
export class ChaCha20Core {
    state: ChaCha,
}

export class AbstractChaCha20Rng {
    seed: [32]u8,
    stream: u64,
    word_pos: u128,
    fn fromRng(r: ChaCha20Rng): AbstractChaCha20Rng;
    fn toRng(): ChaCha20Rng;
}

export class ChaCha20Rng {
    core: ChaCha20Core,
    results: Array64,
    index: usize,
    byte_buf: [64]u8,
    byte_pos: usize,
    fn fromCore(core: ChaCha20Core): ChaCha20Rng;
    fn fromSeed(seed: [32]u8): ChaCha20Rng;
    fn fromU64(seed: u64): ChaCha20Rng;
    fn get_word_pos(): u128;
    fn set_word_pos(_: auto, word_offset: u128);
    fn setWordPos(_: auto, block_counter: u32);
    fn set_stream(_: auto, stream: u64);
    fn get_stream(): u64;
    fn get_seed(): [32]u8;
    fn eqState(other: ChaCha20Rng): bool;
    fn fillBytes(_: auto, out: []u8);
    fn nextU32(_: auto): u32;
    fn nextU64(_: auto): u64;
    fn nextF64(_: auto): f64;
}

export class ChaCha12Core {
    state: ChaCha,
}

export class AbstractChaCha12Rng {
    seed: [32]u8,
    stream: u64,
    word_pos: u128,
    fn fromRng(r: ChaCha12Rng): AbstractChaCha12Rng;
    fn toRng(): ChaCha12Rng;
}

export class ChaCha12Rng {
    core: ChaCha12Core,
    results: Array64,
    index: usize,
    fn fromCore(core: ChaCha12Core): ChaCha12Rng;
    fn get_word_pos(): u128;
    fn set_word_pos(_: auto, word_offset: u128);
    fn set_stream(_: auto, stream: u64);
    fn get_stream(): u64;
    fn get_seed(): [32]u8;
    fn eqState(other: ChaCha12Rng): bool;
}

export class ChaCha8Core {
    state: ChaCha,
}

export class AbstractChaCha8Rng {
    seed: [32]u8,
    stream: u64,
    word_pos: u128,
    fn fromRng(r: ChaCha8Rng): AbstractChaCha8Rng;
    fn toRng(): ChaCha8Rng;
}

export class ChaCha8Rng {
    core: ChaCha8Core,
    results: Array64,
    index: usize,
    fn fromCore(core: ChaCha8Core): ChaCha8Rng;
    fn get_word_pos(): u128;
    fn set_word_pos(_: auto, word_offset: u128);
    fn set_stream(_: auto, stream: u64);
    fn get_stream(): u64;
    fn get_seed(): [32]u8;
    fn eqState(other: ChaCha8Rng): bool;
}

