// Source: npm/wildcard@2.0.1 (https://github.com/DamonOehlman/wildcard, MIT) | Upstream LOC: 114 -> CP LOC: 133 (116.7%)
const std = @import("std");

pub enum PartKind { exact, any, pattern }

pub struct WildcardPart {
    kind: PartKind,
    raw: []const u8,
}

pub struct WildcardEntry {
    key: []const u8,
    value: []const u8,
}

fn matchHere(pat: []const u8, str: []const u8): bool {
    if (pat.len == 0) return true;
    if (pat[0] == '*') {
        let i: usize = 0;
        while (i <= str.len) : (i += 1) {
            if (matchHere(pat[1..], str[i..])) return true;
        }
        return false;
    }
    if (pat[0] == '?') {
        return matchHere(pat[1..], str) || (str.len > 0 && matchHere(pat[1..], str[1..]));
    }
    return str.len > 0 && pat[0] == str[0] && matchHere(pat[1..], str[1..]);
}

fn matchWildPart(pat: []const u8, str: []const u8): bool {
    let i: usize = 0;
    while (i <= str.len) : (i += 1) {
        if (matchHere(pat, str[i..])) return true;
    }
    return false;
}

fn classifyPart(part: []const u8): WildcardPart {
    if (std.mem.eql(u8, part, "*")) return WildcardPart { kind: .any, raw: part };
    if (std.mem.indexOfScalar(u8, part, '*') != null || std.mem.indexOfScalar(u8, part, '?') != null) {
        return WildcardPart { kind: .pattern, raw: part };
    }
    return WildcardPart { kind: .exact, raw: part };
}

fn splitParts(alloc: std.mem.Allocator, text: []const u8, sep: ([]const u8)?): ![][]const u8 {
    let list: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer list.deinit(alloc);
    if (s := sep) {
        if (s.len == 0) {
            try list.append(alloc, text);
        } else {
            let it = std.mem.splitSequence(u8, text, s);
            while (seg := it.next()) try list.append(alloc, seg);
        }
    } else {
        let it = std.mem.splitAny(u8, text, "/.");
        while (seg := it.next()) try list.append(alloc, seg);
    }
    return try list.toOwnedSlice(alloc);
}

pub struct WildcardMatcher {
    alloc: std.mem.Allocator,
    text: []const u8,
    has_wild: bool,
    separator: ([]const u8)?,
    parts: []WildcardPart,

    pub static fn init(alloc: std.mem.Allocator, text: []const u8, separator: ([]const u8)?): !WildcardMatcher {
        const raw_parts = try splitParts(alloc, text, separator);
        defer { unsafe { alloc.free(raw_parts); } }
        let parts = try unsafe { alloc.alloc(WildcardPart, raw_parts.len) };
        for (i of 0..raw_parts.len) parts[i] = classifyPart(raw_parts[i]);
        return WildcardMatcher {
            alloc: alloc, text: text,
            has_wild: std.mem.indexOfScalar(u8, text, '*') != null,
            separator: separator, parts: parts,
        };
    }

    pub fn deinit() { unsafe { _.alloc.free(_.parts); } }

    pub fn matchString(alloc: std.mem.Allocator, input: []const u8): !([][]const u8)? {
        if (!_.has_wild && !std.mem.eql(u8, _.text, input)) return null;
        const test_parts = try splitParts(alloc, input, _.separator);
        let matched = true;
        for (i of 0.._.parts.len) {
            if (!matched) break;
            const part = _.parts[i];
            if (part.kind == .any) continue;
            if (i < test_parts.len) {
                matched = if (part.kind == .pattern) matchWildPart(part.raw, test_parts[i]) else std.mem.eql(u8, part.raw, test_parts[i]);
            } else {
                matched = false;
            }
        }
        if (!matched) { unsafe { alloc.free(test_parts); } return null; }
        return test_parts;
    }

    pub fn isMatch(input: []const u8): !bool {
        if (parts := try _.matchString(_.alloc, input)) { unsafe { _.alloc.free(parts); } return true; }
        return false;
    }

    pub fn matchArray(alloc: std.mem.Allocator, items: []const []const u8): ![][]const u8 {
        let out: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer out.deinit(alloc);
        let i = items.len;
        while (i > 0) {
            i -= 1;
            if (try _.isMatch(items[i])) try out.append(alloc, items[i]);
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn matchEntries(alloc: std.mem.Allocator, entries: []const WildcardEntry): ![]WildcardEntry {
        let out: std.ArrayListUnmanaged(WildcardEntry) = .empty;
        errdefer out.deinit(alloc);
        for (i of 0..entries.len) {
            if (try _.isMatch(entries[i].key)) try out.append(alloc, entries[i]);
        }
        return try out.toOwnedSlice(alloc);
    }
}

pub fn wildcard(alloc: std.mem.Allocator, pattern: []const u8, input: []const u8, separator: ([]const u8)?): !([][]const u8)? {
    let m = try WildcardMatcher.init(alloc, pattern, separator);
    defer m.deinit();
    return try m.matchString(alloc, input);
}
