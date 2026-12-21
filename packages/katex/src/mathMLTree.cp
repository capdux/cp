// KaTeX Virtual MathML Tree (MathNode, TextNode, SpaceNode)
// Ported from src/mathMLTree.ts
const std = @import("std");
import { appendEscapedHtml, formatFixed4 } from "./utils.cp";

pub const NO_MML: u32 = 0xFFFFFFFF;

pub enum MathNodeType {
    math,
    annotation,
    semantics,
    mtext,
    mn,
    mo,
    mi,
    mspace,
    mover,
    munder,
    munderover,
    msup,
    msub,
    msubsup,
    mfrac,
    mroot,
    msqrt,
    mtable,
    mtr,
    mtd,
    mlabeledtr,
    mrow,
    menclose,
    mstyle,
    mpadded,
    mphantom,
    mglyph,
    text_node,
    space_node,

    pub fn tagName(): []const u8 {
        return switch (_) {
            .math => "math",
            .annotation => "annotation",
            .semantics => "semantics",
            .mtext => "mtext",
            .mn => "mn",
            .mo => "mo",
            .mi => "mi",
            .mspace => "mspace",
            .mover => "mover",
            .munder => "munder",
            .munderover => "munderover",
            .msup => "msup",
            .msub => "msub",
            .msubsup => "msubsup",
            .mfrac => "mfrac",
            .mroot => "mroot",
            .msqrt => "msqrt",
            .mtable => "mtable",
            .mtr => "mtr",
            .mtd => "mtd",
            .mlabeledtr => "mlabeledtr",
            .mrow => "mrow",
            .menclose => "menclose",
            .mstyle => "mstyle",
            .mpadded => "mpadded",
            .mphantom => "mphantom",
            .mglyph => "mglyph",
            .text_node => "",
            .space_node => "",
        };
    }
}

pub struct MathAttr {
    name: []const u8,
    value: []const u8,
}

pub struct MathMLNode {
    kind: MathNodeType = .mrow,
    attributes: std.ArrayListUnmanaged(MathAttr) = std.ArrayListUnmanaged(MathAttr).empty,
    classes: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    children: std.ArrayListUnmanaged(u32) = std.ArrayListUnmanaged(u32).empty,
    text: []const u8 = "",
    widthEm: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attributes.deinit(allocator);
        _.classes.deinit(allocator);
        _.children.deinit(allocator);
    }

    pub fn getAttribute(name: []const u8): ([]const u8)? {
        for (a of _.attributes.items) {
            if (std.mem.eql(u8, a.name, name)) return a.value;
        }
        return null;
    }
}

pub struct MathMLPool {
    allocator: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(MathMLNode) = std.ArrayListUnmanaged(MathMLNode).empty,
    ownedStrings: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,

    pub static fn init(allocator: std.mem.Allocator): MathMLPool {
        return MathMLPool{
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

    pub fn allocNode(*_, node: MathMLNode): !u32 {
        const id: u32 = @intCast(_.nodes.items.len);
        try _.nodes.append(_.allocator, node);
        return id;
    }

    pub fn get(id: u32): *const MathMLNode {
        const items = _.nodes.items;
        return &items[id];
    }

    pub fn getMut(*_, id: u32): *MathMLNode {
        return &_.nodes.items[id];
    }

    pub fn dupeString(*_, s: []const u8): ![]const u8 {
        const copy = try unsafe { _.allocator.dupe(u8, s) };
        try _.ownedStrings.append(_.allocator, copy);
        return copy;
    }

    pub fn makeNode(*_, kind: MathNodeType, children: []const u32): !u32 {
        let node = MathMLNode{ kind: kind };
        for (cid of children) {
            if (cid != NO_MML) try node.children.append(_.allocator, cid);
        }
        return try _.allocNode(node);
    }

    pub fn makeText(*_, text: []const u8): !u32 {
        return try _.allocNode(MathMLNode{
            kind: .text_node,
            text: text,
        });
    }

    pub fn makeTextElement(*_, kind: MathNodeType, text: []const u8): !u32 {
        const tId = try _.makeText(text);
        const kids: [1]u32 = [tId];
        return try _.makeNode(kind, &kids);
    }

    pub fn makeSpace(*_, widthEm: f64): !u32 {
        // Choose Unicode space character when matching standard TeX widths, else <mspace>
        let ch: []const u8 = "";
        if (widthEm >= 0.05555 && widthEm <= 0.05556) {
            ch = "\xe2\x80\x8a"; // U+200A hair space (1mu)
        } else if (widthEm >= 0.1666 && widthEm <= 0.1667) {
            ch = "\xe2\x80\x89"; // U+2009 thin space (3mu)
        } else if (widthEm >= 0.2222 && widthEm <= 0.2223) {
            ch = "\xe2\x81\x9f"; // U+205F medium mathematical space (4mu)
        } else if (widthEm >= 0.2777 && widthEm <= 0.2778) {
            ch = "\xe2\x80\x85"; // U+2005 four-per-em space (5mu)
        } else if (widthEm >= 0.3333 && widthEm <= 0.3334) {
            ch = "\xe2\x80\x84"; // U+2004 three-per-em space (6mu)
        }
        if (ch.len > 0) {
            return try _.makeTextElement(.mtext, ch);
        }
        return try _.allocNode(MathMLNode{
            kind: .space_node,
            widthEm: widthEm,
        });
    }

    pub fn setAttribute(*_, id: u32, name: []const u8, value: []const u8): !void {
        let n = _.getMut(id);
        for (*a of n.attributes.items) {
            if (std.mem.eql(u8, a.name, name)) {
                a.value = value;
                return;
            }
        }
        try n.attributes.append(_.allocator, MathAttr{ name: name, value: value });
    }

    pub fn appendChild(*_, parentId: u32, childId: u32): !void {
        if (childId == NO_MML) return;
        try _.nodes.items[parentId].children.append(_.allocator, childId);
    }

    /// Serialize MathML tree to XML/HTML string.
    pub fn toMarkup(id: u32, allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        try _.writeMarkup(id, allocator, &out);
        return try out.toOwnedSlice(allocator);
    }

    pub fn writeMarkup(id: u32, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (id == NO_MML) return;
        const n = _.get(id);

        if (n.kind == .text_node) {
            try appendEscapedHtml(allocator, out, n.text);
            return;
        }
        if (n.kind == .space_node) {
            const num = try formatFixed4(allocator, n.widthEm);
            defer { unsafe { allocator.free(num); } }
            try out.appendSlice(allocator, "<mspace width=\"");
            try out.appendSlice(allocator, num);
            try out.appendSlice(allocator, "em\"/>");
            return;
        }

        const tag = n.kind.tagName();
        try out.append(allocator, '<');
        try out.appendSlice(allocator, tag);

        if (n.classes.items.len > 0) {
            try out.appendSlice(allocator, " class=\"");
            let i: usize = 0;
            while (i < n.classes.items.len) {
                if (i > 0) try out.append(allocator, ' ');
                try appendEscapedHtml(allocator, out, n.classes.items[i]);
                i += 1;
            }
            try out.append(allocator, '"');
        }

        for (attr of n.attributes.items) {
            try out.append(allocator, ' ');
            try out.appendSlice(allocator, attr.name);
            try out.appendSlice(allocator, "=\"");
            try appendEscapedHtml(allocator, out, attr.value);
            try out.append(allocator, '"');
        }

        try out.append(allocator, '>');
        for (cid of n.children.items) {
            try _.writeMarkup(cid, allocator, out);
        }
        try out.appendSlice(allocator, "</");
        try out.appendSlice(allocator, tag);
        try out.append(allocator, '>');
    }

    /// Extract plain text content from MathML tree.
    pub fn toText(id: u32, allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        try _.writeText(id, allocator, &out);
        return try out.toOwnedSlice(allocator);
    }

    fn writeText(id: u32, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (id == NO_MML) return;
        const n = _.get(id);
        if (n.kind == .text_node) {
            try out.appendSlice(allocator, n.text);
        } else if (n.kind == .space_node) {
            try out.append(allocator, ' ');
        } else {
            for (cid of n.children.items) {
                try _.writeText(cid, allocator, out);
            }
        }
    }
}
