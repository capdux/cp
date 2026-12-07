// Source: crates.io/gix-chunk@0.10.2 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 379 -> CP LOC: 522 (137.7%)
//
// Low-level access to reading and writing chunk file based formats.
// Ported 1:1 from Rust `gix-chunk` 0.10.2 to pure CP.

export {
    Id,
    Offset,
    SENTINEL,
    idEquals,
    OffsetRange,
    UsizeRange,
    intoUsize,
    intoUsizeOrPanic,
} from "./range.cp";

export {
    ChunkError,
    Entry,
    ENTRY_SIZE,
    EMPTY_SIZE,
    sizeForEntries,
    IndexResult,
    OffsetRangeResult,
    UsizeRangeResult,
    DataSliceResult,
    ChunkWriter,
    Index,
} from "./file.cp";
