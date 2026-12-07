// Type definitions for CP

import { exists, isDirectory } from "cap:fs";
import { JsonValue } from "cap:json";
import { loadJsonFileSync, LoadJsonOptions } from "load-json-file";
export enum Platform {
    auto,
    posix,
    win32
}

export class PackageResolvingOptions {
    paths: &[]&[]u8,
    platform: Platform,
}

export class PackageInfo {
    name: []u8,
    version: ([]u8)?,
    rootPath: []u8,
    packageJsonPath: []u8,
    packageJson: JsonValue,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parentDir(p: &[]u8): (&[]u8)?;
export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn join3(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8): ![]u8;
export fn extractPkgName(spec: &[]u8): &[]u8;
export fn normalizePlatform(p: []u8, platform: Platform): []u8;
export fn findUpSync(alloc: std.mem.Allocator, name: &[]u8, cwd: &[]u8, stopAt: (&[]u8)?): !([]u8)?;
export fn searchPackageJSON(alloc: std.mem.Allocator, startPath: &[]u8): !([]u8)?;
export fn tryResolveInDir(alloc: std.mem.Allocator, dir: &[]u8, name: &[]u8): !([]u8)?;
export fn resolveModule(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): !([]u8)?;
export fn getPackageJsonPath(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): !([]u8)?;
export fn isPackageExists(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): bool;
export fn getPackageInfoSync(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): !PackageInfo?;
export fn getPackageInfo(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): !PackageInfo?;
export fn loadPackageJSONSync(alloc: std.mem.Allocator, cwd: &[]u8): !JsonValue?;
export fn loadPackageJSON(alloc: std.mem.Allocator, cwd: &[]u8): !JsonValue?;
export fn isPackageListedSync(alloc: std.mem.Allocator, name: &[]u8, cwd: &[]u8): !bool;
export fn isPackageListed(alloc: std.mem.Allocator, name: &[]u8, cwd: &[]u8): !bool;
