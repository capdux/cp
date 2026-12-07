// Source: crates.io/bitcoin_hashes@1.2.0 (https://github.com/rust-bitcoin/rust-bitcoin, CC0-1.0) | Upstream LOC: 7491 -> CP LOC: 6055 (80.8%)
// Comprehensive Bitcoin cryptographic hash library in pure CP:
// - SHA-256 + Midstate + streaming engine (`sha256`)
// - Double SHA-256 with Bitcoin reversed-byte display order (`sha256d`)
// - BIP-340 / Taproot tagged hashes (`sha256t`)
// - SHA-512, SHA-512/256, SHA-384 (`sha512`)
// - FIPS 202 SHA3-256 (`sha3_256`)
// - SHA-1 (`sha1`), RIPEMD-160 (`ripemd160`), Bitcoin HASH160 (`hash160`)
// - RFC 2104 HMAC (`HmacSha256`, `HmacSha512`, `HmacSha1`, `HmacRipemd160`)
// - RFC 5869 HKDF (`HkdfSha256`, `HkdfSha512`)
// - SipHash-2-4 (`SipHash24`, BIP-152 / BIP-158)
// - Bitcoin Core MuHash3072 incremental rolling set hash (`MuHash3072`, `Num3072`)
// - Bitcoin Merkle root, proof verification, and BIP-141 witness commitment (`merkle`)

export {
    fixedTimeEq,
    ctEq16,
    ctEq20,
    ctEq32,
    ctEq48,
    ctEq64,
    ctSelectByte,
    bytesAllZero,
    cmpBytes,
    cmpBytesReversed,
    secureZero,
} from "./cmp.cp";

export {
    HashError,
    hexNibble,
    encodeHexLower,
    encodeHexUpper,
    encodeHexReversedLower,
    encodeHexReversedUpper,
    decodeHexExact,
    decodeHexReversedExact,
    decodeHexOptionalPrefix,
    isValidHexOfLen,
    reverseBytesInPlace,
} from "./hex_codec.cp";

export {
    SHA256_LEN,
    SHA256_BLOCK_SIZE,
    sha256CompressBlock,
    Midstate,
    Sha256Engine,
    Sha256Hash,
} from "./sha256.cp";

export {
    SHA256D_LEN,
    Sha256dEngine,
    Sha256dHash,
} from "./sha256d.cp";

export {
    SHA256T_LEN,
    Sha256tEngine,
    Sha256tHash,
    TAG_BIP340_AUX,
    TAG_BIP340_NONCE,
    TAG_BIP340_CHALLENGE,
    TAG_TAP_LEAF,
    TAG_TAP_BRANCH,
    TAG_TAP_TWEAK,
    TAG_TAP_SIGHASH,
    bip340Challenge,
    tapLeafHash,
    tapBranchHash,
    tapTweakHash,
} from "./sha256t.cp";

export {
    SHA512_LEN,
    SHA512_BLOCK_SIZE,
    SHA512_256_LEN,
    SHA384_LEN,
    Sha512Engine,
    Sha512Hash,
    Sha512_256Engine,
    Sha512_256Hash,
    Sha384Engine,
    Sha384Hash,
} from "./sha512.cp";

export {
    SHA3_256_LEN,
    SHA3_256_RATE,
    Sha3_256Engine,
    Sha3_256Hash,
} from "./sha3_256.cp";

export {
    SHA1_LEN,
    SHA1_BLOCK_SIZE,
    Sha1Engine,
    Sha1Hash,
} from "./sha1.cp";

export {
    RIPEMD160_LEN,
    RIPEMD160_BLOCK_SIZE,
    HASH160_LEN,
    Ripemd160Engine,
    Ripemd160Hash,
    Hash160Engine,
    Hash160,
} from "./ripemd160.cp";

export {
    HmacSha256Engine,
    HmacSha256,
    HmacSha512Engine,
    HmacSha512,
    HmacSha1Engine,
    HmacSha1,
    HmacRipemd160Engine,
    HmacRipemd160,
} from "./hmac.cp";

export {
    HkdfError,
    HkdfSha256,
    HkdfSha512,
} from "./hkdf.cp";

export {
    SIPHASH24_LEN,
    SipHash24Engine,
    SipHash24,
} from "./siphash24.cp";

export {
    MUHASH_LIMBS,
    MUHASH_BYTES,
    MUHASH_REDUCTION_C,
    Num3072,
    elementToNum3072,
    MuHash3072,
} from "./muhash.cp";

export {
    merkleParent,
    computeMerkleRoot,
    MerkleRootResult,
    computeMerkleRootWithMutationFlag,
    verifyMerkleProof,
    computeWitnessCommitment,
} from "./merkle.cp";

export {
    sha256Compress4Way,
    sha256Compress8Way,
    sha256Batch4,
    sha256dBatch4,
    sha256Batch8,
    sha256dBatch8,
    merkleParentBatch4,
} from "./sha256_simd.cp";

export {
    sha512CompressBlock,
    sha512Compress2Way,
    sha512Batch2,
    sha512_256Batch2,
    Sha512Midstate,
} from "./sha512_simd.cp";

export {
    Txid,
    Wtxid,
    BlockHash,
    TxMerkleNode,
    WitnessMerkleNode,
    WitnessCommitment,
    FilterHash,
    FilterHeader,
    PubkeyHash,
    ScriptHash,
    WPubkeyHash,
    WScriptHash,
    TapLeafHash,
    TapBranchHash,
    TapTweakHash,
} from "./bitcoin_types.cp";

export {
    ShortTxidKey,
    BIP158_P,
    BIP158_M,
    bip158HashToRange,
    bip157NextFilterHeader,
    Bip32HashSplit,
    bip32MasterHash,
    bip32HardenedChildHash,
    bip32NormalChildHash,
    Bip324SessionKeys,
    bip324DeriveSessionKeys,
    SegwitV0SighashEngine,
    TaprootSighashEngine,
} from "./bip_hashes.cp";

export {
    HashAlg,
    DynamicDigest,
    MultiDigest,
    MultiHasher,
    CompactSizeDecoded,
    encodeCompactSize,
    decodeCompactSize,
    sha256Chain,
} from "./digest_io.cp";

export {
    MerkleProof,
    BitcoinMerkleTree,
    TapLeafSpec,
    verifyTaprootMerklePath,
    computeTaprootTreeRoot,
} from "./merkle_tree.cp";

export {
    Target256,
    CompactTarget,
    BlockHeader,
} from "./pow.cp";

export {
    EncodingError,
    BASE58_ALPHABET,
    BECH32_CHARSET,
    BECH32_CONST,
    BECH32M_CONST,
    base58Encode,
    base58Decode,
    base58CheckEncode,
    base58CheckDecode,
    encodeP2pkhAddress,
    bech32Polymod,
    bech32HrpExpand,
    bech32CreateChecksum,
    bech32VerifyChecksum,
} from "./encoding.cp";

export {
    keccakF1600,
    KeccakSponge,
    sha3_256Pure,
    keccak256,
    shake128,
    shake256,
} from "./keccak_core.cp";

export {
    HmacDrbgSha256,
    rfc6979NonceForMessage,
} from "./hmac_drbg.cp";

export {
    Pbkdf2Error,
    BIP39_ITERATIONS,
    BIP39_SEED_LEN,
    pbkdf2HmacSha512,
    pbkdf2HmacSha256,
    bip39MnemonicToSeed,
} from "./pbkdf2.cp";
