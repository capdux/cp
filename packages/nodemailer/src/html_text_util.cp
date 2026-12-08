// packages/nodemailer/src/html_text_util.cp
// HTML-to-plain-text fallback generator, HTML entity decoder, inline CID
// reference extractor, and email HTML sanitizer helpers.

import { trim } from "cap:ascii";

const std = @import("std");

/// Decode common named and numeric HTML entities (`&amp;`, `&lt;`, `&#39;`, `&#x27;`, etc.).
pub fn decodeHtmlEntities(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '&') {
            if (semi := std.mem.indexOfScalarPos(u8, input, i + 1, ';')) {
                if (semi - i <= 12) {
                    const ent = input[i + 1 .. semi];
                    if (std.mem.eql(u8, ent, "amp")) {
                        try out.append(alloc, '&');
                        i = semi + 1;
                        continue;
                    } else if (std.mem.eql(u8, ent, "lt")) {
                        try out.append(alloc, '<');
                        i = semi + 1;
                        continue;
                    } else if (std.mem.eql(u8, ent, "gt")) {
                        try out.append(alloc, '>');
                        i = semi + 1;
                        continue;
                    } else if (std.mem.eql(u8, ent, "quot")) {
                        try out.append(alloc, '"');
                        i = semi + 1;
                        continue;
                    } else if (std.mem.eql(u8, ent, "apos")) {
                        try out.append(alloc, '\'');
                        i = semi + 1;
                        continue;
                    } else if (std.mem.eql(u8, ent, "nbsp")) {
                        try out.append(alloc, ' ');
                        i = semi + 1;
                        continue;
                    } else if (ent.len >= 2 and ent[0] == '#') {
                        let cp_opt: u21? = null;
                        if (ent.len >= 3 and (ent[1] == 'x' or ent[1] == 'X')) {
                            cp_opt = std.fmt.parseInt(u21, ent[2..], 16) catch null;
                        } else {
                            cp_opt = std.fmt.parseInt(u21, ent[1..], 10) catch null;
                        }
                        if (cp := cp_opt) {
                            let buf: [4]u8 = undefined;
                            if (n := std.unicode.utf8Encode(cp, &buf) catch null) {
                                try out.appendSlice(alloc, buf[0..n]);
                                i = semi + 1;
                                continue;
                            }
                        }
                    }
                }
            }
        }
        try out.append(alloc, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

/// Convert an HTML email body into a readable plain-text fallback.
pub fn htmlToPlainText(alloc: std.mem.Allocator, html: []const u8): ![]u8 {
    let raw: std.ArrayList(u8) = .empty;
    defer raw.deinit(alloc);

    let i: usize = 0;
    let in_skip_tag = false;
    while (i < html.len) {
        if (html[i] == '<') {
            const gt = std.mem.indexOfScalarPos(u8, html, i + 1, '>') orelse break;
            const tag_inner = trim(html[i + 1 .. gt]);
            if (startsWithTag(tag_inner, "style") or startsWithTag(tag_inner, "script")) {
                in_skip_tag = true;
            } else if (startsWithTag(tag_inner, "/style") or startsWithTag(tag_inner, "/script")) {
                in_skip_tag = false;
            } else if (!in_skip_tag) {
                if (startsWithTag(tag_inner, "br") or startsWithTag(tag_inner, "/p") or
                    startsWithTag(tag_inner, "/div") or startsWithTag(tag_inner, "/tr") or
                    startsWithTag(tag_inner, "/h1") or startsWithTag(tag_inner, "/h2") or
                    startsWithTag(tag_inner, "/h3") or startsWithTag(tag_inner, "/li"))
                {
                    try raw.append(alloc, '\n');
                } else if (startsWithTag(tag_inner, "li")) {
                    try raw.appendSlice(alloc, "- ");
                }
            }
            i = gt + 1;
            continue;
        }
        if (!in_skip_tag) {
            try raw.append(alloc, html[i]);
        }
        i += 1;
    }

    const decoded = try decodeHtmlEntities(alloc, raw.items);
    defer alloc.free(decoded);

    // Collapse runs of horizontal spaces and excess blank lines
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let prev_space = false;
    let nl_count: usize = 0;
    for (c of decoded) {
        if (c == '\r') continue;
        if (c == '\n') {
            if (nl_count < 2) try out.append(alloc, '\n');
            nl_count += 1;
            prev_space = false;
        } else if (c == ' ' or c == '\t') {
            if (!prev_space and nl_count == 0 and out.items.len > 0) {
                try out.append(alloc, ' ');
                prev_space = true;
            }
        } else {
            try out.append(alloc, c);
            prev_space = false;
            nl_count = 0;
        }
    }
    const final_trimmed = trim(out.items);
    return try alloc.dupe(u8, final_trimmed);
}

fn startsWithTag(tag_inner: []const u8, name: []const u8): bool {
    if (tag_inner.len < name.len) return false;
    if (!std.ascii.eqlIgnoreCase(tag_inner[0..name.len], name)) return false;
    if (tag_inner.len == name.len) return true;
    const next = tag_inner[name.len];
    return next == ' ' or next == '\t' or next == '/' or next == '>';
}

/// Extract all `cid:<id>` inline image references from an HTML email body.
pub fn extractCidReferences(alloc: std.mem.Allocator, html: []const u8): !std.ArrayList([]u8) {
    let cids: std.ArrayList([]u8) = .empty;
    errdefer {
        for (c of cids.items) alloc.free(c);
        cids.deinit(alloc);
    }

    let pos: usize = 0;
    while (pos < html.len) {
        const idx = std.mem.indexOfPos(u8, html, pos, "cid:") orelse break;
        const start = idx + 4;
        let end = start;
        while (end < html.len and html[end] != '"' and html[end] != '\'' and html[end] != ' ' and html[end] != '>' and html[end] != ')') {
            end += 1;
        }
        if (end > start) {
            const cid = html[start..end];
            let dup = false;
            for (prev of cids.items) {
                if (std.mem.eql(u8, prev, cid)) {
                    dup = true;
                    break;
                }
            }
            if (!dup) try cids.append(alloc, try alloc.dupe(u8, cid));
        }
        pos = end;
    }
    return cids;
}
