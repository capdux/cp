// Type definitions for CP

import { RegexLite, RegexMatch } from "../../regex-lite/src/index.cp";
export class LazyRegex {
    pattern: &[]u8,
    compiled: RegexLite?,
    init_done: bool,
    fn init(pattern: &[]u8): LazyRegex;
    fn get(_: auto): !RegexLite;
    fn isMatch(_: auto, text: &[]u8): !bool;
    fn find(_: auto, text: &[]u8): !RegexMatch?;
    fn findStr(_: auto, text: &[]u8): !(&[]u8)?;
    fn findAll(_: auto, allocator: std.mem.Allocator, text: &[]u8): ![]RegexMatch;
    fn replace(_: auto, allocator: std.mem.Allocator, text: &[]u8, replacement: &[]u8): ![]u8;
    fn replaceAll(_: auto, allocator: std.mem.Allocator, text: &[]u8, replacement: &[]u8): ![]u8;
    fn remove(_: auto, allocator: std.mem.Allocator, text: &[]u8): ![]u8;
    fn removeAll(_: auto, allocator: std.mem.Allocator, text: &[]u8): ![]u8;
    fn split(_: auto, allocator: std.mem.Allocator, text: &[]u8): ![]&[]u8;
    fn countMatches(_: auto, text: &[]u8): !usize;
}

export class CacheEntry {
    pattern: []u8,
    regex: RegexLite,
}

export class RegexCache {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(CacheEntry),
    hits: u64,
    misses: u64,
    fn init(allocator: std.mem.Allocator): RegexCache;
    fn deinit(_: auto);
    fn getOrCompile(_: auto, pattern: &[]u8): !RegexLite;
    fn isMatch(_: auto, pattern: &[]u8, text: &[]u8): !bool;
    fn find(_: auto, pattern: &[]u8, text: &[]u8): !RegexMatch?;
    fn replace(_: auto, pattern: &[]u8, text: &[]u8, replacement: &[]u8): ![]u8;
    fn replaceAll(_: auto, pattern: &[]u8, text: &[]u8, replacement: &[]u8): ![]u8;
    fn len(): usize;
    fn clear(_: auto);
}

export class RemoveResult {
    removed: bool,
    start: usize,
    end: usize,
    new_len: usize,
}

export fn findAllWith(allocator: std.mem.Allocator, re: RegexLite, text: &[]u8): ![]RegexMatch;
export fn countMatchesWith(re: RegexLite, text: &[]u8): usize;
export fn replaceFirstWith(allocator: std.mem.Allocator, re: RegexLite, text: &[]u8, replacement: &[]u8): ![]u8;
export fn replaceAllWith(allocator: std.mem.Allocator, re: RegexLite, text: &[]u8, replacement: &[]u8): ![]u8;
export fn splitWith(allocator: std.mem.Allocator, re: RegexLite, text: &[]u8): ![]&[]u8;
export fn removeMatchInPlace(re: RegexLite, buf: &mut std.ArrayListUnmanaged(u8)): RemoveResult;
export fn removeAllMatchesInPlace(re: RegexLite, buf: &mut std.ArrayListUnmanaged(u8)): usize;
export fn regexIsMatch(pattern: &[]u8, text: &[]u8): !bool;
export fn regexFind(pattern: &[]u8, text: &[]u8): !(&[]u8)?;
export fn regexReplace(allocator: std.mem.Allocator, pattern: &[]u8, text: &[]u8, replacement: &[]u8): ![]u8;
export fn regexReplaceAll(allocator: std.mem.Allocator, pattern: &[]u8, text: &[]u8, replacement: &[]u8): ![]u8;
export fn regexSplit(allocator: std.mem.Allocator, pattern: &[]u8, text: &[]u8): ![]&[]u8;
export fn regexSwitch(patterns: &[]&[]u8, text: &[]u8): !usize?;
export fn replaceAllCallback(allocator: std.mem.Allocator, re: RegexLite, text: &[]u8, ctx: auto, replacer: &(@TypeOf(ctx), std.mem.Allocator, &[]u8) => []u8 ! AnyErr): ![]u8;
export fn extractAll(allocator: std.mem.Allocator, pattern: &[]u8, text: &[]u8): ![]&[]u8;
export fn isFullMatch(pattern: &[]u8, text: &[]u8): !bool;
export fn isValidPattern(pattern: &[]u8): bool;
export fn trimMatches(allocator: std.mem.Allocator, pattern: &[]u8, text: &[]u8): ![]u8;
export fn matchesAny(patterns: &[]&[]u8, text: &[]u8): !bool;
export fn matchesAll(patterns: &[]&[]u8, text: &[]u8): !bool;
export fn beforeFirstMatch(pattern: &[]u8, text: &[]u8): !&[]u8;
export fn afterFirstMatch(pattern: &[]u8, text: &[]u8): !&[]u8;
export class PartitionResult {
    matched: bool,
    before: &[]u8,
    match_str: &[]u8,
    after: &[]u8,
}

export fn partitionFirst(pattern: &[]u8, text: &[]u8): !PartitionResult;
