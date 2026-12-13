// Type definitions for CP

export class RapidMumPair {
    lo: u64,
    hi: u64,
}

export fn rapidMum(a: u64, b: u64, protected: bool): RapidMumPair;
export fn rapidMix(a: u64, b: u64, protected: bool): u64;
export fn rapidMumNp(a: u64, b: u64, protected: bool): RapidMumPair;
export fn rapidMixNp(a: u64, b: u64, protected: bool): u64;
export fn rapidMumNp32(a: u64, b: u64, protected: bool): RapidMumPair;
export fn rapidMixNp32(a: u64, b: u64, protected: bool): u64;
export fn rapidMixNpLowQuality(x: u64, y: u64): u64;
export fn rapidMixNpLowQuality32(x: u64, y: u64): u64;
export fn readU64(slice: &[]u8, offset: usize): u64;
export fn readU32(slice: &[]u8, offset: usize): u32;
export fn readU32Combined(slice: &[]u8, offset_top: usize, offset_bot: usize): u64;
export fn readU64Np(slice: &[]u8, offset: usize): u64;
export fn readU32Np(slice: &[]u8, offset: usize): u32;
export fn premixSeed(seed_in: u64, idx: usize): u64;
export fn rapidhashSeedV1(seed: u64): u64;
export fn rapidhashSeedV23(seed: u64): u64;
export class SeedingState {
    counter: u64,
    global_seed: u64,
    global_secrets: [7]u64,
    initialized: bool,
    fn initWithEntropy(entropy: u64): SeedingState;
    fn nextSeed(_: auto): u64;
}

export class RapidSecretsV1 {
    seed: u64,
    secrets: [3]u64,
    fn fromSeed(seed_in: u64): RapidSecretsV1;
    fn reseed(): RapidSecretsV1;
    fn seedCpp(seed_in: u64): RapidSecretsV1;
    fn defaultSecrets(): RapidSecretsV1;
    fn eql(other: RapidSecretsV1): bool;
}

export fn rapidhashV1Finish(a: u64, b: u64, len: u64, secrets: [3]u64, protected: bool): u64;
export fn rapidhashV1Core(seed_in: u64, secrets: [3]u64, data: &[]u8, avalanche: bool, compact: bool, protected: bool, v1_bug: bool): u64;
export fn rapidhashV1(data: &[]u8): u64;
export fn rapidhashV1Seeded(data: &[]u8, secrets: RapidSecretsV1): u64;
export fn rapidhashV1Inline(data: &[]u8, secrets: RapidSecretsV1, avalanche: bool, compact: bool, protected: bool, v1_bug: bool): u64;
export fn rapidhashV1File(data: &[]u8): u64;
export fn rapidhashV1FileSeeded(data: &[]u8, secrets: RapidSecretsV1): u64;
export fn rapidhashV1FileInline(data: &[]u8, secrets: RapidSecretsV1, protected: bool): u64;
export class RapidSecretsV2 {
    seed: u64,
    secrets: [7]u64,
    fn fromSeed(seed_in: u64): RapidSecretsV2;
    fn reseed(): RapidSecretsV2;
    fn seedCpp(seed_in: u64): RapidSecretsV2;
    fn defaultSecrets(): RapidSecretsV2;
    fn eql(other: RapidSecretsV2): bool;
}

export fn rapidhashV2Finish(a: u64, b: u64, len: u64, secrets: [7]u64, protected: bool): u64;
export fn rapidhashV2Core(seed_in: u64, secrets: [7]u64, data: &[]u8, minor: u8, avalanche: bool, compact: bool, protected: bool): u64;
export fn rapidhashV2_2(data: &[]u8): u64;
export fn rapidhashV2_2Seeded(data: &[]u8, secrets: RapidSecretsV2): u64;
export fn rapidhashV2Inline(data: &[]u8, secrets: RapidSecretsV2, minor: u8, avalanche: bool, compact: bool, protected: bool): u64;
export fn rapidhashV2_2File(data: &[]u8): u64;
export fn rapidhashV2_2FileSeeded(data: &[]u8, secrets: RapidSecretsV2): u64;
export fn rapidhashV2FileInline(data: &[]u8, secrets: RapidSecretsV2, minor: u8, protected: bool): u64;
export class RapidSecrets {
    seed: u64,
    secrets: [7]u64,
    fn fromSeed(seed_in: u64): RapidSecrets;
    fn reseed(): RapidSecrets;
    fn seedCpp(seed_in: u64): RapidSecrets;
    fn defaultSecrets(): RapidSecrets;
    fn eql(other: RapidSecrets): bool;
}

export fn rapidhashV3Finish(a: u64, b: u64, remainder: u64, secrets: [7]u64, protected: bool): u64;
export fn rapidhashV3Core(seed_in: u64, secrets: [7]u64, data: &[]u8, avalanche: bool, compact: bool, protected: bool): u64;
export fn rapidhashV3MicroCore(seed_in: u64, secrets: [7]u64, data: &[]u8, avalanche: bool, protected: bool): u64;
export fn rapidhashV3NanoCore(seed_in: u64, secrets: [7]u64, data: &[]u8, avalanche: bool, protected: bool): u64;
export fn rapidhashV3(data: &[]u8): u64;
export fn rapidhashV3Seeded(data: &[]u8, secrets: RapidSecrets): u64;
export fn rapidhashV3Inline(data: &[]u8, secrets: RapidSecrets, avalanche: bool, compact: bool, protected: bool): u64;
export fn rapidhashV3MicroInline(data: &[]u8, secrets: RapidSecrets, avalanche: bool, protected: bool): u64;
export fn rapidhashV3NanoInline(data: &[]u8, secrets: RapidSecrets, avalanche: bool, protected: bool): u64;
export fn rapidhashV3File(data: &[]u8): u64;
export fn rapidhashV3FileSeeded(data: &[]u8, secrets: RapidSecrets): u64;
export fn rapidhashV3FileInline(data: &[]u8, secrets: RapidSecrets, protected: bool): u64;
export class RapidStreamChunkState {
    seeds: [7]u64,
    buffer_len: usize,
    processed: bool,
    protected: bool,
    fn init(seed: u64, protected: bool): RapidStreamChunkState;
    fn chunkWrite(_: auto, secrets: [7]u64, chunk: &[]u8);
    fn reset(_: auto, seed: u64);
}

export class RapidStreamHasherV3 {
    seed: u64,
    secrets: [7]u64,
    avalanche: bool,
    protected: bool,
    state: RapidStreamChunkState,
    buffer: [128]u8,
    fn init(secrets: RapidSecrets): RapidStreamHasherV3;
    fn defaultHasher(): RapidStreamHasherV3;
    fn initWithOptions(secrets: RapidSecrets, avalanche: bool, protected: bool): RapidStreamHasherV3;
    fn write(_: auto, data: &[]u8);
    fn writeInner(_: auto, data: &[]u8);
    fn finish(): u64;
    fn reset(_: auto);
}

export class RapidHasherConfig {
    avalanche: bool,
    sponge: bool,
    compact: bool,
    protected: bool,
    fn fastPreset(): RapidHasherConfig;
    fn qualityPreset(): RapidHasherConfig;
    fn protectedPreset(): RapidHasherConfig;
}

export class RapidHasher {
    seed: u64,
    secrets: [7]u64,
    sponge: u128,
    sponge_len: u8,
    config: RapidHasherConfig,
    fn init(seed_in: u64, config: RapidHasherConfig): RapidHasher;
    fn initPrecomputed(seed_in: u64, secrets_in: [7]u64, config: RapidHasherConfig): RapidHasher;
    fn newFast(seed_in: u64): RapidHasher;
    fn newQuality(seed_in: u64): RapidHasher;
    fn defaultFast(): RapidHasher;
    fn defaultQuality(): RapidHasher;
    fn writeNumBits(_: auto, val_u128: u128, bit_width: u8);
    fn write(_: auto, bytes: &[]u8);
    fn writeStr(_: auto, s: string);
    fn writeLengthPrefix(_: auto, len_val: usize);
    fn writeU8(_: auto, v: u8);
    fn writeU16(_: auto, v: u16);
    fn writeU32(_: auto, v: u32);
    fn writeU64(_: auto, v: u64);
    fn writeUsizeVal(_: auto, v: usize);
    fn writeI8(_: auto, v: i8);
    fn writeI16(_: auto, v: i16);
    fn writeI32(_: auto, v: i32);
    fn writeI64(_: auto, v: i64);
    fn writeIsizeVal(_: auto, v: isize);
    fn writeU128(_: auto, v: u128);
    fn writeI128(_: auto, v: i128);
    fn finish(): u64;
}

export class RandomState {
    seed: u64,
    secrets: [7]u64,
    config: RapidHasherConfig,
    fn newFast(seeder: &mut SeedingState): RandomState;
    fn newQuality(seeder: &mut SeedingState): RandomState;
    fn buildHasher(): RapidHasher;
    fn hashBytes(data: &[]u8): u64;
    fn hashU64(val: u64): u64;
}

export class SeedableState {
    seed: u64,
    secrets: [7]u64,
    config: RapidHasherConfig,
    fn init(seed_in: u64, config: RapidHasherConfig): SeedableState;
    fn fixedFast(): SeedableState;
    fn fixedQuality(): SeedableState;
    fn custom(seed_in: u64, secrets_in: [7]u64, config: RapidHasherConfig): SeedableState;
    fn buildHasher(): RapidHasher;
    fn hashBytes(data: &[]u8): u64;
    fn hashU64(val: u64): u64;
}

export class GlobalState {
    seed: u64,
    secrets: [7]u64,
    config: RapidHasherConfig,
    fn newFast(seeder: SeedingState): GlobalState;
    fn newQuality(seeder: SeedingState): GlobalState;
    fn buildHasher(): RapidHasher;
    fn hashBytes(data: &[]u8): u64;
}

export fn rapidrngFast(seed: &mut u64): u64;
export fn rapidrngFastNotPortable(seed: &mut u64): u64;
export fn rapidrngTimeWithClock(seed: &mut u64, secs: u64, subsec_nanos: u32): u64;
export class RapidRng {
    seed: u64,
    fn init(seed_in: u64): RapidRng;
    fn defaultRng(): RapidRng;
    fn fromSeed(bytes: [8]u8): RapidRng;
    fn seedFromU64(state_in: u64): RapidRng;
    fn state(): [8]u8;
    fn next(_: auto): u64;
    fn nextU64(_: auto): u64;
    fn nextU32(_: auto): u32;
    fn fillBytes(_: auto, dest: []u8);
    fn eql(other: RapidRng): bool;
}

export class RapidHashMap {
    slots: []MapSlot<V>,
    count: usize,
    tombstones: usize,
    hasher_state: SeedableState,
    fn init(allocator: std.mem.Allocator): RapidHashMap<V>;
    fn withHasher(state: SeedableState): RapidHashMap<V>;
    fn withCapacity(allocator: std.mem.Allocator, cap: usize): RapidHashMap<V>;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn growTo(_: auto, new_cap: usize);
    fn insert(_: auto, key: &[]u8, val: V): bool;
    fn get(key: &[]u8): V?;
    fn containsKey(key: &[]u8): bool;
    fn remove(_: auto, key: &[]u8): V?;
    fn clear(_: auto);
}

export class RapidHashSet {
    inner: RapidHashMap<u8>,
    fn init(allocator: std.mem.Allocator): RapidHashSet;
    fn withCapacity(allocator: std.mem.Allocator, cap: usize): RapidHashSet;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn insert(_: auto, key: &[]u8): bool;
    fn contains(key: &[]u8): bool;
    fn remove(_: auto, key: &[]u8): bool;
    fn clear(_: auto);
}

export class RapidHashMapU64 {
    slots: []U64MapSlot<V>,
    count: usize,
    tombstones: usize,
    hasher_state: SeedableState,
    fn init(): RapidHashMapU64<V>;
    fn withHasher(state: SeedableState): RapidHashMapU64<V>;
    fn withCapacity(cap: usize): RapidHashMapU64<V>;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn growTo(_: auto, new_cap: usize);
    fn insert(_: auto, key: u64, val: V): bool;
    fn get(key: u64): V?;
    fn containsKey(key: u64): bool;
    fn remove(_: auto, key: u64): V?;
    fn clear(_: auto);
}

export class RapidHashSetU64 {
    inner: RapidHashMapU64<u8>,
    fn init(): RapidHashSetU64;
    fn withCapacity(cap: usize): RapidHashSetU64;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn insert(_: auto, key: u64): bool;
    fn contains(key: u64): bool;
    fn remove(_: auto, key: u64): bool;
    fn clear(_: auto);
}

export class ByteReader {
    data: &[]u8,
    pos: usize,
    fn init(buf: &[]u8): ByteReader;
    fn totalLen(): usize;
    fn remaining(): usize;
    fn read(_: auto, dst: []u8): usize;
    fn readExact(_: auto, dst: []u8): bool;
    fn rewind(_: auto);
}

export fn rapidhashV1ReaderInline(reader: &mut ByteReader, secrets: RapidSecretsV1, protected: bool): u64;
export fn rapidhashV1Reader(reader: &mut ByteReader): u64;
export fn rapidhashV2ReaderInline(reader: &mut ByteReader, secrets: RapidSecretsV2, minor: u8, protected: bool): u64;
export fn rapidhashV2_2Reader(reader: &mut ByteReader): u64;
export fn rapidhashV3ReaderInline(reader: &mut ByteReader, secrets: RapidSecrets, protected: bool): u64;
export fn rapidhashV3Reader(reader: &mut ByteReader): u64;
export class FastRapidHasher {
    inner: RapidHasher,
    fn init(seed_in: u64): FastRapidHasher;
    fn defaultConst(): FastRapidHasher;
    fn fromPrecomputed(seed_in: u64, secrets_in: [7]u64): FastRapidHasher;
    fn write(_: auto, bytes: &[]u8);
    fn writeStr(_: auto, s: string);
    fn writeU8(_: auto, v: u8);
    fn writeU16(_: auto, v: u16);
    fn writeU32(_: auto, v: u32);
    fn writeU64(_: auto, v: u64);
    fn writeU128(_: auto, v: u128);
    fn writeI8(_: auto, v: i8);
    fn writeI16(_: auto, v: i16);
    fn writeI32(_: auto, v: i32);
    fn writeI64(_: auto, v: i64);
    fn writeI128(_: auto, v: i128);
    fn finish(): u64;
}

export class FastRandomState {
    inner: RandomState,
    fn init(seeder: &mut SeedingState): FastRandomState;
    fn buildHasher(): FastRapidHasher;
    fn hashBytes(data: &[]u8): u64;
    fn hashU64(val: u64): u64;
}

export class FastSeedableState {
    inner: SeedableState,
    fn init(seed_in: u64): FastSeedableState;
    fn fixed(): FastSeedableState;
    fn custom(seed_in: u64, secrets_in: [7]u64): FastSeedableState;
    fn buildHasher(): FastRapidHasher;
    fn hashBytes(data: &[]u8): u64;
    fn hashU64(val: u64): u64;
}

export class FastGlobalState {
    inner: GlobalState,
    fn init(seeder: SeedingState): FastGlobalState;
    fn buildHasher(): FastRapidHasher;
    fn hashBytes(data: &[]u8): u64;
}

export class QualityRapidHasher {
    inner: RapidHasher,
    fn init(seed_in: u64): QualityRapidHasher;
    fn defaultConst(): QualityRapidHasher;
    fn fromPrecomputed(seed_in: u64, secrets_in: [7]u64): QualityRapidHasher;
    fn write(_: auto, bytes: &[]u8);
    fn writeStr(_: auto, s: string);
    fn writeU8(_: auto, v: u8);
    fn writeU16(_: auto, v: u16);
    fn writeU32(_: auto, v: u32);
    fn writeU64(_: auto, v: u64);
    fn writeU128(_: auto, v: u128);
    fn writeI8(_: auto, v: i8);
    fn writeI16(_: auto, v: i16);
    fn writeI32(_: auto, v: i32);
    fn writeI64(_: auto, v: i64);
    fn writeI128(_: auto, v: i128);
    fn finish(): u64;
}

export class QualityRandomState {
    inner: RandomState,
    fn init(seeder: &mut SeedingState): QualityRandomState;
    fn buildHasher(): QualityRapidHasher;
    fn hashBytes(data: &[]u8): u64;
    fn hashU64(val: u64): u64;
}

export class QualitySeedableState {
    inner: SeedableState,
    fn init(seed_in: u64): QualitySeedableState;
    fn fixed(): QualitySeedableState;
    fn custom(seed_in: u64, secrets_in: [7]u64): QualitySeedableState;
    fn buildHasher(): QualityRapidHasher;
    fn hashBytes(data: &[]u8): u64;
    fn hashU64(val: u64): u64;
}

export class QualityGlobalState {
    inner: GlobalState,
    fn init(seeder: SeedingState): QualityGlobalState;
    fn buildHasher(): QualityRapidHasher;
    fn hashBytes(data: &[]u8): u64;
}

export fn likely(cond: bool): bool;
export fn unlikely(cond: bool): bool;
export fn rapidhashInnerFinish(a: u64, b: u64, remainder: u64, secrets: [7]u64, protected: bool): u64;
export fn rapidhashInnerCore(seed_in: u64, secrets: [7]u64, data: &[]u8, avalanche: bool, compact: bool, protected: bool): u64;
export class GlobalSecrets {
    global_seed: u64,
    secrets: [7]u64,
    fn fixed(): GlobalSecrets;
    fn fromEntropy(entropy: u64): GlobalSecrets;
    fn get(): [7]u64;
    fn getGlobalSeed(): u64;
}

export enum RapidhashVersion {
    V1,
    V2_0,
    V2_1,
    V2_2,
    V3,
    V3Micro,
    V3Nano
}

export enum OutputFormat {
    Decimal,
    Hex,
    HexUpper
}

export class RapidhashCliOptions {
    version: RapidhashVersion,
    seed: u64,
    has_custom_seed: bool,
    protected: bool,
    avalanche: bool,
    compact: bool,
    format: OutputFormat,
    fn defaultOptions(): RapidhashCliOptions;
}

export fn parseVersion(s: &[]u8): RapidhashVersion?;
export fn hashWithCliOptions(data: &[]u8, opts: RapidhashCliOptions): u64;
export fn formatHashDigest(allocator: std.mem.Allocator, digest: u64, fmt: OutputFormat): ![]u8;
