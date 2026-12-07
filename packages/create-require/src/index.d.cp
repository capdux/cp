// Type definitions for CP

import { joinPosix } from "cap:path";
import { exists, isDirectory } from "cap:fs";
export class RequireContext {
    filename: []u8,
    dirname: []u8,
    paths: std.ArrayList([]u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isDir(target_path: &[]u8): bool;
export fn joinAlloc(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn nodeModulePaths(allocator: std.mem.Allocator, from_dir: &[]u8): !std.ArrayList([]u8);
export fn createRequire(allocator: std.mem.Allocator, filename: (&[]u8)?): !RequireContext;
