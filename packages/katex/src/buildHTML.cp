// KaTeX HTML Builder (ParseNode -> DomNode tree)
// Ported from src/buildHTML.ts and src/functions/*.ts htmlBuilder implementations
const std = @import("std");
import { Mode, DomType, Measurement } from "./types.cp";
import { Style, DISPLAY_STYLE, TEXT_STYLE } from "./style.cp";
import { Options } from "./options.cp";
import { NodePool, ParseNode, NodeType, NO_NODE } from "./nodes.cp";
import { DomPool, NO_DOM } from "./domTree.cp";
import { makeSymbol, mathsym, makeLineSpan, makeGlue, makeVList, VListChild, applySizingClasses } from "./buildCommon.cp";
import { sizedDelim, leftRightDelim, sqrtImage } from "./delimiter.cp";
import { stretchySvgSpan, encloseSpan } from "./stretchy.cp";
import { getInterAtomSpacing } from "./spacingData.cp";
import { calculateSizeWithMetrics } from "./units.cp";
import { maxF64 } from "./utils.cp";

const EMPTY_U32: [0]u32 = [];
const EMPTY_STRS: [0][]const u8 = [];

pub fn spacingTextToEm(text: []const u8): f64 {
    if (std.mem.eql(u8, text, "\\,") || std.mem.eql(u8, text, "\\thinspace")) return 0.1667;
    if (std.mem.eql(u8, text, "\\:") || std.mem.eql(u8, text, "\\>") || std.mem.eql(u8, text, "\\medspace")) return 0.2222;
    if (std.mem.eql(u8, text, "\\;") || std.mem.eql(u8, text, "\\thickspace")) return 0.2778;
    if (std.mem.eql(u8, text, "\\!")) return -0.1667;
    if (std.mem.eql(u8, text, "\\quad")) return 1.0;
    if (std.mem.eql(u8, text, "\\qquad")) return 2.0;
    if (std.mem.eql(u8, text, "\\enspace")) return 0.5;
    if (std.mem.eql(u8, text, "\\ ") || std.mem.eql(u8, text, "~") || std.mem.eql(u8, text, "\\space") || std.mem.eql(u8, text, "\\nobreakspace")) return 0.25;
    return 0.0;
}

pub fn accentGlyph(label: []const u8): []const u8 {
    if (std.mem.eql(u8, label, "\\hat") || std.mem.eql(u8, label, "\\^")) return "\xcb\x86";
    if (std.mem.eql(u8, label, "\\tilde") || std.mem.eql(u8, label, "\\~")) return "\xcb\x9c";
    if (std.mem.eql(u8, label, "\\bar") || std.mem.eql(u8, label, "\\=")) return "\xc2\xaf";
    if (std.mem.eql(u8, label, "\\vec")) return "\xe2\x83\x97";
    if (std.mem.eql(u8, label, "\\dot") || std.mem.eql(u8, label, "\\.")) return "\xcb\x99";
    if (std.mem.eql(u8, label, "\\ddot") || std.mem.eql(u8, label, "\\\"")) return "\xc2\xa8";
    if (std.mem.eql(u8, label, "\\acute") || std.mem.eql(u8, label, "\\'")) return "\xc2\xb4";
    if (std.mem.eql(u8, label, "\\grave") || std.mem.eql(u8, label, "\\`")) return "`";
    if (std.mem.eql(u8, label, "\\breve") || std.mem.eql(u8, label, "\\u")) return "\xcb\x98";
    if (std.mem.eql(u8, label, "\\check") || std.mem.eql(u8, label, "\\v")) return "\xcb\x87";
    if (std.mem.eql(u8, label, "\\mathring") || std.mem.eql(u8, label, "\\r")) return "\xcb\x9a";
    if (std.mem.eql(u8, label, "\\H")) return "\xcb\x9d";
    if (std.mem.eql(u8, label, "\\c")) return "\xc2\xb8";
    return "\xcb\x86";
}

/// Determine the TeX math DomType of a rendered DOM node from its CSS classes.
pub fn getDomType(dom: *DomPool, domId: u32): DomType? {
    if (domId == NO_DOM) return null;
    const n = dom.get(domId);
    for (c of n.classes.items) {
        if (dt := DomType.fromClassName(c)) return dt;
    }
    return null;
}

/// Build an HTML DOM list from a slice of ParseNode IDs, inserting TeX inter-atom spacing.
pub fn buildExpression(
    pool: *const NodePool,
    dom: *DomPool,
    expr: []const u32,
    options: Options,
    isRealGroup: bool,
): ![]u32 {
    * = isRealGroup;
    let rawGroups = std.ArrayListUnmanaged(u32).empty;
    defer rawGroups.deinit(dom.allocator);

    for (nodeId of expr) {
        if (nodeId == NO_NODE) continue;
        const g = try buildGroup(pool, dom, nodeId, options, options);
        if (g != NO_DOM) {
            try rawGroups.append(dom.allocator, g);
        }
    }

    // Insert TeX inter-atom spacing and convert leading/post-operator mbin to mord
    let out = std.ArrayListUnmanaged(u32).empty;
    errdefer out.deinit(dom.allocator);

    let prevType: DomType? = null;
    let i: usize = 0;
    while (i < rawGroups.items.len) {
        const curId = rawGroups.items[i];
        let curType = getDomType(dom, curId);

        // TeX rule: a binary operator at start of expression or after mbin/mopen/mrel/mop/mpunct becomes mord (unary)
        if (curType != null && curType.? == .mbin) {
            const isUnary = prevType == null ||
                prevType.? == .mbin ||
                prevType.? == .mopen ||
                prevType.? == .mrel ||
                prevType.? == .mop ||
                prevType.? == .mpunct;
            if (isUnary) {
                curType = .mord;
            }
        }

        // Insert inter-atom glue if both prevType and curType are present
        if (pt := prevType) {
            if (ct := curType) {
                if (space := getInterAtomSpacing(pt, ct, options.style.isTight())) {
                    const glueId = try makeGlue(dom, space, options);
                    try out.append(dom.allocator, glueId);
                }
            }
        }

        try out.append(dom.allocator, curId);
        if (curType != null) {
            prevType = curType;
        }
        i += 1;
    }

    return try out.toOwnedSlice(dom.allocator);
}

/// Build an HTML DOM node from a single ParseNode ID.
pub fn buildGroup(
    pool: *const NodePool,
    dom: *DomPool,
    nodeId: u32,
    options: Options,
    baseOptions: Options,
): anyerror!u32 {
    if (nodeId == NO_NODE) {
        return try dom.makeSpan(&EMPTY_STRS, &EMPTY_U32);
    }

    const node = pool.get(nodeId);
    const resultId = try buildGroupInner(pool, dom, node, options);

    if (resultId != NO_DOM && options.hasSizeChange(baseOptions)) {
        try applySizingClasses(dom, resultId, options, baseOptions);
    }
    return resultId;
}

fn buildGroupInner(
    pool: *const NodePool,
    dom: *DomPool,
    node: *const ParseNode,
    options: Options,
): anyerror!u32 {
    switch (node.kind) {
        .ordgroup => {
            const kids = try buildExpression(pool, dom, node.children.items, options, true);
            defer dom.allocator.free(kids);
            const classes: [1][]const u8 = ["mord"];
            const spanId = try dom.makeSpan(&classes, kids);
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .mathord => {
            const classes: [1][]const u8 = ["mord"];
            return try mathsym(dom, node.text, .math, options, &classes);
        },
        .textord => {
            const classes: [1][]const u8 = ["mord"];
            return try mathsym(dom, node.text, node.mode, options, &classes);
        },
        .atom => {
            const cls = node.family.toClassName();
            const classes: [1][]const u8 = [cls];
            return try mathsym(dom, node.text, node.mode, options, &classes);
        },
        .spacing => {
            const em = spacingTextToEm(node.text);
            if (em != 0.0) {
                return try makeGlue(dom, Measurement{ number: em, unit: "em" }, options);
            }
            const classes: [1][]const u8 = ["mspace"];
            return try dom.makeSpan(&classes, &EMPTY_U32);
        },
        .supsub => {
            return try buildSupSub(pool, dom, node, options);
        },
        .genfrac => {
            return try buildGenfrac(pool, dom, node, options);
        },
        .sqrt => {
            return try buildSqrt(pool, dom, node, options);
        },
        .accent => {
            return try buildAccent(pool, dom, node, options);
        },
        .accentUnder => {
            return try buildAccentUnder(pool, dom, node, options);
        },
        .op => {
            return try buildOp(dom, node, options);
        },
        .operatorname => {
            const bodyDom = try buildGroup(pool, dom, node.bodyNode, options.withFont("mathrm"), options);
            const classes: [1][]const u8 = ["mop"];
            const kids: [1]u32 = [bodyDom];
            const spanId = try dom.makeSpan(&classes, &kids);
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .delimsizing => {
            return try sizedDelim(dom, node.delim, node.delimSize, options, node.mode, node.mclass);
        },
        .leftright => {
            return try buildLeftRight(pool, dom, node, options);
        },
        .middle => {
            return try leftRightDelim(dom, node.delim, 1.0, 0.25, options, node.mode, "mrel");
        },
        .array => {
            return try buildArray(pool, dom, node, options);
        },
        .color => {
            const newOpts = options.withColor(node.color);
            const kids = try buildExpression(pool, dom, node.children.items, newOpts, false);
            defer dom.allocator.free(kids);
            const spanId = try dom.makeSpan(&EMPTY_STRS, kids);
            try dom.setStyle(spanId, "color", node.color);
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .font => {
            const newOpts = options.withFont(node.font);
            return try buildGroup(pool, dom, node.bodyNode, newOpts, options);
        },
        .sizing => {
            const newOpts = options.havingSize(node.sizeIndex);
            const kids = try buildExpression(pool, dom, node.children.items, newOpts, false);
            defer dom.allocator.free(kids);
            const spanId = try dom.makeSpan(&EMPTY_STRS, kids);
            try applySizingClasses(dom, spanId, newOpts, options);
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .styling => {
            const newStyle = Style.fromStyleStr(node.styleStr);
            const newOpts = options.havingStyle(newStyle);
            const kids = try buildExpression(pool, dom, node.children.items, newOpts, false);
            defer dom.allocator.free(kids);
            const spanId = try dom.makeSpan(&EMPTY_STRS, kids);
            try applySizingClasses(dom, spanId, newOpts, options);
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .overline => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options.havingCrampedStyle(), options);
            const lineId = try makeLineSpan(dom, "overline-line", options, null);
            const bodyH = dom.get(bodyId).height;
            const fm = options.fontMetrics();
            const vChildren: [2]VListChild = [
                VListChild{ domId: bodyId, shift: 0.0 },
                VListChild{ domId: lineId, shift: -(bodyH + 3.0 * fm.defaultRuleThickness) },
            ];
            const vlist = try makeVList(dom, &vChildren);
            const classes: [2][]const u8 = ["mord", "overline"];
            const kids: [1]u32 = [vlist];
            const spanId = try dom.makeSpan(&classes, &kids);
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .underline => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options, options);
            const lineId = try makeLineSpan(dom, "underline-line", options, null);
            const bodyD = dom.get(bodyId).depth;
            const fm = options.fontMetrics();
            const vChildren: [2]VListChild = [
                VListChild{ domId: lineId, shift: bodyD + 3.0 * fm.defaultRuleThickness },
                VListChild{ domId: bodyId, shift: 0.0 },
            ];
            const vlist = try makeVList(dom, &vChildren);
            const classes: [2][]const u8 = ["mord", "underline"];
            const kids: [1]u32 = [vlist];
            const spanId = try dom.makeSpan(&classes, &kids);
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .horizBrace => {
            const baseId = try buildGroup(pool, dom, node.base, options, options);
            const baseH = dom.get(baseId).height;
            const baseD = dom.get(baseId).depth;
            const braceId = try stretchySvgSpan(dom, node.label, options);
            const vChildren: [2]VListChild = if (node.isOver)
                [
                    VListChild{ domId: baseId, shift: 0.0 },
                    VListChild{ domId: braceId, shift: -(baseH + 0.2) },
                ]
            else
                [
                    VListChild{ domId: braceId, shift: baseD + 0.5 },
                    VListChild{ domId: baseId, shift: 0.0 },
                ];
            const vlist = try makeVList(dom, &vChildren);
            const classes: [2][]const u8 = ["mop", "op-limits"];
            const kids: [1]u32 = [vlist];
            const spanId = try dom.makeSpan(&classes, &kids);
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .xArrow => {
            const supOpts = options.havingStyle(options.style.sup());
            const subOpts = options.havingStyle(options.style.sub());
            const arrowId = try stretchySvgSpan(dom, node.label, options);
            const upperId = try buildGroup(pool, dom, node.bodyNode, supOpts, options);
            const lowerId = if (node.below != NO_NODE)
                try buildGroup(pool, dom, node.below, subOpts, options)
            else
                NO_DOM;
            const vChildren: [3]VListChild = [
                VListChild{ domId: lowerId, shift: 0.35 },
                VListChild{ domId: arrowId, shift: -0.2 },
                VListChild{ domId: upperId, shift: -0.65 },
            ];
            const vlist = try makeVList(dom, &vChildren);
            const classes: [2][]const u8 = ["mrel", "x-arrow"];
            const kids: [1]u32 = [vlist];
            const spanId = try dom.makeSpan(&classes, &kids);
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .enclose => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options, options);
            if (std.mem.eql(u8, node.label, "\\boxed") || std.mem.eql(u8, node.label, "\\fbox") || std.mem.eql(u8, node.label, "\\colorbox") || std.mem.eql(u8, node.label, "\\fcolorbox")) {
                const classes: [2][]const u8 = ["mord", "boxpad"];
                const kids: [1]u32 = [bodyId];
                const spanId = try dom.makeSpan(&classes, &kids);
                if (node.bgColor.len > 0) {
                    try dom.setStyle(spanId, "backgroundColor", node.bgColor);
                }
                if (std.mem.eql(u8, node.label, "\\boxed") || std.mem.eql(u8, node.label, "\\fbox") || std.mem.eql(u8, node.label, "\\fcolorbox")) {
                    try dom.addClass(spanId, "fbox");
                    if (node.color.len > 0) {
                        try dom.setStyle(spanId, "borderColor", node.color);
                    }
                }
                dom.sizeElementFromChildren(spanId);
                return spanId;
            }
            const bodyH = dom.get(bodyId).height;
            const bodyD = dom.get(bodyId).depth;
            const overlayId = try encloseSpan(dom, node.label, bodyH, bodyD);
            const classes: [2][]const u8 = ["mord", "enclose"];
            const kids: [2]u32 = [bodyId, overlayId];
            const spanId = try dom.makeSpan(&classes, &kids);
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .phantom => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options.withPhantom(), options);
            const classes: [1][]const u8 = ["mord"];
            const kids: [1]u32 = [bodyId];
            const spanId = try dom.makeSpan(&classes, &kids);
            try dom.setStyle(spanId, "color", "transparent");
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .hphantom => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options.withPhantom(), options);
            dom.getMut(bodyId).height = 0.0;
            dom.getMut(bodyId).depth = 0.0;
            try dom.setStyle(bodyId, "color", "transparent");
            return bodyId;
        },
        .vphantom => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options.withPhantom(), options);
            const classes: [2][]const u8 = ["mord", "rlap"];
            const kids: [1]u32 = [bodyId];
            const spanId = try dom.makeSpan(&classes, &kids);
            try dom.setStyle(spanId, "color", "transparent");
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .smash => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options, options);
            if (node.smashHeight) dom.getMut(bodyId).height = 0.0;
            if (node.smashDepth) dom.getMut(bodyId).depth = 0.0;
            return bodyId;
        },
        .lap => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options, options);
            const innerClasses: [1][]const u8 = ["inner"];
            const innerKids: [1]u32 = [bodyId];
            const innerId = try dom.makeSpan(&innerClasses, &innerKids);
            const fixClasses: [1][]const u8 = ["fix"];
            const fixId = try dom.makeSpan(&fixClasses, &EMPTY_U32);
            const lapClasses: [2][]const u8 = ["mord", node.alignment];
            const lapKids: [2]u32 = [innerId, fixId];
            const spanId = try dom.makeSpan(&lapClasses, &lapKids);
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .rule => {
            const fm = options.fontMetrics();
            const w = calculateSizeWithMetrics(node.measurement, fm.ptPerEm, fm.xHeight, fm.quad, options.sizeMultiplier, options.maxSize) catch 0.0;
            const h = calculateSizeWithMetrics(node.measurement2, fm.ptPerEm, fm.xHeight, fm.quad, options.sizeMultiplier, options.maxSize) catch 0.0;
            const shift = if (node.hasMeasurement3)
                calculateSizeWithMetrics(node.measurement3, fm.ptPerEm, fm.xHeight, fm.quad, options.sizeMultiplier, options.maxSize) catch 0.0
            else
                0.0;
            const classes: [2][]const u8 = ["mord", "rule"];
            const ruleId = try dom.makeSpan(&classes, &EMPTY_U32);
            const wEm = try dom.makeEmStr(w);
            const hEm = try dom.makeEmStr(h);
            try dom.setStyle(ruleId, "borderRightWidth", wEm);
            try dom.setStyle(ruleId, "borderTopWidth", hEm);
            if (shift != 0.0) {
                const sEm = try dom.makeEmStr(shift);
                try dom.setStyle(ruleId, "bottom", sEm);
            }
            let rn = dom.getMut(ruleId);
            rn.width = w;
            rn.height = h + shift;
            rn.depth = -shift;
            return ruleId;
        },
        .kern => {
            return try makeGlue(dom, node.measurement, options);
        },
        .raisebox => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options, options);
            const fm = options.fontMetrics();
            const dy = calculateSizeWithMetrics(node.measurement, fm.ptPerEm, fm.xHeight, fm.quad, options.sizeMultiplier, options.maxSize) catch 0.0;
            const vChildren: [1]VListChild = [VListChild{ domId: bodyId, shift: -dy }];
            return try makeVList(dom, &vChildren);
        },
        .vcenter => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options, options);
            const dy = 0.5 * (dom.get(bodyId).height - dom.get(bodyId).depth) - options.fontMetrics().axisHeight;
            const vChildren: [1]VListChild = [VListChild{ domId: bodyId, shift: dy }];
            return try makeVList(dom, &vChildren);
        },
        .reflectbox => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options, options);
            try dom.setStyle(bodyId, "transform", "scaleX(-1)");
            return bodyId;
        },
        .pmb => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options, options);
            try dom.setStyle(bodyId, "textShadow", "0.02em 0.01em 0.04px");
            return bodyId;
        },
        .href => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options, options);
            const kids: [1]u32 = [bodyId];
            return try dom.makeAnchor(node.text, &EMPTY_STRS, &kids);
        },
        .html => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options, options);
            if (std.mem.eql(u8, node.label, "id")) {
                try dom.setAttribute(bodyId, "id", node.text);
            } else if (std.mem.eql(u8, node.label, "class")) {
                try dom.addClass(bodyId, node.text);
            } else if (std.mem.eql(u8, node.label, "style")) {
                try dom.setAttribute(bodyId, "style", node.text);
            }
            return bodyId;
        },
        .includegraphics => {
            return try dom.makeImg(node.text, node.label);
        },
        .verb => {
            const classes: [2][]const u8 = ["mord", "texttt"];
            return try makeSymbol(dom, node.text, "Typewriter-Regular", .text, options, &classes);
        },
        .text, .hbox => {
            const newOpts = if (node.font.len > 0) options.withFont(node.font) else options;
            const bodyId = try buildGroup(pool, dom, node.bodyNode, newOpts, options);
            const classes: [2][]const u8 = ["mord", "text"];
            const kids: [1]u32 = [bodyId];
            const spanId = try dom.makeSpan(&classes, &kids);
            if (node.font.len > 0) {
                try dom.addClass(spanId, node.font);
            }
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .mclass => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options, options);
            const classes: [1][]const u8 = [node.mclass];
            const kids: [1]u32 = [bodyId];
            const spanId = try dom.makeSpan(&classes, &kids);
            dom.sizeElementFromChildren(spanId);
            return spanId;
        },
        .mathchoice => {
            const chosen = if (options.style.isDisplay())
                node.displayNode
            else if (options.style.isText())
                node.textNode
            else if (options.style.isScript())
                node.scriptNode
            else
                node.scriptscriptNode;
            return try buildGroup(pool, dom, chosen, options, options);
        },
        .tag => {
            const bodyId = try buildGroup(pool, dom, node.bodyNode, options, options);
            const classes: [1][]const u8 = ["tag"];
            const kids: [1]u32 = [bodyId];
            return try dom.makeSpan(&classes, &kids);
        },
        .cr => {
            const classes: [1][]const u8 = ["mspace"];
            return try dom.makeSpan(&classes, &EMPTY_U32);
        },
        else => {
            return try dom.makeSpan(&EMPTY_STRS, &EMPTY_U32);
        },
    }
}

fn buildSupSub(pool: *const NodePool, dom: *DomPool, node: *const ParseNode, options: Options): !u32 {
    const baseId = if (node.base != NO_NODE)
        try buildGroup(pool, dom, node.base, options, options)
    else
        try dom.makeSpan(&EMPTY_STRS, &EMPTY_U32);

    const supOpts = options.havingStyle(options.style.sup());
    const subOpts = options.havingStyle(options.style.sub());

    let supDom: u32 = NO_DOM;
    let subDom: u32 = NO_DOM;
    if (node.sup != NO_NODE) {
        supDom = try buildGroup(pool, dom, node.sup, supOpts, options);
    }
    if (node.sub != NO_NODE) {
        subDom = try buildGroup(pool, dom, node.sub, subOpts, options);
    }

    // Check if base is an operator with limits in display style
    let isOpLimits = false;
    if (node.base != NO_NODE) {
        const bn = pool.get(node.base);
        if ((bn.kind == .op || bn.kind == .operatorname) && bn.limits && (options.style.isDisplay() || bn.alwaysHandleSupSub)) {
            isOpLimits = true;
        }
    }

    const fm = options.fontMetrics();
    const baseH = dom.get(baseId).height;
    const baseD = dom.get(baseId).depth;

    if (isOpLimits) {
        let vChildren = std.ArrayListUnmanaged(VListChild).empty;
        defer vChildren.deinit(dom.allocator);
        if (subDom != NO_DOM) {
            const subH = dom.get(subDom).height;
            try vChildren.append(dom.allocator, VListChild{
                domId: subDom,
                shift: baseD + fm.bigOpSpacing2 + subH,
            });
        }
        try vChildren.append(dom.allocator, VListChild{ domId: baseId, shift: 0.0 });
        if (supDom != NO_DOM) {
            const supD = dom.get(supDom).depth;
            try vChildren.append(dom.allocator, VListChild{
                domId: supDom,
                shift: -(baseH + fm.bigOpSpacing1 + supD),
            });
        }
        const vlist = try makeVList(dom, vChildren.items);
        const classes: [2][]const u8 = ["mop", "op-limits"];
        const kids: [1]u32 = [vlist];
        const spanId = try dom.makeSpan(&classes, &kids);
        dom.sizeElementFromChildren(spanId);
        return spanId;
    }

    // Standard side superscript/subscript placement (TeXbook Rule 18)
    let supShift: f64 = 0.0;
    let subShift: f64 = 0.0;
    const minSupShift = if (options.style.cramped) fm.sup3 else if (options.style.isDisplay()) fm.sup1 else fm.sup2;

    if (supDom != NO_DOM) {
        const supD = dom.get(supDom).depth;
        supShift = maxF64(maxF64(baseH - fm.supDrop, minSupShift), supD + 0.25 * fm.xHeight);
    }
    if (subDom != NO_DOM) {
        const subH = dom.get(subDom).height;
        const minSubShift = if (supDom != NO_DOM) fm.sub2 else fm.sub1;
        subShift = maxF64(maxF64(baseD + fm.subDrop, minSubShift), subH - 0.8 * fm.xHeight);
    }

    let supsubSpan: u32 = NO_DOM;
    if (supDom != NO_DOM && subDom != NO_DOM) {
        const vChildren: [2]VListChild = [
            VListChild{ domId: subDom, shift: subShift },
            VListChild{ domId: supDom, shift: -supShift },
        ];
        const vlist = try makeVList(dom, &vChildren);
        const classes: [1][]const u8 = ["msupsub"];
        const kids: [1]u32 = [vlist];
        supsubSpan = try dom.makeSpan(&classes, &kids);
    } else if (supDom != NO_DOM) {
        const vChildren: [1]VListChild = [VListChild{ domId: supDom, shift: -supShift }];
        const vlist = try makeVList(dom, &vChildren);
        const classes: [1][]const u8 = ["msupsub"];
        const kids: [1]u32 = [vlist];
        supsubSpan = try dom.makeSpan(&classes, &kids);
    } else if (subDom != NO_DOM) {
        const vChildren: [1]VListChild = [VListChild{ domId: subDom, shift: subShift }];
        const vlist = try makeVList(dom, &vChildren);
        const classes: [1][]const u8 = ["msupsub"];
        const kids: [1]u32 = [vlist];
        supsubSpan = try dom.makeSpan(&classes, &kids);
    }

    const baseCls = if (dt := getDomType(dom, baseId)) dt.toClassName() else "mord";
    const outerClasses: [1][]const u8 = [baseCls];
    const outerKids: [2]u32 = [baseId, supsubSpan];
    const outerId = try dom.makeSpan(&outerClasses, &outerKids);
    dom.sizeElementFromChildren(outerId);
    return outerId;
}

fn buildGenfrac(pool: *const NodePool, dom: *DomPool, node: *const ParseNode, options: Options): !u32 {
    let style = options.style;
    if (node.hasExplicitStyle) {
        style = Style.fromStyleStr(node.styleStr);
    }
    const fracOpts = options.havingStyle(style);
    const numOpts = fracOpts.havingStyle(style.fracNum());
    const denOpts = fracOpts.havingStyle(style.fracDen());

    const numId = try buildGroup(pool, dom, node.numer, numOpts, fracOpts);
    const denId = try buildGroup(pool, dom, node.denom, denOpts, fracOpts);

    const fm = fracOpts.fontMetrics();
    const ruleWidth = if (!node.hasBarLine)
        0.0
    else if (bs := node.barSize)
        calculateSizeWithMetrics(bs, fm.ptPerEm, fm.xHeight, fm.quad, fracOpts.sizeMultiplier, fracOpts.maxSize) catch fm.defaultRuleThickness
    else
        fm.defaultRuleThickness;

    const numShift = if (style.isDisplay()) fm.num1 else if (node.hasBarLine) fm.num2 else fm.num3;
    const denShift = if (style.isDisplay()) fm.denom1 else fm.denom2;

    let vlist: u32 = NO_DOM;
    if (ruleWidth > 0.0) {
        const lineId = try makeLineSpan(dom, "frac-line", fracOpts, ruleWidth);
        const vChildren: [3]VListChild = [
            VListChild{ domId: denId, shift: denShift },
            VListChild{ domId: lineId, shift: -fm.axisHeight },
            VListChild{ domId: numId, shift: -numShift },
        ];
        vlist = try makeVList(dom, &vChildren);
    } else {
        const vChildren: [2]VListChild = [
            VListChild{ domId: denId, shift: denShift },
            VListChild{ domId: numId, shift: -numShift },
        ];
        vlist = try makeVList(dom, &vChildren);
    }

    const mfracClasses: [1][]const u8 = ["mfrac"];
    const mfracKids: [1]u32 = [vlist];
    const mfracId = try dom.makeSpan(&mfracClasses, &mfracKids);
    dom.sizeElementFromChildren(mfracId);

    const nullOpenClasses: [2][]const u8 = ["nulldelimiter", "mopen"];
    const leftDelim = if (node.delim.len > 0)
        try leftRightDelim(dom, node.delim, dom.get(mfracId).height, dom.get(mfracId).depth, fracOpts, node.mode, "mopen")
    else
        try dom.makeSpan(&nullOpenClasses, &EMPTY_U32);

    const nullCloseClasses: [2][]const u8 = ["nulldelimiter", "mclose"];
    const rightDelim = if (node.rightDelim.len > 0)
        try leftRightDelim(dom, node.rightDelim, dom.get(mfracId).height, dom.get(mfracId).depth, fracOpts, node.mode, "mclose")
    else
        try dom.makeSpan(&nullCloseClasses, &EMPTY_U32);

    const outerClasses: [1][]const u8 = ["mord"];
    const outerKids: [3]u32 = [leftDelim, mfracId, rightDelim];
    const outerId = try dom.makeSpan(&outerClasses, &outerKids);
    dom.sizeElementFromChildren(outerId);
    return outerId;
}

fn buildSqrt(pool: *const NodePool, dom: *DomPool, node: *const ParseNode, options: Options): !u32 {
    const innerId = try buildGroup(pool, dom, node.bodyNode, options.havingCrampedStyle(), options);
    const inH = dom.get(innerId).height;
    const inD = dom.get(innerId).depth;
    const fm = options.fontMetrics();
    const theta = maxF64(fm.sqrtRuleThickness, options.minRuleThickness);
    const phi = if (options.style.isDisplay()) fm.xHeight else theta;
    const lineClearance = theta + 0.25 * phi;
    const minHeight = inH + inD + lineClearance + theta;

    const img = try sqrtImage(dom, minHeight, options);
    const vChildren: [2]VListChild = [
        VListChild{ domId: innerId, shift: 0.0 },
        VListChild{ domId: img.spanId, shift: -(inH + lineClearance) },
    ];
    const bodyVlist = try makeVList(dom, &vChildren);

    const sqrtClasses: [2][]const u8 = ["mord", "sqrt"];
    if (node.index != NO_NODE) {
        const rootOpts = options.havingStyle(Style.fromId(6)); // SCRIPTSCRIPT
        const rootInner = try buildGroup(pool, dom, node.index, rootOpts, options);
        const rootClasses: [1][]const u8 = ["root"];
        const rootKids: [1]u32 = [rootInner];
        const rootSpan = try dom.makeSpan(&rootClasses, &rootKids);
        const kids: [2]u32 = [rootSpan, bodyVlist];
        const spanId = try dom.makeSpan(&sqrtClasses, &kids);
        dom.sizeElementFromChildren(spanId);
        return spanId;
    } else {
        const kids: [1]u32 = [bodyVlist];
        const spanId = try dom.makeSpan(&sqrtClasses, &kids);
        dom.sizeElementFromChildren(spanId);
        return spanId;
    }
}

fn buildAccent(pool: *const NodePool, dom: *DomPool, node: *const ParseNode, options: Options): !u32 {
    const baseId = try buildGroup(pool, dom, node.base, options.havingCrampedStyle(), options);
    const baseH = dom.get(baseId).height;
    let accentDom: u32 = NO_DOM;
    if (node.isStretchy) {
        accentDom = try stretchySvgSpan(dom, node.label, options);
    } else {
        const glyph = accentGlyph(node.label);
        const accClasses: [1][]const u8 = ["accent-body"];
        accentDom = try makeSymbol(dom, glyph, "Main-Regular", node.mode, options, &accClasses);
    }
    const clearance = maxF64(baseH, options.fontMetrics().xHeight);
    const vChildren: [2]VListChild = [
        VListChild{ domId: baseId, shift: 0.0 },
        VListChild{ domId: accentDom, shift: -clearance },
    ];
    const vlist = try makeVList(dom, &vChildren);
    const classes: [2][]const u8 = ["mord", "accent"];
    const kids: [1]u32 = [vlist];
    const spanId = try dom.makeSpan(&classes, &kids);
    dom.sizeElementFromChildren(spanId);
    return spanId;
}

fn buildAccentUnder(pool: *const NodePool, dom: *DomPool, node: *const ParseNode, options: Options): !u32 {
    const baseId = try buildGroup(pool, dom, node.base, options, options);
    const baseD = dom.get(baseId).depth;
    const accentDom = try stretchySvgSpan(dom, node.label, options);
    const vChildren: [2]VListChild = [
        VListChild{ domId: accentDom, shift: baseD + 0.25 },
        VListChild{ domId: baseId, shift: 0.0 },
    ];
    const vlist = try makeVList(dom, &vChildren);
    const classes: [2][]const u8 = ["mord", "accent"];
    const kids: [1]u32 = [vlist];
    const spanId = try dom.makeSpan(&classes, &kids);
    dom.sizeElementFromChildren(spanId);
    return spanId;
}

fn buildOp(dom: *DomPool, node: *const ParseNode, options: Options): !u32 {
    if (node.symbol) {
        const isLarge = options.style.isDisplay();
        const fontName: []const u8 = if (isLarge) "Size2-Regular" else "Size1-Regular";
        const sizeCls: []const u8 = if (isLarge) "large-op" else "small-op";
        const classes: [3][]const u8 = ["mop", "op-symbol", sizeCls];
        return try makeSymbol(dom, node.text, fontName, node.mode, options, &classes);
    } else {
        const classes: [1][]const u8 = ["mop"];
        return try makeSymbol(dom, node.text, "Main-Regular", node.mode, options, &classes);
    }
}

fn buildLeftRight(pool: *const NodePool, dom: *DomPool, node: *const ParseNode, options: Options): !u32 {
    const inner = try buildExpression(pool, dom, node.children.items, options, true);
    defer dom.allocator.free(inner);

    let innerH: f64 = 0.0;
    let innerD: f64 = 0.0;
    for (cid of inner) {
        const cn = dom.get(cid);
        if (cn.height > innerH) innerH = cn.height;
        if (cn.depth > innerD) innerD = cn.depth;
    }

    const leftId = try leftRightDelim(dom, node.delim, innerH, innerD, options, node.mode, "mopen");
    const rightId = try leftRightDelim(dom, node.rightDelim, innerH, innerD, options, node.mode, "mclose");

    let allKids = std.ArrayListUnmanaged(u32).empty;
    defer allKids.deinit(dom.allocator);
    try allKids.append(dom.allocator, leftId);
    for (cid of inner) {
        try allKids.append(dom.allocator, cid);
    }
    try allKids.append(dom.allocator, rightId);

    const classes: [1][]const u8 = ["minner"];
    const spanId = try dom.makeSpan(&classes, allKids.items);
    dom.sizeElementFromChildren(spanId);
    return spanId;
}

fn buildArray(pool: *const NodePool, dom: *DomPool, node: *const ParseNode, options: Options): !u32 {
    const numRows = node.rows.items.len;
    let numCols: usize = 0;
    for (r of node.rows.items) {
        if (r.cells.items.len > numCols) numCols = r.cells.items.len;
    }

    let colSpans = std.ArrayListUnmanaged(u32).empty;
    defer colSpans.deinit(dom.allocator);

    let c: usize = 0;
    while (c < numCols) {
        let colRows = std.ArrayListUnmanaged(VListChild).empty;
        defer colRows.deinit(dom.allocator);

        let rIdx: usize = 0;
        while (rIdx < numRows) {
            const row = &node.rows.items[rIdx];
            const cellDom = if (c < row.cells.items.len)
                try buildGroup(pool, dom, row.cells.items[c], options, options)
            else
                try dom.makeSpan(&EMPTY_STRS, &EMPTY_U32);
            const yShift: f64 = @as(f64, @floatFromInt(rIdx)) * 1.2 * node.arraystretch;
            try colRows.append(dom.allocator, VListChild{
                domId: cellDom,
                shift: yShift,
            });
            rIdx += 1;
        }

        const colVlist = try makeVList(dom, colRows.items);
        let alignCls: []const u8 = "col-align-c";
        if (c < node.cols.items.len) {
            const ch = node.cols.items[c].alignChar;
            if (ch == 'l') alignCls = "col-align-l";
            if (ch == 'r') alignCls = "col-align-r";
        }
        const colClasses: [1][]const u8 = [alignCls];
        const colKids: [1]u32 = [colVlist];
        const colSpan = try dom.makeSpan(&colClasses, &colKids);
        try colSpans.append(dom.allocator, colSpan);
        c += 1;
    }

    const mtableClasses: [1][]const u8 = ["mtable"];
    const mtableId = try dom.makeSpan(&mtableClasses, colSpans.items);
    dom.sizeElementFromChildren(mtableId);

    const outerClasses: [1][]const u8 = ["mord"];
    const outerKids: [1]u32 = [mtableId];
    const outerId = try dom.makeSpan(&outerClasses, &outerKids);
    dom.sizeElementFromChildren(outerId);
    return outerId;
}

/// Top-level HTML builder: wraps root expression inside `.katex-html` and `.base`.
pub fn buildHTML(pool: *const NodePool, dom: *DomPool, tree: []const u32, options: Options): !u32 {
    const kids = try buildExpression(pool, dom, tree, options, true);
    defer dom.allocator.free(kids);

    const baseClasses: [1][]const u8 = ["base"];
    const baseSpan = try dom.makeSpan(&baseClasses, kids);
    dom.sizeElementFromChildren(baseSpan);

    const strutClasses: [1][]const u8 = ["strut"];
    const strutSpan = try dom.makeSpan(&strutClasses, &EMPTY_U32);
    const totalH = dom.get(baseSpan).height + dom.get(baseSpan).depth;
    if (totalH > 0.0) {
        const hEm = try dom.makeEmStr(totalH);
        try dom.setStyle(strutSpan, "height", hEm);
    }
    if (dom.get(baseSpan).depth > 0.0) {
        const vaEm = try dom.makeEmStr(-dom.get(baseSpan).depth);
        try dom.setStyle(strutSpan, "verticalAlign", vaEm);
    }

    const katexHtmlClasses: [1][]const u8 = ["katex-html"];
    const baseWithStrutKids: [2]u32 = [strutSpan, baseSpan];
    const wrapperSpan = try dom.makeSpan(&katexHtmlClasses, &baseWithStrutKids);
    try dom.setAttribute(wrapperSpan, "aria-hidden", "true");
    return wrapperSpan;
}
