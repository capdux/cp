// Source: crates.io/gix-diff@0.71.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 5675 -> CP LOC: 4585 (80.8%)
//
// Git diffing algorithms: blob unified diff, blob pipeline/platform, tree-to-tree diff,
// index-to-index diff, and Git diffcore-delta rename/copy rewrite tracking.
// Ported 1:1 from crates.io/gix-diff@0.71.0 to pure CP.

export {
    MAX_SIMILARITY_SCORE,
    Similarity,
    CopySource,
    Copies,
    Rewrites,
    fractionToScore,
    RewriteOutcome,
    SpanBucket,
    Signature,
    computeBytesSimilarity,
    sizeAllowsSimilarity,
    pathBasename,
    pathDirname,
} from "./similarity.cp";

export {
    Algorithm,
    BINARY_SNIFF_LEN,
    isBinaryData,
    NewlineMode,
    ContextSize,
    HunkRange,
    HunkHeader,
    DiffLineStats,
    UnifiedDiffOptions,
    computeHunkRanges,
    computeBlobLineStats,
    computeUnifiedDiff,
    splitLinesPreserveNewline,
    renderUnifiedDiffDetailed,
} from "./blob_unified.cp";

export {
    ResourceKind,
    BlobDataKind,
    ConversionMode,
    BlobPlatformOptions,
    BlobResource,
    BlobPlatform,
} from "./blob_pipeline.cp";

export {
    TreeLocationMode,
    TreeChangeKind,
    TreeChange,
    TreeDiffRecorder,
    TreeDiffState,
    TreeDiffOptions,
    diffTrees,
} from "./tree_diff.cp";

export {
    TrackedKind,
    TrackedItem,
    EmittedChangeKind,
    EmittedChange,
    RewritesTracker,
} from "./rewrites_tracker.cp";

export {
    TreeWithRewritesOptions,
    DirectoryRename,
    DirectoryRenameMap,
    TreeWithRewritesOutcome,
    diffTreesWithRewrites,
} from "./tree_with_rewrites.cp";

export {
    INDEX_FLAG_SKIP_WORKTREE,
    INDEX_FLAG_INTENT_TO_ADD,
    IndexEntry,
    IndexState,
    IndexDiffOptions,
    IndexDiffOutcome,
    diffIndices,
} from "./index_diff.cp";

export {
    GitPatchOptions,
    formatOctalMode,
    formatAbbrevOid,
    formatChangeStatusCode,
    renderNameStatus,
    renderRawFormat,
    FileDiffStat,
    computeFileDiffStats,
    renderNumstat,
    renderShortstat,
    renderGitPatch,
} from "./patch_format.cp";

export {
    BinaryOverride,
    DiffDriver,
    DriverRule,
    DriverRegistry,
    CachedBlob,
    BlobCache,
    splitWordTokens,
    computeWordDiff,
} from "./blob_drivers.cp";

export {
    changeIsAddition,
    changeIsDeletion,
    changeIsModification,
    changeIsRename,
    changeIsCopy,
    changeIsModeChange,
    changeIsContentChange,
    changeSimilarityPercent,
    cloneEmittedChange,
    DiffChangeSummary,
    ChangeFilter,
    filterChanges,
    invertChanges,
    applyChangesToIndex,
    sortChangesByLocation,
} from "./tree_change_ops.cp";

export {
    HunkLineKind,
    HunkLine,
    ParsedHunk,
    ParsedFilePatch,
    parseUnifiedPatch,
    applyParsedHunks,
    renderDiffStat,
    ParsedPatchSummary,
    reverseParsedHunks,
    serializeParsedFilePatch,
} from "./patch_apply.cp";
