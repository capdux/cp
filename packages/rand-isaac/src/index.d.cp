// Type definitions for CP

export error IsaacError { InvalidLength, InvalidData, DuplicateField, MissingField }

export class IsaacCore {
    mem: [RAND_SIZE]u32,
    a: u32,
    b: u32,
    c: u32,
    fn initWithRounds(memInit: [RAND_SIZE]u32, rounds: u32): IsaacCore;
    fn fromSeed(seed: [SEED_SIZE]u8): IsaacCore;
    fn fromSeedSlice(bytes: &[]u8): IsaacCore;
    fn seedFromU64(seed: u64): IsaacCore;
    fn fromRng(rng: &mut IsaacRng): IsaacCore;
    fn generate(_: auto, results: &mut [RAND_SIZE]u32);
    fn eql(other: IsaacCore): bool;
    fn clone(): IsaacCore;
    fn debugStr(): &[]u8;
    fn toBytes(): [CORE_BYTES_LEN]u8;
    fn fromBytes(src: &[]u8): !IsaacCore;
}

export class IsaacState {
    core: IsaacCore,
    results: [RAND_SIZE]u32,
    len: usize,
    fn toRng(): !IsaacRng;
}

export class BlockRng32 {
    results: [RAND_SIZE]u32,
    index: usize,
    core: IsaacCore,
    fn init(core: IsaacCore): BlockRng32;
    fn reconstruct(core: IsaacCore, remaining: &[]u32): !BlockRng32;
    fn wordOffset(): usize;
    fn remainingCount(): usize;
    fn reset(_: auto);
    fn nextWord(_: auto): u32;
    fn nextU64FromU32(_: auto): u64;
    fn fillBytes(_: auto, dest: []u8);
    fn clone(): BlockRng32;
    fn eql(other: BlockRng32): bool;
}

export class IsaacRng {
    inner: BlockRng32,
    fn fromSeed(seed: [SEED_SIZE]u8): IsaacRng;
    fn fromSeedSlice(bytes: &[]u8): IsaacRng;
    fn seedFromU64(seed: u64): IsaacRng;
    fn fromRng(rng: &mut IsaacRng): IsaacRng;
    fn tryFromRng(rng: &mut IsaacRng): !IsaacRng;
    fn reconstruct(core: IsaacCore, remaining: &[]u32): !IsaacRng;
    fn nextU32(_: auto): u32;
    fn tryNextU32(_: auto): !u32;
    fn nextU64(_: auto): u64;
    fn tryNextU64(_: auto): !u64;
    fn fillBytes(_: auto, dest: []u8);
    fn tryFillBytes(_: auto, dest: []u8): !bool;
    fn toState(): IsaacState;
    fn fromState(state: IsaacState): !IsaacRng;
    fn clone(): IsaacRng;
    fn eql(other: IsaacRng): bool;
    fn debugStr(): &[]u8;
}

export class Isaac64Core {
    mem: [RAND_SIZE]u64,
    a: u64,
    b: u64,
    c: u64,
    fn initWithRounds(memInit: [RAND_SIZE]u64, rounds: u32): Isaac64Core;
    fn fromSeed(seed: [SEED_SIZE]u8): Isaac64Core;
    fn fromSeedSlice(bytes: &[]u8): Isaac64Core;
    fn seedFromU64(seed: u64): Isaac64Core;
    fn fromRng(rng: &mut Isaac64Rng): Isaac64Core;
    fn generate(_: auto, results: &mut [RAND_SIZE]u64);
    fn eql(other: Isaac64Core): bool;
    fn clone(): Isaac64Core;
    fn debugStr(): &[]u8;
    fn toBytes(): [CORE64_BYTES_LEN]u8;
    fn fromBytes(src: &[]u8): !Isaac64Core;
}

export class Isaac64State {
    core: Isaac64Core,
    results: [RAND_SIZE]u64,
    len: usize,
    fn toRng(): !Isaac64Rng;
}

export class BlockRng64 {
    results: [RAND_SIZE]u64,
    index: usize,
    core: Isaac64Core,
    fn init(core: Isaac64Core): BlockRng64;
    fn reconstruct(core: Isaac64Core, remaining: &[]u64): !BlockRng64;
    fn wordOffset(): usize;
    fn remainingCount(): usize;
    fn reset(_: auto);
    fn nextWord(_: auto): u64;
    fn fillBytes(_: auto, dest: []u8);
    fn clone(): BlockRng64;
    fn eql(other: BlockRng64): bool;
}

export class Isaac64Rng {
    inner: BlockRng64,
    fn fromSeed(seed: [SEED_SIZE]u8): Isaac64Rng;
    fn fromSeedSlice(bytes: &[]u8): Isaac64Rng;
    fn seedFromU64(seed: u64): Isaac64Rng;
    fn fromRng(rng: &mut Isaac64Rng): Isaac64Rng;
    fn tryFromRng(rng: &mut Isaac64Rng): !Isaac64Rng;
    fn reconstruct(core: Isaac64Core, remaining: &[]u64): !Isaac64Rng;
    fn nextU32(_: auto): u32;
    fn tryNextU32(_: auto): !u32;
    fn nextU64(_: auto): u64;
    fn tryNextU64(_: auto): !u64;
    fn fillBytes(_: auto, dest: []u8);
    fn tryFillBytes(_: auto, dest: []u8): !bool;
    fn toState(): Isaac64State;
    fn fromState(state: Isaac64State): !Isaac64Rng;
    fn clone(): Isaac64Rng;
    fn eql(other: Isaac64Rng): bool;
    fn debugStr(): &[]u8;
}

