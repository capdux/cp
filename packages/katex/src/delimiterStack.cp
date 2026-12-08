// KaTeX Stacked & Stretchy Delimiter Tables & Assembly
// Ported from src/delimiter.ts
const std = @import("std");
import { Mode } from "./types.cp";
import { Options } from "./options.cp";
import { DomPool, NO_DOM } from "./domTree.cp";
import { makeVList, VListChild } from "./buildCommon.cp";
import { tallDelimPath } from "./svgGeometry.cp";
import { maxF64 } from "./utils.cp";

pub enum DelimStackKind {
    stack_never,
    stack_large,
    stack_always,
}

pub struct DelimStackInfo {
    delim: []const u8,
    kind: DelimStackKind,
    svgLabel: []const u8,
    topGlyph: []const u8,
    midGlyph: []const u8,
    botGlyph: []const u8,
    repeatGlyph: []const u8,
    viewBoxWidth: u32,
}

pub const DELIM_STACK_TABLE: [24]DelimStackInfo = [
    DelimStackInfo{ delim: "(", kind: .stack_large, svgLabel: "lparen", topGlyph: "\xe2\x8e\x9b", midGlyph: "", botGlyph: "\xe2\x8e\x9d", repeatGlyph: "\xe2\x8e\x9c", viewBoxWidth: 875 },
    DelimStackInfo{ delim: ")", kind: .stack_large, svgLabel: "rparen", topGlyph: "\xe2\x8e\x9e", midGlyph: "", botGlyph: "\xe2\x8e\xa0", repeatGlyph: "\xe2\x8e\x9f", viewBoxWidth: 875 },
    DelimStackInfo{ delim: "[", kind: .stack_large, svgLabel: "lbrack", topGlyph: "\xe2\x8e\xa1", midGlyph: "", botGlyph: "\xe2\x8e\xa3", repeatGlyph: "\xe2\x8e\xa2", viewBoxWidth: 667 },
    DelimStackInfo{ delim: "]", kind: .stack_large, svgLabel: "rbrack", topGlyph: "\xe2\x8e\xa4", midGlyph: "", botGlyph: "\xe2\x8e\xa6", repeatGlyph: "\xe2\x8e\xa5", viewBoxWidth: 667 },
    DelimStackInfo{ delim: "\\lbrack", kind: .stack_large, svgLabel: "lbrack", topGlyph: "\xe2\x8e\xa1", midGlyph: "", botGlyph: "\xe2\x8e\xa3", repeatGlyph: "\xe2\x8e\xa2", viewBoxWidth: 667 },
    DelimStackInfo{ delim: "\\rbrack", kind: .stack_large, svgLabel: "rbrack", topGlyph: "\xe2\x8e\xa4", midGlyph: "", botGlyph: "\xe2\x8e\xa6", repeatGlyph: "\xe2\x8e\xa5", viewBoxWidth: 667 },
    DelimStackInfo{ delim: "\\{", kind: .stack_large, svgLabel: "", topGlyph: "\xe2\x8e\xa7", midGlyph: "\xe2\x8e\xa8", botGlyph: "\xe2\x8e\xa9", repeatGlyph: "\xe2\x8e\xaa", viewBoxWidth: 889 },
    DelimStackInfo{ delim: "\\}", kind: .stack_large, svgLabel: "", topGlyph: "\xe2\x8e\xab", midGlyph: "\xe2\x8e\xac", botGlyph: "\xe2\x8e\xad", repeatGlyph: "\xe2\x8e\xaa", viewBoxWidth: 889 },
    DelimStackInfo{ delim: "\\lfloor", kind: .stack_large, svgLabel: "lfloor", topGlyph: "", midGlyph: "", botGlyph: "\xe2\x8c\x8a", repeatGlyph: "\xe2\x8e\xa2", viewBoxWidth: 667 },
    DelimStackInfo{ delim: "\\rfloor", kind: .stack_large, svgLabel: "rfloor", topGlyph: "", midGlyph: "", botGlyph: "\xe2\x8c\x8b", repeatGlyph: "\xe2\x8e\xa5", viewBoxWidth: 667 },
    DelimStackInfo{ delim: "\\lceil", kind: .stack_large, svgLabel: "lceil", topGlyph: "\xe2\x8c\x88", midGlyph: "", botGlyph: "", repeatGlyph: "\xe2\x8e\xa2", viewBoxWidth: 667 },
    DelimStackInfo{ delim: "\\rceil", kind: .stack_large, svgLabel: "rceil", topGlyph: "\xe2\x8c\x89", midGlyph: "", botGlyph: "", repeatGlyph: "\xe2\x8e\xa5", viewBoxWidth: 667 },
    DelimStackInfo{ delim: "|", kind: .stack_always, svgLabel: "vert", topGlyph: "|", midGlyph: "", botGlyph: "|", repeatGlyph: "|", viewBoxWidth: 333 },
    DelimStackInfo{ delim: "\\vert", kind: .stack_always, svgLabel: "vert", topGlyph: "|", midGlyph: "", botGlyph: "|", repeatGlyph: "|", viewBoxWidth: 333 },
    DelimStackInfo{ delim: "\\|", kind: .stack_always, svgLabel: "doublevert", topGlyph: "\xe2\x80\x96", midGlyph: "", botGlyph: "\xe2\x80\x96", repeatGlyph: "\xe2\x80\x96", viewBoxWidth: 556 },
    DelimStackInfo{ delim: "\\Vert", kind: .stack_always, svgLabel: "doublevert", topGlyph: "\xe2\x80\x96", midGlyph: "", botGlyph: "\xe2\x80\x96", repeatGlyph: "\xe2\x80\x96", viewBoxWidth: 556 },
    DelimStackInfo{ delim: "\\uparrow", kind: .stack_always, svgLabel: "", topGlyph: "\xe2\x86\x91", midGlyph: "", botGlyph: "", repeatGlyph: "\xe2\x8e\xaa", viewBoxWidth: 500 },
    DelimStackInfo{ delim: "\\downarrow", kind: .stack_always, svgLabel: "", topGlyph: "", midGlyph: "", botGlyph: "\xe2\x86\x93", repeatGlyph: "\xe2\x8e\xaa", viewBoxWidth: 500 },
    DelimStackInfo{ delim: "\\updownarrow", kind: .stack_always, svgLabel: "", topGlyph: "\xe2\x86\x91", midGlyph: "", botGlyph: "\xe2\x86\x93", repeatGlyph: "\xe2\x8e\xaa", viewBoxWidth: 500 },
    DelimStackInfo{ delim: "\\Uparrow", kind: .stack_always, svgLabel: "", topGlyph: "\xe2\x87\x91", midGlyph: "", botGlyph: "", repeatGlyph: "\xe2\x80\x96", viewBoxWidth: 611 },
    DelimStackInfo{ delim: "\\Downarrow", kind: .stack_always, svgLabel: "", topGlyph: "", midGlyph: "", botGlyph: "\xe2\x87\x93", repeatGlyph: "\xe2\x80\x96", viewBoxWidth: 611 },
    DelimStackInfo{ delim: "\\Updownarrow", kind: .stack_always, svgLabel: "", topGlyph: "\xe2\x87\x91", midGlyph: "", botGlyph: "\xe2\x87\x93", repeatGlyph: "\xe2\x80\x96", viewBoxWidth: 611 },
    DelimStackInfo{ delim: "\\langle", kind: .stack_never, svgLabel: "", topGlyph: "", midGlyph: "", botGlyph: "", repeatGlyph: "", viewBoxWidth: 389 },
    DelimStackInfo{ delim: "\\rangle", kind: .stack_never, svgLabel: "", topGlyph: "", midGlyph: "", botGlyph: "", repeatGlyph: "", viewBoxWidth: 389 },
];

pub fn lookupDelimStack(delim: []const u8): DelimStackInfo? {
    for (entry of DELIM_STACK_TABLE) {
        if (std.mem.eql(u8, entry.delim, delim)) return entry;
    }
    return null;
}

/// Build an SVG tall delimiter for very large heights (> 3.0em).
pub fn makeSvgTallDelim(
    dom: *DomPool,
    delim: []const u8,
    heightTotal: f64,
    options: Options,
    mclass: []const u8,
): !u32? {
    const info = lookupDelimStack(delim) orelse return null;
    if (info.svgLabel.len == 0) return null;

    const midHeight = maxF64(0.0, (heightTotal - 3.6) * 1000.0);
    const pathStr = tallDelimPath(dom.allocator, info.svgLabel, midHeight) catch return null;
    try dom.ownedStrings.append(dom.allocator, pathStr);

    const pathId = try dom.makePath(info.svgLabel, pathStr);
    const svgKids: [1]u32 = [pathId];
    const svgId = try dom.makeSvg(&svgKids);

    const viewBoxH = maxF64(heightTotal * 1000.0, 1200.0);
    let vbBuf: [64]u8 = undefined;
    const vb = try std.fmt.bufPrint(&vbBuf, "0 0 {d} {d:.0}", .{ info.viewBoxWidth, viewBoxH });
    const vbOwned = try dom.dupeString(vb);

    const wEm = try dom.makeEmStr(@as(f64, @floatFromInt(info.viewBoxWidth)) / 1000.0);
    const hEm = try dom.makeEmStr(heightTotal);
    try dom.setAttribute(svgId, "width", wEm);
    try dom.setAttribute(svgId, "height", hEm);
    try dom.setAttribute(svgId, "viewBox", vbOwned);

    const axis = options.fontMetrics().axisHeight;
    const topH = heightTotal / 2.0 + axis;
    const botD = heightTotal / 2.0 - axis;

    const classes: [2][]const u8 = ["delimsizing", "mult"];
    const spanKids: [1]u32 = [svgId];
    const innerId = try dom.makeSpan(&classes, &spanKids);
    dom.getMut(innerId).height = topH;
    dom.getMut(innerId).depth = botD;

    const outerClasses: [1][]const u8 = [mclass];
    const outerKids: [1]u32 = [innerId];
    const outerId = try dom.makeSpan(&outerClasses, &outerKids);
    dom.getMut(outerId).height = topH;
    dom.getMut(outerId).depth = botD;
    return outerId;
}

/// Build a vertically stacked glyph delimiter (for braces, arrows, etc.).
pub fn makeStackedDelim(
    dom: *DomPool,
    delim: []const u8,
    heightTotal: f64,
    options: Options,
    mode: Mode,
    mclass: []const u8,
): !u32 {
    * = mode;
    if (svgId := try makeSvgTallDelim(dom, delim, heightTotal, options, mclass)) {
        return svgId;
    }

    const info = lookupDelimStack(delim) orelse DelimStackInfo{
        delim: delim,
        kind: .stack_always,
        svgLabel: "",
        topGlyph: delim,
        midGlyph: "",
        botGlyph: delim,
        repeatGlyph: delim,
        viewBoxWidth: 500,
    };

    const repeatCount: usize = if (heightTotal > 2.0) @intFromFloat(@ceil(heightTotal - 1.5)) else 1;
    let vChildren = std.ArrayListUnmanaged(VListChild).empty;
    defer vChildren.deinit(dom.allocator);

    let y: f64 = 0.0;
    const symClasses: [1][]const u8 = ["delimsizinginner"];

    if (info.botGlyph.len > 0) {
        const botId = try dom.makeSymbol(info.botGlyph, 0.9, 0.0, 0.0, 0.0, 0.5, &symClasses);
        try vChildren.append(dom.allocator, VListChild{ domId: botId, shift: y });
        y -= 0.9;
    }
    let r: usize = 0;
    while (r < repeatCount) {
        if (info.repeatGlyph.len > 0) {
            const repId = try dom.makeSymbol(info.repeatGlyph, 0.6, 0.0, 0.0, 0.0, 0.5, &symClasses);
            try vChildren.append(dom.allocator, VListChild{ domId: repId, shift: y });
            y -= 0.6;
        }
        if (info.midGlyph.len > 0 && r == repeatCount / 2) {
            const midId = try dom.makeSymbol(info.midGlyph, 0.9, 0.0, 0.0, 0.0, 0.5, &symClasses);
            try vChildren.append(dom.allocator, VListChild{ domId: midId, shift: y });
            y -= 0.9;
        }
        r += 1;
    }
    if (info.topGlyph.len > 0) {
        const topId = try dom.makeSymbol(info.topGlyph, 0.9, 0.0, 0.0, 0.0, 0.5, &symClasses);
        try vChildren.append(dom.allocator, VListChild{ domId: topId, shift: y });
    }

    const vlist = try makeVList(dom, vChildren.items);
    const outerClasses: [2][]const u8 = ["delimsizing", mclass];
    const outerKids: [1]u32 = [vlist];
    const outerId = try dom.makeSpan(&outerClasses, &outerKids);
    dom.sizeElementFromChildren(outerId);
    return outerId;
}
