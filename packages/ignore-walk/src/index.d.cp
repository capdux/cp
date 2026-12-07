// Type definitions for CP

import { trim } from "cap:ascii";
import { readFileSync } from "cap:fs";
import { PosixPath } from "cap:path";
import { minimatchWithOptions, MinimatchOptions } from "minimatch";
export class WalkOptions {
    path: &[]u8,
    ignore_files: &[]&[]u8,
    include_empty: bool,
    follow: bool,
}

export class IgnoreRule {
    pattern: &[]u8,
    negate: bool,
    dir_only: bool,
    is_relative: bool,
    fn parse(raw_line: &[]u8): IgnoreRule?;
    fn matchPattern(target: &[]u8, match_base: bool): bool;
    fn matchesPrefixOfNegated(dir_entry: &[]u8): bool;
    fn matches(entry: &[]u8, partial: bool, entry_basename: (&[]u8)?): bool;
}

export class IgnoreFileRules {
    file_name: &[]u8,
    raw_content: &[]u8,
    rules: std.ArrayListUnmanaged(IgnoreRule),
}

export class DirEntry {
    name: []u8,
    is_dir: bool,
    is_symlink: bool,
}

export class WalkerNode {
    alloc: std.mem.Allocator,
    path: &[]u8,
    basename: &[]u8,
    opts: WalkOptions,
    exact: bool,
    parent: (&WalkerNode)?,
    rule_sets: std.ArrayListUnmanaged(IgnoreFileRules),
    results: &mut std.ArrayListUnmanaged([]u8),
    fn init(alloc: std.mem.Allocator, path: &[]u8, opts: WalkOptions, exact: bool, parent: (&WalkerNode)?, results: &mut std.ArrayListUnmanaged([]u8)): WalkerNode;
    fn deinit(_: auto);
    fn isIgnoreFile(name: &[]u8): bool;
    fn loadIgnoreFile(_: auto, file_name: &[]u8): !void;
    fn findRulesFor(file_name: &[]u8): (&[]IgnoreRule)?;
    fn filterEntry(entry: &[]u8, partial: bool, entry_basename: (&[]u8)?): bool;
    fn addRelativeResult(_: auto, abs_path: &[]u8): !void;
    fn run(_: auto): !void;
}

export fn joinPath(alloc: std.mem.Allocator, base: &[]u8, name: &[]u8): ![]u8;
export fn sliceRelative(root: &[]u8, abs_path: &[]u8): &[]u8;
export fn readDirEntries(alloc: std.mem.Allocator, dir_path: &[]u8, follow: bool): !std.ArrayListUnmanaged(DirEntry);
export fn lessThanString(_ctx: void, a: []u8, b: []u8): bool;
export class Walker {
    opts: WalkOptions,
    fn init(opts: WalkOptions): Walker;
    fn start(alloc: std.mem.Allocator): ![][]u8;
}

export fn walkSync(alloc: std.mem.Allocator, opts: WalkOptions): ![][]u8;
export fn walk(alloc: std.mem.Allocator, opts: WalkOptions): ![][]u8;
export fn freeResults(alloc: std.mem.Allocator, results: [][]u8);
