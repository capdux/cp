// Source: npm/jsc-safe-url@0.2.4 (https://github.com/robhogan/jsc-safe-url, 0BSD) | Upstream LOC: 96 -> CP LOC: 97 (101.0%)
const std = @import("std");
import { strEq } from "cap:ascii";

pub const JscSafeUrlError = error{ EmptyPath };

pub struct ParsedUri {
    scheme_and_authority: []const u8,
    path: []const u8,
    has_query_part: bool,
    query_without_question_mark: []const u8,
    fragment_with_hash: []const u8,
}

/// RFC 3986 Appendix B URI parser: ^(([^:/?#]+):)?(//([^/?#]*))?([^?#]*)(\?([^#]*))?(#(.*))?
pub fn rfc3986Parse(url: []const u8): ParsedUri {
    let pos: usize = 0;
    let s_idx: usize = 0;
    while (s_idx < url.len) {
        const ch = url[s_idx];
        if (ch == ':' || ch == '/' || ch == '?' || ch == '#') break;
        s_idx += 1;
    }
    if (s_idx > 0 && s_idx < url.len && url[s_idx] == ':') pos = s_idx + 1;

    if (pos + 2 <= url.len && url[pos] == '/' && url[pos + 1] == '/') {
        pos += 2;
        while (pos < url.len && url[pos] != '/' && url[pos] != '?' && url[pos] != '#') pos += 1;
    }
    const scheme_and_authority = url[0..pos];

    const path_start = pos;
    while (pos < url.len && url[pos] != '?' && url[pos] != '#') pos += 1;
    const path = url[path_start..pos];

    let has_query_part: bool = false;
    let query_without_question_mark: []const u8 = "";
    if (pos < url.len && url[pos] == '?') {
        has_query_part = true;
        pos += 1;
        const q_start = pos;
        while (pos < url.len && url[pos] != '#') pos += 1;
        query_without_question_mark = url[q_start..pos];
    }

    const fragment_with_hash: []const u8 = if (pos < url.len && url[pos] == '#') url[pos..] else "";
    return ParsedUri {
        scheme_and_authority: scheme_and_authority,
        path: path,
        has_query_part: has_query_part,
        query_without_question_mark: query_without_question_mark,
        fragment_with_hash: fragment_with_hash,
    };
}

pub fn isJscSafeUrl(url: []const u8): bool {
    return !rfc3986Parse(url).has_query_part;
}

pub fn toNormalUrl(alloc: std.mem.Allocator, url_to_normalize: []const u8): ![]u8 {
    const parsed = rfc3986Parse(url_to_normalize);
    const marker_pos = std.mem.indexOf(u8, parsed.path, "//&") orelse return try alloc.dupe(u8, url_to_normalize);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, parsed.scheme_and_authority);
    try out.appendSlice(alloc, parsed.path[0..marker_pos]);
    try out.append(alloc, '?');
    try out.appendSlice(alloc, parsed.path[marker_pos + 3 ..]);
    if (parsed.query_without_question_mark.len > 0) {
        try out.append(alloc, '&');
        try out.appendSlice(alloc, parsed.query_without_question_mark);
    }
    try out.appendSlice(alloc, parsed.fragment_with_hash);
    return try out.toOwnedSlice(alloc);
}

pub fn toJscSafeUrl(alloc: std.mem.Allocator, url_to_convert: []const u8): ![]u8 {
    if (!rfc3986Parse(url_to_convert).has_query_part) return try alloc.dupe(u8, url_to_convert);
    const normalized = try toNormalUrl(alloc, url_to_convert);
    defer alloc.free(normalized);
    const parsed = rfc3986Parse(normalized);
    if (parsed.query_without_question_mark.len > 0 && (parsed.path.len == 0 || strEq(parsed.path, "/"))) {
        return JscSafeUrlError.EmptyPath;
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, parsed.scheme_and_authority);
    try out.appendSlice(alloc, parsed.path);
    if (parsed.query_without_question_mark.len > 0) {
        try out.appendSlice(alloc, "//&");
        for (ch of parsed.query_without_question_mark) {
            if (ch == '?') try out.appendSlice(alloc, "%3F") else try out.append(alloc, ch);
        }
    }
    try out.appendSlice(alloc, parsed.fragment_with_hash);
    return try out.toOwnedSlice(alloc);
}
