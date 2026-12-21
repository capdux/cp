// Source: npm/matcher@7.0.0 (https://github.com/sindresorhus/matcher, MIT) | Upstream LOC: 221 -> CP LOC: 251 (113.6%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { toUpperByte } from "cap:ascii";

pub const MAXIMUM_CACHE_SIZE: usize = 1000;

pub struct MatcherOptions {
    pub all_patterns: bool = false,
    pub case_sensitive: bool = false,
}

/// Splits a pattern into literal parts between unescaped `*` wildcards.
/// A backslash makes the next byte literal (e.g. `\*` or `\\`).
pub fn splitOnWildcards(alloc: std.mem.Allocator, pattern: []const u8): ![][]u8 {
    let parts: std.ArrayList([]u8) = .empty;
    errdefer {
        for (p of parts.items) unsafe { alloc.free(p); }
        parts.deinit(alloc);
    }

    let cur = OwnedBytes.init(alloc);
    let slice_start: usize = 0;
    let idx: usize = 0;

    while (idx < pattern.len) : (idx += 1) {
        const ch = pattern[idx];
        if (ch == '*') {
            try cur.appendSlice(pattern[slice_start..idx]);
            try parts.append(alloc, try cur.toOwnedSlice());
            slice_start = idx + 1;
        } else if (ch == '\\' && idx + 1 < pattern.len) {
            try cur.appendSlice(pattern[slice_start..idx]);
            slice_start = idx + 1;
            idx += 1;
        }
    }

    try cur.appendSlice(pattern[slice_start..]);
    try parts.append(alloc, try cur.toOwnedSlice());
    return try parts.toOwnedSlice(alloc);
}

/// Greedy matching of each literal part at its first possible position.
/// Linear-time with zero regex backtracking.
pub fn matchesParts(input: []const u8, parts: []const []const u8): bool {
    if (parts.len == 0) return input.len == 0;
    if (parts.len == 1) {
        return std.mem.eql(u8, input, parts[0]);
    }

    const first = parts[0];
    const last = parts[parts.len - 1];
    if (input.len < last.len) return false;
    const end = input.len - last.len;

    if (
        end < first.len
        || !std.mem.startsWith(u8, input, first)
        || !std.mem.endsWith(u8, input, last)
    ) {
        return false;
    }

    let pos: usize = first.len;
    for (part_idx of 1..(parts.len - 1)) {
        const part = parts[part_idx];
        const found = std.mem.indexOfPos(u8, input, pos, part) ?? return false;
        if (found + part.len > end) {
            return false;
        }
        pos = found + part.len;
    }

    return true;
}

/// Normalizes case for case-insensitive matching.
/// Uppercases ASCII and single-length Latin-1 letters while keeping lookalikes
/// (`ß`, `ı`, `ſ`) unchanged so they do not match ASCII patterns.
pub fn normalizeCase(alloc: std.mem.Allocator, input: []const u8, case_sensitive: bool): ![]u8 {
    if (case_sensitive) {
        return try unsafe { alloc.dupe(u8, input) };
    }

    let out = try unsafe { alloc.alloc(u8, input.len) };
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b < 0x80) {
            out[i] = toUpperByte(b);
            i += 1;
        } else if (b == 0xC3 && i + 1 < input.len) {
            const b2 = input[i + 1];
            // UTF-8 Latin-1 lowercase à..ö (0xA0..0xB6) and ø..þ (0xB8..0xBE) -> uppercase
            if ((b2 >= 0xA0 && b2 <= 0xB6) || (b2 >= 0xB8 && b2 <= 0xBE)) {
                out[i] = 0xC3;
                out[i + 1] = b2 - 0x20;
            } else {
                out[i] = b;
                out[i + 1] = b2;
            }
            i += 2;
        } else {
            out[i] = b;
            i += 1;
        }
    }
    return out;
}

pub struct CompiledPattern {
    pub negated: bool,
    pub parts: [][]u8,

    pub static fn compile(alloc: std.mem.Allocator, raw_pattern: []const u8, case_sensitive: bool): !CompiledPattern {
        let pat = raw_pattern;
        const negated = pat.len > 0 && pat[0] == '!';
        if (negated) {
            pat = pat[1..];
        }
        const norm = try normalizeCase(alloc, pat, case_sensitive);
        defer { unsafe { alloc.free(norm); } }
        const parts = try splitOnWildcards(alloc, norm);
        return CompiledPattern{
            negated: negated,
            parts: parts,
        };
    }

    pub fn testNormalized(input: []const u8): bool {
        return matchesParts(input, _.parts);
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        for (p of _.parts) unsafe { alloc.free(p); }
        unsafe { alloc.free(_.parts); }
    }
}

pub struct CompiledMatcher {
    negated: []CompiledPattern,
    positive: []CompiledPattern,
    has_patterns: bool,
    all_patterns: bool,
    case_sensitive: bool,

    pub static fn compile(alloc: std.mem.Allocator, patterns: []const []const u8, options: MatcherOptions): !CompiledMatcher {
        if (patterns.len == 0) {
            return CompiledMatcher{
                negated: &.{},
                positive: &.{},
                has_patterns: false,
                all_patterns: options.all_patterns,
                case_sensitive: options.case_sensitive,
            };
        }

        let neg: std.ArrayList(CompiledPattern) = .empty;
        errdefer {
            for (p of neg.items) p.deinit(alloc);
            neg.deinit(alloc);
        }
        let pos: std.ArrayList(CompiledPattern) = .empty;
        errdefer {
            for (p of pos.items) p.deinit(alloc);
            pos.deinit(alloc);
        }

        for (raw of patterns) {
            const cp = try CompiledPattern.compile(alloc, raw, options.case_sensitive);
            if (cp.negated) {
                try neg.append(alloc, cp);
            } else {
                try pos.append(alloc, cp);
            }
        }

        return CompiledMatcher{
            negated: try neg.toOwnedSlice(alloc),
            positive: try pos.toOwnedSlice(alloc),
            has_patterns: true,
            all_patterns: options.all_patterns,
            case_sensitive: options.case_sensitive,
        };
    }

    pub fn testInput(alloc: std.mem.Allocator, input: []const u8): !bool {
        if (!_.has_patterns) return false;

        const comparable = try normalizeCase(alloc, input, _.case_sensitive);
        defer { unsafe { alloc.free(comparable); } }

        // Check negated patterns first (immediate exclusion)
        for (pat of _.negated) {
            if (pat.testNormalized(comparable)) return false;
        }

        // No positive patterns: include if no negations matched
        if (_.positive.len == 0) return true;

        if (_.all_patterns) {
            for (pat of _.positive) {
                if (!pat.testNormalized(comparable)) return false;
            }
            return true;
        }

        for (pat of _.positive) {
            if (pat.testNormalized(comparable)) return true;
        }
        return false;
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        for (p of _.negated) p.deinit(alloc);
        if (_.negated.len > 0) unsafe { alloc.free(_.negated); }
        for (p of _.positive) p.deinit(alloc);
        if (_.positive.len > 0) unsafe { alloc.free(_.positive); }
    }
}

pub fn matcher(alloc: std.mem.Allocator, inputs: []const []const u8, patterns: []const []const u8, options: MatcherOptions): ![][]const u8 {
    let cm = try CompiledMatcher.compile(alloc, patterns, options);
    defer cm.deinit(alloc);

    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(alloc);
    for (input of inputs) {
        if (try cm.testInput(alloc, input)) {
            try out.append(alloc, input);
        }
    }
    return try out.toOwnedSlice(alloc);
}

pub fn isMatch(alloc: std.mem.Allocator, inputs: []const []const u8, patterns: []const []const u8, options: MatcherOptions): !bool {
    let cm = try CompiledMatcher.compile(alloc, patterns, options);
    defer cm.deinit(alloc);

    for (input of inputs) {
        if (try cm.testInput(alloc, input)) return true;
    }
    return false;
}

pub fn isMatchOne(alloc: std.mem.Allocator, input: []const u8, pattern: []const u8, options: MatcherOptions): !bool {
    const inputs: [1][]const u8 = [ input ];
    const patterns: [1][]const u8 = [ pattern ];
    return isMatch(alloc, &inputs, &patterns, options);
}
