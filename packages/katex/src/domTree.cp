// KaTeX Virtual DOM Tree (Span, Anchor, Img, SymbolNode, SvgNode, PathNode, LineNode, DocumentFragment)
// Ported from src/domTree.ts and src/tree.ts
const std = @import("std");
import { appendEscapedHtml, formatFixed4, hyphenate } from "./utils.cp";

pub const NO_DOM: u32 = 0xFFFFFFFF;

pub enum DomNodeKind {
    span,
    anchor,
    img,
    symbol,
    svg,
    path,
    line,
    fragment,
}

pub struct DomAttr {
    name: []const u8,
    value: []const u8,
}

pub struct CssProp {
    name: []const u8,
    value: []const u8,
}

pub struct DomNode {
    kind: DomNodeKind = .span,
    classes: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    attributes: std.ArrayListUnmanaged(DomAttr) = std.ArrayListUnmanaged(DomAttr).empty,
    styles: std.ArrayListUnmanaged(CssProp) = std.ArrayListUnmanaged(CssProp).empty,
    children: std.ArrayListUnmanaged(u32) = std.ArrayListUnmanaged(u32).empty,

    // Layout metrics (in em)
    height: f64 = 0.0,
    depth: f64 = 0.0,
    width: f64 = 0.0,
    maxFontSize: f64 = 0.0,
    italic: f64 = 0.0,
    skew: f64 = 0.0,

    // Kind-specific payload
    text: []const u8 = "",      // SymbolNode text / Img alt / PathNode pathName
    href: []const u8 = "",      // Anchor href
    src: []const u8 = "",       // Img src
    pathData: []const u8 = "",  // PathNode alternate SVG path data

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.classes.deinit(allocator);
        _.attributes.deinit(allocator);
        _.styles.deinit(allocator);
        _.children.deinit(allocator);
    }

    pub fn hasClass(className: []const u8): bool {
        for (c of _.classes.items) {
            if (std.mem.eql(u8, c, className)) return true;
        }
        return false;
    }

    pub fn getAttribute(name: []const u8): ([]const u8)? {
        for (a of _.attributes.items) {
            if (std.mem.eql(u8, a.name, name)) return a.value;
        }
        return null;
    }

    pub fn getStyle(name: []const u8): ([]const u8)? {
        for (st of _.styles.items) {
            if (std.mem.eql(u8, st.name, name)) return st.value;
        }
        return null;
    }
}

pub struct DomPool {
    allocator: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(DomNode) = std.ArrayListUnmanaged(DomNode).empty,
    ownedStrings: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,

    pub static fn init(allocator: std.mem.Allocator): DomPool {
        return DomPool{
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

    pub fn allocNode(*_, node: DomNode): !u32 {
        const id: u32 = @intCast(_.nodes.items.len);
        try _.nodes.append(_.allocator, node);
        return id;
    }

    pub fn get(id: u32): *const DomNode {
        const items = _.nodes.items;
        return &items[id];
    }

    pub fn getMut(*_, id: u32): *DomNode {
        return &_.nodes.items[id];
    }

    pub fn dupeString(*_, s: []const u8): ![]const u8 {
        const copy = try unsafe { _.allocator.dupe(u8, s) };
        try _.ownedStrings.append(_.allocator, copy);
        return copy;
    }

    pub fn makeEmStr(*_, val: f64): ![]const u8 {
        const num = try formatFixed4(_.allocator, val);
        defer { unsafe { _.allocator.free(num); } }
        let buf = try unsafe { _.allocator.alloc(u8, num.len + 2) };
        @memcpy(buf[0..num.len], num);
        buf[num.len] = 'e';
        buf[num.len + 1] = 'm';
        try _.ownedStrings.append(_.allocator, buf);
        return buf;
    }

    pub fn addClass(*_, id: u32, className: []const u8): !void {
        if (className.len == 0) return;
        let n = _.getMut(id);
        if (!n.hasClass(className)) {
            try n.classes.append(_.allocator, className);
        }
    }

    pub fn setAttribute(*_, id: u32, name: []const u8, value: []const u8): !void {
        let n = _.getMut(id);
        for (*a of n.attributes.items) {
            if (std.mem.eql(u8, a.name, name)) {
                a.value = value;
                return;
            }
        }
        try n.attributes.append(_.allocator, DomAttr{ name: name, value: value });
    }

    pub fn setStyle(*_, id: u32, name: []const u8, value: []const u8): !void {
        if (value.len == 0) return;
        let n = _.getMut(id);
        for (*st of n.styles.items) {
            if (std.mem.eql(u8, st.name, name)) {
                st.value = value;
                return;
            }
        }
        try n.styles.append(_.allocator, CssProp{ name: name, value: value });
    }

    pub fn appendChild(*_, parentId: u32, childId: u32): !void {
        if (childId == NO_DOM) return;
        try _.nodes.items[parentId].children.append(_.allocator, childId);
    }

    pub fn makeSpan(*_, classes: []const []const u8, children: []const u32): !u32 {
        let node = DomNode{ kind: .span };
        for (c of classes) {
            if (c.len > 0) try node.classes.append(_.allocator, c);
        }
        for (cid of children) {
            if (cid != NO_DOM) try node.children.append(_.allocator, cid);
        }
        return try _.allocNode(node);
    }

    pub fn makeAnchor(*_, href: []const u8, classes: []const []const u8, children: []const u32): !u32 {
        let node = DomNode{ kind: .anchor, href: href };
        for (c of classes) {
            if (c.len > 0) try node.classes.append(_.allocator, c);
        }
        for (cid of children) {
            if (cid != NO_DOM) try node.children.append(_.allocator, cid);
        }
        return try _.allocNode(node);
    }

    pub fn makeImg(*_, src: []const u8, alt: []const u8): !u32 {
        return try _.allocNode(DomNode{
            kind: .img,
            src: src,
            text: alt,
        });
    }

    pub fn makeSymbol(
        *_,
        text: []const u8,
        height: f64,
        depth: f64,
        italic: f64,
        skew: f64,
        width: f64,
        classes: []const []const u8,
    ): !u32 {
        let node = DomNode{
            kind: .symbol,
            text: text,
            height: height,
            depth: depth,
            italic: italic,
            skew: skew,
            width: width,
        };
        for (c of classes) {
            if (c.len > 0) try node.classes.append(_.allocator, c);
        }
        return try _.allocNode(node);
    }

    pub fn makeSvg(*_, children: []const u32): !u32 {
        let node = DomNode{ kind: .svg };
        for (cid of children) {
            if (cid != NO_DOM) try node.children.append(_.allocator, cid);
        }
        return try _.allocNode(node);
    }

    pub fn makePath(*_, pathName: []const u8, pathData: []const u8): !u32 {
        return try _.allocNode(DomNode{
            kind: .path,
            text: pathName,
            pathData: pathData,
        });
    }

    pub fn makeLine(*_): !u32 {
        return try _.allocNode(DomNode{ kind: .line });
    }

    pub fn makeFragment(*_, children: []const u32): !u32 {
        let node = DomNode{ kind: .fragment };
        for (cid of children) {
            if (cid != NO_DOM) try node.children.append(_.allocator, cid);
        }
        return try _.allocNode(node);
    }

    /// Update height, depth, and maxFontSize of `parentId` from its children.
    pub fn sizeElementFromChildren(*_, parentId: u32) {
        const children = _.nodes.items[parentId].children.items;
        let maxH: f64 = 0.0;
        let maxD: f64 = 0.0;
        let maxF: f64 = 0.0;
        for (cid of children) {
            const ch = _.get(cid);
            if (ch.height > maxH) maxH = ch.height;
            if (ch.depth > maxD) maxD = ch.depth;
            if (ch.maxFontSize > maxF) maxF = ch.maxFontSize;
        }
        _.nodes.items[parentId].height = maxH;
        _.nodes.items[parentId].depth = maxD;
        _.nodes.items[parentId].maxFontSize = maxF;
    }

    /// Serialize any DomNode tree to HTML markup.
    pub fn toMarkup(id: u32, allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        try _.writeMarkup(id, allocator, &out);
        return try out.toOwnedSlice(allocator);
    }

    pub fn writeMarkup(id: u32, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (id == NO_DOM) return;
        const n = _.get(id);

        switch (n.kind) {
            .fragment => {
                for (cid of n.children.items) {
                    try _.writeMarkup(cid, allocator, out);
                }
            },
            .span => {
                try out.appendSlice(allocator, "<span");
                try DomPool.writeClassesStylesAttrs(n, allocator, out);
                try out.append(allocator, '>');
                for (cid of n.children.items) {
                    try _.writeMarkup(cid, allocator, out);
                }
                try out.appendSlice(allocator, "</span>");
            },
            .anchor => {
                try out.appendSlice(allocator, "<a href=\"");
                try appendEscapedHtml(allocator, out, n.href);
                try out.append(allocator, '"');
                try DomPool.writeClassesStylesAttrs(n, allocator, out);
                try out.append(allocator, '>');
                for (cid of n.children.items) {
                    try _.writeMarkup(cid, allocator, out);
                }
                try out.appendSlice(allocator, "</a>");
            },
            .img => {
                try out.appendSlice(allocator, "<img src=\"");
                try appendEscapedHtml(allocator, out, n.src);
                try out.appendSlice(allocator, "\" alt=\"");
                try appendEscapedHtml(allocator, out, n.text);
                try out.append(allocator, '"');
                try DomPool.writeClassesStylesAttrs(n, allocator, out);
                try out.appendSlice(allocator, "/>");
            },
            .symbol => {
                let needsSpan = n.classes.items.len > 0 || n.styles.items.len > 0 || n.attributes.items.len > 0;
                if (needsSpan) {
                    try out.appendSlice(allocator, "<span");
                    try DomPool.writeClassesStylesAttrs(n, allocator, out);
                    try out.append(allocator, '>');
                    try appendEscapedHtml(allocator, out, n.text);
                    try out.appendSlice(allocator, "</span>");
                } else {
                    try appendEscapedHtml(allocator, out, n.text);
                }
            },
            .svg => {
                try out.appendSlice(allocator, "<svg xmlns=\"http://www.w3.org/2000/svg\"");
                try DomPool.writeClassesStylesAttrs(n, allocator, out);
                try out.append(allocator, '>');
                for (cid of n.children.items) {
                    try _.writeMarkup(cid, allocator, out);
                }
                try out.appendSlice(allocator, "</svg>");
            },
            .path => {
                try out.appendSlice(allocator, "<path d=\"");
                try appendEscapedHtml(allocator, out, n.pathData);
                try out.appendSlice(allocator, "\"/>");
            },
            .line => {
                try out.appendSlice(allocator, "<line");
                try DomPool.writeClassesStylesAttrs(n, allocator, out);
                try out.appendSlice(allocator, "/>");
            },
        }
    }

    static fn writeClassesStylesAttrs(n: *const DomNode, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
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
        if (n.styles.items.len > 0) {
            try out.appendSlice(allocator, " style=\"");
            let i: usize = 0;
            while (i < n.styles.items.len) {
                if (i > 0) try out.append(allocator, ';');
                const hy = try hyphenate(allocator, n.styles.items[i].name);
                defer { unsafe { allocator.free(hy); } }
                try out.appendSlice(allocator, hy);
                try out.append(allocator, ':');
                try appendEscapedHtml(allocator, out, n.styles.items[i].value);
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
    }

    /// Extract plain text content from a DomNode tree.
    pub fn toText(id: u32, allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        try _.writeText(id, allocator, &out);
        return try out.toOwnedSlice(allocator);
    }

    fn writeText(id: u32, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (id == NO_DOM) return;
        const n = _.get(id);
        if (n.kind == .symbol) {
            try out.appendSlice(allocator, n.text);
        } else {
            for (cid of n.children.items) {
                try _.writeText(cid, allocator, out);
            }
        }
    }
}
