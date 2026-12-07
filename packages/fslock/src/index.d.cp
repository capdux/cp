// Type definitions for CP

import { FileDesc, Pid, FsLockError, OsError, INVALID_FD, DEFAULT_OPEN_MODE, open as sysOpen, openWithMode as sysOpenWithMode, lock as sysLock, lockShared as sysLockShared, tryLock as sysTryLock, tryLockShared as sysTryLockShared, unlock as sysUnlock, truncate as sysTruncate, writeAll as sysWriteAll, readFromStart as sysReadFromStart, fsync as sysFsync, close as sysClose, pid as sysPid, asCapFd, mapErrnoToFsLockError, mapFdLockError, probePosixErrorCode } from "./unix.cp";
import { OsStr, OsString, EitherOsStr, EitherOsStrKind, OsStringError, validatePathNoInteriorNul, makeOsStr, copyPathToStackBuf } from "./string.cp";
import { BUF_SIZE, Adapter, Writer } from "./fmt.cp";
import { WinOverlapped, WinOpenParams, WinLockParams, WinWideString, WIN_GENERIC_READ, WIN_GENERIC_WRITE, WIN_FILE_SHARE_READ, WIN_FILE_SHARE_WRITE, WIN_FILE_SHARE_DELETE, WIN_OPEN_ALWAYS, WIN_FILE_ATTRIBUTE_NORMAL, WIN_LOCKFILE_FAIL_IMMEDIATELY, WIN_LOCKFILE_EXCLUSIVE_LOCK, WIN_ERROR_LOCK_VIOLATION, WIN_ERROR_IO_PENDING, mapWin32Error, isWin32WouldBlock, isWindowsTarget } from "./windows.cp";
export class LockFile {
    locked: bool,
    desc: FileDesc,
    closed: bool,
    fn open(path: &[]u8): LockFile ! FsLockError;
    fn openOsStr(path: OsStr): LockFile ! FsLockError;
    fn openWithMode(path: &[]u8, mode: u32): LockFile ! FsLockError;
    fn rawFd(): FileDesc;
    fn isOpen(): bool;
    fn ownsLock(): bool;
    fn lock(_: auto): void ! FsLockError;
    fn lockShared(_: auto): void ! FsLockError;
    fn lockWithPid(_: auto): void ! FsLockError;
    fn tryLock(_: auto): bool ! FsLockError;
    fn tryLockShared(_: auto): bool ! FsLockError;
    fn tryLockWithPid(_: auto): bool ! FsLockError;
    fn writeCurrentPid(_: auto): void ! FsLockError;
    fn readPid(): Pid? ! FsLockError;
    fn writeContent(_: auto, content: &[]u8): void ! FsLockError;
    fn readContent(out: []u8): &[]u8 ! FsLockError;
    fn unlock(_: auto): void ! FsLockError;
    fn deinit(_: auto);
    fn close(_: auto);
}

export fn currentPid(): Pid;
export class ScopedLock {
    file: LockFile,
    fn acquire(path: &[]u8): ScopedLock ! FsLockError;
    fn acquireWithPid(path: &[]u8): ScopedLock ! FsLockError;
    fn tryAcquire(path: &[]u8): ScopedLock? ! FsLockError;
    fn ownsLock(): bool;
    fn deinit(_: auto);
}

