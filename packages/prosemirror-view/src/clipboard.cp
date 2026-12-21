const std = @import("std");
import { OwnedBytes } from "cap:col";

import { EditorState, docTextSlice, selectionFrom, selectionTo } from "prosemirror-state";

pub const SliceMeta = struct {
    pub openStart: usize = 0,
    pub openEnd: usize = 0,
    pub contextLen: usize = 0,
};

pub const SerializedClipboard = struct {
    pub html: []u8,
    pub text: []u8,
    pub sliceMeta: SliceMeta,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.html); }
        unsafe { alloc.free(_.text); }
    }
};

pub const ParsedClipboard = struct {
    pub text: []u8,
    pub openStart: usize,
    pub openEnd: usize,
    pub fromProseMirror: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.text); }
    }
};

pub fn escapeHtmlAlloc(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    for (c of input) {
        switch (c) {
            '&' => try out.appendSlice(alloc, "&amp;"),
            '<' => try out.appendSlice(alloc, "&lt;"),
            '>' => try out.appendSlice(alloc, "&gt;"),
            '"' => try out.appendSlice(alloc, "&quot;"),
            '\'' => try out.appendSlice(alloc, "&#39;"),
            else => try out.append(alloc, c),
        }
    }
    return try out.toOwnedSlice(alloc);
}

pub fn unescapeHtmlAlloc(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '&') {
            if (std.mem.startsWith(u8, input[i..], "&amp;")) {
                try out.append(alloc, '&');
                i += 5;
                continue;
            }
            if (std.mem.startsWith(u8, input[i..], "&lt;")) {
                try out.append(alloc, '<');
                i += 4;
                continue;
            }
            if (std.mem.startsWith(u8, input[i..], "&gt;")) {
                try out.append(alloc, '>');
                i += 4;
                continue;
            }
            if (std.mem.startsWith(u8, input[i..], "&quot;")) {
                try out.append(alloc, '"');
                i += 6;
                continue;
            }
            if (std.mem.startsWith(u8, input[i..], "&#39;")) {
                try out.append(alloc, '\'');
                i += 5;
                continue;
            }
            if (std.mem.startsWith(u8, input[i..], "&nbsp;")) {
                try out.append(alloc, ' ');
                i += 6;
                continue;
            }
        }
        try out.append(alloc, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn formatSliceAttribute(alloc: std.mem.Allocator, openStart: usize, openEnd: usize): ![]u8 {
    return std.fmt.allocPrint(alloc, "{d} {d} []", .{ openStart, openEnd });
}

pub fn parseSliceAttribute(attr: []const u8): SliceMeta? {
    const trimmed = std.mem.trim(u8, attr, " \t\n\r");
    let it = std.mem.tokenizeScalar(u8, trimmed, ' ');
    const s1 = it.next() ?? return null;
    const s2 = it.next() ?? return null;
    const openStart = std.fmt.parseInt(usize, s1, 10) catch return null;
    const openEnd = std.fmt.parseInt(usize, s2, 10) catch return null;
    return SliceMeta{
        openStart: openStart,
        openEnd: openEnd,
        contextLen: 0,
    };
}

/// Serializes the selected range of `state.doc` into HTML (with `data-pm-slice`)
/// and plain text for clipboard copy/cut operations.
pub fn serializeForClipboard(
    alloc: std.mem.Allocator,
    state: *const EditorState,
    openStart: usize,
    openEnd: usize,
): !SerializedClipboard {
    const fullText = docTextSlice(&state.doc);
    const startPos = @min(selectionFrom(state.selection), fullText.len);
    const to = @min(selectionTo(state.selection), fullText.len);
    const selected = fullText[startPos..to];

    const escaped = try escapeHtmlAlloc(alloc, selected);
    defer { unsafe { alloc.free(escaped); } }
    const sliceAttr = try formatSliceAttribute(alloc, openStart, openEnd);
    defer { unsafe { alloc.free(sliceAttr); } }

    const html = try std.fmt.allocPrint(alloc, "<p data-pm-slice=\"{s}\">{s}</p>", .{ sliceAttr, escaped });
    errdefer { unsafe { alloc.free(html); } }
    const plain = try unsafe { alloc.dupe(u8, selected) };

    return SerializedClipboard{
        html: html,
        text: plain,
        sliceMeta: SliceMeta{ openStart: openStart, openEnd: openEnd, contextLen: 0 },
    };
}

/// Strips HTML tags and decodes entities to extract clean text from clipboard HTML,
/// while detecting `data-pm-slice` metadata when pasted from ProseMirror.
pub fn parseFromClipboard(
    alloc: std.mem.Allocator,
    plainText: []const u8,
    html: []const u8,
    preferPlainText: bool,
): !ParsedClipboard {
    if (preferPlainText || html.len == 0) {
        const normalized = try normalizeNewlinesAlloc(alloc, plainText);
        return ParsedClipboard{
            text: normalized,
            openStart: 0,
            openEnd: 0,
            fromProseMirror: false,
        };
    }

    let openStart: usize = 0;
    let openEnd: usize = 0;
    let fromPM = false;

    const marker = "data-pm-slice=\"";
    if (mIdx := std.mem.indexOf(u8, html, marker)) {
        const startVal = mIdx + marker.len;
        if (endRel := std.mem.indexOfScalar(u8, html[startVal..], '"')) {
            if (sliceMeta := parseSliceAttribute(html[startVal..(startVal + endRel)])) {
                openStart = sliceMeta.openStart;
                openEnd = sliceMeta.openEnd;
                fromPM = true;
            }
        }
    }

    // Strip HTML tags & <meta> / comments
    let stripped = std.ArrayListUnmanaged(u8).empty;
    defer stripped.deinit(alloc);

    let i: usize = 0;
    let inTag = false;
    while (i < html.len) : (i += 1) {
        const c = html[i];
        if (c == '<') {
            inTag = true;
            continue;
        }
        if (c == '>') {
            inTag = false;
            continue;
        }
        if (!inTag) {
            try stripped.append(alloc, c);
        }
    }

    const decoded = try unescapeHtmlAlloc(alloc, stripped.items);
    defer { unsafe { alloc.free(decoded); } }
    const normalized = try normalizeNewlinesAlloc(alloc, decoded);

    return ParsedClipboard{
        text: normalized,
        openStart: openStart,
        openEnd: openEnd,
        fromProseMirror: fromPM,
    };
}

pub fn normalizeNewlinesAlloc(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\r') {
            try out.appendByte('\n');
            if (i + 1 < input.len && input[i + 1] == '\n') {
                i += 2;
            } else {
                i += 1;
            }
        } else {
            try out.appendByte(input[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice();
}
