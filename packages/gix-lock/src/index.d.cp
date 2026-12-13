// Type definitions for CP

export error LockError { AlreadyLocked, PermissionDenied, NotFound, IoError, OutOfMemory, NotCreatedFromFile, AlreadyFinalized }

export enum FailKind {
    Immediately,
    AfterDurationWithBackoff
}

export class Fail {
    kind: FailKind,
    duration: DurationMs,
    fn immediately(): Fail;
    fn afterDurationWithBackoff(duration: DurationMs): Fail;
    fn fromDuration(duration: DurationMs): Fail;
    fn isImmediate(): bool;
    fn describe(alloc: std.mem.Allocator): []u8 ! LockError;
}

export enum ContainingDirectory {
    Exists,
    CreateAllRaceProof
}

export enum AutoRemove {
    Tempfile,
    TempfileAndEmptyParentDirectoriesUntil
}

export fn keepResource(alloc: std.mem.Allocator, path: string): []u8;
export fn resolveSymlink(alloc: std.mem.Allocator, path: string): []u8;
export fn addLockSuffix(alloc: std.mem.Allocator, resource_path: string): []u8 ! LockError;
export class AcquiredRaw {
    fd: std.posix.fd_t,
    lock_path: []u8,
    resource_path: []u8,
    boundary_dir: ([]u8)?,
    attempts: usize,
}

export fn acquireRaw(alloc: std.mem.Allocator, at_path: string, mode: Fail, boundary_directory: (&[]u8)?, shared_perms: SharedPermissions, resolve_fn: ResolveResourceFn?, open_rw: bool): AcquiredRaw ! LockError;
export fn cleanupLockPath(alloc: std.mem.Allocator, lock_path: string, boundary_dir: (&[]u8)?);
export enum CommitErrorKind {
    None,
    NotCreatedFromFile,
    AlreadyFinalized,
    PermissionDenied,
    NotFound,
    IsDirectory,
    CrossDevice,
    IoError
}

export class CommitError {
    kind: CommitErrorKind,
    lock_path: string,
    resource_path: string,
    fn isOk(): bool;
    fn message(): string;
    fn toLockError(): LockError;
}

export fn persistLockFile(lock_path: string, resource_path: string): CommitError;
export enum SeekFrom {
    Start,
    Current,
    End
}

export class Marker {
    alloc: std.mem.Allocator,
    lock_path_buf: []u8,
    resource_path_buf: []u8,
    boundary_dir: ([]u8)?,
    created_from_file: bool,
    active: bool,
    fn acquireToHoldResource(alloc: std.mem.Allocator, at_path: string, mode: Fail, boundary_directory: (&[]u8)?, shared_perms: SharedPermissions): Marker ! LockError;
    fn lockPath(): string;
    fn resourcePath(): string;
    fn isActive(): bool;
    fn isCreatedFromFile(): bool;
    fn commit(_: auto): []u8 ! LockError;
    fn rollback(_: auto);
    fn deinit(_: auto);
    fn freeOwnedPaths(_: auto);
}

export class File {
    alloc: std.mem.Allocator,
    fd: std.posix.fd_t,
    lock_path_buf: []u8,
    resource_path_buf: []u8,
    boundary_dir: ([]u8)?,
    active: bool,
    fn acquire(alloc: std.mem.Allocator, at_path: string, mode: Fail, boundary_directory: (&[]u8)?, shared_perms: SharedPermissions, resolve_resource: ResolveResourceFn?): File ! LockError;
    fn acquireToUpdateResource(alloc: std.mem.Allocator, at_path: string, mode: Fail, boundary_directory: (&[]u8)?, shared_perms: SharedPermissions): File ! LockError;
    fn lockPath(): string;
    fn resourcePath(): string;
    fn isActive(): bool;
    fn write(_: auto, buf: &[]u8): usize ! LockError;
    fn writeAll(_: auto, buf: &[]u8): !LockError;
    fn read(_: auto, buf: []u8): usize ! LockError;
    fn seek(_: auto, origin: SeekFrom, offset: i64): !LockError;
    fn flush(_: auto): !LockError;
    fn close(_: auto): Marker ! LockError;
    fn commit(_: auto): []u8 ! LockError;
    fn rollback(_: auto);
    fn deinit(_: auto);
    fn freeOwnedPaths(_: auto);
}

export { SharedPermissions } from "gix-fs";
export { DurationMs, Quadratic, UntilNoRemaining } from "gix-utils";
