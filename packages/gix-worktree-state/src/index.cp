// Source: crates.io/gix-worktree-state@0.38.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1079 -> CP LOC: 1246 (115.5%)
// Git worktree checkout state machine: index-to-worktree checkout with delayed symlinks,
// executable bit adjustment, collision tracking, filter pipeline & delayed filter streams.

export {
    FLAG_SKIP_WORKTREE,
    FLAG_EXTENDED,
    FLAG_INTENT_TO_ADD,
    EntryMode,
    FsCapabilities,
    ValidateOptions,
    StatOptions,
    FilterDelayMode,
    EntryStat,
    IndexEntry,
    IndexState,
    ObjectStore,
    CollisionKind,
    Collision,
    ErrorRecord,
    FilterOutcomeKind,
    FilterResult,
    DelayedDriverItem,
    FilterPipeline,
    Outcome,
    Options,
    ProgressCounter,
    validateEntryPath,
} from "./types.cp";

export {
    ExecutableBitChange,
    DelayedFilteredStream,
    EntryOutcomeKind,
    EntryOutcome,
    OpenedFile,
    EntryChunkOptions,
    adjustModeExecutableBits,
    chmodPath,
    mkdirAll,
    isSymlinkPath,
    readSymlinkTarget,
    createSymlink,
    ensureParentDirs,
    tryUnlinkPath,
    openFile,
    finalizeEntry,
    checkoutEntry,
} from "./entry.cp";

export {
    ChunkOutcome,
    chunkOptionsFrom,
    classifyCollision,
    recordCollision,
    handleError,
    checkoutEntryHandleResult,
    processChunk,
    processDelayedFilterResults,
} from "./chunk.cp";

export {
    computeChunkSize,
    checkout,
} from "./checkout.cp";
