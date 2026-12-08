// Source: npm/proper-lockfile@4.1.2 (https://github.com/moxystudio/node-proper-lockfile, MIT) | Upstream LOC: 522 -> CP LOC: 615 (117.8%)
export {
    MtimePrecision,
    ProbeResult,
    nowMs,
    sleepMs,
    getMtimeMs,
    getMtimeNs,
    makePathZ,
    statMtimeMs,
    setPathUtimesMs,
    probeMtimePrecision,
} from "./mtime_precision.cp";

export {
    DEFAULT_STALE_MS,
    MIN_STALE_MS,
    MIN_UPDATE_MS,
    LockError,
    RetryOptions,
    LockOptions,
    UnlockOptions,
    CheckOptions,
    NormalizedOptions,
    LockRecord,
    LockHandle,
    LockManager,
    normalizeLockOptions,
    validateSyncOptions,
    computeRetryDelayMs,
    getLockFilePath,
    resolveCanonicalPath,
    isLockStale,
} from "./lockfile.cp";
