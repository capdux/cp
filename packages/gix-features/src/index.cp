// Source: crates.io/gix-features@0.50.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 2164 -> CP LOC: 1806 (83.5%)
//
// Foundational capabilities shared across gitoxide crates:
// - `cache`:     Cache efficiency debug counters (`CacheEfficiencyTracker`, `CacheStats`, `CacheDebug`)
// - `decode`:    Git offset LEB64 encoding/decoding (`leb64FromRead`, `leb64FromSlice`, `leb64Encode`)
// - `hash`:      IEEE 802.3 CRC32 & Adler32 checksums (`crc32`, `crc32Update`, `Crc32Hasher`, `adler32`)
// - `interrupt`: Atomic interrupt wrappers for iterators, readers, and writers
// - `io`:        Unidirectional in-memory pipes (`unidirectionalPipe`, `BoundedPipe`)
// - `progress`:  Progress units, counters, and nested progress trackers
// - `threading`: `OnceCell<T>`, `OwnShared<T>`, `MutableOnDemand<T>`, `Mutable<T>`
// - `fs`:        Portable POSIX `WalkDir` & `openOptionsNoFollow`
// - `parallel`:  Chunk-size optimization, `InOrderReorderer<T>`, `EagerChunkIter<T>`, `IdentityReducer<T>`, `mapReduceSlice`
// - `iter`:      `Chunks` (re-exported from `gix-utils`)

export { Chunks } from "gix-utils";

export {
    CacheDebug,
    CacheDebugNoop,
    CacheStats,
    CacheEfficiencyTracker,
} from "./cache.cp";

export {
    Leb64ErrorKind,
    Leb64Result,
    leb64FromSlice,
    ByteCursor,
    leb64FromRead,
    leb64Encode,
} from "./decode.cp";

export {
    CRC32_POLY,
    Crc32Hasher,
    crc32Update,
    crc32,
    crc32Combine,
    adler32Update,
    adler32,
} from "./hash.cp";

export {
    AtomicFlag,
    InterruptSliceIter,
    InterruptIoResult,
    InterruptWriter,
    IterErrStatus,
    IterErrItem,
    InterruptIterWithErr,
    InterruptBufReader,
} from "./interrupt.cp";

export {
    PipeChannel,
    PipeWriter,
    PipeReader,
    PipeEnds,
    unidirectionalPipe,
    PipeStatus,
    PipeOpResult,
    BoundedPipe,
} from "./io.cp";

export {
    ByteSize,
    ProgressUnit,
    Unit,
    bytesUnit,
    countUnit,
    countUnitWithDecimals,
    stepsUnit,
    bytes,
    count,
    countWithDecimals,
    steps,
    ProgressCounter,
    ProgressReader,
    ProgressWriter,
    DiscardProgress,
    NestedProgress,
} from "./progress.cp";

export {
    OnceCell,
    OwnShared,
    MutableOnDemand,
    Mutable,
    getRef,
    getMut,
    lock,
    makeMut,
} from "./threading.cp";

export {
    EntryKind,
    WalkDirEntry,
    WalkDirOptions,
    OpenOptionsNoFollow,
    openOptionsNoFollow,
    FileMetadata,
    statPath,
    WalkDir,
    walkDirCollect,
    freeWalkDirEntries,
} from "./fs.cp";

export {
    SequenceId,
    ChunkOptimization,
    optimizeChunkSizeAndThreadLimit,
    numThreads,
    SequencedEntry,
    InOrderReorderer,
    EagerChunkIter,
    StepAction,
    IdentityReducer,
    JoinPair,
    joinPair,
    SliceMapReduce,
} from "./parallel.cp";

export {
    PipelineErrorKind,
    PipelineError,
    PipelineStats,
    ParallelOptions,
    EagerMode,
    EagerIterIf,
    Stepwise,
    CountingReducer,
    ParallelFinalizeRunner,
} from "./parallel_reduce.cp";
