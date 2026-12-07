// Source: crates.io/transpose@0.2.3 (https://github.com/ejmahler/transpose, MIT OR Apache-2.0) | Upstream LOC: 424 -> CP LOC: 447 (105.4%)
//
// Utility for transposing multi-dimensional data stored as a flat row-major 2D slice.
// Provides both fast out-of-place transposition (small, tiled, and cache-oblivious recursive)
// and memory-efficient in-place transposition using `num-integer` and `strength-reduce`.

export {
    BLOCK_SIZE,
    NBR_SEGMENTS,
    RECURSIVE_LIMIT,
    SMALL_LEN,
    MEDIUM_LEN,
    TransposeError,
    transpose,
    transposeChecked,
} from "./out_of_place.cp";

export {
    multiplicativeInverse,
    transposeInplace,
    transposeInplaceChecked,
} from "./in_place.cp";
