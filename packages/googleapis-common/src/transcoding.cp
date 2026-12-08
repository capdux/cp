// googleapis-common/src/transcoding.cp — RFC 3986 encoding, URI template wildcards, headers & User-Agent
const std = @import("std");
import { eqIgnoreCase, strEq } from "cap:ascii";
import { HeaderEntry, ParamEntry, UserAgentDirective } from "./schema.cp";

const HEX_UPPER = "0123456789ABCDEF";

fn isRfc3986Unreserved(c: u8): bool {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    return c == '-' || c == '_' || c == '.' || c == '~';
}

// Percent-encodes strictly per RFC 3986 (including !, ', (, ), *, and /).
pub fn encodeWithSlashes(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of input) {
        if (isRfc3986Unreserved(c)) {
            try out.append(allocator, c);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, HEX_UPPER[(c >> 4) & 0x0f]);
            try out.append(allocator, HEX_UPPER[c & 0x0f]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

// Percent-encodes per RFC 3986 while preserving '/'.
pub fn encodeWithoutSlashes(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of input) {
        if (isRfc3986Unreserved(c) || c == '/') {
            try out.append(allocator, c);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, HEX_UPPER[(c >> 4) & 0x0f]);
            try out.append(allocator, HEX_UPPER[c & 0x0f]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub enum WildcardKind {
    SingleSegment, // * (e.g. {databaseId})
    MultiSegment,  // ** (e.g. {+parent})
}

pub struct TemplateWildcard {
    pub name: []u8,
    pub kind: WildcardKind,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.name);
    }
}

// Extracts template parameters and their wildcard types ('*' vs '**') from a URI template.
pub fn extractWildcards(allocator: std.mem.Allocator, url_template: []const u8): ![]TemplateWildcard {
    let out: std.ArrayList(TemplateWildcard) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < out.items.len) {
            out.items[i].deinit(allocator);
            i += 1;
        }
        out.deinit(allocator);
    }

    let pos: usize = 0;
    while (pos < url_template.len) {
        if (url_template[pos] == '{') {
            const close = std.mem.indexOfScalarPos(u8, url_template, pos + 1, '}') orelse return error.InvalidUrlTemplate;
            const inner = url_template[pos + 1 .. close];
            if (inner.len > 0) {
                let kind: WildcardKind = .SingleSegment;
                let name_slice = inner;
                if (inner[0] == '+') {
                    kind = .MultiSegment;
                    name_slice = inner[1..];
                } else if (inner[0] == '/') {
                    kind = .MultiSegment;
                    name_slice = inner[1..];
                }
                if (name_slice.len > 0) {
                    try out.append(allocator, TemplateWildcard{
                        name: try allocator.dupe(u8, name_slice),
                        kind: kind,
                    });
                }
            }
            pos = close + 1;
        } else {
            pos += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn findParamValue(params: []const ParamEntry, key: []const u8): ([]const u8)? {
    for (p of params) {
        if (strEq(p.key, key)) return p.value;
    }
    return null;
}

// Expands RFC 6570 URI template with Google API transcoding rules:
// `{param}` encodes slashes; `{+param}` preserves slashes; `{/param}` prefixes '/'.
pub fn expandUrlTemplate(
    allocator: std.mem.Allocator,
    url_template: []const u8,
    params: []const ParamEntry,
): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let pos: usize = 0;
    while (pos < url_template.len) {
        if (url_template[pos] == '{') {
            const close = std.mem.indexOfScalarPos(u8, url_template, pos + 1, '}') orelse return error.InvalidUrlTemplate;
            const inner = url_template[pos + 1 .. close];
            if (inner.len > 0) {
                let is_reserved = false;
                let is_slash_prefix = false;
                let name_slice = inner;
                if (inner[0] == '+') {
                    is_reserved = true;
                    name_slice = inner[1..];
                } else if (inner[0] == '/') {
                    is_slash_prefix = true;
                    name_slice = inner[1..];
                }
                if (val := findParamValue(params, name_slice)) {
                    if (is_slash_prefix) try out.append(allocator, '/');
                    const enc = if (is_reserved) try encodeWithoutSlashes(allocator, val) else try encodeWithSlashes(allocator, val);
                    defer allocator.free(enc);
                    try out.appendSlice(allocator, enc);
                }
            }
            pos = close + 1;
        } else {
            try out.append(allocator, url_template[pos]);
            pos += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn serializeQueryParams(
    allocator: std.mem.Allocator,
    params: []const ParamEntry,
    exclude_keys: []const []const u8,
): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let first = true;
    for (p of params) {
        let excluded = false;
        for (ex of exclude_keys) {
            if (strEq(p.key, ex)) {
                excluded = true;
                break;
            }
        }
        if (excluded) continue;
        if (!first) try out.append(allocator, '&');
        const ek = try encodeWithSlashes(allocator, p.key);
        defer allocator.free(ek);
        const ev = try encodeWithSlashes(allocator, p.value);
        defer allocator.free(ev);
        try out.appendSlice(allocator, ek);
        try out.append(allocator, '=');
        try out.appendSlice(allocator, ev);
        first = false;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn headersToClassicHeaders(allocator: std.mem.Allocator, headers: []const HeaderEntry): !std.ArrayList(HeaderEntry) {
    let out: std.ArrayList(HeaderEntry) = .empty;
    errdefer {
        for (h of out.items) {
            allocator.free(h.name);
            allocator.free(h.value);
        }
        out.deinit(allocator);
    }
    for (h of headers) {
        let replaced = false;
        for (*existing of out.items) {
            if (eqIgnoreCase(existing.name, h.name)) {
                allocator.free(existing.value);
                existing.value = try allocator.dupe(u8, h.value);
                replaced = true;
                break;
            }
        }
        if (!replaced) {
            try out.append(allocator, HeaderEntry{
                name: try allocator.dupe(u8, h.name),
                value: try allocator.dupe(u8, h.value),
            });
        }
    }
    return out;
}

pub fn formatUserAgent(allocator: std.mem.Allocator, directives: []const UserAgentDirective): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let idx: usize = 0;
    while (idx < directives.len) {
        const d = directives[idx];
        if (idx > 0) try out.append(allocator, ' ');
        try out.appendSlice(allocator, d.product);
        try out.append(allocator, '/');
        try out.appendSlice(allocator, d.version);
        if (c := d.comment) {
            try out.appendSlice(allocator, " (");
            try out.appendSlice(allocator, c);
            try out.append(allocator, ')');
        }
        idx += 1;
    }
    return try out.toOwnedSlice(allocator);
}
