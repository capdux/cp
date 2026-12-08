// KaTeX CSS Classes, Font-Face Metadata & Style Helpers
const std = @import("std");
import { hyphenate } from "./utils.cp";

pub struct FontFaceInfo {
    name: []const u8,
    cssFamily: []const u8,
    weight: []const u8,
    style: []const u8,
}

pub const KATEX_FONTS: [20]FontFaceInfo = [
    FontFaceInfo{ name: "AMS-Regular", cssFamily: "KaTeX_AMS", weight: "normal", style: "normal" },
    FontFaceInfo{ name: "Caligraphic-Regular", cssFamily: "KaTeX_Caligraphic", weight: "normal", style: "normal" },
    FontFaceInfo{ name: "Caligraphic-Bold", cssFamily: "KaTeX_Caligraphic", weight: "bold", style: "normal" },
    FontFaceInfo{ name: "Fraktur-Regular", cssFamily: "KaTeX_Fraktur", weight: "normal", style: "normal" },
    FontFaceInfo{ name: "Fraktur-Bold", cssFamily: "KaTeX_Fraktur", weight: "bold", style: "normal" },
    FontFaceInfo{ name: "Main-Regular", cssFamily: "KaTeX_Main", weight: "normal", style: "normal" },
    FontFaceInfo{ name: "Main-Bold", cssFamily: "KaTeX_Main", weight: "bold", style: "normal" },
    FontFaceInfo{ name: "Main-Italic", cssFamily: "KaTeX_Main", weight: "normal", style: "italic" },
    FontFaceInfo{ name: "Main-BoldItalic", cssFamily: "KaTeX_Main", weight: "bold", style: "italic" },
    FontFaceInfo{ name: "Math-Italic", cssFamily: "KaTeX_Math", weight: "normal", style: "italic" },
    FontFaceInfo{ name: "Math-BoldItalic", cssFamily: "KaTeX_Math", weight: "bold", style: "italic" },
    FontFaceInfo{ name: "SansSerif-Regular", cssFamily: "KaTeX_SansSerif", weight: "normal", style: "normal" },
    FontFaceInfo{ name: "SansSerif-Bold", cssFamily: "KaTeX_SansSerif", weight: "bold", style: "normal" },
    FontFaceInfo{ name: "SansSerif-Italic", cssFamily: "KaTeX_SansSerif", weight: "normal", style: "italic" },
    FontFaceInfo{ name: "Script-Regular", cssFamily: "KaTeX_Script", weight: "normal", style: "normal" },
    FontFaceInfo{ name: "Size1-Regular", cssFamily: "KaTeX_Size1", weight: "normal", style: "normal" },
    FontFaceInfo{ name: "Size2-Regular", cssFamily: "KaTeX_Size2", weight: "normal", style: "normal" },
    FontFaceInfo{ name: "Size3-Regular", cssFamily: "KaTeX_Size3", weight: "normal", style: "normal" },
    FontFaceInfo{ name: "Size4-Regular", cssFamily: "KaTeX_Size4", weight: "normal", style: "normal" },
    FontFaceInfo{ name: "Typewriter-Regular", cssFamily: "KaTeX_Typewriter", weight: "normal", style: "normal" },
];

pub fn lookupFontFace(fontName: []const u8): FontFaceInfo? {
    for (f of KATEX_FONTS) {
        if (std.mem.eql(u8, f.name, fontName)) return f;
    }
    return null;
}

pub struct StylePair {
    prop: []const u8,
    val: []const u8,
}

pub struct CssStyleBuilder {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(StylePair) = std.ArrayListUnmanaged(StylePair).empty,

    pub static fn init(allocator: std.mem.Allocator): CssStyleBuilder {
        return CssStyleBuilder{ allocator: allocator };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    pub fn set(*_, prop: []const u8, val: []const u8): !void {
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.prop, prop)) {
                e.val = val;
                return;
            }
        }
        try _.entries.append(_.allocator, StylePair{ prop: prop, val: val });
    }

    pub fn get(prop: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.prop, prop)) return e.val;
        }
        return null;
    }

    pub fn formatCss(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (i > 0) try out.append(allocator, ';');
            const hy = try hyphenate(allocator, _.entries.items[i].prop);
            defer allocator.free(hy);
            try out.appendSlice(allocator, hy);
            try out.append(allocator, ':');
            try out.appendSlice(allocator, _.entries.items[i].val);
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }
}
