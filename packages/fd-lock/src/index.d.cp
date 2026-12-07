// Type definitions for CP

import { FD, O_RDONLY, O_RDWR, O_CREAT, O_CLOEXEC } from "cap:sys";
import { LockError, LockBackend, FlockOperation, WinOverlapped, WIN_LOCKFILE_FAIL_IMMEDIATELY, WIN_LOCKFILE_EXCLUSIVE_LOCK, WIN_ERROR_LOCK_VIOLATION, WIN_ERROR_INVALID_HANDLE, WIN_ERROR_ACCESS_DENIED, activeBackend, mapWindowsError, mapPosixErrno, extractRawFd, unixFlockOnce, unixFlockRetry, compatibleUnixLock, compatibleUnixUnlockQuiet, SysRwLock, SysReadGuard, SysWriteGuard, UnsupportedRwLock } from "./sys";
export enum LockMode {
    Shared,
    Exclusive
}

export enum LockStatus {
    Unlocked,
    LockedByOther,
    InvalidDescriptor,
    Unsupported
}

export fn RwLock(comptime T: type): type;
export fn RwLockReadGuard(comptime T: type): type;
export fn RwLockWriteGuard(comptime T: type): type;
export class FdLock {
    fd: FD,
    owns_fd: bool,
    fn fromFd(handle: FD): FdLock;
    fn fromRawFd(raw_fd: i32): FdLock;
    fn fromOwnedFd(handle: FD): FdLock;
    fn asFd(): FD;
    fn rawFd(): i32;
    fn lock(mode: LockMode): FdLockGuard ! LockError;
    fn tryLock(mode: LockMode): FdLockGuard ! LockError;
    fn read(): FdLockGuard ! LockError;
    fn tryRead(): FdLockGuard ! LockError;
    fn write(): FdLockGuard ! LockError;
    fn tryWrite(): FdLockGuard ! LockError;
    fn unlockRaw(): void ! LockError;
    fn intoFd(_: auto): FD;
    fn deinit(_: auto);
}

export class FdLockGuard {
    fd: FD,
    mode: LockMode,
    active: bool,
    fn lockMode(): LockMode;
    fn isLocked(): bool;
    fn asFd(): FD;
    fn convert(_: auto, new_mode: LockMode, non_blocking: bool): void ! LockError;
    fn unlock(_: auto): void ! LockError;
    fn deinit(_: auto);
}

export fn openLockFile(path: &[]u8, writable: bool): FdLock ! LockError;
export fn isFdUncontended(raw_fd: i32): bool;
