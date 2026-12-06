// Source: crates.io/rapidhash@4.5.1 (https://github.com/hoxxep/rapidhash, MIT OR Apache-2.0) | Upstream LOC: 4160 -> CP LOC: 3363 (80.8%)
//
// Fast, high-quality non-cryptographic hash function (V1, V2, V3, Micro, Nano,
// RapidStreamHasherV3, in-memory RapidHasher fast/quality, RandomState/SeedableState/GlobalState,
// RapidRng, RapidHashMap, RapidHashSet).
// 1:1 port of `crates.io/rapidhash@4.5.1`.

export {
    RapidMumPair,
    DEFAULT_V1_SEED,
    DEFAULT_SEED,
    DEFAULT_V1_SECRETS,
    DEFAULT_SECRETS,
    rapidMum,
    rapidMix,
    rapidMumNp,
    rapidMixNp,
    rapidMumNp32,
    rapidMixNp32,
    rapidMixNpLowQuality,
    rapidMixNpLowQuality32,
    readU64,
    readU32,
    readU32Combined,
    readU64Np,
    readU32Np,
    premixSeed,
    rapidhashSeedV1,
    rapidhashSeedV23,
    SeedingState,
} from "./util.cp";

export {
    RapidSecretsV1,
    rapidhashV1Finish,
    rapidhashV1Core,
    rapidhashV1,
    rapidhashV1Seeded,
    rapidhashV1Inline,
    rapidhashV1File,
    rapidhashV1FileSeeded,
    rapidhashV1FileInline,
} from "./v1.cp";

export {
    RapidSecretsV2,
    rapidhashV2Finish,
    rapidhashV2Core,
    rapidhashV2_2,
    rapidhashV2_2Seeded,
    rapidhashV2Inline,
    rapidhashV2_2File,
    rapidhashV2_2FileSeeded,
    rapidhashV2FileInline,
} from "./v2.cp";

export {
    RapidSecrets,
    rapidhashV3Finish,
    rapidhashV3Core,
    rapidhashV3MicroCore,
    rapidhashV3NanoCore,
    rapidhashV3,
    rapidhashV3Seeded,
    rapidhashV3Inline,
    rapidhashV3MicroInline,
    rapidhashV3NanoInline,
    rapidhashV3File,
    rapidhashV3FileSeeded,
    rapidhashV3FileInline,
} from "./v3.cp";

export {
    STREAM_CHUNK_SIZE,
    STREAM_CHUNK_PREV,
    RapidStreamChunkState,
    RapidStreamHasherV3,
} from "./stream.cp";

export {
    RapidHasherConfig,
    RapidHasher,
    RandomState,
    SeedableState,
    GlobalState,
} from "./hasher.cp";

export {
    RAPID_SEED,
    RAPID_SECRET,
    rapidrngFast,
    rapidrngFastNotPortable,
    rapidrngTimeWithClock,
    RapidRng,
} from "./rng.cp";

export {
    RapidHashMap,
    RapidHashSet,
    RapidHashMapU64,
    RapidHashSetU64,
} from "./collections.cp";

export {
    ByteReader,
    rapidhashV1ReaderInline,
    rapidhashV1Reader,
    rapidhashV2ReaderInline,
    rapidhashV2_2Reader,
    rapidhashV3ReaderInline,
    rapidhashV3Reader,
} from "./file.cp";

export {
    FastRapidHasher,
    FastRandomState,
    FastSeedableState,
    FastGlobalState,
    QualityRapidHasher,
    QualityRandomState,
    QualitySeedableState,
    QualityGlobalState,
} from "./presets.cp";

export {
    likely,
    unlikely,
    rapidhashInnerFinish,
    rapidhashInnerCore,
    GlobalSecrets,
} from "./inner_core.cp";

export {
    RapidhashVersion,
    OutputFormat,
    RapidhashCliOptions,
    parseVersion,
    hashWithCliOptions,
    formatHashDigest,
} from "./cli.cp";
