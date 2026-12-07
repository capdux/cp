// Source: crates.io/gix-lock@27.0.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 494 -> CP LOC: 571 (115.6%)
// Git-style registered lock files for atomic resource updates: acquire, write, commit, rollback, marker.

export {
    DOT_LOCK_SUFFIX,
    DEFAULT_LOCK_MODE,
    MAX_SYMLINK_DEPTH,
    LockError,
    FailKind,
    Fail,
    ContainingDirectory,
    AutoRemove,
    ResolveResourceFn,
    AcquiredRaw,
    keepResource,
    resolveSymlink,
    addLockSuffix,
    acquireRaw,
    cleanupLockPath,
} from "./acquire.cp";

export {
    CommitErrorKind,
    CommitError,
    persistLockFile,
} from "./commit.cp";

export {
    SeekFrom,
    Marker,
    File,
} from "./file.cp";

export { SharedPermissions } from "gix-fs";
export { DurationMs, Quadratic, UntilNoRemaining } from "gix-utils";
