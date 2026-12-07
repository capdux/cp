// Type definitions for CP

import { GlobOverride, GlobSetOptions, OVERRIDE_NONE, OVERRIDE_WHITELIST, OVERRIDE_IGNORE } from "../../globset/src/index.cp";
export fn getIo(): std.Io;
export class FileType {
    bits: u32,
    fn empty(): FileType;
    fn all(): FileType;
    fn fromBits(raw: u32): FileType;
    fn isEmpty(): bool;
    fn contains(other: FileType): bool;
    fn unionWith(other: FileType): FileType;
    fn intersection(other: FileType): FileType;
    fn isFile(): bool;
    fn isDir(): bool;
    fn isSymlink(): bool;
    fn eql(other: FileType): bool;
}

export class DirEntry {
    full_path: []u8,
    rel_path: []u8,
    depth_val: usize,
    ftype: FileType,
    fn path(): &[]u8;
    fn relPath(): &[]u8;
    fn fileName(): &[]u8;
    fn depth(): usize;
    fn fileType(): FileType;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn normalizePattern(pattern: &[]u8): &[]u8;
export fn stripLeadingSlash(p: &[]u8): &[]u8;
export fn hasGlobMeta(s: &[]u8): bool;
export class GlobWalkerBuilder {
    alloc: std.mem.Allocator,
    root: []u8,
    patterns: std.ArrayList([]u8),
    min_depth_val: usize,
    max_depth_val: usize,
    follow_links_val: bool,
    max_open_val: usize,
    sort_cmp: SortCompareFn?,
    contents_first_val: bool,
    case_insensitive_val: bool,
    file_type_val: FileType?,
    fn new(alloc: std.mem.Allocator, base: &[]u8, pattern: &[]u8): !GlobWalkerBuilder;
    fn fromPatterns(alloc: std.mem.Allocator, base: &[]u8, patterns: &[]&[]u8): !GlobWalkerBuilder;
    fn deinit(_: auto);
    fn minDepth(_: auto, depth: usize): &mut GlobWalkerBuilder;
    fn maxDepth(_: auto, depth: usize): &mut GlobWalkerBuilder;
    fn followLinks(_: auto, yes: bool): &mut GlobWalkerBuilder;
    fn maxOpen(_: auto, n: usize): &mut GlobWalkerBuilder;
    fn sortBy(_: auto, cmp: SortCompareFn): &mut GlobWalkerBuilder;
    fn contentsFirst(_: auto, yes: bool): &mut GlobWalkerBuilder;
    fn caseInsensitive(_: auto, yes: bool): &mut GlobWalkerBuilder;
    fn fileType(_: auto, ft: FileType): &mut GlobWalkerBuilder;
    fn build(_: auto): !GlobWalker;
}

export class GlobWalker {
    alloc: std.mem.Allocator,
    root: []u8,
    override_rules: GlobOverride,
    min_depth_val: usize,
    max_depth_val: usize,
    follow_links_val: bool,
    sort_cmp: SortCompareFn?,
    contents_first_val: bool,
    file_type_filter: FileType?,
    entries: std.ArrayList(DirEntry),
    cursor: usize,
    fn deinit(_: auto);
    fn next(_: auto): (&DirEntry)?;
    fn count(): usize;
    fn reset(_: auto);
    fn matchesFileType(ft: FileType): bool;
    fn scanRoot(_: auto): !void;
    fn scanDir(_: auto, rel_dir: &[]u8, cur_depth: usize): !void;
}

export fn globBuilder(alloc: std.mem.Allocator, pattern: &[]u8): !GlobWalkerBuilder;
export fn glob(alloc: std.mem.Allocator, pattern: &[]u8): !GlobWalker;
