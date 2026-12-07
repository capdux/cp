// Type definitions for CP

import { joinPosix } from "cap:path";
export enum ScratchError {
    BufferTooSmall,
    InvalidPath
}

export fn getEnvSlice(key: [:0:const]u8): (&[]u8)?;
export fn resolveBaseDir(): string;
export fn createDirBestEffort(dir_path: string);
export fn ensureDirTree(dir_path: string);
export fn dirExists(dir_path: string): bool;
export fn pathWithBase(alloc: std.mem.Allocator, base: string, suffix: string): ![]u8;
export fn path(alloc: std.mem.Allocator, suffix: string): ![]u8;
export fn lockFilePathWithBase(alloc: std.mem.Allocator, base: string, suffix: string): ![]u8;
export fn lockFilePath(alloc: std.mem.Allocator, suffix: string): ![]u8;
