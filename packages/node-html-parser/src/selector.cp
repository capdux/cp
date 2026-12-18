// CSS selector matching engine for node-html-parser (querySelector, querySelectorAll, matches, closest).
// Supports tag, *, #id, .class, [attr] (=, ~=, |=, ^=, $=, *=, i-flag), combinators (' ', '>', '+', '~'),
// comma lists, and pseudo-classes (:first-child, :last-child, :only-child, :empty, :nth-child, :not).
const std = @import("std");
import { Node } from "./dom.cp";

pub const AttrOp = enum {
    exists,
    equals,
    includes,
    dash_match,
    prefix,
    suffix,
    substring,
};

pub struct AttrFilter {
    pub name: []const u8,
    pub op: AttrOp = .exists,
    pub value: []const u8 = "",
    pub ignore_case: bool = false,
}

pub const Combinator = enum {
    descendant,
    child,
    adjacent_sibling,
    general_sibling,
};

pub struct SimpleSelector {
    pub tag: ([]const u8)? = null,
    pub id: ([]const u8)? = null,
    pub classes: std.ArrayListUnmanaged([]const u8) = .empty,
    pub attrs: std.ArrayListUnmanaged(AttrFilter) = .empty,
    pub pseudos: std.ArrayListUnmanaged([]const u8) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.classes.deinit(alloc);
        _.attrs.deinit(alloc);
        _.pseudos.deinit(alloc);
    }
}

pub struct ComplexSelectorPart {
    pub simple: SimpleSelector,
    pub combinator_before: Combinator? = null,
}

fn parseSimple(alloc: std.mem.Allocator, s: []const u8): !SimpleSelector {
    let sel = SimpleSelector {};
    errdefer sel.deinit(alloc);
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '#') {
            i += 1;
            const start = i;
            while (i < s.len and !isDelim(s[i])) i += 1;
            sel.id = s[start..i];
        } else if (c == '.') {
            i += 1;
            const start = i;
            while (i < s.len and !isDelim(s[i])) i += 1;
            if (i > start) try sel.classes.append(alloc, s[start..i]);
        } else if (c == '[') {
            i += 1;
            while (i < s.len and std.ascii.isWhitespace(s[i])) i += 1;
            const nstart = i;
            while (i < s.len and s[i] != ']' and s[i] != '=' and s[i] != '~' and s[i] != '|' and s[i] != '^' and s[i] != '$' and s[i] != '*' and !std.ascii.isWhitespace(s[i])) i += 1;
            const name = s[nstart..i];
            while (i < s.len and std.ascii.isWhitespace(s[i])) i += 1;
            let af = AttrFilter { name: name };
            if (i < s.len and s[i] != ']') {
                if (s[i] == '=') { af.op = .equals; i += 1; }
                else if (i + 1 < s.len and s[i + 1] == '=') {
                    af.op = switch (s[i]) {
                        '~' => .includes,
                        '|' => .dash_match,
                        '^' => .prefix,
                        '$' => .suffix,
                        '*' => .substring,
                        else => .equals,
                    };
                    i += 2;
                }
                while (i < s.len and std.ascii.isWhitespace(s[i])) i += 1;
                if (i < s.len and (s[i] == '"' or s[i] == '\'')) {
                    const q = s[i];
                    i += 1;
                    const vstart = i;
                    while (i < s.len and s[i] != q) i += 1;
                    af.value = s[vstart..i];
                    if (i < s.len and s[i] == q) i += 1;
                } else {
                    const vstart = i;
                    while (i < s.len and s[i] != ']' and !std.ascii.isWhitespace(s[i])) i += 1;
                    af.value = s[vstart..i];
                }
                while (i < s.len and std.ascii.isWhitespace(s[i])) i += 1;
                if (i < s.len and (s[i] == 'i' or s[i] == 'I')) {
                    af.ignore_case = true;
                    i += 1;
                }
            }
            while (i < s.len and s[i] != ']') i += 1;
            if (i < s.len and s[i] == ']') i += 1;
            try sel.attrs.append(alloc, af);
        } else if (c == ':') {
            i += 1;
            if (i < s.len and s[i] == ':') i += 1;
            const pstart = i;
            let depth: usize = 0;
            while (i < s.len) {
                if (s[i] == '(') depth += 1
                else if (s[i] == ')' and depth > 0) depth -= 1
                else if (depth == 0 and isDelim(s[i])) break;
                i += 1;
            }
            try sel.pseudos.append(alloc, s[pstart..i]);
        } else {
            const tstart = i;
            while (i < s.len and !isDelim(s[i])) i += 1;
            sel.tag = s[tstart..i];
        }
    }
    return sel;
}

fn isDelim(c: u8): bool {
    return c == '#' or c == '.' or c == '[' or c == ':' or std.ascii.isWhitespace(c);
}

fn parseComplex(alloc: std.mem.Allocator, raw: []const u8): !std.ArrayListUnmanaged(ComplexSelectorPart) {
    let parts: std.ArrayListUnmanaged(ComplexSelectorPart) = .empty;
    errdefer {
        for (i of 0..parts.items.len) parts.items[i].simple.deinit(alloc);
        parts.deinit(alloc);
    }
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    let i: usize = 0;
    let pending_comb: Combinator? = null;
    while (i < trimmed.len) {
        let bracket_depth: usize = 0;
        let paren_depth: usize = 0;
        let in_quote: u8 = 0;
        const start = i;
        while (i < trimmed.len) {
            const c = trimmed[i];
            if (in_quote != 0) {
                if (c == in_quote) in_quote = 0;
            } else if (c == '"' or c == '\'') {
                in_quote = c;
            } else if (c == '[') {
                bracket_depth += 1;
            } else if (c == ']' and bracket_depth > 0) {
                bracket_depth -= 1;
            } else if (c == '(') {
                paren_depth += 1;
            } else if (c == ')' and paren_depth > 0) {
                paren_depth -= 1;
            } else if (bracket_depth == 0 and paren_depth == 0 and (std.ascii.isWhitespace(c) or c == '>' or c == '+' or c == '~')) {
                break;
            }
            i += 1;
        }
        if (i > start) {
            const simple = try parseSimple(alloc, trimmed[start..i]);
            try parts.append(alloc, ComplexSelectorPart { simple: simple, combinator_before: pending_comb });
            pending_comb = null;
        }
        let saw_ws = false;
        while (i < trimmed.len and std.ascii.isWhitespace(trimmed[i])) { saw_ws = true; i += 1; }
        if (i < trimmed.len) {
            if (trimmed[i] == '>') { pending_comb = .child; i += 1; }
            else if (trimmed[i] == '+') { pending_comb = .adjacent_sibling; i += 1; }
            else if (trimmed[i] == '~') { pending_comb = .general_sibling; i += 1; }
            else if (saw_ws) { pending_comb = .descendant; }
            while (i < trimmed.len and std.ascii.isWhitespace(trimmed[i])) i += 1;
        }
    }
    return parts;
}

fn strEq(a: []const u8, b: []const u8, icase: bool): bool {
    return if (icase) std.ascii.eqlIgnoreCase(a, b) else std.mem.eql(u8, a, b);
}

fn matchAttr(node: *const Node, af: AttrFilter): bool {
    const val = node.getAttribute(af.name) orelse return false;
    return switch (af.op) {
        .exists => true,
        .equals => strEq(val, af.value, af.ignore_case),
        .includes => blk: {
            if (af.value.len == 0) break :blk false;
            let it = std.mem.tokenizeAny(u8, val, " \t\r\n");
            while (tok := it.next()) {
                if (strEq(tok, af.value, af.ignore_case)) break :blk true;
            }
            break :blk false;
        },
        .dash_match => strEq(val, af.value, af.ignore_case) or
            (val.len > af.value.len and val[af.value.len] == '-' and strEq(val[0..af.value.len], af.value, af.ignore_case)),
        .prefix => af.value.len > 0 and val.len >= af.value.len and strEq(val[0..af.value.len], af.value, af.ignore_case),
        .suffix => af.value.len > 0 and val.len >= af.value.len and strEq(val[(val.len - af.value.len)..], af.value, af.ignore_case),
        .substring => blk: {
            if (af.value.len == 0) break :blk false;
            if (!af.ignore_case) break :blk std.mem.indexOf(u8, val, af.value) != null;
            if (af.value.len > val.len) break :blk false;
            for (k of 0..(val.len - af.value.len + 1)) {
                if (std.ascii.eqlIgnoreCase(val[k..(k + af.value.len)], af.value)) break :blk true;
            }
            break :blk false;
        },
    };
}

fn elementIndexInParent(node: *const Node): usize {
    const p = node.parent_node orelse return 1;
    let idx: usize = 0;
    for (c of p.child_nodes.items) {
        if (c.node_type == .ELEMENT_NODE) {
            idx += 1;
            if (c == node) return idx;
        }
    }
    return 1;
}

fn matchPseudo(alloc: std.mem.Allocator, node: *const Node, pseudo: []const u8): bool {
    if (std.ascii.eqlIgnoreCase(pseudo, "first-child")) return node.previousElementSibling() == null;
    if (std.ascii.eqlIgnoreCase(pseudo, "last-child")) return node.nextElementSibling() == null;
    if (std.ascii.eqlIgnoreCase(pseudo, "only-child")) {
        return node.previousElementSibling() == null and node.nextElementSibling() == null;
    }
    if (std.ascii.eqlIgnoreCase(pseudo, "empty")) {
        for (c of node.child_nodes.items) {
            if (c.node_type == .ELEMENT_NODE) return false;
            if (c.node_type == .TEXT_NODE and c.raw_text_buf.len > 0) return false;
        }
        return true;
    }
    if (std.ascii.startsWithIgnoreCase(pseudo, "nth-child(") and pseudo[pseudo.len - 1] == ')') {
        const arg = std.mem.trim(u8, pseudo[10..(pseudo.len - 1)], " \t");
        const idx = elementIndexInParent(node);
        if (std.ascii.eqlIgnoreCase(arg, "odd")) return (idx % 2) == 1;
        if (std.ascii.eqlIgnoreCase(arg, "even")) return (idx % 2) == 0;
        if (n := std.fmt.parseInt(usize, arg, 10) catch null) return idx == n;
        return false;
    }
    if (std.ascii.startsWithIgnoreCase(pseudo, "not(") and pseudo[pseudo.len - 1] == ')') {
        const inner = pseudo[4..(pseudo.len - 1)];
        return !(matches(alloc, node, inner) catch false);
    }
    return false;
}

fn matchSimple(alloc: std.mem.Allocator, node: *const Node, sel: SimpleSelector): bool {
    if (node.node_type != .ELEMENT_NODE or node.raw_tag_name.len == 0) return false;
    if (t := sel.tag) {
        if (!std.mem.eql(u8, t, "*") and !std.ascii.eqlIgnoreCase(node.raw_tag_name, t)) return false;
    }
    if (id := sel.id) {
        if (!std.mem.eql(u8, node.id_val, id)) return false;
    }
    for (cls of sel.classes.items) {
        if (!node.class_list.contains(cls)) return false;
    }
    for (af of sel.attrs.items) {
        if (!matchAttr(node, af)) return false;
    }
    for (ps of sel.pseudos.items) {
        if (!matchPseudo(alloc, node, ps)) return false;
    }
    return true;
}

fn matchPartsAt(alloc: std.mem.Allocator, node: *const Node, parts: []const ComplexSelectorPart, idx: usize): bool {
    if (!matchSimple(alloc, node, parts[idx].simple)) return false;
    if (idx == 0) return true;
    const comb = parts[idx].combinator_before orelse .descendant;
    switch (comb) {
        .child => {
            const p = node.parent_node orelse return false;
            return matchPartsAt(alloc, p, parts, idx - 1);
        },
        .descendant => {
            let cur = node.parent_node;
            while (p := cur) {
                if (matchPartsAt(alloc, p, parts, idx - 1)) return true;
                cur = p.parent_node;
            }
            return false;
        },
        .adjacent_sibling => {
            const prev = node.previousElementSibling() orelse return false;
            return matchPartsAt(alloc, prev, parts, idx - 1);
        },
        .general_sibling => {
            let cur = node.previousElementSibling();
            while (prev := cur) {
                if (matchPartsAt(alloc, prev, parts, idx - 1)) return true;
                cur = prev.previousElementSibling();
            }
            return false;
        },
    }
}

/// Split selector list on top-level commas (ignoring commas inside `[...]` or `(...)`).
fn splitSelectorList(alloc: std.mem.Allocator, selector: []const u8): !std.ArrayListUnmanaged([]const u8) {
    let list: std.ArrayListUnmanaged([]const u8) = .empty;
    let start: usize = 0;
    let b_depth: usize = 0;
    let p_depth: usize = 0;
    let quote: u8 = 0;
    for (i of 0..selector.len) {
        const c = selector[i];
        if (quote != 0) { if (c == quote) quote = 0; }
        else if (c == '"' or c == '\'') { quote = c; }
        else if (c == '[') { b_depth += 1; }
        else if (c == ']' and b_depth > 0) { b_depth -= 1; }
        else if (c == '(') { p_depth += 1; }
        else if (c == ')' and p_depth > 0) { p_depth -= 1; }
        else if (c == ',' and b_depth == 0 and p_depth == 0) {
            try list.append(alloc, selector[start..i]);
            start = i + 1;
        }
    }
    try list.append(alloc, selector[start..]);
    return list;
}

/// Return true if `node` matches CSS `selector`.
pub fn matches(alloc: std.mem.Allocator, node: *const Node, selector: []const u8): !bool {
    let list = try splitSelectorList(alloc, selector);
    defer list.deinit(alloc);
    for (raw of list.items) {
        let parts = try parseComplex(alloc, raw);
        defer {
            for (i of 0..parts.items.len) parts.items[i].simple.deinit(alloc);
            parts.deinit(alloc);
        }
        if (parts.items.len > 0 and matchPartsAt(alloc, node, parts.items, parts.items.len - 1)) {
            return true;
        }
    }
    return false;
}

/// Find the closest ancestor (including `node` itself) matching `selector`.
pub fn closest(alloc: std.mem.Allocator, node: *Node, selector: []const u8): !(*Node)? {
    let cur: (*Node)? = node;
    while (n := cur) {
        if (n.node_type == .ELEMENT_NODE and n.raw_tag_name.len > 0) {
            if (try matches(alloc, n, selector)) return n;
        }
        cur = n.parent_node;
    }
    return null;
}

/// Find the first descendant element of `root` matching CSS `selector`.
pub fn querySelector(alloc: std.mem.Allocator, root: *Node, selector: []const u8): !(*Node)? {
    for (child of root.child_nodes.items) {
        if (child.node_type == .ELEMENT_NODE) {
            if (try matches(alloc, child, selector)) return child;
            if (found := try querySelector(alloc, child, selector)) return found;
        }
    }
    return null;
}

/// Find all descendant elements of `root` matching CSS `selector` in document order.
pub fn querySelectorAll(alloc: std.mem.Allocator, root: *Node, selector: []const u8): ![]*Node {
    let out: std.ArrayListUnmanaged(*Node) = .empty;
    errdefer out.deinit(alloc);
    try collectQueryAll(alloc, root, selector, &out);
    return try out.toOwnedSlice(alloc);
}

fn collectQueryAll(alloc: std.mem.Allocator, node: *Node, selector: []const u8, out: *std.ArrayListUnmanaged(*Node)): !void {
    for (child of node.child_nodes.items) {
        if (child.node_type == .ELEMENT_NODE) {
            if (try matches(alloc, child, selector)) try out.append(alloc, child);
            try collectQueryAll(alloc, child, selector, out);
        }
    }
}
