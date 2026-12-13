// Type definitions for CP

export enum MtimePrecision {
    unknown,
    seconds,
    milliseconds
}

export class ProbeResult {
    mtime_ms: i64,
    precision: MtimePrecision,
}

export fn nowMs(): i64;
export fn sleepMs(ms: u64);
export fn getMtimeMs(precision: MtimePrecision, current_ms: i64): i64;
export fn getMtimeNs(precision: MtimePrecision, current_ms: i64): i128;
export fn makePathZ(buf: &mut [4096]u8, path: &[]u8): ![*:0]&u8!;
export fn statMtimeMs(path: &[]u8): !i64;
export fn setPathUtimesMs(path: &[]u8, mtime_ms: i64): !void;
export fn probeMtimePrecision(path: &[]u8, cached: MtimePrecision): !ProbeResult;
export error LockError { ELOCKED, ECOMPROMISED, ERELEASED, ENOTACQUIRED, ESYNC, FileNotFound, AccessDenied, InvalidPath, IoError, OutOfMemory }

export class RetryOptions {
    retries: u32,
    factor: f64,
    min_timeout_ms: u64,
    max_timeout_ms: u64,
    randomize: bool,
    forever: bool,
    max_retry_time_ms: u64,
}

export class LockOptions {
    stale: i64,
    update: i64,
    realpath: bool,
    retries: RetryOptions,
    lockfile_path: (&[]u8)?,
    on_compromised: (&(LockError) => void)?,
}

export class UnlockOptions {
    realpath: bool,
    lockfile_path: (&[]u8)?,
}

export class CheckOptions {
    stale: i64,
    realpath: bool,
    lockfile_path: (&[]u8)?,
}

export class NormalizedOptions {
    stale: i64,
    update: i64,
    realpath: bool,
    retries: RetryOptions,
    lockfile_path: (&[]u8)?,
    on_compromised: (&(LockError) => void)?,
}

export fn normalizeLockOptions(opts: LockOptions): NormalizedOptions;
export fn validateSyncOptions(opts: LockOptions): void ! LockError;
export fn computeRetryDelayMs(opts: RetryOptions, attempt: u32, jitter_seed: u64): u64;
export fn getLockFilePath(alloc: std.mem.Allocator, file: &[]u8, custom_path: (&[]u8)?): ![]u8;
export fn resolveCanonicalPath(alloc: std.mem.Allocator, file: &[]u8, use_realpath: bool): []u8 ! LockError;
export fn isLockStale(mtime_ms: i64, current_ms: i64, stale_ms: i64): bool;
export class LockRecord {
    canonical_file: []u8,
    lockfile_path: []u8,
    mtime_ms: i64,
    mtime_precision: MtimePrecision,
    last_update_ms: i64,
    stale_ms: i64,
    update_ms: i64,
    update_delay_ms: i64,
    released: bool,
    compromised: bool,
    on_compromised: (&(LockError) => void)?,
}

export class LockHandle {
    manager: &mut LockManager,
    canonical_file: []u8,
    lockfile_path: []u8,
    released: bool,
    fn release(_: auto): void ! LockError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LockManager {
    alloc: std.mem.Allocator,
    locks: std.StringHashMap(LockRecord),
    cached_precision: MtimePrecision,
    fn init(alloc: std.mem.Allocator): LockManager;
    fn deinit(_: auto);
    fn activeLockCount(): usize;
    fn isOwned(canonical_file: &[]u8): bool;
    fn getRecord(canonical_file: &[]u8): LockRecord?;
    fn removeLockDir(lockfile_path: &[]u8): void ! LockError;
    fn acquireOnce(_: auto, lockfile_path: &[]u8, stale_ms: i64): ProbeResult ! LockError;
    fn lock(_: auto, file: &[]u8, opts: LockOptions): LockHandle ! LockError;
    fn lockSync(_: auto, file: &[]u8, opts: LockOptions): LockHandle ! LockError;
    fn unlock(_: auto, file: &[]u8, opts: UnlockOptions): void ! LockError;
    fn unlockSync(_: auto, file: &[]u8, opts: UnlockOptions): void ! LockError;
    fn check(_: auto, file: &[]u8, opts: CheckOptions): bool ! LockError;
    fn checkSync(_: auto, file: &[]u8, opts: CheckOptions): bool ! LockError;
    fn markCompromised(_: auto, canonical_file: &[]u8);
    fn updateLock(_: auto, file: &[]u8, use_realpath: bool): void ! LockError;
    fn releaseAll(_: auto);
}

