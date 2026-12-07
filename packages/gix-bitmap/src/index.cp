// Source: crates.io/gix-bitmap@0.6.2 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 216 -> CP LOC: 353 (163.4%)
//
// An implementation of the shared parts of git bitmaps used in `gix-pack`, `gix-index` and `gix-worktree`.
// Ported 1:1 from Rust `gix-bitmap` 0.6.2 to pure CP.

export {
    RLW_RUNNING_BITS,
    RLW_LARGEST_RUNNING_COUNT,
    EwahError,
    DecodedU32,
    decodeU32,
    rlwRunningLen,
    rlwRunningLenBits,
    rlwLiteralWords,
    rlwRunbitIsSet,
    EwahVec,
    DecodedEwah,
    DecodeResult,
    decode,
} from "./ewah.cp";
