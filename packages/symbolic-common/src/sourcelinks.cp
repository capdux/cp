// SourceLinkMappings: maps local source paths to remote repository URLs using
// exact and wildcard-prefix rules (port of symbolic-common/src/sourcelinks.rs).
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { toLower } from "cap:ascii";

/// Kind of SourceLink pattern: exact match or trailing-`*` prefix match.
pub enum SourceLinkPatternKind {
    exact,
    prefix,
}

/// A single compiled SourceLink rule (pattern stored lowercased for case-insensitive matching).
pub struct SourceLinkEntry {
    kind: SourceLinkPatternKind,
    pattern_lower: []u8,
    target: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.pattern_lower); }
        unsafe { alloc.free(_.target); }
    }
}

fn toLowerAlloc(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    * = toLower(s, out);
    return out;
}

/// Returns `true` if `a` should come before `b` in upstream `Pattern::Ord` priority:
/// 1. Exact patterns come before Prefix patterns.
/// 2. Exact patterns are ordered lexicographically.
/// 3. Prefix patterns are ordered longest-first, then lexicographically.
fn entryLessThan(a: SourceLinkEntry, b: SourceLinkEntry): bool {
    if (a.kind == SourceLinkPatternKind.exact && b.kind == SourceLinkPatternKind.prefix) {
        return true;
    }
    if (a.kind == SourceLinkPatternKind.prefix && b.kind == SourceLinkPatternKind.exact) {
        return false;
    }
    if (a.kind == SourceLinkPatternKind.prefix) {
        if (a.pattern_lower.len != b.pattern_lower.len) {
            return a.pattern_lower.len > b.pattern_lower.len;
        }
    }
    return std.mem.order(u8, a.pattern_lower, b.pattern_lower) == .lt;
}

/// Result of `SourceLinkMappings.resolve` holding an optional heap-allocated URL.
pub struct ResolvedUrl {
    value: ([]u8)?,

    pub fn isMatched(): bool {
        return _.value != null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.value) {
            unsafe { alloc.free(v); }
            _.value = null;
        }
    }
}

/// A structure mapping local source file paths to remote URLs
/// (matching `symbolic_common::SourceLinkMappings`).
pub struct SourceLinkMappings {
    entries: std.ArrayListUnmanaged(SourceLinkEntry),

    pub static fn init(): SourceLinkMappings {
        return SourceLinkMappings {
            entries: std.ArrayListUnmanaged(SourceLinkEntry).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    /// Returns `true` if there are no mappings.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Returns the number of registered mappings.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Add a single `(pattern, target_url)` mapping, maintaining upstream priority order.
    pub fn add(*_, alloc: std.mem.Allocator, pattern: []const u8, target: []const u8): !void {
        let kind = SourceLinkPatternKind.exact;
        let raw_pat = pattern;
        if (pattern.len > 0 && pattern[pattern.len - 1] == '*') {
            kind = SourceLinkPatternKind.prefix;
            raw_pat = pattern[0..pattern.len - 1];
        }
        const pat_lower = try toLowerAlloc(alloc, raw_pat);
        errdefer { unsafe { alloc.free(pat_lower); } }
        const tgt_copy = try unsafe { alloc.dupe(u8, target) };
        errdefer { unsafe { alloc.free(tgt_copy); } }

        const new_entry = SourceLinkEntry {
            kind: kind,
            pattern_lower: pat_lower,
            target: tgt_copy,
        };

        // Check for duplicate exact/prefix pattern and replace in place
        for (i of 0.._.entries.items.len) {
            const cur = _.entries.items[i];
            if (cur.kind == new_entry.kind && std.mem.eql(u8, cur.pattern_lower, new_entry.pattern_lower)) {
                _.entries.items[i].deinit(alloc);
                _.entries.items[i] = new_entry;
                return;
            }
        }

        // Insert in sorted priority order
        let pos: usize = _.entries.items.len;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (entryLessThan(new_entry, _.entries.items[i])) {
                pos = i;
                break;
            }
            i += 1;
        }
        try _.entries.insert(alloc, pos, new_entry);
    }

    /// Resolve a local file `path` to a remote URL, or `null` if no rule matches.
    /// Backslashes in the wildcard-captured suffix are normalized to forward slashes (`/`).
    pub fn resolve(alloc: std.mem.Allocator, path: []const u8): !ResolvedUrl {
        if (_.entries.items.len == 0) {
            return ResolvedUrl { value: null };
        }
        const path_lower = try toLowerAlloc(alloc, path);
        defer { unsafe { alloc.free(path_lower); } }

        for (entry of _.entries.items) {
            if (entry.kind == SourceLinkPatternKind.exact) {
                if (std.mem.eql(u8, entry.pattern_lower, path_lower)) {
                    return ResolvedUrl { value: try unsafe { alloc.dupe(u8, entry.target) } };
                }
            } else {
                if (std.mem.startsWith(u8, path_lower, entry.pattern_lower)) {
                    const tail = if (entry.pattern_lower.len <= path.len)
                        path[entry.pattern_lower.len..]
                    else
                        "";
                    // Build replacement with '\' -> '/'
                    let out = OwnedBytes.init(alloc);
                    for (c of entry.target) {
                        if (c == '*') {
                            for (tc of tail) {
                                try out.appendByte(if (tc == '\\') '/' else tc);
                            }
                        } else {
                            try out.appendByte(c);
                        }
                    }
                    return ResolvedUrl { value: try out.toOwnedSlice() };
                }
            }
        }
        return ResolvedUrl { value: null };
    }
}
