// Source: crates.io/arcstr@1.2.0 (https://github.com/thomcc/arcstr, Apache-2.0 OR MIT OR Zlib) | Upstream LOC: 2625 -> CP LOC: 2297 (87.5%)
//
// Better reference-counted strings (`ArcStr`) and shared substring slices (`Substr`).
//
// ## Highlights
//
// - **Zero-cost static literals**: `literal("...")` / `ArcStr.literal("...")` and
//   `ArcStr.new()` perform zero heap allocations and zero atomic operations on
//   `clone()` / `deinit()`.
// - **Single-allocation dynamic storage**: dynamically allocated `ArcStr` instances
//   pack their `ThinInner` header (packed length flag, atomic strong refcount,
//   allocator) and inline UTF-8 payload into a single contiguous heap block.
// - **Compact `Substr` slices**: `(ArcStr, u32, u32)` shared slices supporting
//   nested slicing, pointer-provenance `substrFrom`/`trySubstrFrom`,
//   `substrUsing`/`trySubstrUsing`, trimming, prefix/suffix stripping, and splitting
//   without re-allocating the underlying string buffer.
// - **Formatting, joining, builder, interning pool, and JSON serde helpers**.

import {
    ArcStrError,
    Range,
    Ordering,
    PackedFlagUint,
    ThinInner,
    THIN_INNER_ALIGN,
    isCharBoundary,
    cmpBytes,
    hashBytes,
    subsliceRange,
    isAsciiWhitespace,
} from "./packed.cp";

import {
    SplitPair,
    SplitRangePair,
    LineIter,
    SplitIter,
    CharIter,
    startsWith,
    endsWith,
    contains,
    find,
    rfind,
    findByte,
    rfindByte,
    countMatches,
    trimSlice,
    trimStartSlice,
    trimEndSlice,
    isAscii,
    eqIgnoreAsciiCase,
    charCount,
    isValidUtf8,
    decodeUtf8Lossy,
} from "./ops.cp";

import {
    ArcStr,
    Substr,
    SubstrPair,
} from "./arc_str.cp";

import {
    literal,
    literalSubstr,
    literal_substr,
    literalSubstrRange,
    format,
    formatSubstr,
    join,
    joinArcStrs,
    concatAll,
    sliceOf,
} from "./mac.cp";

import {
    StrVisitor,
    serializeJsonSlice,
    deserializeJsonSlice,
    serializeArcStr,
    deserializeArcStr,
    serializeSubstr,
    deserializeSubstr,
} from "./serde.cp";

import {
    ArcStrBuilder,
    ArcStrPool,
} from "./builder.cp";

pub {
    ArcStr,
    Substr,
    SubstrPair,
    ArcStrError,
    Range,
    Ordering,
    PackedFlagUint,
    ThinInner,
    THIN_INNER_ALIGN,
    SplitPair,
    SplitRangePair,
    LineIter,
    SplitIter,
    CharIter,
    StrVisitor,
    ArcStrBuilder,
    ArcStrPool,
    literal,
    literalSubstr,
    literal_substr,
    literalSubstrRange,
    format,
    formatSubstr,
    join,
    joinArcStrs,
    concatAll,
    sliceOf,
    serializeJsonSlice,
    deserializeJsonSlice,
    serializeArcStr,
    deserializeArcStr,
    serializeSubstr,
    deserializeSubstr,
    isCharBoundary,
    cmpBytes,
    hashBytes,
    subsliceRange,
    isAsciiWhitespace,
    startsWith,
    endsWith,
    contains,
    find,
    rfind,
    findByte,
    rfindByte,
    countMatches,
    trimSlice,
    trimStartSlice,
    trimEndSlice,
    isAscii,
    eqIgnoreAsciiCase,
    charCount,
    isValidUtf8,
    decodeUtf8Lossy,
};
