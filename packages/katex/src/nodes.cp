// KaTeX ParseNode AST & Arena Pool
// Ported from src/types/nodes.ts and src/parseNode.ts
const std = @import("std");
import { Mode, StyleStr, AtomGroup, Measurement, DomType } from "./types.cp";
import { SourceLocation } from "./sourceLocation.cp";

pub const NO_NODE: u32 = 0xFFFFFFFF;

pub enum NodeType {
    ordgroup,
    mathord,
    textord,
    atom,
    spacing,
    accent_token,
    op_token,
    color_token,
    raw,
    url,
    size,
    supsub,
    genfrac,
    sqrt,
    accent,
    accentUnder,
    op,
    operatorname,
    delimsizing,
    leftright,
    leftright_right,
    middle,
    array,
    color,
    font,
    sizing,
    styling,
    overline,
    underline,
    horizBrace,
    xArrow,
    enclose,
    phantom,
    hphantom,
    vphantom,
    smash,
    lap,
    rule,
    kern,
    raisebox,
    vcenter,
    reflectbox,
    pmb,
    href,
    html,
    htmlmathml,
    includegraphics,
    verb,
    text,
    hbox,
    mclass,
    mathchoice,
    infix,
    cr,
    tag,
    internal,
    cdlabel,
    cdlabelparent,

    pub fn toString(): []const u8 {
        return switch (_) {
            .ordgroup => "ordgroup",
            .mathord => "mathord",
            .textord => "textord",
            .atom => "atom",
            .spacing => "spacing",
            .accent_token => "accent-token",
            .op_token => "op-token",
            .color_token => "color-token",
            .raw => "raw",
            .url => "url",
            .size => "size",
            .supsub => "supsub",
            .genfrac => "genfrac",
            .sqrt => "sqrt",
            .accent => "accent",
            .accentUnder => "accentUnder",
            .op => "op",
            .operatorname => "operatorname",
            .delimsizing => "delimsizing",
            .leftright => "leftright",
            .leftright_right => "leftright-right",
            .middle => "middle",
            .array => "array",
            .color => "color",
            .font => "font",
            .sizing => "sizing",
            .styling => "styling",
            .overline => "overline",
            .underline => "underline",
            .horizBrace => "horizBrace",
            .xArrow => "xArrow",
            .enclose => "enclose",
            .phantom => "phantom",
            .hphantom => "hphantom",
            .vphantom => "vphantom",
            .smash => "smash",
            .lap => "lap",
            .rule => "rule",
            .kern => "kern",
            .raisebox => "raisebox",
            .vcenter => "vcenter",
            .reflectbox => "reflectbox",
            .pmb => "pmb",
            .href => "href",
            .html => "html",
            .htmlmathml => "htmlmathml",
            .includegraphics => "includegraphics",
            .verb => "verb",
            .text => "text",
            .hbox => "hbox",
            .mclass => "mclass",
            .mathchoice => "mathchoice",
            .infix => "infix",
            .cr => "cr",
            .tag => "tag",
            .internal => "internal",
            .cdlabel => "cdlabel",
            .cdlabelparent => "cdlabelparent",
        };
    }
}

pub enum ColAlignType {
    align_col,
    separator,
}

pub struct ColSpec {
    kind: ColAlignType = .align_col,
    alignChar: u8 = 'c', // 'l', 'c', 'r'
    pregap: f64? = null,
    postgap: f64? = null,
    separator: []const u8 = "", // "|" or ":"
}

pub struct ArrayRow {
    cells: std.ArrayListUnmanaged(u32) = std.ArrayListUnmanaged(u32).empty,
    rowGap: Measurement? = null,
    hasTag: bool = false,
    tagNode: u32 = NO_NODE,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.cells.deinit(allocator);
    }
}

pub struct ParseNode {
    kind: NodeType = .ordgroup,
    mode: Mode = .math,
    loc: SourceLocation? = null,

    // Common text / label / name / color / font / delim / url
    text: []const u8 = "",
    label: []const u8 = "",
    delim: []const u8 = "",
    rightDelim: []const u8 = "",
    color: []const u8 = "",
    bgColor: []const u8 = "",
    font: []const u8 = "",
    mclass: []const u8 = "mord",
    alignment: []const u8 = "",

    // Atom family for .atom nodes
    family: AtomGroup = .bin,

    // Style & sizing parameters
    styleStr: StyleStr = .text,
    hasExplicitStyle: bool = false,
    sizeIndex: u8 = 6,
    delimSize: u8 = 1,

    // Measurements
    measurement: Measurement = Measurement{},
    measurement2: Measurement = Measurement{},
    measurement3: Measurement = Measurement{},
    hasMeasurement: bool = false,
    hasMeasurement2: bool = false,
    hasMeasurement3: bool = false,
    barSize: Measurement? = null,

    // Boolean flags
    semisimple: bool = false,
    continued: bool = false,
    hasBarLine: bool = true,
    isStretchy: bool = false,
    isShifty: bool = true,
    isOver: bool = true,
    limits: bool = false,
    alwaysHandleSupSub: bool = false,
    suppressBaseShift: bool = false,
    symbol: bool = false,
    star: bool = false,
    smashHeight: bool = false,
    smashDepth: bool = false,
    newLine: bool = false,
    addJot: bool = false,
    hskipBeforeAndAfter: bool = false,
    isCD: bool = false,
    arraystretch: f64 = 1.0,
    colSeparationType: []const u8 = "",

    // Single child references (indices into NodePool)
    base: u32 = NO_NODE,
    sup: u32 = NO_NODE,
    sub: u32 = NO_NODE,
    numer: u32 = NO_NODE,
    denom: u32 = NO_NODE,
    index: u32 = NO_NODE, // for \sqrt[index]{body}
    bodyNode: u32 = NO_NODE,
    below: u32 = NO_NODE, // for \xrightarrow[below]{above}
    displayNode: u32 = NO_NODE,
    textNode: u32 = NO_NODE,
    scriptNode: u32 = NO_NODE,
    scriptscriptNode: u32 = NO_NODE,

    // Child list (for ordgroup, leftright, color, sizing, styling, text, etc.)
    children: std.ArrayListUnmanaged(u32) = std.ArrayListUnmanaged(u32).empty,

    // Array/matrix rows & column specifications
    rows: std.ArrayListUnmanaged(ArrayRow) = std.ArrayListUnmanaged(ArrayRow).empty,
    cols: std.ArrayListUnmanaged(ColSpec) = std.ArrayListUnmanaged(ColSpec).empty,
    hlinesBeforeRow: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty, // 0=none, 1=solid, 2=dashed

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.children.deinit(allocator);
        for (*r of _.rows.items) {
            r.deinit(allocator);
        }
        _.rows.deinit(allocator);
        _.cols.deinit(allocator);
        _.hlinesBeforeRow.deinit(allocator);
    }
}

pub struct NodePool {
    allocator: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(ParseNode) = std.ArrayListUnmanaged(ParseNode).empty,
    ownedStrings: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,

    pub static fn init(allocator: std.mem.Allocator): NodePool {
        return NodePool{
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        for (*n of _.nodes.items) {
            n.deinit(_.allocator);
        }
        _.nodes.deinit(_.allocator);
        for (s of _.ownedStrings.items) {
            unsafe { _.allocator.free(s); }
        }
        _.ownedStrings.deinit(_.allocator);
    }

    pub fn allocNode(*_, node: ParseNode): !u32 {
        const id: u32 = @intCast(_.nodes.items.len);
        try _.nodes.append(_.allocator, node);
        return id;
    }

    pub fn get(id: u32): *const ParseNode {
        const items = _.nodes.items;
        return &items[id];
    }

    pub fn getMut(*_, id: u32): *ParseNode {
        return &_.nodes.items[id];
    }

    pub fn dupeString(*_, s: []const u8): ![]const u8 {
        const copy = try unsafe { _.allocator.dupe(u8, s) };
        try _.ownedStrings.append(_.allocator, copy);
        return copy;
    }

    pub fn appendChild(*_, parentId: u32, childId: u32): !void {
        try _.nodes.items[parentId].children.append(_.allocator, childId);
    }

    pub fn makeOrdgroup(*_, mode: Mode, items: []const u32, semisimple: bool): !u32 {
        let node = ParseNode{
            kind: .ordgroup,
            mode: mode,
            semisimple: semisimple,
        };
        for (cid of items) {
            try node.children.append(_.allocator, cid);
        }
        return try _.allocNode(node);
    }

    pub fn makeMathOrd(*_, mode: Mode, text: []const u8, loc: SourceLocation?): !u32 {
        return try _.allocNode(ParseNode{
            kind: .mathord,
            mode: mode,
            text: text,
            loc: loc,
        });
    }

    pub fn makeTextOrd(*_, mode: Mode, text: []const u8, loc: SourceLocation?): !u32 {
        return try _.allocNode(ParseNode{
            kind: .textord,
            mode: mode,
            text: text,
            loc: loc,
        });
    }

    pub fn makeAtom(*_, mode: Mode, family: AtomGroup, text: []const u8, loc: SourceLocation?): !u32 {
        return try _.allocNode(ParseNode{
            kind: .atom,
            mode: mode,
            family: family,
            text: text,
            loc: loc,
        });
    }

    pub fn makeSpacing(*_, mode: Mode, text: []const u8, loc: SourceLocation?): !u32 {
        return try _.allocNode(ParseNode{
            kind: .spacing,
            mode: mode,
            text: text,
            loc: loc,
        });
    }

    pub fn makeSupSub(*_, mode: Mode, base: u32, sup: u32, sub: u32): !u32 {
        return try _.allocNode(ParseNode{
            kind: .supsub,
            mode: mode,
            base: base,
            sup: sup,
            sub: sub,
        });
    }

    pub fn makeGenfrac(
        *_,
        mode: Mode,
        numer: u32,
        denom: u32,
        hasBarLine: bool,
        leftDelim: []const u8,
        rightDelim: []const u8,
        styleStr: StyleStr,
        hasExplicitStyle: bool,
        continued: bool,
    ): !u32 {
        return try _.allocNode(ParseNode{
            kind: .genfrac,
            mode: mode,
            numer: numer,
            denom: denom,
            hasBarLine: hasBarLine,
            delim: leftDelim,
            rightDelim: rightDelim,
            styleStr: styleStr,
            hasExplicitStyle: hasExplicitStyle,
            continued: continued,
        });
    }

    pub fn makeSqrt(*_, mode: Mode, bodyNode: u32, indexNode: u32): !u32 {
        return try _.allocNode(ParseNode{
            kind: .sqrt,
            mode: mode,
            bodyNode: bodyNode,
            index: indexNode,
        });
    }

    pub fn makeOp(*_, mode: Mode, name: []const u8, limits: bool, symbol: bool): !u32 {
        return try _.allocNode(ParseNode{
            kind: .op,
            mode: mode,
            text: name,
            limits: limits,
            symbol: symbol,
        });
    }

    pub fn makeAccent(*_, mode: Mode, label: []const u8, base: u32, isStretchy: bool, isShifty: bool): !u32 {
        return try _.allocNode(ParseNode{
            kind: .accent,
            mode: mode,
            label: label,
            base: base,
            isStretchy: isStretchy,
            isShifty: isShifty,
        });
    }

    pub fn makeColor(*_, mode: Mode, color: []const u8, items: []const u32): !u32 {
        let node = ParseNode{
            kind: .color,
            mode: mode,
            color: color,
        };
        for (cid of items) {
            try node.children.append(_.allocator, cid);
        }
        return try _.allocNode(node);
    }

    pub fn makeFont(*_, mode: Mode, font: []const u8, bodyNode: u32): !u32 {
        return try _.allocNode(ParseNode{
            kind: .font,
            mode: mode,
            font: font,
            bodyNode: bodyNode,
        });
    }

    pub fn makeKern(*_, mode: Mode, dim: Measurement): !u32 {
        return try _.allocNode(ParseNode{
            kind: .kern,
            mode: mode,
            measurement: dim,
            hasMeasurement: true,
        });
    }

    pub fn count(): usize {
        return _.nodes.items.len;
    }

    /// Recursively check if a node is a single-character box (for italic/accent placement).
    pub fn isCharacterBox(id: u32): bool {
        if (id == NO_NODE) return false;
        const n = _.get(id);
        return switch (n.kind) {
            .mathord, .textord, .atom => true,
            .ordgroup => if (n.children.items.len == 1) _.isCharacterBox(n.children.items[0]) else false,
            .font => _.isCharacterBox(n.bodyNode),
            .color => if (n.children.items.len == 1) _.isCharacterBox(n.children.items[0]) else false,
            else => false,
        };
    }

    /// Unwrap ordgroup to get a list of children, or a 1-element slice if not ordgroup.
    pub fn ordargument(id: u32): []const u32 {
        if (id == NO_NODE) return &EMPTY_IDS;
        const n = _.get(id);
        if (n.kind == .ordgroup) {
            return n.children.items;
        }
        return &EMPTY_IDS;
    }
}

const EMPTY_IDS: [0]u32 = [];
