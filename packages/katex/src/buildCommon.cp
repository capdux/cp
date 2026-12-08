// KaTeX Common HTML Building Primitives (makeSymbol, makeSpan, makeVList, makeGlue, fontMap)
// Ported from src/buildCommon.ts
const std = @import("std");
import { Mode, FontVariant, Measurement } from "./types.cp";
import { Options } from "./options.cp";
import { DomPool, NO_DOM } from "./domTree.cp";
import { getCharacterMetrics } from "./fontMetrics.cp";
import { getSymbol } from "./symbols.cp";
import { calculateSizeWithMetrics } from "./units.cp";
import { maxF64 } from "./utils.cp";

const EMPTY_U32: [0]u32 = [];
const EMPTY_STRS: [0][]const u8 = [];

pub struct FontMapEntry {
    command: []const u8,
    variant: FontVariant,
    fontName: []const u8,
    cssClass: []const u8,
}

pub const FONT_MAP: [14]FontMapEntry = [
    FontMapEntry{ command: "mathbf", variant: .bold, fontName: "Main-Bold", cssClass: "mathbf" },
    FontMapEntry{ command: "mathrm", variant: .normal, fontName: "Main-Regular", cssClass: "mathrm" },
    FontMapEntry{ command: "textit", variant: .italic, fontName: "Main-Italic", cssClass: "textit" },
    FontMapEntry{ command: "mathit", variant: .italic, fontName: "Main-Italic", cssClass: "mathit" },
    FontMapEntry{ command: "mathnormal", variant: .italic, fontName: "Math-Italic", cssClass: "mathnormal" },
    FontMapEntry{ command: "mathbb", variant: .double_struck, fontName: "AMS-Regular", cssClass: "mathbb" },
    FontMapEntry{ command: "mathcal", variant: .script, fontName: "Caligraphic-Regular", cssClass: "mathcal" },
    FontMapEntry{ command: "mathfrak", variant: .fraktur, fontName: "Fraktur-Regular", cssClass: "mathfrak" },
    FontMapEntry{ command: "mathtt", variant: .monospace, fontName: "Typewriter-Regular", cssClass: "mathtt" },
    FontMapEntry{ command: "mathscr", variant: .script, fontName: "Script-Regular", cssClass: "mathscr" },
    FontMapEntry{ command: "mathsf", variant: .sans_serif, fontName: "SansSerif-Regular", cssClass: "mathsf" },
    FontMapEntry{ command: "boldsymbol", variant: .bold_italic, fontName: "Math-BoldItalic", cssClass: "boldsymbol" },
    FontMapEntry{ command: "textbf", variant: .bold, fontName: "Main-Bold", cssClass: "textbf" },
    FontMapEntry{ command: "texttt", variant: .monospace, fontName: "Typewriter-Regular", cssClass: "texttt" },
];

pub fn lookupFontMap(fontCmd: []const u8): FontMapEntry? {
    for (entry of FONT_MAP) {
        if (std.mem.eql(u8, entry.command, fontCmd)) return entry;
    }
    return null;
}

/// Build a single character/symbol DOM node with authentic KaTeX font metrics.
pub fn makeSymbol(
    dom: *DomPool,
    value: []const u8,
    fontName: []const u8,
    mode: Mode,
    options: Options,
    classes: []const []const u8,
): !u32 {
    const metrics = getCharacterMetrics(value, fontName, mode);
    let h: f64 = 0.0;
    let d: f64 = 0.0;
    let it: f64 = 0.0;
    let sk: f64 = 0.0;
    let w: f64 = 0.0;
    if (m := metrics) {
        h = m.height;
        d = m.depth;
        it = m.italic;
        sk = m.skew;
        w = m.width;
    }

    const symId = try dom.makeSymbol(value, h, d, it, sk, w, classes);
    let n = dom.getMut(symId);
    n.maxFontSize = options.sizeMultiplier;

    if (color := options.getColor()) {
        try dom.setStyle(symId, "color", color);
    }
    if (it > 0.0) {
        const mr = try dom.makeEmStr(it);
        try dom.setStyle(symId, "marginRight", mr);
    }
    return symId;
}

/// Build a math symbol from `symbols` table with appropriate font & CSS classes.
pub fn mathsym(
    dom: *DomPool,
    value: []const u8,
    mode: Mode,
    options: Options,
    extraClasses: []const []const u8,
): !u32 {
    let fontName: []const u8 = "Main-Regular";
    let fontClass: []const u8 = "";

    if (options.font.len > 0) {
        if (fm := lookupFontMap(options.font)) {
            fontName = fm.fontName;
            fontClass = fm.cssClass;
        }
    } else if (sym := getSymbol(mode, value)) {
        if (sym.font == .ams) {
            fontName = "AMS-Regular";
            fontClass = "amsrm";
        } else if (mode == .math && sym.group == .mathord) {
            fontName = "Math-Italic";
            fontClass = "mathnormal";
        }
    }

    const symId = try makeSymbol(dom, value, fontName, mode, options, extraClasses);
    if (fontClass.len > 0) {
        try dom.addClass(symId, fontClass);
    }
    return symId;
}

/// Create a horizontal rule / line span (fraction bar, overline, underline, etc.).
pub fn makeLineSpan(dom: *DomPool, className: []const u8, options: Options, thickness: f64?): !u32 {
    const classes: [1][]const u8 = [className];
    const lineId = try dom.makeSpan(&classes, &EMPTY_U32);
    const thick = maxF64(
        thickness orelse options.fontMetrics().defaultRuleThickness,
        options.minRuleThickness,
    );
    let n = dom.getMut(lineId);
    n.height = thick;
    n.maxFontSize = 1.0;
    const bw = try dom.makeEmStr(thick);
    try dom.setStyle(lineId, "borderBottomWidth", bw);
    return lineId;
}

/// Create a horizontal spacing glue span (`\kern`, `\mkern`, inter-atom spaces).
pub fn makeGlue(dom: *DomPool, measurement: Measurement, options: Options): !u32 {
    const classes: [1][]const u8 = ["mspace"];
    const ruleId = try dom.makeSpan(&classes, &EMPTY_U32);
    const fm = options.fontMetrics();
    const size = calculateSizeWithMetrics(
        measurement,
        fm.ptPerEm,
        fm.xHeight,
        fm.quad,
        options.sizeMultiplier,
        options.maxSize,
    ) catch 0.0;
    const mr = try dom.makeEmStr(size);
    try dom.setStyle(ruleId, "marginRight", mr);
    dom.getMut(ruleId).width = size;
    return ruleId;
}

pub struct VListChild {
    domId: u32,
    shift: f64 = 0.0,
    marginLeft: f64 = 0.0,
    marginRight: f64 = 0.0,
}

/// Build a vertical list (`vlist-t` / `vlist-r` / `vlist`) positioning children at specified vertical shifts.
pub fn makeVList(dom: *DomPool, children: []const VListChild): !u32 {
    let rows = std.ArrayListUnmanaged(u32).empty;
    defer rows.deinit(dom.allocator);

    let maxHeight: f64 = 0.0;
    let maxDepth: f64 = 0.0;

    for (child of children) {
        if (child.domId == NO_DOM) continue;
        const topH = dom.get(child.domId).height - child.shift;
        const botD = dom.get(child.domId).depth + child.shift;
        if (topH > maxHeight) maxHeight = topH;
        if (botD > maxDepth) maxDepth = botD;

        const pstrutClasses: [1][]const u8 = ["pstrut"];
        const pstrut = try dom.makeSpan(&pstrutClasses, &EMPTY_U32);
        try dom.setStyle(pstrut, "height", "3em");

        const rowKids: [2]u32 = [pstrut, child.domId];
        const rowId = try dom.makeSpan(&EMPTY_STRS, &rowKids);
        const topVal = try dom.makeEmStr(-3.0 + child.shift);
        try dom.setStyle(rowId, "top", topVal);
        if (child.marginLeft != 0.0) {
            const ml = try dom.makeEmStr(child.marginLeft);
            try dom.setStyle(rowId, "marginLeft", ml);
        }
        if (child.marginRight != 0.0) {
            const mr = try dom.makeEmStr(child.marginRight);
            try dom.setStyle(rowId, "marginRight", mr);
        }
        try rows.append(dom.allocator, rowId);
    }

    const vlistClasses: [1][]const u8 = ["vlist"];
    const vlistId = try dom.makeSpan(&vlistClasses, rows.items);
    const vlistH = try dom.makeEmStr(maxHeight);
    try dom.setStyle(vlistId, "height", vlistH);

    const vlistRClasses: [1][]const u8 = ["vlist-r"];
    const vlistRKids: [1]u32 = [vlistId];
    const vlistRId = try dom.makeSpan(&vlistRClasses, &vlistRKids);

    const vlistTClasses: [1][]const u8 = ["vlist-t"];
    const vlistTKids: [1]u32 = [vlistRId];
    const vlistTId = try dom.makeSpan(&vlistTClasses, &vlistTKids);
    let tn = dom.getMut(vlistTId);
    tn.height = maxHeight;
    tn.depth = maxDepth;
    return vlistTId;
}

/// Apply sizing classes to a DOM span if `options.size != baseOptions.size`.
pub fn applySizingClasses(dom: *DomPool, spanId: u32, options: Options, baseOptions: Options): !void {
    if (options.hasSizeChange(baseOptions)) {
        try dom.addClass(spanId, "sizing");
        try dom.addClass(spanId, options.resetSizeClass(baseOptions));
        try dom.addClass(spanId, options.sizeClass());
    }
}
