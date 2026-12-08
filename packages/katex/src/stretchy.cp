// KaTeX Stretchy Accents, Arrows, Braces, and Enclose SVG/MathML Helpers
// Ported from src/stretchy.ts
const std = @import("std");
import { DomPool, NO_DOM } from "./domTree.cp";
import { MathMLPool, NO_MML } from "./mathMLTree.cp";
import { Options } from "./options.cp";
import { getStaticSvgPath } from "./svgGeometry.cp";

pub struct StretchyEntry {
    label: []const u8,
    svgName: []const u8,
    heightEm: f64,
    viewBoxHeight: u32,
    minWidthEm: f64,
    mathmlChar: []const u8,
}

pub const STRETCHY_TABLE: [36]StretchyEntry = [
    StretchyEntry{ label: "\\widehat", svgName: "widehat1", heightEm: 0.24, viewBoxHeight: 240, minWidthEm: 0.5, mathmlChar: "^" },
    StretchyEntry{ label: "\\widecheck", svgName: "widecheck1", heightEm: 0.24, viewBoxHeight: 240, minWidthEm: 0.5, mathmlChar: "\xcb\x87" },
    StretchyEntry{ label: "\\widetilde", svgName: "widetilde1", heightEm: 0.30, viewBoxHeight: 300, minWidthEm: 0.5, mathmlChar: "~" },
    StretchyEntry{ label: "\\utilde", svgName: "widetilde1", heightEm: 0.30, viewBoxHeight: 300, minWidthEm: 0.5, mathmlChar: "~" },
    StretchyEntry{ label: "\\overleftarrow", svgName: "leftarrow", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 0.888, mathmlChar: "\xe2\x86\x90" },
    StretchyEntry{ label: "\\underleftarrow", svgName: "leftarrow", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 0.888, mathmlChar: "\xe2\x86\x90" },
    StretchyEntry{ label: "\\xleftarrow", svgName: "leftarrow", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 1.46, mathmlChar: "\xe2\x86\x90" },
    StretchyEntry{ label: "\\overrightarrow", svgName: "rightarrow", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 0.888, mathmlChar: "\xe2\x86\x92" },
    StretchyEntry{ label: "\\underrightarrow", svgName: "rightarrow", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 0.888, mathmlChar: "\xe2\x86\x92" },
    StretchyEntry{ label: "\\xrightarrow", svgName: "rightarrow", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 1.46, mathmlChar: "\xe2\x86\x92" },
    StretchyEntry{ label: "\\Overrightarrow", svgName: "doublerightarrow", heightEm: 0.56, viewBoxHeight: 560, minWidthEm: 0.888, mathmlChar: "\xe2\x87\x92" },
    StretchyEntry{ label: "\\xRightarrow", svgName: "doublerightarrow", heightEm: 0.56, viewBoxHeight: 560, minWidthEm: 1.526, mathmlChar: "\xe2\x87\x92" },
    StretchyEntry{ label: "\\xLeftarrow", svgName: "doubleleftarrow", heightEm: 0.56, viewBoxHeight: 560, minWidthEm: 1.526, mathmlChar: "\xe2\x87\x90" },
    StretchyEntry{ label: "\\overleftrightarrow", svgName: "leftrightarrow", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 0.888, mathmlChar: "\xe2\x86\x94" },
    StretchyEntry{ label: "\\underleftrightarrow", svgName: "leftrightarrow", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 0.888, mathmlChar: "\xe2\x86\x94" },
    StretchyEntry{ label: "\\xleftrightarrow", svgName: "leftrightarrow", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 1.75, mathmlChar: "\xe2\x86\x94" },
    StretchyEntry{ label: "\\xLeftrightarrow", svgName: "doubleleftrightarrow", heightEm: 0.56, viewBoxHeight: 560, minWidthEm: 1.75, mathmlChar: "\xe2\x87\x94" },
    StretchyEntry{ label: "\\xhookleftarrow", svgName: "hookleftarrow", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 1.08, mathmlChar: "\xe2\x86\xa9" },
    StretchyEntry{ label: "\\xhookrightarrow", svgName: "hookrightarrow", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 1.08, mathmlChar: "\xe2\x86\xaa" },
    StretchyEntry{ label: "\\xmapsto", svgName: "mapsto", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 1.5, mathmlChar: "\xe2\x86\xa6" },
    StretchyEntry{ label: "\\xrightharpoondown", svgName: "rightharpoondown", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 0.888, mathmlChar: "\xe2\x87\x81" },
    StretchyEntry{ label: "\\xrightharpoonup", svgName: "rightharpoonup", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 0.888, mathmlChar: "\xe2\x87\x80" },
    StretchyEntry{ label: "\\xleftharpoondown", svgName: "leftharpoondown", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 0.888, mathmlChar: "\xe2\x86\xbd" },
    StretchyEntry{ label: "\\xleftharpoonup", svgName: "leftharpoonup", heightEm: 0.522, viewBoxHeight: 522, minWidthEm: 0.888, mathmlChar: "\xe2\x86\xbc" },
    StretchyEntry{ label: "\\xrightleftharpoons", svgName: "rightleftharpoons", heightEm: 0.716, viewBoxHeight: 716, minWidthEm: 1.75, mathmlChar: "\xe2\x87\x8c" },
    StretchyEntry{ label: "\\xleftrightharpoons", svgName: "leftrightharpoons", heightEm: 0.716, viewBoxHeight: 716, minWidthEm: 1.75, mathmlChar: "\xe2\x87\x8b" },
    StretchyEntry{ label: "\\xlongequal", svgName: "longequal", heightEm: 0.334, viewBoxHeight: 334, minWidthEm: 0.888, mathmlChar: "=" },
    StretchyEntry{ label: "\\xtwoheadrightarrow", svgName: "twoheadrightarrow", heightEm: 0.334, viewBoxHeight: 334, minWidthEm: 0.888, mathmlChar: "\xe2\x86\xa0" },
    StretchyEntry{ label: "\\xtwoheadleftarrow", svgName: "twoheadleftarrow", heightEm: 0.334, viewBoxHeight: 334, minWidthEm: 0.888, mathmlChar: "\xe2\x86\x9e" },
    StretchyEntry{ label: "\\xtofrom", svgName: "tofrom", heightEm: 0.528, viewBoxHeight: 528, minWidthEm: 1.75, mathmlChar: "\xe2\x87\x84" },
    StretchyEntry{ label: "\\overbrace", svgName: "overbrace", heightEm: 0.548, viewBoxHeight: 548, minWidthEm: 1.6, mathmlChar: "\xe2\x8f\x9e" },
    StretchyEntry{ label: "\\underbrace", svgName: "underbrace", heightEm: 0.548, viewBoxHeight: 548, minWidthEm: 1.6, mathmlChar: "\xe2\x8f\x9f" },
    StretchyEntry{ label: "\\overbracket", svgName: "overbracket", heightEm: 0.24, viewBoxHeight: 240, minWidthEm: 0.5, mathmlChar: "\xe2\x8e\xb4" },
    StretchyEntry{ label: "\\underbracket", svgName: "underbracket", heightEm: 0.24, viewBoxHeight: 240, minWidthEm: 0.5, mathmlChar: "\xe2\x8e\xb5" },
    StretchyEntry{ label: "\\overgroup", svgName: "overgroup", heightEm: 0.342, viewBoxHeight: 342, minWidthEm: 0.5, mathmlChar: "\xe2\x8f\xa0" },
    StretchyEntry{ label: "\\undergroup", svgName: "undergroup", heightEm: 0.342, viewBoxHeight: 342, minWidthEm: 0.5, mathmlChar: "\xe2\x8f\xa1" },
];

pub fn lookupStretchy(label: []const u8): StretchyEntry? {
    for (entry of STRETCHY_TABLE) {
        if (std.mem.eql(u8, entry.label, label)) return entry;
    }
    return null;
}

/// Build an HTML stretchy SVG span for an accent, arrow, or horizontal brace.
pub fn stretchySvgSpan(dom: *DomPool, label: []const u8, options: Options): !u32 {
    const entry = lookupStretchy(label) orelse StretchyEntry{
        label: label,
        svgName: "rightarrow",
        heightEm: 0.522,
        viewBoxHeight: 522,
        minWidthEm: 0.888,
        mathmlChar: "\xe2\x86\x92",
    };

    const pathStr = getStaticSvgPath(entry.svgName) orelse "M0 0h400000v40H0z";
    const pathId = try dom.makePath(entry.svgName, pathStr);
    const svgKids: [1]u32 = [pathId];
    const svgId = try dom.makeSvg(&svgKids);

    let vbBuf: [64]u8 = undefined;
    const vb = try std.fmt.bufPrint(&vbBuf, "0 0 400000 {d}", .{entry.viewBoxHeight});
    const vbOwned = try dom.dupeString(vb);
    try dom.setAttribute(svgId, "width", "400em");
    const hEm = try dom.makeEmStr(entry.heightEm);
    try dom.setAttribute(svgId, "height", hEm);
    try dom.setAttribute(svgId, "viewBox", vbOwned);
    try dom.setAttribute(svgId, "preserveAspectRatio", "xMinYMin slice");

    const classes: [2][]const u8 = ["hide-tail", "svg-align"];
    const spanKids: [1]u32 = [svgId];
    const spanId = try dom.makeSpan(&classes, &spanKids);
    let n = dom.getMut(spanId);
    n.height = entry.heightEm / options.sizeMultiplier;
    try dom.setStyle(spanId, "height", hEm);
    if (entry.minWidthEm > 0.0) {
        const mwEm = try dom.makeEmStr(entry.minWidthEm);
        try dom.setStyle(spanId, "minWidth", mwEm);
    }
    return spanId;
}

/// Build a MathML stretchy `<mo stretchy="true">` node for the given label.
pub fn stretchyMathMLNode(mml: *MathMLPool, label: []const u8): !u32 {
    const ch = if (entry := lookupStretchy(label)) entry.mathmlChar else label;
    const moId = try mml.makeTextElement(.mo, ch);
    try mml.setAttribute(moId, "stretchy", "true");
    return moId;
}

/// Build an SVG enclose overlay (for `\cancel`, `\bcancel`, `\xcancel`, `\phase`).
pub fn encloseSpan(dom: *DomPool, label: []const u8, height: f64, depth: f64): !u32 {
    const totalH = height + depth;
    const lineId = try dom.makeLine();
    if (std.mem.eql(u8, label, "\\cancel")) {
        try dom.setAttribute(lineId, "x1", "0");
        try dom.setAttribute(lineId, "y1", "100%");
        try dom.setAttribute(lineId, "x2", "100%");
        try dom.setAttribute(lineId, "y2", "0");
    } else if (std.mem.eql(u8, label, "\\bcancel")) {
        try dom.setAttribute(lineId, "x1", "0");
        try dom.setAttribute(lineId, "y1", "0");
        try dom.setAttribute(lineId, "x2", "100%");
        try dom.setAttribute(lineId, "y2", "100%");
    } else {
        try dom.setAttribute(lineId, "x1", "0");
        try dom.setAttribute(lineId, "y1", "50%");
        try dom.setAttribute(lineId, "x2", "100%");
        try dom.setAttribute(lineId, "y2", "50%");
    }
    try dom.setAttribute(lineId, "stroke", "currentColor");
    try dom.setAttribute(lineId, "stroke-width", "0.046em");

    const kids: [1]u32 = [lineId];
    const svgId = try dom.makeSvg(&kids);
    try dom.setAttribute(svgId, "width", "100%");
    const hEm = try dom.makeEmStr(if (totalH > 0.0) totalH else 1.0);
    try dom.setAttribute(svgId, "height", hEm);

    const classes: [1][]const u8 = ["svg-align"];
    const spanKids: [1]u32 = [svgId];
    const spanId = try dom.makeSpan(&classes, &spanKids);
    dom.getMut(spanId).height = height;
    dom.getMut(spanId).depth = depth;
    return spanId;
}
