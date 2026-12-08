// KaTeX AMScd Commutative Diagram Parser & Cell Builder
// Ported from src/environments/cd.ts
const std = @import("std");
import { Mode } from "./types.cp";
import { NodePool, ParseNode, ArrayRow, ColSpec, NO_NODE } from "./nodes.cp";
import { DomPool, NO_DOM } from "./domTree.cp";
import { Options } from "./options.cp";
import { stretchySvgSpan } from "./stretchy.cp";
import { makeVList, VListChild, makeLineSpan } from "./buildCommon.cp";

const EMPTY_U32: [0]u32 = [];
const EMPTY_STRS: [0][]const u8 = [];

pub enum CdArrowDir {
    right,      // @>>>
    left,       // @<<<
    down,       // @VVV
    up,         // @AAA
    horiz_eq,   // @===
    vert_eq,    // @|||
    empty,      // @.
    none,
}

pub struct CdArrowSpec {
    dir: CdArrowDir = .none,
    labelAboveOrLeft: []const u8 = "",
    labelBelowOrRight: []const u8 = "",
    consumedBytes: usize = 0,

    pub fn isHorizontal(): bool {
        return _.dir == .right || _.dir == .left || _.dir == .horiz_eq;
    }

    pub fn isVertical(): bool {
        return _.dir == .down || _.dir == .up || _.dir == .vert_eq;
    }

    pub fn stretchyLabel(): []const u8 {
        return switch (_.dir) {
            .right => "\\xrightarrow",
            .left => "\\xleftarrow",
            .horiz_eq => "\\xlongequal",
            .down => "\\downarrow",
            .up => "\\uparrow",
            .vert_eq => "\\Vert",
            else => "",
        };
    }
}

/// Parse an AMScd arrow command starting at `@` in `src[pos..]`.
/// Supports: `@>above>below>`, `@<above<below<`, `@VleftVrightV`, `@AleftArightA`,
/// `@=`, `@|`, `@.`.
pub fn parseCdArrow(src: []const u8, pos: usize): CdArrowSpec {
    if (pos >= src.len || src[pos] != '@') {
        return CdArrowSpec{ dir: .none, consumedBytes: 0 };
    }
    if (pos + 1 >= src.len) {
        return CdArrowSpec{ dir: .none, consumedBytes: 1 };
    }

    const ch = src[pos + 1];
    if (ch == '.') {
        return CdArrowSpec{ dir: .empty, consumedBytes: 2 };
    }
    if (ch == '=') {
        let p = pos + 1;
        while (p < src.len && src[p] == '=') {
            p += 1;
        }
        return CdArrowSpec{ dir: .horiz_eq, consumedBytes: p - pos };
    }
    if (ch == '|') {
        let p = pos + 1;
        while (p < src.len && src[p] == '|') {
            p += 1;
        }
        return CdArrowSpec{ dir: .vert_eq, consumedBytes: p - pos };
    }

    const dir: CdArrowDir = switch (ch) {
        '>' => .right,
        '<' => .left,
        'V' => .down,
        'A' => .up,
        else => return CdArrowSpec{ dir: .none, consumedBytes: 1 },
    };

    // Scan first label up to second delimiter `ch`
    let p = pos + 2;
    const label1Start = p;
    let braceDepth: usize = 0;
    while (p < src.len) {
        const c = src[p];
        if (c == '{') {
            braceDepth += 1;
        } else if (c == '}' && braceDepth > 0) {
            braceDepth -= 1;
        } else if (c == ch && braceDepth == 0) {
            break;
        }
        p += 1;
    }
    const label1 = src[label1Start..p];
    if (p >= src.len) {
        return CdArrowSpec{
            dir: dir,
            labelAboveOrLeft: label1,
            consumedBytes: p - pos,
        };
    }
    p += 1; // consume second delimiter

    // Scan second label up to third delimiter `ch`
    const label2Start = p;
    braceDepth = 0;
    while (p < src.len) {
        const c = src[p];
        if (c == '{') {
            braceDepth += 1;
        } else if (c == '}' && braceDepth > 0) {
            braceDepth -= 1;
        } else if (c == ch && braceDepth == 0) {
            break;
        }
        p += 1;
    }
    const label2 = src[label2Start..p];
    if (p < src.len && src[p] == ch) {
        p += 1; // consume third delimiter
    }

    return CdArrowSpec{
        dir: dir,
        labelAboveOrLeft: label1,
        labelBelowOrRight: label2,
        consumedBytes: p - pos,
    };
}

pub struct CdCell {
    isArrow: bool = false,
    arrow: CdArrowSpec = CdArrowSpec{},
    text: []const u8 = "",
}

pub struct CdRow {
    cells: std.ArrayListUnmanaged(CdCell) = std.ArrayListUnmanaged(CdCell).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.cells.deinit(allocator);
    }
}

pub struct CdDiagram {
    allocator: std.mem.Allocator,
    rows: std.ArrayListUnmanaged(CdRow) = std.ArrayListUnmanaged(CdRow).empty,

    pub static fn init(allocator: std.mem.Allocator): CdDiagram {
        return CdDiagram{ allocator: allocator };
    }

    pub fn deinit(*_) {
        for (*r of _.rows.items) {
            r.deinit(_.allocator);
        }
        _.rows.deinit(_.allocator);
    }

    pub fn rowCount(): usize {
        return _.rows.items.len;
    }

    pub fn maxCols(): usize {
        let m: usize = 0;
        for (r of _.rows.items) {
            if (r.cells.items.len > m) m = r.cells.items.len;
        }
        return m;
    }
}

/// Parse the body of a `\begin{CD}...\end{CD}` diagram into structured rows and cells.
pub fn parseCdDiagram(allocator: std.mem.Allocator, body: []const u8): !CdDiagram {
    let diag = CdDiagram.init(allocator);
    errdefer diag.deinit();

    let curRow = CdRow{};
    errdefer curRow.deinit(allocator);

    let i: usize = 0;
    let textStart: usize = 0;

    while (i < body.len) {
        if (body[i] == '@' && i + 1 < body.len) {
            const trimmed = std.mem.trim(u8, body[textStart..i], " \t\r\n");
            if (trimmed.len > 0) {
                try curRow.cells.append(allocator, CdCell{
                    isArrow: false,
                    text: trimmed,
                });
            }
            const arrow = parseCdArrow(body, i);
            if (arrow.dir != .none) {
                try curRow.cells.append(allocator, CdCell{
                    isArrow: true,
                    arrow: arrow,
                });
                i += arrow.consumedBytes;
                textStart = i;
                continue;
            }
        } else if (body[i] == '\\' && i + 1 < body.len && body[i + 1] == '\\') {
            const trimmed = std.mem.trim(u8, body[textStart..i], " \t\r\n");
            if (trimmed.len > 0) {
                try curRow.cells.append(allocator, CdCell{
                    isArrow: false,
                    text: trimmed,
                });
            }
            try diag.rows.append(allocator, curRow);
            curRow = CdRow{};
            i += 2;
            textStart = i;
            continue;
        }
        i += 1;
    }

    const tail = std.mem.trim(u8, body[textStart..], " \t\r\n");
    if (tail.len > 0) {
        try curRow.cells.append(allocator, CdCell{
            isArrow: false,
            text: tail,
        });
    }
    if (curRow.cells.items.len > 0) {
        try diag.rows.append(allocator, curRow);
    } else {
        curRow.deinit(allocator);
    }

    return diag;
}

/// Build an HTML DOM span for a single CD arrow cell.
pub fn buildCdArrowDom(dom: *DomPool, arrow: CdArrowSpec, options: Options): !u32 {
    if (arrow.dir == .empty || arrow.dir == .none) {
        return try dom.makeSpan(&EMPTY_STRS, &EMPTY_U32);
    }
    if (arrow.isHorizontal()) {
        const arrowSpan = try stretchySvgSpan(dom, arrow.stretchyLabel(), options);
        const classes: [2][]const u8 = ["mrel", "cd-arrow"];
        const kids: [1]u32 = [arrowSpan];
        const outerId = try dom.makeSpan(&classes, &kids);
        dom.sizeElementFromChildren(outerId);
        return outerId;
    }

    // Vertical arrow (up, down, or double vertical equals)
    const glyph: []const u8 = switch (arrow.dir) {
        .down => "\xe2\x86\x93",
        .up => "\xe2\x86\x91",
        .vert_eq => "\xe2\x80\x96",
        else => "",
    };
    const symClasses: [2][]const u8 = ["mrel", "cd-vert-arrow"];
    const symId = try dom.makeSymbol(glyph, 1.0, 0.5, 0.0, 0.0, 0.5, &symClasses);
    const vChildren: [1]VListChild = [VListChild{ domId: symId, shift: 0.0 }];
    return try makeVList(dom, &vChildren);
}

/// Build an HTML label span for a CD arrow label (positioned left, right, above, or below).
pub fn buildCdLabelDom(dom: *DomPool, side: []const u8, labelDom: u32, options: Options): !u32 {
    const fm = options.fontMetrics();
    const axis = fm.axisHeight;
    const classes: [2][]const u8 = ["cd-label", side];
    const kids: [1]u32 = [labelDom];
    const spanId = try dom.makeSpan(&classes, &kids);
    if (std.mem.eql(u8, side, "cd-label-left")) {
        const mr = try dom.makeEmStr(0.3);
        try dom.setStyle(spanId, "marginRight", mr);
    } else if (std.mem.eql(u8, side, "cd-label-right")) {
        const ml = try dom.makeEmStr(0.3);
        try dom.setStyle(spanId, "marginLeft", ml);
    } else {
        const topStr = try dom.makeEmStr(-axis);
        try dom.setStyle(spanId, "top", topStr);
    }
    dom.sizeElementFromChildren(spanId);
    return spanId;
}

/// Convert a parsed `CdDiagram` into a `ParseNode` of kind `.array` with `isCD = true`.
pub fn cdDiagramToParseNode(pool: *NodePool, diag: *const CdDiagram): !u32 {
    let rows = std.ArrayListUnmanaged(ArrayRow).empty;
    errdefer {
        for (*r of rows.items) r.deinit(pool.allocator);
        rows.deinit(pool.allocator);
    }

    for (cdRow of diag.rows.items) {
        let arrRow = ArrayRow{};
        errdefer arrRow.deinit(pool.allocator);
        for (cell of cdRow.cells.items) {
            if (cell.isArrow) {
                const arrowNode = try pool.allocNode(ParseNode{
                    kind: .xArrow,
                    mode: .math,
                    label: cell.arrow.stretchyLabel(),
                    text: cell.arrow.labelAboveOrLeft,
                    alignment: cell.arrow.labelBelowOrRight,
                });
                try arrRow.cells.append(pool.allocator, arrowNode);
            } else {
                const txtNode = try pool.makeMathOrd(.math, cell.text, null);
                try arrRow.cells.append(pool.allocator, txtNode);
            }
        }
        try rows.append(pool.allocator, arrRow);
    }

    let cols = std.ArrayListUnmanaged(ColSpec).empty;
    const maxC = diag.maxCols();
    let c: usize = 0;
    while (c < maxC) {
        try cols.append(pool.allocator, ColSpec{ alignChar: 'c' });
        c += 1;
    }

    return try pool.allocNode(ParseNode{
        kind: .array,
        mode: .math,
        label: "CD",
        isCD: true,
        colSeparationType: "CD",
        rows: rows,
        cols: cols,
    });
}
