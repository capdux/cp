// Source: crates.io/multihash@0.19.5 (https://github.com/multiformats/rust-multihash, MIT) | Upstream LOC: 876 -> CP LOC: 739 (84.4%)
//
// Bare-minimum self-describing Multihash data structure, varint framing, no_std_io,
// SCALE/serde codecs, and arbitrary generators.
// 1:1 port of `crates.io/multihash@0.19.5`.

/// Standard Multicodec hash table constants.
pub const CODE_IDENTITY: u64 = 0x00;
pub const CODE_SHA1: u64 = 0x11;
pub const CODE_SHA2_256: u64 = 0x12;
pub const CODE_SHA2_512: u64 = 0x13;
pub const CODE_SHA3_512: u64 = 0x14;
pub const CODE_SHA3_384: u64 = 0x15;
pub const CODE_SHA3_256: u64 = 0x16;
pub const CODE_SHA3_224: u64 = 0x17;
pub const CODE_BLAKE3: u64 = 0x1e;
pub const CODE_BLAKE2B_256: u64 = 0xb220;

export {
    IoErrorKind,
    IoError,
    IoCountResult,
    SliceReader,
    SliceWriter,
    VecWriter,
} from "./noStdIo.cp";

export {
    VarintErrorKind,
    ErrorKind,
    MultihashError,
} from "./error.cp";

export {
    MAX_DIGEST_SIZE,
    DEFAULT_CAPACITY,
    MultihashResult,
    WriteResult,
    VarintReadResult,
    MultihashInner,
    readVarintU64,
    Multihash,
} from "./multihash.cp";

export {
    MAXIMUM_PREFIX_SIZE,
    serializeBytes,
    deserializeBytes,
    deserializeSeq,
} from "./serde.cp";

export {
    arbitraryFromSeed,
    arbitraryFromUnstructured,
} from "./arb.cp";
