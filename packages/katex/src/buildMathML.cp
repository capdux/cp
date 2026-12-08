// KaTeX MathML Builder (ParseNode -> MathMLNode tree)
// Ported from src/buildMathML.ts and src/functions/*.ts mathmlBuilder implementations
const std = @import("std");
import { Mode, FontVariant } from "./types.cp";
import { Style } from "./style.cp";
import { Options } from "./options.cp";
import { NodePool, ParseNode, NodeType, NO_NODE } from "./nodes.cp";
import { MathMLPool, MathNodeType, NO_MML } from "./mathMLTree.cp";
import { lookupFontMap } from "./buildCommon.cp";
import { delimiterGlyph } from "./delimiter.cp";
import { stretchyMathMLNode } from "./stretchy.cp";
import { accentGlyph, spacingTextToEm } from "./buildHTML.cp";
import { calculateSizeWithMetrics } from "./units.cp";
import { isAsciiDigit } from "./utils.cp";

const EMPTY_U32: [0]u32 = [];

/// Wrap multiple MathML nodes into an `<mrow>` if len != 1.
pub fn makeRow(mml: *MathMLPool, nodes: []const u32): !u32 {
    if (nodes.len == 1) return nodes[0];
    return try mml.makeNode(.mrow, nodes);
}

/// Determine MathML `mathvariant` attribute for the current `options`.
pub fn getVariant(options: Options): ([]const u8)? {
    if (options.font.len > 0) {
        if (fm := lookupFontMap(options.font)) {
            return fm.variant.toMathMLAttr();
        }
    }
    return null;
}

/// Build a list of MathML nodes from a slice of ParseNode IDs.
pub fn buildMathMLExpression(
    pool: *const NodePool,
    mml: *MathMLPool,
    expr: []const u32,
    options: Options,
): ![]u32 {
    let out = std.ArrayListUnmanaged(u32).empty;
    errdefer out.deinit(mml.allocator);

    for (nodeId of expr) {
        if (nodeId == NO_NODE) continue;
        const m = try buildMathMLGroup(pool, mml, nodeId, options);
        if (m != NO_MML) {
            try out.append(mml.allocator, m);
        }
    }

    return try out.toOwnedSlice(mml.allocator);
}

/// Build a MathML node from a single ParseNode ID.
pub fn buildMathMLGroup(
    pool: *const NodePool,
    mml: *MathMLPool,
    nodeId: u32,
    options: Options,
): anyerror!u32 {
    if (nodeId == NO_NODE) {
        return try mml.makeNode(.mrow, &EMPTY_U32);
    }

    const node = pool.get(nodeId);

    switch (node.kind) {
        .ordgroup => {
            const kids = try buildMathMLExpression(pool, mml, node.children.items, options);
            defer mml.allocator.free(kids);
            return try makeRow(mml, kids);
        },
        .mathord => {
            const miId = try mml.makeTextElement(.mi, node.text);
            if (v := getVariant(options)) {
                try mml.setAttribute(miId, "mathvariant", v);
            }
            return miId;
        },
        .textord => {
            const isDigit = node.text.len == 1 && isAsciiDigit(node.text[0]);
            const tag: MathNodeType = if (node.mode == .text) .mtext else if (isDigit) .mn else .mi;
            const id = try mml.makeTextElement(tag, node.text);
            if (tag == .mi) {
                try mml.setAttribute(id, "mathvariant", getVariant(options) orelse "normal");
            }
            return id;
        },
        .atom => {
            return try mml.makeTextElement(.mo, node.text);
        },
        .spacing => {
            const em = spacingTextToEm(node.text);
            return try mml.makeSpace(em);
        },
        .supsub => {
            const baseId = if (node.base != NO_NODE)
                try buildMathMLGroup(pool, mml, node.base, options)
            else
                try mml.makeNode(.mrow, &EMPTY_U32);

            let isLimits = false;
            if (node.base != NO_NODE) {
                const bn = pool.get(node.base);
                if ((bn.kind == .op || bn.kind == .operatorname) && bn.limits) {
                    isLimits = true;
                }
            }

            if (node.sup != NO_NODE && node.sub != NO_NODE) {
                const subId = try buildMathMLGroup(pool, mml, node.sub, options);
                const supId = try buildMathMLGroup(pool, mml, node.sup, options);
                const kids: [3]u32 = [baseId, subId, supId];
                return try mml.makeNode(if (isLimits) .munderover else .msubsup, &kids);
            } else if (node.sup != NO_NODE) {
                const supId = try buildMathMLGroup(pool, mml, node.sup, options);
                const kids: [2]u32 = [baseId, supId];
                return try mml.makeNode(if (isLimits) .mover else .msup, &kids);
            } else if (node.sub != NO_NODE) {
                const subId = try buildMathMLGroup(pool, mml, node.sub, options);
                const kids: [2]u32 = [baseId, subId];
                return try mml.makeNode(if (isLimits) .munder else .msub, &kids);
            }
            return baseId;
        },
        .genfrac => {
            const numId = try buildMathMLGroup(pool, mml, node.numer, options);
            const denId = try buildMathMLGroup(pool, mml, node.denom, options);
            const fracKids: [2]u32 = [numId, denId];
            let fracId = try mml.makeNode(.mfrac, &fracKids);
            if (!node.hasBarLine) {
                try mml.setAttribute(fracId, "linethickness", "0px");
            }
            if (node.delim.len > 0 || node.rightDelim.len > 0) {
                let rowKids = std.ArrayListUnmanaged(u32).empty;
                defer rowKids.deinit(mml.allocator);
                if (node.delim.len > 0) {
                    const lo = try mml.makeTextElement(.mo, delimiterGlyph(node.delim));
                    try mml.setAttribute(lo, "fence", "true");
                    try rowKids.append(mml.allocator, lo);
                }
                try rowKids.append(mml.allocator, fracId);
                if (node.rightDelim.len > 0) {
                    const ro = try mml.makeTextElement(.mo, delimiterGlyph(node.rightDelim));
                    try mml.setAttribute(ro, "fence", "true");
                    try rowKids.append(mml.allocator, ro);
                }
                fracId = try mml.makeNode(.mrow, rowKids.items);
            }
            return fracId;
        },
        .sqrt => {
            const bodyId = try buildMathMLGroup(pool, mml, node.bodyNode, options);
            if (node.index != NO_NODE) {
                const idxId = try buildMathMLGroup(pool, mml, node.index, options);
                const kids: [2]u32 = [bodyId, idxId];
                return try mml.makeNode(.mroot, &kids);
            }
            const kids: [1]u32 = [bodyId];
            return try mml.makeNode(.msqrt, &kids);
        },
        .accent => {
            const baseId = try buildMathMLGroup(pool, mml, node.base, options);
            const accMo = if (node.isStretchy)
                try stretchyMathMLNode(mml, node.label)
            else
                try mml.makeTextElement(.mo, accentGlyph(node.label));
            const kids: [2]u32 = [baseId, accMo];
            const overId = try mml.makeNode(.mover, &kids);
            try mml.setAttribute(overId, "accent", "true");
            return overId;
        },
        .accentUnder => {
            const baseId = try buildMathMLGroup(pool, mml, node.base, options);
            const accMo = try stretchyMathMLNode(mml, node.label);
            const kids: [2]u32 = [baseId, accMo];
            const underId = try mml.makeNode(.munder, &kids);
            try mml.setAttribute(underId, "accentunder", "true");
            return underId;
        },
        .op => {
            if (node.symbol) {
                return try mml.makeTextElement(.mo, node.text);
            }
            return try mml.makeTextElement(.mi, node.text);
        },
        .operatorname => {
            const bodyId = try buildMathMLGroup(pool, mml, node.bodyNode, options.withFont("mathrm"));
            const opApply = try mml.makeTextElement(.mo, "\xe2\x81\xa1");
            const kids: [2]u32 = [bodyId, opApply];
            return try mml.makeNode(.mrow, &kids);
        },
        .delimsizing => {
            const moId = try mml.makeTextElement(.mo, delimiterGlyph(node.delim));
            try mml.setAttribute(moId, "fence", "true");
            try mml.setAttribute(moId, "symmetric", "true");
            return moId;
        },
        .leftright => {
            let kids = std.ArrayListUnmanaged(u32).empty;
            defer kids.deinit(mml.allocator);
            const lg = delimiterGlyph(node.delim);
            if (lg.len > 0) {
                const lo = try mml.makeTextElement(.mo, lg);
                try mml.setAttribute(lo, "fence", "true");
                try kids.append(mml.allocator, lo);
            }
            const inner = try buildMathMLExpression(pool, mml, node.children.items, options);
            defer mml.allocator.free(inner);
            for (cid of inner) {
                try kids.append(mml.allocator, cid);
            }
            const rg = delimiterGlyph(node.rightDelim);
            if (rg.len > 0) {
                const ro = try mml.makeTextElement(.mo, rg);
                try mml.setAttribute(ro, "fence", "true");
                try kids.append(mml.allocator, ro);
            }
            return try mml.makeNode(.mrow, kids.items);
        },
        .middle => {
            const moId = try mml.makeTextElement(.mo, delimiterGlyph(node.delim));
            try mml.setAttribute(moId, "fence", "true");
            return moId;
        },
        .array => {
            let mtrList = std.ArrayListUnmanaged(u32).empty;
            defer mtrList.deinit(mml.allocator);
            for (row of node.rows.items) {
                let mtdList = std.ArrayListUnmanaged(u32).empty;
                defer mtdList.deinit(mml.allocator);
                for (cellId of row.cells.items) {
                    const cellMml = try buildMathMLGroup(pool, mml, cellId, options);
                    const tdKids: [1]u32 = [cellMml];
                    const td = try mml.makeNode(.mtd, &tdKids);
                    try mtdList.append(mml.allocator, td);
                }
                const tr = try mml.makeNode(.mtr, mtdList.items);
                try mtrList.append(mml.allocator, tr);
            }
            return try mml.makeNode(.mtable, mtrList.items);
        },
        .color => {
            const kids = try buildMathMLExpression(pool, mml, node.children.items, options.withColor(node.color));
            defer mml.allocator.free(kids);
            const styleId = try mml.makeNode(.mstyle, kids);
            try mml.setAttribute(styleId, "mathcolor", node.color);
            return styleId;
        },
        .font => {
            return try buildMathMLGroup(pool, mml, node.bodyNode, options.withFont(node.font));
        },
        .sizing => {
            const newOpts = options.havingSize(node.sizeIndex);
            const kids = try buildMathMLExpression(pool, mml, node.children.items, newOpts);
            defer mml.allocator.free(kids);
            return try mml.makeNode(.mstyle, kids);
        },
        .styling => {
            const newOpts = options.havingStyle(Style.fromStyleStr(node.styleStr));
            const kids = try buildMathMLExpression(pool, mml, node.children.items, newOpts);
            defer mml.allocator.free(kids);
            const stId = try mml.makeNode(.mstyle, kids);
            try mml.setAttribute(stId, "displaystyle", if (newOpts.style.isDisplay()) "true" else "false");
            return stId;
        },
        .overline => {
            const bodyId = try buildMathMLGroup(pool, mml, node.bodyNode, options);
            const bar = try mml.makeTextElement(.mo, "\xe2\x80\xbe");
            try mml.setAttribute(bar, "stretchy", "true");
            const kids: [2]u32 = [bodyId, bar];
            return try mml.makeNode(.mover, &kids);
        },
        .underline => {
            const bodyId = try buildMathMLGroup(pool, mml, node.bodyNode, options);
            const bar = try mml.makeTextElement(.mo, "\xe2\x80\xbe");
            try mml.setAttribute(bar, "stretchy", "true");
            const kids: [2]u32 = [bodyId, bar];
            return try mml.makeNode(.munder, &kids);
        },
        .horizBrace => {
            const baseId = try buildMathMLGroup(pool, mml, node.base, options);
            const brace = try stretchyMathMLNode(mml, node.label);
            const kids: [2]u32 = [baseId, brace];
            return try mml.makeNode(if (node.isOver) .mover else .munder, &kids);
        },
        .xArrow => {
            const arrow = try stretchyMathMLNode(mml, node.label);
            const upper = try buildMathMLGroup(pool, mml, node.bodyNode, options);
            if (node.below != NO_NODE) {
                const lower = try buildMathMLGroup(pool, mml, node.below, options);
                const kids: [3]u32 = [arrow, lower, upper];
                return try mml.makeNode(.munderover, &kids);
            }
            const kids: [2]u32 = [arrow, upper];
            return try mml.makeNode(.mover, &kids);
        },
        .enclose => {
            const bodyId = try buildMathMLGroup(pool, mml, node.bodyNode, options);
            const kids: [1]u32 = [bodyId];
            const enc = try mml.makeNode(.menclose, &kids);
            const notation: []const u8 = if (std.mem.eql(u8, node.label, "\\cancel"))
                "updiagonalstrike"
            else if (std.mem.eql(u8, node.label, "\\bcancel"))
                "downdiagonalstrike"
            else if (std.mem.eql(u8, node.label, "\\xcancel"))
                "updiagonalstrike downdiagonalstrike"
            else if (std.mem.eql(u8, node.label, "\\sout"))
                "horizontalstrike"
            else
                "box";
            try mml.setAttribute(enc, "notation", notation);
            return enc;
        },
        .phantom, .hphantom, .vphantom => {
            const bodyId = try buildMathMLGroup(pool, mml, node.bodyNode, options);
            const kids: [1]u32 = [bodyId];
            return try mml.makeNode(.mphantom, &kids);
        },
        .smash, .lap, .raisebox, .vcenter, .reflectbox, .pmb, .href, .html, .mclass, .text, .hbox => {
            return try buildMathMLGroup(pool, mml, node.bodyNode, options);
        },
        .rule => {
            const fm = options.fontMetrics();
            const w = calculateSizeWithMetrics(node.measurement, fm.ptPerEm, fm.xHeight, fm.quad, options.sizeMultiplier, options.maxSize) catch 0.0;
            return try mml.makeSpace(w);
        },
        .kern => {
            const fm = options.fontMetrics();
            const w = calculateSizeWithMetrics(node.measurement, fm.ptPerEm, fm.xHeight, fm.quad, options.sizeMultiplier, options.maxSize) catch 0.0;
            return try mml.makeSpace(w);
        },
        .verb => {
            const mt = try mml.makeTextElement(.mtext, node.text);
            try mml.setAttribute(mt, "mathvariant", "monospace");
            return mt;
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
            return try buildMathMLGroup(pool, mml, chosen, options);
        },
        else => {
            return try mml.makeNode(.mrow, &EMPTY_U32);
        },
    }
}

/// Build the complete `<math xmlns="http://www.w3.org/1998/Math/MathML"><semantics>...</semantics></math>` tree.
pub fn buildMathML(
    pool: *const NodePool,
    mml: *MathMLPool,
    tree: []const u32,
    texExpression: []const u8,
    options: Options,
    isDisplayMode: bool,
): !u32 {
    const exprNodes = try buildMathMLExpression(pool, mml, tree, options);
    defer mml.allocator.free(exprNodes);
    const rootRow = try makeRow(mml, exprNodes);

    const ann = try mml.makeTextElement(.annotation, texExpression);
    try mml.setAttribute(ann, "encoding", "application/x-tex");

    const semKids: [2]u32 = [rootRow, ann];
    const semantics = try mml.makeNode(.semantics, &semKids);

    const mathKids: [1]u32 = [semantics];
    const mathEl = try mml.makeNode(.math, &mathKids);
    try mml.setAttribute(mathEl, "xmlns", "http://www.w3.org/1998/Math/MathML");
    if (isDisplayMode) {
        try mml.setAttribute(mathEl, "display", "block");
    }
    return mathEl;
}
