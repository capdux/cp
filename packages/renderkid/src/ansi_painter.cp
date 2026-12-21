// ANSI color painter and escape-sequence stripper for renderkid@3.0.0
// (port of lib/AnsiPainter.js + lib/ansiPainter/styles.js + lib/ansiPainter/tags.js)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq, isDigit } from "cap:ascii";
import { DomNodeType } from "dom-converter";
import { RkNode, stringToDom, replaceAll } from "./tools.cp";

pub const AnsiPainterError = error{
    UnknownColor,
    UnknownBgColor,
    UnknownTag,
    OutOfMemory,
};

struct ColorCodeEntry {
    name: []const u8,
    code: u8,
}

const FG_CODES: [17]ColorCodeEntry = [
    ColorCodeEntry{ name: "none", code: 0 },
    ColorCodeEntry{ name: "black", code: 30 },
    ColorCodeEntry{ name: "red", code: 31 },
    ColorCodeEntry{ name: "green", code: 32 },
    ColorCodeEntry{ name: "yellow", code: 33 },
    ColorCodeEntry{ name: "blue", code: 34 },
    ColorCodeEntry{ name: "magenta", code: 35 },
    ColorCodeEntry{ name: "cyan", code: 36 },
    ColorCodeEntry{ name: "white", code: 37 },
    ColorCodeEntry{ name: "grey", code: 90 },
    ColorCodeEntry{ name: "bright-red", code: 91 },
    ColorCodeEntry{ name: "bright-green", code: 92 },
    ColorCodeEntry{ name: "bright-yellow", code: 93 },
    ColorCodeEntry{ name: "bright-blue", code: 94 },
    ColorCodeEntry{ name: "bright-magenta", code: 95 },
    ColorCodeEntry{ name: "bright-cyan", code: 96 },
    ColorCodeEntry{ name: "bright-white", code: 97 },
];

const BG_CODES: [16]ColorCodeEntry = [
    ColorCodeEntry{ name: "black", code: 40 },
    ColorCodeEntry{ name: "red", code: 41 },
    ColorCodeEntry{ name: "green", code: 42 },
    ColorCodeEntry{ name: "yellow", code: 43 },
    ColorCodeEntry{ name: "blue", code: 44 },
    ColorCodeEntry{ name: "magenta", code: 45 },
    ColorCodeEntry{ name: "cyan", code: 46 },
    ColorCodeEntry{ name: "white", code: 47 },
    ColorCodeEntry{ name: "grey", code: 100 },
    ColorCodeEntry{ name: "bright-red", code: 101 },
    ColorCodeEntry{ name: "bright-green", code: 102 },
    ColorCodeEntry{ name: "bright-yellow", code: 103 },
    ColorCodeEntry{ name: "bright-blue", code: 104 },
    ColorCodeEntry{ name: "bright-magenta", code: 105 },
    ColorCodeEntry{ name: "bright-cyan", code: 106 },
    ColorCodeEntry{ name: "bright-white", code: 107 },
];

pub fn lookupFgCode(name: []const u8): u8? {
    for (i of 0..FG_CODES.len) {
        if (strEq(FG_CODES[i].name, name)) return FG_CODES[i].code;
    }
    return null;
}

pub fn lookupBgCode(name: []const u8): u8? {
    for (i of 0..BG_CODES.len) {
        if (strEq(BG_CODES[i].name, name)) return BG_CODES[i].code;
    }
    return null;
}

pub fn isValidColorName(name: []const u8): bool {
    return lookupFgCode(name) != null;
}

pub fn ansiColorSeq(alloc: std.mem.Allocator, name: []const u8): ![]u8 {
    if (strEq(name, "none")) return unsafe { alloc.dupe(u8, "") };
    const code = lookupFgCode(name) orelse return error.UnknownColor;
    return std.fmt.allocPrint(alloc, "\x1b[{d}m", .{ code });
}

pub fn ansiBgSeq(alloc: std.mem.Allocator, name: []const u8): ![]u8 {
    if (strEq(name, "none")) return unsafe { alloc.dupe(u8, "") };
    const code = lookupBgCode(name) orelse return error.UnknownBgColor;
    return std.fmt.allocPrint(alloc, "\x1b[{d}m", .{ code });
}

pub fn ansiResetSeq(): []const u8 {
    return "\x1b[0m";
}

pub struct PaintStyle {
    color: []const u8 = "none",
    bg: []const u8 = "none",
}

pub struct TagStyle {
    color: []const u8 = "inherit",
    bg: []const u8 = "inherit",
}

/// Resolve an AnsiPainter tag name (`none`, `red`, `color-red`, `bg-blue`, `bg-none`, `color-none`).
pub fn resolveTagStyle(name: []const u8): !TagStyle {
    if (strEq(name, "none")) return TagStyle{ color: "none", bg: "none" };
    if (strEq(name, "bg-none")) return TagStyle{ color: "inherit", bg: "none" };
    if (strEq(name, "color-none")) return TagStyle{ color: "none", bg: "inherit" };

    if (std.mem.startsWith(u8, name, "color-")) {
        const c = name[6..];
        if (isValidColorName(c)) return TagStyle{ color: c, bg: "inherit" };
        return error.UnknownTag;
    }
    if (std.mem.startsWith(u8, name, "bg-")) {
        const c = name[3..];
        if (lookupBgCode(c) != null) return TagStyle{ color: "inherit", bg: c };
        return error.UnknownTag;
    }
    if (isValidColorName(name)) {
        return TagStyle{ color: name, bg: "inherit" };
    }
    return error.UnknownTag;
}

fn mixPaintStyle(parent: PaintStyle, tag: TagStyle): PaintStyle {
    return PaintStyle{
        color: if (strEq(tag.color, "inherit")) parent.color else tag.color,
        bg: if (strEq(tag.bg, "inherit")) parent.bg else tag.bg,
    };
}

fn renderPaintNode(
    alloc: std.mem.Allocator,
    node: *const RkNode,
    parent_style: PaintStyle,
    out: *std.ArrayList(u8),
): !void {
    if (node.node_type == .Text) {
        if (node.data.len == 0) return;
        const fg = try ansiColorSeq(alloc, parent_style.color);
        defer { unsafe { alloc.free(fg); } }
        const bg = try ansiBgSeq(alloc, parent_style.bg);
        defer { unsafe { alloc.free(bg); } }
        try out.appendSlice(alloc, fg);
        try out.appendSlice(alloc, bg);
        try out.appendSlice(alloc, node.data);
        try out.appendSlice(alloc, ansiResetSeq());
        return;
    }

    const tag_style = try resolveTagStyle(node.name);
    const current = mixPaintStyle(parent_style, tag_style);
    for (i of 0..node.children.items.len) {
        try renderPaintNode(alloc, node.children.items[i], current, out);
    }
}

fn replaceSpecialEntities(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    const s1 = try replaceAll(alloc, input, "&sp;", " ");
    defer { unsafe { alloc.free(s1); } }
    const s2 = try replaceAll(alloc, s1, "&lt;", "<");
    defer { unsafe { alloc.free(s2); } }
    const s3 = try replaceAll(alloc, s2, "&gt;", ">");
    defer { unsafe { alloc.free(s3); } }
    const s4 = try replaceAll(alloc, s3, "&quot;", "\"");
    defer { unsafe { alloc.free(s4); } }
    return replaceAll(alloc, s4, "&amp;", "&");
}

/// Paint RenderKid color-tag markup (e.g. `<red>hello <bg-blue>world</bg-blue></red>`) into ANSI escape codes.
pub fn paint(alloc: std.mem.Allocator, markup: []const u8): ![]u8 {
    let wrapped = OwnedBytes.init(alloc);
    try wrapped.appendSlice("<none>");
    try wrapped.appendSlice(markup);
    try wrapped.appendSlice("</none>");

    let root = try stringToDom(alloc, wrapped.items);
    defer {
        root.deinit(alloc);
        unsafe { alloc.destroy(root); }
    }

    let raw = std.ArrayList(u8).empty;
    defer raw.deinit(alloc);
    const base = PaintStyle{ color: "none", bg: "none" };
    for (i of 0..root.children.items.len) {
        try renderPaintNode(alloc, root.children.items[i], base, &raw);
    }
    return replaceSpecialEntities(alloc, raw.items);
}

/// Strip ANSI CSI SGR escape sequences (`\x1b[...m`) from a string.
pub fn stripAnsi(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == 0x1B and i + 1 < s.len and s[i + 1] == '[') {
            let j = i + 2;
            while (j < s.len and (isDigit(s[j]) or s[j] == ';')) j += 1;
            if (j < s.len and s[j] == 'm') {
                i = j + 1;
                continue;
            }
        }
        try out.appendByte(s[i]);
        i += 1;
    }
    return out.toOwnedSlice();
}
