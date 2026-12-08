// Attribute & item parser for `maybe-async` (mirrors upstream `src/parse.rs` & test attribute parsing).

const std = @import("std");
import * as visit from "./visit.cp";

/// Parsed `#[maybe_async::test(...)]` arguments from a raw attribute string.
pub struct ParsedTestArgs {
    pub sync_cond: []const u8,
    pub async_conds: std.ArrayListUnmanaged([]const u8),
    pub async_attrs: std.ArrayListUnmanaged([]const u8),
    pub sync_test_attr: []const u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.async_conds.deinit(allocator);
        _.async_attrs.deinit(allocator);
    }

    pub fn asyncCount(): usize {
        return _.async_conds.items.len;
    }
}

/// Parse raw `#[maybe_async::test(sync(cond, attr), async(cond, attr), ...)]` or
/// `#[maybe_async::test(feature = "is_sync", async(cond, attr))]` argument lists.
pub fn parseTestAttrArgs(allocator: std.mem.Allocator, raw: []const u8): !ParsedTestArgs {
    let async_conds: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer async_conds.deinit(allocator);
    let async_attrs: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer async_attrs.deinit(allocator);

    let sync_cond: []const u8 = "";
    let sync_attr: []const u8 = "test";

    let parts = try splitTopLevelCommas(allocator, raw);
    defer parts.deinit(allocator);

    let i: usize = 0;
    while (i < parts.items.len) {
        const part = std.mem.trim(u8, parts.items[i], " \t\n\r");
        if (part.len == 0) {
            i += 1;
            continue;
        }
        if (std.mem.startsWith(u8, part, "async(") and part[part.len - 1] == ')') {
            const inner = part[6 .. part.len - 1];
            let pair = try splitTopLevelCommas(allocator, inner);
            defer pair.deinit(allocator);
            if (pair.items.len < 2) return error.InvalidAsyncTestArg;
            try async_conds.append(allocator, std.mem.trim(u8, pair.items[0], " \t\n\r"));
            try async_attrs.append(allocator, std.mem.trim(u8, pair.items[1], " \t\n\r"));
        } else if (std.mem.startsWith(u8, part, "sync(") and part[part.len - 1] == ')') {
            const inner = part[5 .. part.len - 1];
            let pair = try splitTopLevelCommas(allocator, inner);
            defer pair.deinit(allocator);
            if (pair.items.len < 1) return error.InvalidSyncTestArg;
            sync_cond = std.mem.trim(u8, pair.items[0], " \t\n\r");
            if (pair.items.len >= 2) {
                sync_attr = std.mem.trim(u8, pair.items[1], " \t\n\r");
            }
        } else if (sync_cond.len == 0) {
            sync_cond = part;
        }
        i += 1;
    }

    if (sync_cond.len == 0) return error.MissingSyncCondition;
    return ParsedTestArgs{
        .sync_cond = sync_cond,
        .async_conds = async_conds,
        .async_attrs = async_attrs,
        .sync_test_attr = sync_attr,
    };
}

/// Split `s` on commas at nesting depth 0 (respecting `(...)`, `[...]`, `{...}`, and `"..."`).
pub fn splitTopLevelCommas(allocator: std.mem.Allocator, s: []const u8): !std.ArrayListUnmanaged([]const u8) {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(allocator);

    let depth: usize = 0;
    let in_str = false;
    let start: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (in_str) {
            if (ch == '\\' and i + 1 < s.len) {
                i += 2;
                continue;
            }
            if (ch == '"') in_str = false;
            i += 1;
            continue;
        }
        if (ch == '"') {
            in_str = true;
        } else if (ch == '(' or ch == '[' or ch == '{') {
            depth += 1;
        } else if (ch == ')' or ch == ']' or ch == '}') {
            if (depth > 0) depth -= 1;
        } else if (ch == ',' and depth == 0) {
            try out.append(allocator, s[start..i]);
            start = i + 1;
        }
        i += 1;
    }
    if (start <= s.len) {
        try out.append(allocator, s[start..]);
    }
    return out;
}

/// Parsed top-level `#[maybe_async...]` attribute header extracted from source text.
pub struct AttributeHeader {
    pub name: []const u8,
    pub args: []const u8,
    pub body_start: usize,
}

/// Parse a leading `#[<path>]` or `#[<path>(<args>)]` attribute at the start of `src`.
pub fn parseLeadingAttribute(src: []const u8): AttributeHeader? {
    const start = visit.skipWs(src, 0);
    if (start + 2 >= src.len or src[start] != '#' or src[start + 1] != '[') return null;

    let depth: usize = 0;
    let close_b: usize = 0;
    let found = false;
    let i = start + 1;
    while (i < src.len) {
        if (src[i] == '[') {
            depth += 1;
        } else if (src[i] == ']') {
            depth -= 1;
            if (depth == 0) {
                close_b = i;
                found = true;
                break;
            }
        }
        i += 1;
    }
    if (!found) return null;

    const inner = std.mem.trim(u8, src[start + 2 .. close_b], " \t\n\r");
    if (lparen := std.mem.indexOfScalar(u8, inner, '(')) {
        if (inner[inner.len - 1] == ')') {
            return AttributeHeader{
                .name = std.mem.trim(u8, inner[0..lparen], " \t"),
                .args = std.mem.trim(u8, inner[lparen + 1 .. inner.len - 1], " \t"),
                .body_start = visit.skipWs(src, close_b + 1),
            };
        }
    }
    return AttributeHeader{
        .name = inner,
        .args = "",
        .body_start = visit.skipWs(src, close_b + 1),
    };
}

/// Check whether an attribute path refers to `maybe_async`, `sync_impl`, `async_impl`, `must_be_sync`, or `must_be_async`.
pub fn isMaybeAsyncAttrName(name: []const u8): bool {
    const short = lastPathSegment(name);
    return std.mem.eql(u8, short, "maybe_async") or
        std.mem.eql(u8, short, "sync_impl") or
        std.mem.eql(u8, short, "async_impl") or
        std.mem.eql(u8, short, "must_be_sync") or
        std.mem.eql(u8, short, "must_be_async") or
        std.mem.eql(u8, short, "test");
}

/// Return the trailing identifier after the last `::` in a Rust path (e.g. `"maybe_async::sync_impl"` -> `"sync_impl"`).
pub fn lastPathSegment(path_str: []const u8): []const u8 {
    let i = path_str.len;
    while (i >= 2) {
        if (path_str[i - 2] == ':' and path_str[i - 1] == ':') {
            return path_str[i..];
        }
        i -= 1;
    }
    return path_str;
}

/// Strip a leading `#[maybe_async...]` attribute line if present and return the remaining item source.
pub fn stripLeadingMaybeAsyncAttr(src: []const u8): []const u8 {
    if (hdr := parseLeadingAttribute(src)) {
        if (isMaybeAsyncAttrName(hdr.name)) {
            return src[hdr.body_start..];
        }
    }
    return src;
}

/// Validate that balanced braces `{ ... }` exist in an item body.
pub fn hasBalancedBraces(src: []const u8): bool {
    let depth: i64 = 0;
    let in_str = false;
    let i: usize = 0;
    while (i < src.len) {
        const ch = src[i];
        if (in_str) {
            if (ch == '\\' and i + 1 < src.len) {
                i += 2;
                continue;
            }
            if (ch == '"') in_str = false;
            i += 1;
            continue;
        }
        if (ch == '"') {
            in_str = true;
        } else if (ch == '{') {
            depth += 1;
        } else if (ch == '}') {
            depth -= 1;
            if (depth < 0) return false;
        }
        i += 1;
    }
    return depth == 0 and !in_str;
}
