import { MultiToken, MultiTokenKind } from "./parser.cp";
import { CustomScheme, eqAsciiIgnoreCase } from "./tlds.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct LinkifyOptions {
    default_protocol: []const u8 = "http",
    class_name: []const u8 = "",
    rel: []const u8 = "",
    target: []const u8 = "",
    nl2br: bool = false,
    truncate: usize = 0,
    validate_url: bool = true,
    validate_email: bool = true,
    custom_schemes: []const CustomScheme = &.{},
}

pub struct LinkMatch {
    kind: MultiTokenKind,
    value: []const u8,
    href: []u8,
    is_link: bool,
    start: usize,
    end: usize,
}

pub fn tokenKindName(kind: MultiTokenKind): []const u8 {
    if (kind == .url) return "url";
    if (kind == .email) return "email";
    if (kind == .nl) return "nl";
    return "text";
}

pub fn parseKindFilter(name: []const u8): MultiTokenKind? {
    if (eqAsciiIgnoreCase(name, "url")) return .url;
    if (eqAsciiIgnoreCase(name, "email")) return .email;
    if (eqAsciiIgnoreCase(name, "text")) return .text;
    if (eqAsciiIgnoreCase(name, "nl")) return .nl;
    return null;
}

pub fn formatHref(alloc: std.mem.Allocator, tok: MultiToken, opts: LinkifyOptions): ![]u8 {
    if (tok.kind == .email) {
        if (tok.has_scheme) {
            return unsafe { alloc.dupe(u8, tok.value) };
        }
        let out: std.ArrayList(u8) = .empty;
        try out.appendSlice(alloc, "mailto:");
        try out.appendSlice(alloc, tok.value);
        return out.toOwnedSlice(alloc);
    }
    if (tok.kind == .url) {
        if (tok.has_scheme) {
            return unsafe { alloc.dupe(u8, tok.value) };
        }
        let out: std.ArrayList(u8) = .empty;
        try out.appendSlice(alloc, opts.default_protocol);
        try out.appendSlice(alloc, "://");
        try out.appendSlice(alloc, tok.value);
        return out.toOwnedSlice(alloc);
    }
    return unsafe { alloc.dupe(u8, tok.value) };
}

pub fn formatDisplayValue(alloc: std.mem.Allocator, value: []const u8, truncate: usize): ![]u8 {
    if (truncate > 0 && value.len > truncate) {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice(value[0..truncate]);
        try out.appendSlice("…");
        return out.toOwnedSlice();
    }
    return unsafe { alloc.dupe(u8, value) };
}

pub fn appendHtmlEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8): !void {
    for (ch of text) {
        if (ch == '&') {
            try out.appendSlice(alloc, "&amp;");
        } else if (ch == '<') {
            try out.appendSlice(alloc, "&lt;");
        } else if (ch == '>') {
            try out.appendSlice(alloc, "&gt;");
        } else if (ch == '"') {
            try out.appendSlice(alloc, "&quot;");
        } else {
            try out.append(alloc, ch);
        }
    }
}

pub fn renderAnchorTag(alloc: std.mem.Allocator, out: *std.ArrayList(u8), tok: MultiToken, opts: LinkifyOptions): !void {
    const href = try formatHref(alloc, tok, opts);
    defer { unsafe { alloc.free(href); } }
    const display = try formatDisplayValue(alloc, tok.value, opts.truncate);
    defer { unsafe { alloc.free(display); } }

    try out.appendSlice(alloc, "<a href=\"");
    try appendHtmlEscaped(alloc, out, href);
    try out.append(alloc, '"');
    if (opts.class_name.len > 0) {
        try out.appendSlice(alloc, " class=\"");
        try appendHtmlEscaped(alloc, out, opts.class_name);
        try out.append(alloc, '"');
    }
    if (opts.target.len > 0) {
        try out.appendSlice(alloc, " target=\"");
        try appendHtmlEscaped(alloc, out, opts.target);
        try out.append(alloc, '"');
    }
    if (opts.rel.len > 0) {
        try out.appendSlice(alloc, " rel=\"");
        try appendHtmlEscaped(alloc, out, opts.rel);
        try out.append(alloc, '"');
    }
    try out.append(alloc, '>');
    try appendHtmlEscaped(alloc, out, display);
    try out.appendSlice(alloc, "</a>");
}

pub fn shouldLinkifyToken(tok: MultiToken, opts: LinkifyOptions): bool {
    if (!tok.is_link) return false;
    if (tok.kind == .url) return opts.validate_url;
    if (tok.kind == .email) return opts.validate_email;
    return false;
}
