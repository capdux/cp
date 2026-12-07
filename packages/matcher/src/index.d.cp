// Type definitions for CP

import { toUpperByte } from "cap:ascii";
export class MatcherOptions {
    all_patterns: bool,
    case_sensitive: bool,
}

export fn splitOnWildcards(alloc: std.mem.Allocator, pattern: &[]u8): ![][]u8;
export fn matchesParts(input: &[]u8, parts: &[]&[]u8): bool;
export fn normalizeCase(alloc: std.mem.Allocator, input: &[]u8, case_sensitive: bool): ![]u8;
export class CompiledPattern {
    negated: bool,
    parts: [][]u8,
    fn compile(alloc: std.mem.Allocator, raw_pattern: &[]u8, case_sensitive: bool): !CompiledPattern;
    fn testNormalized(input: &[]u8): bool;
    fn deinit(alloc: std.mem.Allocator);
}

export class CompiledMatcher {
    negated: []CompiledPattern,
    positive: []CompiledPattern,
    has_patterns: bool,
    all_patterns: bool,
    case_sensitive: bool,
    fn compile(alloc: std.mem.Allocator, patterns: &[]&[]u8, options: MatcherOptions): !CompiledMatcher;
    fn testInput(alloc: std.mem.Allocator, input: &[]u8): !bool;
    fn deinit(alloc: std.mem.Allocator);
}

export fn matcher(alloc: std.mem.Allocator, inputs: &[]&[]u8, patterns: &[]&[]u8, options: MatcherOptions): ![]&[]u8;
export fn isMatch(alloc: std.mem.Allocator, inputs: &[]&[]u8, patterns: &[]&[]u8, options: MatcherOptions): !bool;
export fn isMatchOne(alloc: std.mem.Allocator, input: &[]u8, pattern: &[]u8, options: MatcherOptions): !bool;
