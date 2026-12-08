// Cytoscape Label Text Wrapping, Glyph Metrics, Autorotation, and Text Box Layout
// Faithfully ported from cytoscape/src/extensions/renderer/base/coord-ele-math/labels.mjs & canvas/drawing-label-text.mjs
const std = @import("std");
import { Point, BoundingBox, PI, HALF_PI } from "./math.cp";
import { trimAscii, isAsciiSpace, eqlIgnoreCase, absF64 } from "./util.cp";

pub enum TextWrapMode {
    None,
    Wrap,
    Ellipsis,
}

pub enum TextAlignH {
    Left,
    Center,
    Right,
}

pub enum TextAlignV {
    Top,
    Center,
    Bottom,
}

pub struct TextStyleSpec {
    pub fontSize: f64 = 16.0,
    pub lineHeight: f64 = 1.2,
    pub wrapMode: TextWrapMode = TextWrapMode.None,
    pub maxWidth: f64 = 9999.0,
    pub halign: TextAlignH = TextAlignH.Center,
    pub valign: TextAlignV = TextAlignV.Top,
    pub padding: f64 = 0.0,
    pub marginX: f64 = 0.0,
    pub marginY: f64 = 0.0,
    pub outlineWidth: f64 = 0.0,
    pub rotationRad: f64 = 0.0,
    pub autorotate: bool = false,
}

pub struct TextLine {
    pub text: []u8,
    pub width: f64,
    pub yOffset: f64,
}

pub struct LabelLayout {
    pub lines: std.ArrayListUnmanaged(TextLine) = std.ArrayListUnmanaged(TextLine).empty,
    pub totalWidth: f64 = 0.0,
    pub totalHeight: f64 = 0.0,
    pub anchor: Point = Point.zero(),
    pub rotationRad: f64 = 0.0,
    pub boundingBox: BoundingBox = BoundingBox.empty(),

    pub static fn init(): LabelLayout {
        return LabelLayout{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (ln of _.lines.items) {
            allocator.free(ln.text);
        }
        _.lines.deinit(allocator);
    }

    pub fn lineCount(): usize {
        return _.lines.items.len;
    }
}

pub fn parseTextWrapMode(s: []const u8): TextWrapMode {
    if (eqlIgnoreCase(s, "wrap")) return TextWrapMode.Wrap;
    if (eqlIgnoreCase(s, "ellipsis")) return TextWrapMode.Ellipsis;
    return TextWrapMode.None;
}

/// Approximate proportional advance width of an ASCII character relative to `fontSize`.
pub fn charAdvanceFactor(ch: u8): f64 {
    if (ch == ' ' || ch == '\t') return 0.28;
    if (ch == 'i' || ch == 'l' || ch == 'I' || ch == '!' || ch == '|' || ch == '.' || ch == ',' || ch == ':' || ch == ';') return 0.28;
    if (ch == 'j' || ch == 'f' || ch == 't' || ch == 'r' || ch == '(' || ch == ')' || ch == '[' || ch == ']') return 0.36;
    if (ch == 'm' || ch == 'w' || ch == 'M' || ch == 'W' || ch == '@' || ch == '%') return 0.82;
    if (ch >= 'A' && ch <= 'Z') return 0.66;
    if (ch >= '0' && ch <= '9') return 0.56;
    return 0.54;
}

/// Estimate rendered width in pixels of a single line of text at `fontSize`.
pub fn measureTextWidth(text: []const u8, fontSize: f64): f64 {
    let sum: f64 = 0.0;
    for (ch of text) {
        sum += charAdvanceFactor(ch);
    }
    return sum * fontSize;
}

/// Truncate a single line with "..." ellipsis to fit within `maxWidth`.
pub fn truncateWithEllipsis(allocator: std.mem.Allocator, text: []const u8, fontSize: f64, maxWidth: f64): ![]u8 {
    if (measureTextWidth(text, fontSize) <= maxWidth) {
        return try allocator.dupe(u8, text);
    }
    const ellipsisW = measureTextWidth("...", fontSize);
    if (maxWidth <= ellipsisW) {
        return try allocator.dupe(u8, "...");
    }
    let accW: f64 = 0.0;
    let end: usize = 0;
    while (end < text.len) {
        const cw = charAdvanceFactor(text[end]) * fontSize;
        if (accW + cw + ellipsisW > maxWidth) break;
        accW += cw;
        end += 1;
    }
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, trimAscii(text[0..end]));
    try out.appendSlice(allocator, "...");
    return try out.toOwnedSlice(allocator);
}

/// Wrap text into multiple lines honoring explicit `\n`, word boundaries, and `maxWidth`.
pub fn layoutLabelText(
    allocator: std.mem.Allocator,
    text: []const u8,
    anchor: Point,
    spec: TextStyleSpec,
): !LabelLayout {
    let layout = LabelLayout.init();
    errdefer layout.deinit(allocator);
    layout.anchor = Point{ x: anchor.x + spec.marginX, y: anchor.y + spec.marginY };
    layout.rotationRad = spec.rotationRad;

    if (text.len == 0) return layout;

    const lineStep = spec.fontSize * spec.lineHeight;

    if (spec.wrapMode == TextWrapMode.None) {
        const w = measureTextWidth(text, spec.fontSize);
        try layout.lines.append(allocator, TextLine{
            text: try allocator.dupe(u8, text),
            width: w,
            yOffset: 0.0,
        });
    } else if (spec.wrapMode == TextWrapMode.Ellipsis) {
        const trunc = try truncateWithEllipsis(allocator, text, spec.fontSize, spec.maxWidth);
        const w = measureTextWidth(trunc, spec.fontSize);
        try layout.lines.append(allocator, TextLine{
            text: trunc,
            width: w,
            yOffset: 0.0,
        });
    } else {
        // Word-wrapping respecting explicit newlines
        let start: usize = 0;
        while (start <= text.len) {
            let nl = start;
            while (nl < text.len && text[nl] != '\n') nl += 1;
            const para = text[start..nl];

            if (para.len == 0) {
                try layout.lines.append(allocator, TextLine{
                    text: try allocator.dupe(u8, ""),
                    width: 0.0,
                    yOffset: 0.0,
                });
            } else {
                let curLine = std.ArrayListUnmanaged(u8).empty;
                defer curLine.deinit(allocator);
                let i: usize = 0;
                while (i < para.len) {
                    while (i < para.len && isAsciiSpace(para[i])) i += 1;
                    const wStart = i;
                    while (i < para.len && !isAsciiSpace(para[i])) i += 1;
                    const word = para[wStart..i];
                    if (word.len == 0) continue;

                    if (curLine.items.len == 0) {
                        try curLine.appendSlice(allocator, word);
                    } else {
                        const candW = measureTextWidth(curLine.items, spec.fontSize) +
                            measureTextWidth(" ", spec.fontSize) +
                            measureTextWidth(word, spec.fontSize);
                        if (candW <= spec.maxWidth) {
                            try curLine.append(allocator, ' ');
                            try curLine.appendSlice(allocator, word);
                        } else {
                            const owned = try allocator.dupe(u8, curLine.items);
                            const lw = measureTextWidth(owned, spec.fontSize);
                            try layout.lines.append(allocator, TextLine{ text: owned, width: lw, yOffset: 0.0 });
                            curLine.clearRetainingCapacity();
                            try curLine.appendSlice(allocator, word);
                        }
                    }
                }
                if (curLine.items.len > 0) {
                    const owned = try allocator.dupe(u8, curLine.items);
                    const lw = measureTextWidth(owned, spec.fontSize);
                    try layout.lines.append(allocator, TextLine{ text: owned, width: lw, yOffset: 0.0 });
                }
            }

            if (nl >= text.len) break;
            start = nl + 1;
        }
    }

    // Compute total dimensions and per-line vertical offsets
    let maxW: f64 = 0.0;
    let idx: usize = 0;
    while (idx < layout.lines.items.len) {
        if (layout.lines.items[idx].width > maxW) maxW = layout.lines.items[idx].width;
        layout.lines.items[idx].yOffset = @as(f64, @floatFromInt(idx)) * lineStep;
        idx += 1;
    }

    layout.totalWidth = maxW + 2.0 * spec.padding + spec.outlineWidth;
    layout.totalHeight = @as(f64, @floatFromInt(layout.lines.items.len)) * lineStep + 2.0 * spec.padding + spec.outlineWidth;

    let x1 = layout.anchor.x;
    switch (spec.halign) {
        TextAlignH.Left => x1 = layout.anchor.x - layout.totalWidth,
        TextAlignH.Center => x1 = layout.anchor.x - layout.totalWidth * 0.5,
        TextAlignH.Right => x1 = layout.anchor.x,
    }
    let y1 = layout.anchor.y;
    switch (spec.valign) {
        TextAlignV.Top => y1 = layout.anchor.y - layout.totalHeight,
        TextAlignV.Center => y1 = layout.anchor.y - layout.totalHeight * 0.5,
        TextAlignV.Bottom => y1 = layout.anchor.y,
    }
    layout.boundingBox = BoundingBox.fromXYWH(x1, y1, layout.totalWidth, layout.totalHeight);
    return layout;
}

/// Normalize an edge tangent angle so autorotated edge labels are always right-side-up (in [-PI/2, PI/2]).
pub fn normalizeAutorotateAngle(rawAngleRad: f64): f64 {
    let a = rawAngleRad;
    while (a > PI) a -= 2.0 * PI;
    while (a < -PI) a += 2.0 * PI;
    if (a > HALF_PI) a -= PI;
    if (a < -HALF_PI) a += PI;
    return a;
}

/// Check if two label bounding boxes overlap (used for label decluttering / collision avoidance).
pub fn labelsOverlap(a: *const LabelLayout, b: *const LabelLayout, margin: f64): bool {
    if (a.boundingBox.isEmpty() || b.boundingBox.isEmpty()) return false;
    let expanded = BoundingBox.fromCoords(a.boundingBox.x1, a.boundingBox.y1, a.boundingBox.x2, a.boundingBox.y2);
    if (margin > 0.0) expanded.expand(margin);
    return expanded.intersects(b.boundingBox);
}
