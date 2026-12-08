// Source: crates.io/gix-worktree@0.60.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 2354 -> CP LOC: 2043 (86.8%)
// Git worktree utilities: lock, add/prepare, remove, sparse-checkout cone & pattern matching,
// and directory/attribute/ignore cache stack.
// Pure CP port of crates.io/gix-worktree@0.60.0.

export {
    LockError,
    mkdirAll,
    isSymlinkPath,
    setLock,
    isLocked,
    lockReason,
} from "./lock.cp";

export {
    AddContext,
    SharedPermissions,
    AddOptions,
    WorkDirCleanup,
    PreparedWorktree,
    basenameOf,
    sanitizeWorktreeId,
    computeRelativePath,
    reserveWorktreeGitDir,
    prepareWorktree,
} from "./add.cp";

export {
    RemoveOptions,
    DirectoryError,
    RemoveStatus,
    RemoveOutcome,
    isAbsolutePath,
    removeWorktree,
} from "./remove.cp";

export {
    Case,
    FLAG_SKIP_WORKTREE,
    FLAG_EXTENDED,
    SparseIndexEntry,
    readSparsePatterns,
    SparsePattern,
    allocAsciiLower,
    parseSparsePatterns,
    parentPath,
    ConeDecision,
    Cone,
    applySparsePatterns,
} from "./sparse.cp";

export {
    AttributesStats,
    IgnoreStats,
    DelegateStats,
    StackStatistics,
    AttributesSource,
    IgnoreSource,
    IgnoreKind,
    PathBlobMapping,
    AttrValue,
    AttrAssignment,
    AttrRule,
    parseAttributesBuffer,
    AttributesState,
    IgnoreRule,
    parseIgnoreBuffer,
    IgnoreState,
    StackStateKind,
    StackState,
} from "./stack_state.cp";

export {
    isValidPathComponent,
    Platform,
    Stack,
} from "./stack.cp";
