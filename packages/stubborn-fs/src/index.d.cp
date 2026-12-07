// Type definitions for CP

import { exists as fsExists, mkdir as fsMkdir, remove as fsRemove, rename as fsRename, readFileSync as fsReadFile, writeFileSync as fsWriteFile } from "cap:fs";
export class RetryPolicy {
    max_retries: usize,
    is_user_root: bool,
}

export fn isChangeErrorOk(code: &[]u8, is_user_root: bool): bool;
export fn isRetriableError(code: &[]u8): bool;
export fn onChangeError(code: &[]u8, is_user_root: bool): !void;
export fn attempt(comptime T: type, op: &() => !T): T?;
export fn retryWithCtx(comptime T: type, comptime Ctx: type, ctx: Ctx, policy: RetryPolicy, op: &(Ctx) => !T): !T;
export fn attemptExists(path: &[]u8): bool;
export fn attemptMkdir(path: &[]u8);
export fn attemptUnlink(path: &[]u8);
export fn retryWriteFile(path: &[]u8, content: &[]u8);
export fn retryReadFile(path: &[]u8): &[]u8;
export fn retryRename(old_path: &[]u8, new_path: &[]u8);
