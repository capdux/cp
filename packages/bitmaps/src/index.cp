// Source: crates.io/bitmaps@3.2.1 (https://github.com/bodil/bitmaps, MPL-2.0+) | Upstream LOC: 2456 -> CP LOC: 2014 (82.0%)
//
// Fixed-size compact bitmaps (1 to 1024 bits) with BitOps, BitsImpl metadata,
// double-ended Iter, and SIMD load helpers.
// 1:1 port of `crates.io/bitmaps@3.2.1`.

export {
    BitOpsBool,
    BitOpsU8,
    BitOpsU16,
    BitOpsU32,
    BitOpsU64,
    BitOpsU128,
} from "./bitops_small.cp";

export {
    BitOpsWords,
    BitOpsBig2,
    BitOpsBig3,
    BitOpsBig4,
    BitOpsBig5,
    BitOpsBig6,
    BitOpsBig7,
    BitOpsBig8,
} from "./bitops_big.cp";

export {
    StoreKind,
    BitsImpl,
    storeKindForSize,
    storeBitSizeForKind,
    storeByteSizeForKind,
    wordCountForKind,
    BitmapOrdering,
    M128i,
    M256i,
} from "./types.cp";

export {
    Bitmap,
    BitmapIter,
} from "./bitmap.cp";

export {
    Bitmap1,
    Bitmap8,
    Bitmap16,
    Bitmap32,
    Bitmap64,
    Bitmap128,
    Bitmap256,
    Bitmap384,
    Bitmap512,
    Bitmap640,
    Bitmap768,
    Bitmap896,
    Bitmap1024,
} from "./fixed.cp";
