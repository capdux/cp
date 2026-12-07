// Type definitions for CP

import { PosixPath } from "cap:path";
import { exists as fsExists, rename as fsRename } from "cap:fs";
import { RetryPolicy, attemptExists, attemptMkdir, attemptUnlink, retryReadFile, retryWriteFile, isRetriableError, isChangeErrorOk } from "../../stubborn-fs/src/index.cp";
import { DEFAULT_FILE_MODE, DEFAULT_TIMEOUT_SYNC, ReadOptions, WriteOptions } from "./constants.cp";
import { Scheduler } from "./utils/scheduler.cp";
import { TempManager, truncate } from "./utils/temp.cp";
export fn isString(s: (&[]u8)?): bool;
export fn isUndefined(comptime T: type, val: T?): bool;
export fn isExceptionCode(code: &[]u8): bool;
export fn readFileSync(filePath: &[]u8, options: ReadOptions): !&[]u8;
export fn readFile(filePath: &[]u8, options: ReadOptions): !&[]u8;
export fn writeFileSync(allocator: std.mem.Allocator, filePath: &[]u8, data: &[]u8, options: WriteOptions): !void;
export fn writeFile(allocator: std.mem.Allocator, filePath: &[]u8, data: &[]u8, options: WriteOptions): !void;
export fn writeFileWithTemp(allocator: std.mem.Allocator, temp_mgr: &mut TempManager, filePath: &[]u8, data: &[]u8, options: WriteOptions): !void;
export fn ensureParentDirs(dirPath: &[]u8);
export fn checkChangeError(code: &[]u8, is_root: bool): bool;
export fn cleanupTempFile(path: &[]u8);
export fn defaultWriteOptions(): WriteOptions;
