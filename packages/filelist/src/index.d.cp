// Type definitions for CP

import { exists, isDirectory } from "cap:fs";
import { Glob } from "cap:glob";
export fn escapeRegExpChars(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn normalizeSlashes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn basedir(allocator: std.mem.Allocator, pathParam: &[]u8): ![]u8;
export fn readDirRec(allocator: std.mem.Allocator, dirPath: &[]u8, out: &mut std.ArrayList([]u8)): !void;
export fn readdirR(allocator: std.mem.Allocator, dirPath: &[]u8): ![][]u8;
export fn globSync(allocator: std.mem.Allocator, pat: &[]u8): ![][]u8;
export fn hasGlobChar(s: &[]u8): bool;
export fn hasSegment(path: &[]u8, segName: &[]u8): bool;
export fn isDefaultIgnored(name: &[]u8): bool;
export class IncludeItem {
    path: []u8,
}

export class ExcludeRule {
    pattern: []u8,
    isGlob: bool,
}

export class FileList {
    allocator: std.mem.Allocator,
    pendingAdd: std.ArrayList(IncludeItem),
    pending: bool,
    useDefaultExcludes: bool,
    excludeRules: std.ArrayList(ExcludeRule),
    excludeFuncs: std.ArrayList(*const fn ([]const u8) bool),
    items: std.ArrayList([]u8),
    verbose: bool,
    fn init(allocator: std.mem.Allocator): FileList;
    fn deinit(_: auto);
    fn include(_: auto, pattern: &[]u8): !void;
    fn includeMany(_: auto, patterns: &[]&[]u8): !void;
    fn exclude(_: auto, pattern: &[]u8): !void;
    fn excludeFunc(_: auto, pred: &(&[]u8) => bool): !void;
    fn shouldExclude(name: &[]u8): bool;
    fn resolveExclude(_: auto);
    fn appendUnique(_: auto, path: &[]u8): !void;
    fn resolve(_: auto): !void;
    fn toArray(_: auto): !&[][]u8;
    fn length(_: auto): !usize;
    fn clearInclusions(_: auto);
    fn clearExclusions(_: auto);
    fn clone(_: auto, allocator: std.mem.Allocator): !FileList;
    fn push(_: auto, path: &[]u8): !void;
    fn pop(_: auto): !([]u8)?;
    fn shift(_: auto): !([]u8)?;
    fn indexOf(_: auto, target: &[]u8): !usize?;
    fn includes(_: auto, target: &[]u8): !bool;
    fn slice(_: auto, allocator: std.mem.Allocator, start: usize, end: usize?): !FileList;
    fn filter(_: auto, allocator: std.mem.Allocator, pred: &(&[]u8) => bool): !FileList;
    fn concat(_: auto, allocator: std.mem.Allocator, other: &mut FileList): !FileList;
    fn join(_: auto, allocator: std.mem.Allocator, sep: &[]u8): ![]u8;
}

export fn readdirRString(allocator: std.mem.Allocator, dirPath: &[]u8): ![]u8;
