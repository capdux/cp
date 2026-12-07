// Type definitions for CP

import { exists, isDirectory, readFileSync } from "cap:fs";
import { joinPosix } from "cap:path";
export fn fileExistsSync(path: &[]u8): bool;
export fn fileExists(path: &[]u8): bool;
export fn findPackagePathSync(allocator: std.mem.Allocator, cwd: &[]u8): !([]u8)?;
export fn findPackagePath(allocator: std.mem.Allocator, cwd: &[]u8): !([]u8)?;
export class PackageJson {
    path: []u8,
    raw: []u8,
    parsed: std.json.Parsed(std.json.Value),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getString(key: &[]u8): (&[]u8)?;
}

export fn findPackageSync(allocator: std.mem.Allocator, cwd: &[]u8): !PackageJson?;
export fn findPackage(allocator: std.mem.Allocator, cwd: &[]u8): !PackageJson?;
