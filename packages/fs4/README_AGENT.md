# fs4@1.1.1 (Agent Quickref)

> Cross-platform file locks, file allocation, and filesystem statistics — pure CP port of crates.io/fs4 | License: MIT OR Apache-2.0
> Import: `import { ... } from "fs4";` | Full types: `src/index.d.cp`

## Functions
- `export fn statvfs(path: &[]u8): !FsStats;`
- `export fn freeSpace(path: &[]u8): !u64;`
- `export fn availableSpace(path: &[]u8): !u64;`
- `export fn totalSpace(path: &[]u8): !u64;`
- `export fn allocationGranularity(path: &[]u8): !u64;`
- `export fn lockFile(fd: i32): !void;`
- `export fn lockFileShared(fd: i32): !void;`
- `export fn tryLockFile(fd: i32): TryLockResult;`
- `export fn tryLockFileShared(fd: i32): TryLockResult;`
- `export fn unlockFile(fd: i32): !void;`
- `export fn allocatedSizeFile(fd: i32): !u64;`
- `export fn allocateFile(fd: i32, len: u64): !void;`
- `export fn truncateFile(fd: i32, len: u64): !void;`
- `export fn removeFile(path: &[]u8): !void;`
