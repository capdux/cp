// Type definitions for CP

import { mkdir, exists, writeFileSync } from "cap:fs";
import { isAbsolutePosix, joinPosix } from "cap:path";
import { fillRandom } from "cap:crypto";
import { osTmpdir } from "os-tmpdir";
export class TempDirOptions {
    prefix: &[]u8,
    parent_directory: (&[]u8)?,
    root_directory: (&[]u8)?,
}

export class TempFileOptions {
    name: (&[]u8)?,
    extension: (&[]u8)?,
    parent_directory: (&[]u8)?,
    root_directory: (&[]u8)?,
}

export fn assertSafePathComponent(component: &[]u8): void ! TempyError;
export fn uniqueString(allocator: std.mem.Allocator): ![]u8;
export fn rootTemporaryDirectory(allocator: std.mem.Allocator): ![]u8;
export fn ensureDirRecursive(dir_path: &[]u8);
export fn joinTwo(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn resolveParentDirectory(allocator: std.mem.Allocator, parent_dir: &[]u8, root_dir: (&[]u8)?): ![]u8;
export fn getPath(allocator: std.mem.Allocator, prefix: &[]u8, parent_dir: (&[]u8)?, root_dir: (&[]u8)?): ![]u8;
export fn temporaryDirectory(allocator: std.mem.Allocator, opts: TempDirOptions): ![]u8;
export fn temporaryFile(allocator: std.mem.Allocator, opts: TempFileOptions): ![]u8;
export fn temporaryWriteSync(allocator: std.mem.Allocator, content: &[]u8, opts: TempFileOptions): ![]u8;
