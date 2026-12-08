// Type definitions for CP

import { FsStats } from "./fs_stats.cp";
import { TryLockResult } from "./try_lock_error.cp";
import { statvfsPath, lockSharedFd, lockExclusiveFd, tryLockSharedFd, tryLockExclusiveFd, unlockFd, allocatedSizeFd, allocateFd, setLenFd, removeFilePath } from "./unix.cp";
export fn statvfs(path: &[]u8): !FsStats;
export fn freeSpace(path: &[]u8): !u64;
export fn availableSpace(path: &[]u8): !u64;
export fn totalSpace(path: &[]u8): !u64;
export fn allocationGranularity(path: &[]u8): !u64;
export fn lockFile(fd: i32): !void;
export fn lockFileShared(fd: i32): !void;
export fn tryLockFile(fd: i32): TryLockResult;
export fn tryLockFileShared(fd: i32): TryLockResult;
export fn unlockFile(fd: i32): !void;
export fn allocatedSizeFile(fd: i32): !u64;
export fn allocateFile(fd: i32, len: u64): !void;
export fn truncateFile(fd: i32, len: u64): !void;
export fn removeFile(path: &[]u8): !void;
