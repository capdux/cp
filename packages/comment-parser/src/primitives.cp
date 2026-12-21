const std = @import("std");

pub struct BlockMarkers {
    pub start: []const u8 = "/**",
    pub nostart: []const u8 = "/***",
    pub delim: []const u8 = "*",
    pub end: []const u8 = "*/",
}

pub const DEFAULT_MARKERS = BlockMarkers {};

pub enum Spacing: u8 {
    compact,
    preserve,
}

pub enum ProblemCode: u8 {
    unhandled,
    custom,
    source_startline,
    spec_tag_prefix,
    spec_type_unpaired_curlies,
    spec_name_unpaired_brackets,
    spec_name_empty_name,
    spec_name_invalid_default,
    spec_name_empty_default,
}

pub struct Problem {
    pub code: ProblemCode,
    pub msg: []const u8,
    pub line: usize,
    pub critical: bool,
}

pub struct Tokens {
    pub start: []const u8 = "",
    pub delimiter: []const u8 = "",
    pub post_delimiter: []const u8 = "",
    pub tag: []const u8 = "",
    pub post_tag: []const u8 = "",
    pub type_tok: []const u8 = "",
    pub post_type: []const u8 = "",
    pub name: []const u8 = "",
    pub post_name: []const u8 = "",
    pub description: []const u8 = "",
    pub end: []const u8 = "",
    pub line_end: []const u8 = "",
}

pub struct Line {
    pub number: usize = 0,
    pub source: []const u8 = "",
    pub tokens: Tokens = Tokens {},
}

pub struct Spec {
    pub tag: []const u8 = "",
    pub name: []const u8 = "",
    pub default_val: ([]const u8)? = null,
    pub type_str: []const u8 = "",
    pub optional: bool = false,
    pub description: []const u8 = "",
    pub problems: std.ArrayListUnmanaged(Problem) = .empty,
    pub source: std.ArrayListUnmanaged(Line) = .empty,
    pub owned_bufs: std.ArrayListUnmanaged([]u8) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.problems.deinit(allocator);
        _.source.deinit(allocator);
        for (b of _.owned_bufs.items) unsafe { allocator.free(b); }
        _.owned_bufs.deinit(allocator);
    }

    pub fn trackOwned(*_, allocator: std.mem.Allocator, buf: []u8): ![]const u8 {
        try _.owned_bufs.append(allocator, buf);
        return buf;
    }
}

pub struct Block {
    pub description: []const u8 = "",
    pub tags: std.ArrayListUnmanaged(Spec) = .empty,
    pub source: std.ArrayListUnmanaged(Line) = .empty,
    pub problems: std.ArrayListUnmanaged(Problem) = .empty,
    pub owned_bufs: std.ArrayListUnmanaged([]u8) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.tags.items.len) {
            _.tags.items[i].deinit(allocator);
        }
        _.tags.deinit(allocator);
        _.source.deinit(allocator);
        _.problems.deinit(allocator);
        for (b of _.owned_bufs.items) unsafe { allocator.free(b); }
        _.owned_bufs.deinit(allocator);
    }

    pub fn trackOwned(*_, allocator: std.mem.Allocator, buf: []u8): ![]const u8 {
        try _.owned_bufs.append(allocator, buf);
        return buf;
    }
}

pub struct ParseOptions {
    pub start_line: usize = 0,
    pub spacing: Spacing = Spacing.compact,
    pub markers: BlockMarkers = DEFAULT_MARKERS,
    pub fence: []const u8 = "```",
}

pub struct SplitPair {
    pub left: []const u8,
    pub right: []const u8,
}

pub fn isSpaceChar(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\r' or c == '\n' or c == 0x0b or c == 0x0c;
}

pub fn isSpaceStr(s: []const u8): bool {
    if (s.len == 0) return false;
    for (c of s) {
        if (!isSpaceChar(c)) return false;
    }
    return true;
}

pub fn splitSpace(s: []const u8): SplitPair {
    let i: usize = 0;
    while (i < s.len and isSpaceChar(s[i])) {
        i += 1;
    }
    return SplitPair { left: s[0..i], right: s[i..] };
}

pub fn splitCR(s: []const u8): SplitPair {
    if (s.len > 0 and s[s.len - 1] == '\r') {
        return SplitPair { left: "\r", right: s[0 .. s.len - 1] };
    }
    return SplitPair { left: "", right: s };
}

pub fn trimStart(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len and isSpaceChar(s[i])) i += 1;
    return s[i..];
}

pub fn trimEnd(s: []const u8): []const u8 {
    let end: usize = s.len;
    while (end > 0 and isSpaceChar(s[end - 1])) end -= 1;
    return s[0..end];
}

pub fn trimBoth(s: []const u8): []const u8 {
    return trimEnd(trimStart(s));
}

pub fn seedTokens(): Tokens {
    return Tokens {};
}

pub fn seedSpec(): Spec {
    return Spec {};
}

pub fn seedBlock(): Block {
    return Block {};
}

pub fn countSubstring(haystack: []const u8, needle: []const u8): usize {
    if (needle.len == 0 or needle.len > haystack.len) return 0;
    let count: usize = 0;
    let pos: usize = 0;
    while (pos + needle.len <= haystack.len) {
        if (std.mem.eql(u8, haystack[pos .. pos + needle.len], needle)) {
            count += 1;
            pos += needle.len;
        } else {
            pos += 1;
        }
    }
    return count;
}

pub fn hasTagPrefix(desc: []const u8): bool {
    if (desc.len < 2 or desc[0] != '@') return false;
    let i: usize = 1;
    while (i < desc.len and !isSpaceChar(desc[i])) {
        if (desc[i] == '/') return false;
        i += 1;
    }
    return i > 1;
}

pub fn freeBlocks(allocator: std.mem.Allocator, blocks: []Block) {
    for (i of 0..blocks.len) {
        blocks[i].deinit(allocator);
    }
    unsafe { allocator.free(blocks); }
}
