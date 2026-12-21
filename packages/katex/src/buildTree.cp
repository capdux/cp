// KaTeX Tree Builder (combines HTML and MathML into .katex / .katex-display output)
// Ported from src/buildTree.ts
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { OutputType } from "./types.cp";
import { Style, DISPLAY_STYLE, TEXT_STYLE } from "./style.cp";
import { Settings } from "./settings.cp";
import { Options } from "./options.cp";
import { NodePool } from "./nodes.cp";
import { DomPool, NO_DOM } from "./domTree.cp";
import { MathMLPool, NO_MML } from "./mathMLTree.cp";
import { buildHTML } from "./buildHTML.cp";
import { buildMathML } from "./buildMathML.cp";

pub fn optionsFromSettings(settings: Settings): Options {
    const startStyle = if (settings.displayMode) DISPLAY_STYLE else TEXT_STYLE;
    return Options.init(startStyle, settings.maxSize, settings.minRuleThickness);
}

pub struct BuiltTreeMarkup {
    html: []u8,
    mathml: []u8,
    combined: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.html.len > 0) unsafe { allocator.free(_.html); }
        if (_.mathml.len > 0) unsafe { allocator.free(_.mathml); }
        if (_.combined.len > 0) unsafe { allocator.free(_.combined); }
        _.html = "";
        _.mathml = "";
        _.combined = "";
    }
}

/// Render parsed AST `tree` into full KaTeX HTML + MathML markup according to `settings`.
pub fn buildTreeMarkup(
    allocator: std.mem.Allocator,
    pool: *const NodePool,
    tree: []const u32,
    texExpression: []const u8,
    settings: Settings,
): !BuiltTreeMarkup {
    const options = optionsFromSettings(settings);

    let htmlStr: []u8 = try unsafe { allocator.alloc(u8, 0) };
    errdefer { unsafe { allocator.free(htmlStr); } }
    let mathmlStr: []u8 = try unsafe { allocator.alloc(u8, 0) };
    errdefer { unsafe { allocator.free(mathmlStr); } }

    if (settings.shouldRenderHtml()) {
        let dom = DomPool.init(allocator);
        defer dom.deinit();
        const htmlRoot = try buildHTML(pool, &dom, tree, options);
        unsafe { allocator.free(htmlStr); }
        htmlStr = try dom.toMarkup(htmlRoot, allocator);
    }

    if (settings.shouldRenderMathML()) {
        let mml = MathMLPool.init(allocator);
        defer mml.deinit();
        const mmlRoot = try buildMathML(pool, &mml, tree, texExpression, options, settings.displayMode);
        unsafe { allocator.free(mathmlStr); }
        mathmlStr = try mml.toMarkup(mmlRoot, allocator);
    }

    let out = OwnedBytes.init(allocator);

    if (settings.displayMode) {
        if (settings.fleqn) {
            try out.appendSlice("<span class=\"katex-display fleqn\">");
        } else {
            try out.appendSlice("<span class=\"katex-display\">");
        }
    }

    if (settings.output == .mathml) {
        try out.appendSlice("<span class=\"katex\">");
        try out.appendSlice(mathmlStr);
        try out.appendSlice("</span>");
    } else if (settings.output == .html) {
        try out.appendSlice("<span class=\"katex\">");
        try out.appendSlice(htmlStr);
        try out.appendSlice("</span>");
    } else {
        try out.appendSlice("<span class=\"katex\"><span class=\"katex-mathml\">");
        try out.appendSlice(mathmlStr);
        try out.appendSlice("</span>");
        try out.appendSlice(htmlStr);
        try out.appendSlice("</span>");
    }

    if (settings.displayMode) {
        try out.appendSlice("</span>");
    }

    const combined = try out.toOwnedSlice();
    return BuiltTreeMarkup{
        html: htmlStr,
        mathml: mathmlStr,
        combined: combined,
    };
}
