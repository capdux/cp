// KaTeX Delimiter Sizing & Radical (sqrt) Image Builder
// Ported from src/delimiter.ts
const std = @import("std");
import { Mode } from "./types.cp";
import { Options } from "./options.cp";
import { Style, TEXT_STYLE } from "./style.cp";
import { DomPool, NO_DOM } from "./domTree.cp";
import { getCharacterMetrics } from "./fontMetrics.cp";
import { getSymbol } from "./symbols.cp";
import { sqrtPath, H_LINE_PAD } from "./svgGeometry.cp";
import { maxF64 } from "./utils.cp";

const EMPTY_U32: [0]u32 = [];
const EMPTY_STRS: [0][]const u8 = [];

// Maximum heights (in em) for delimiter sizes 0 (normal), 1 (\big), 2 (\Big), 3 (\bigg), 4 (\Bigg)
pub const SIZE_TO_MAX_HEIGHT: [5]f64 = [0.0, 1.2, 1.8, 2.4, 3.0];

pub const DELIM_SIZE_CLASSES: [5][]const u8 = [
    "",
    "delimsizing size1",
    "delimsizing size2",
    "delimsizing size3",
    "delimsizing size4",
];

pub const DELIM_SIZE_FONTS: [5][]const u8 = [
    "Main-Regular",
    "Size1-Regular",
    "Size2-Regular",
    "Size3-Regular",
    "Size4-Regular",
];

/// Map a TeX delimiter command to its canonical Unicode glyph.
pub fn delimiterGlyph(delim: []const u8): []const u8 {
    if (std.mem.eql(u8, delim, ".")) return "";
    if (std.mem.eql(u8, delim, "\\{") || std.mem.eql(u8, delim, "\\lbrace")) return "{";
    if (std.mem.eql(u8, delim, "\\}") || std.mem.eql(u8, delim, "\\rbrace")) return "}";
    if (std.mem.eql(u8, delim, "\\lbrack")) return "[";
    if (std.mem.eql(u8, delim, "\\rbrack")) return "]";
    if (std.mem.eql(u8, delim, "\\vert") || std.mem.eql(u8, delim, "\\lvert") || std.mem.eql(u8, delim, "\\rvert")) return "|";
    if (std.mem.eql(u8, delim, "\\|") || std.mem.eql(u8, delim, "\\Vert") || std.mem.eql(u8, delim, "\\lVert") || std.mem.eql(u8, delim, "\\rVert")) return "\xe2\x80\x96";
    if (std.mem.eql(u8, delim, "\\langle") || std.mem.eql(u8, delim, "<") || std.mem.eql(u8, delim, "\\lt")) return "\xe2\x9f\xa8";
    if (std.mem.eql(u8, delim, "\\rangle") || std.mem.eql(u8, delim, ">") || std.mem.eql(u8, delim, "\\gt")) return "\xe2\x9f\xa9";
    if (std.mem.eql(u8, delim, "\\lfloor")) return "\xe2\x8c\x8a";
    if (std.mem.eql(u8, delim, "\\rfloor")) return "\xe2\x8c\x8b";
    if (std.mem.eql(u8, delim, "\\lceil")) return "\xe2\x8c\x88";
    if (std.mem.eql(u8, delim, "\\rceil")) return "\xe2\x8c\x89";
    if (std.mem.eql(u8, delim, "\\backslash")) return "\\";
    if (std.mem.eql(u8, delim, "\\uparrow")) return "\xe2\x86\x91";
    if (std.mem.eql(u8, delim, "\\downarrow")) return "\xe2\x86\x93";
    if (std.mem.eql(u8, delim, "\\updownarrow")) return "\xe2\x86\x95";
    if (std.mem.eql(u8, delim, "\\Uparrow")) return "\xe2\x87\x91";
    if (std.mem.eql(u8, delim, "\\Downarrow")) return "\xe2\x87\x93";
    if (std.mem.eql(u8, delim, "\\Updownarrow")) return "\xe2\x87\x95";
    if (sym := getSymbol(.math, delim)) {
        return sym.displayText();
    }
    return delim;
}

/// Build a small (non-stretched) delimiter symbol span.
pub fn makeSmallDelim(
    dom: *DomPool,
    delim: []const u8,
    style: Style,
    center: bool,
    options: Options,
    mode: Mode,
    mclass: []const u8,
): !u32 {
    * = style;
    const glyph = delimiterGlyph(delim);
    if (glyph.len == 0) {
        const emptyClasses: [1][]const u8 = ["nulldelimiter"];
        return try dom.makeSpan(&emptyClasses, &EMPTY_U32);
    }
    const metrics = getCharacterMetrics(glyph, "Main-Regular", mode);
    const h = if (m := metrics) m.height else 0.75;
    const d = if (m := metrics) m.depth else 0.25;
    const w = if (m := metrics) m.width else 0.389;
    const it = if (m := metrics) m.italic else 0.0;
    const sk = if (m := metrics) m.skew else 0.0;

    const symClasses: [1][]const u8 = [mclass];
    const symId = try dom.makeSymbol(glyph, h, d, it, sk, w, &symClasses);
    if (center) {
        const axis = options.fontMetrics().axisHeight;
        const shift = (h - d) / 2.0 - axis;
        if (shift != 0.0) {
            const topStr = try dom.makeEmStr(shift);
            try dom.setStyle(symId, "top", topStr);
        }
    }
    return symId;
}

/// Build a fixed-size delimiter (`\big`, `\Big`, `\bigg`, `\Bigg`, size = 1..4).
pub fn sizedDelim(
    dom: *DomPool,
    delim: []const u8,
    size: u8,
    options: Options,
    mode: Mode,
    mclass: []const u8,
): !u32 {
    const glyph = delimiterGlyph(delim);
    if (glyph.len == 0) {
        const emptyClasses: [1][]const u8 = ["nulldelimiter"];
        return try dom.makeSpan(&emptyClasses, &EMPTY_U32);
    }
    const clampedSize: usize = if (size < 1) 1 else if (size > 4) 4 else @intCast(size);
    const fontName = DELIM_SIZE_FONTS[clampedSize];
    const metrics = getCharacterMetrics(glyph, fontName, mode) orelse getCharacterMetrics(glyph, "Main-Regular", mode);
    const h = if (m := metrics) m.height else SIZE_TO_MAX_HEIGHT[clampedSize] * 0.7;
    const d = if (m := metrics) m.depth else SIZE_TO_MAX_HEIGHT[clampedSize] * 0.3;
    const w = if (m := metrics) m.width else 0.45;

    const symId = try dom.makeSymbol(glyph, h, d, 0.0, 0.0, w, &EMPTY_STRS);
    const sizeCls = switch (clampedSize) {
        1 => "size1",
        2 => "size2",
        3 => "size3",
        else => "size4",
    };
    const innerClasses: [2][]const u8 = ["delimsizing", sizeCls];
    const innerKids: [1]u32 = [symId];
    const innerId = try dom.makeSpan(&innerClasses, &innerKids);
    dom.getMut(innerId).height = h;
    dom.getMut(innerId).depth = d;
    dom.getMut(innerId).maxFontSize = options.sizeMultiplier;

    const outerClasses: [1][]const u8 = [mclass];
    const outerKids: [1]u32 = [innerId];
    const outerId = try dom.makeSpan(&outerClasses, &outerKids);
    dom.getMut(outerId).height = h;
    dom.getMut(outerId).depth = d;
    return outerId;
}

/// Choose an appropriate delimiter size for a target height + depth (used by `\left`/`\right`).
pub fn leftRightDelim(
    dom: *DomPool,
    delim: []const u8,
    height: f64,
    depth: f64,
    options: Options,
    mode: Mode,
    mclass: []const u8,
): !u32 {
    const glyph = delimiterGlyph(delim);
    if (glyph.len == 0) {
        const emptyClasses: [2][]const u8 = ["nulldelimiter", mclass];
        return try dom.makeSpan(&emptyClasses, &EMPTY_U32);
    }

    const axisHeight = options.fontMetrics().axisHeight * options.sizeMultiplier;
    const delimFactor: f64 = 901.0;
    const delimShortfall: f64 = 5.0 / options.fontMetrics().ptPerEm;
    const maxDistFromAxis = maxF64(height - axisHeight, depth + axisHeight);
    const totalHeight = maxF64(
        maxDistFromAxis / 500.0 * delimFactor,
        2.0 * maxDistFromAxis - delimShortfall,
    );

    if (totalHeight <= 1.0) {
        return try makeSmallDelim(dom, delim, options.style, true, options, mode, mclass);
    } else if (totalHeight <= 1.2) {
        return try sizedDelim(dom, delim, 1, options, mode, mclass);
    } else if (totalHeight <= 1.8) {
        return try sizedDelim(dom, delim, 2, options, mode, mclass);
    } else if (totalHeight <= 2.4) {
        return try sizedDelim(dom, delim, 3, options, mode, mclass);
    } else {
        return try sizedDelim(dom, delim, 4, options, mode, mclass);
    }
}

pub struct SqrtImageResult {
    spanId: u32,
    ruleWidth: f64,
    advanceWidth: f64,
}

/// Build the SVG radical sign for `\sqrt` sized to `minHeight`.
pub fn sqrtImage(dom: *DomPool, minHeight: f64, options: Options): !SqrtImageResult {
    const extraVinculum = maxF64(0.0, options.minRuleThickness - options.fontMetrics().sqrtRuleThickness);
    const sizeName: []const u8 = if (minHeight <= 1.0)
        "sqrtMain"
    else if (minHeight <= 1.2)
        "sqrtSize1"
    else if (minHeight <= 1.8)
        "sqrtSize2"
    else if (minHeight <= 2.4)
        "sqrtSize3"
    else if (minHeight <= 3.0)
        "sqrtSize4"
    else
        "sqrtTall";

    const viewBoxH = maxF64(minHeight * 1000.0 + H_LINE_PAD + extraVinculum * 1000.0, 1000.0);
    const pathStr = try sqrtPath(dom.allocator, sizeName, extraVinculum * 1000.0, viewBoxH);
    try dom.ownedStrings.append(dom.allocator, pathStr);

    const pathId = try dom.makePath(sizeName, pathStr);
    const svgKids: [1]u32 = [pathId];
    const svgId = try dom.makeSvg(&svgKids);

    let vbBuf: [64]u8 = undefined;
    const vb = try std.fmt.bufPrint(&vbBuf, "0 0 400000 {d:.0}", .{viewBoxH});
    const vbOwned = try dom.dupeString(vb);
    const hEm = try dom.makeEmStr(viewBoxH / 1000.0);
    try dom.setAttribute(svgId, "width", "400em");
    try dom.setAttribute(svgId, "height", hEm);
    try dom.setAttribute(svgId, "viewBox", vbOwned);
    try dom.setAttribute(svgId, "preserveAspectRatio", "xMinYMin slice");

    const classes: [1][]const u8 = ["hide-tail"];
    const spanKids: [1]u32 = [svgId];
    const spanId = try dom.makeSpan(&classes, &spanKids);
    dom.getMut(spanId).height = viewBoxH / 1000.0;

    return SqrtImageResult{
        spanId: spanId,
        ruleWidth: options.fontMetrics().sqrtRuleThickness + extraVinculum,
        advanceWidth: if (std.mem.eql(u8, sizeName, "sqrtMain")) 0.833 else 1.0,
    };
}
