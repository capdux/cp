// Source: crates.io/blake2b_simd@1.0.5 (https://github.com/oconnor663/blake2_simd, MIT) | Upstream LOC: 3563 -> CP LOC: 2916 (81.8%)
// packages/blake2b-simd/src/index.cp
// 1:1 port of blake2b_simd 1.0.5 (`src/lib.rs`, `src/guts.rs`, `src/portable.rs`, `src/sse41.rs`, `src/avx2.rs`, `src/many.rs`, `src/blake2bp.rs`).

export {
    Word,
    Count,
    WORD_BYTES,
    OUTBYTES,
    KEYBYTES,
    SALTBYTES,
    PERSONALBYTES,
    BLOCKBYTES,
    BLAKE2BP_DEGREE,
    IV,
    SIGMA,
    rotr64,
    readLeU64,
    writeLeU64,
    stateWordsToBytes,
    constantTimeEq,
    copyBytes,
    HEX_DIGITS,
    HexString,
} from "./constants.cp";

export {
    MAX_DEGREE,
    Platform,
    Finalize,
    finalizeYes,
    LastNode,
    lastNodeYes,
    Stride,
    stridePaddedBlockbytes,
    Job,
    countLow,
    countHigh,
    assembleCount,
    flagWord,
    FinalBlockResult,
    finalBlock,
    wrappingAddCount,
    saturatingSub,
    minUsize,
} from "./guts.cp";

export {
    g,
    round,
    compressBlock,
    compress1Loop as portableCompress1Loop,
} from "./portable.cp";

export {
    DEGREE as SSE41_DEGREE,
    Vec2,
    round2,
    compress2Transposed,
    transposeStateVecs as transposeStateVecs2,
    untransposeStateVecs as untransposeStateVecs2,
    transposeMsgVecs as transposeMsgVecs2,
    loadCounts as loadCounts2,
    storeCounts as storeCounts2,
    addToCounts as addToCounts2,
    flagsVec as flagsVec2,
    compress2Loop,
} from "./sse41.cp";

export {
    DEGREE as AVX2_DEGREE,
    Vec4,
    g1,
    g2,
    diagonalize,
    undiagonalize,
    compressBlockAvx2,
    compress1Loop as avx2Compress1Loop,
    round4,
    compress4Transposed,
    transposeVecs,
    transposeStateVecs as transposeStateVecs4,
    untransposeStateVecs as untransposeStateVecs4,
    transposeMsgVecs as transposeMsgVecs4,
    loadCounts as loadCounts4,
    storeCounts as storeCounts4,
    addToCounts as addToCounts4,
    flagsVec as flagsVec4,
    compress4Loop,
} from "./avx2.cp";

export {
    Implementation,
    compressMany,
} from "./dispatch.cp";

export {
    Hash,
    Params,
    State,
    blake2b,
} from "./state.cp";

export {
    MANY_MAX_DEGREE,
    degree,
    UpdatePair,
    updateMany,
    HashManyJob,
    hashMany,
} from "./many.cp";

export {
    Blake2bpWords,
    Blake2bpParams,
    BLAKE2BP_BUF_LEN,
    Blake2bpState,
    blake2bp,
} from "./blake2bp.cp";

export {
    forcePortable,
    forceSse41,
    forceAvx2,
    forcePortableBlake2bp,
    forceSse41Blake2bp,
    forceAvx2Blake2bp,
    paintTestInput,
    blake2b256,
    blake2b384,
    blake2b512,
    blake2bWithLength,
    blake2bKeyed,
    blake2bFull,
    blake2bpKeyed,
    blake2bpWithLength,
    blake2bpReference,
    verifyBackendsMatch,
    verifyBlake2bpMatchesReference,
} from "./benchmarks.cp";
