// Lightweight MiniSelector with text-matching extensions (:has-text, :only-text, :contains).
// Mirrors crates.io/dom_query mini_selector/{parser,selector,extension}.rs.
const std = @import("std");
import {
    isHtmlWhitespace,
    trimHtmlWhitespace,
    allocAsciiLower,
    containsStr,
    equalsStr,
    containsWhitespaceToken,
} from "./entities.cp";
import { NodeId } from "./node_data.cp";
import { Tree } from "./tree.cp";
import { parentElementOf, prevElementSibling, collectDescendants } from "./traversal.cp";
import { extractText, extractImmediateText } from "./text_formatting.cp";

pub enum MiniCombinator: u8 {
    Descendant,
    Child,
    NextSibling,
    SubsequentSibling,
}

pub enum MiniExtensionKind: u8 {
    None,
    HasText,
    OnlyText,
    ContainsText,
    StartsWithText,
    EndsWithText,
}

pub struct MiniSelectorPart {
    combinator: MiniCombinator?,
    tag: ([]u8)?,
    id: ([]u8)?,
    classes: std.ArrayListUnmanaged([]u8),
    attr_name: ([]u8)?,
    attr_val: ([]u8)?,
    ext_kind: MiniExtensionKind,
    ext_text: ([]u8)?,

    pub static fn init(comb: MiniCombinator?): MiniSelectorPart {
        return MiniSelectorPart {
            combinator: comb,
            tag: null,
            id: null,
            classes: .empty,
            attr_name: null,
            attr_val: null,
            ext_kind: MiniExtensionKind.None,
            ext_text: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (t := _.tag) unsafe { alloc.free(t); }
        if (id := _.id) unsafe { alloc.free(id); }
        for (c of _.classes.items) unsafe { alloc.free(c); }
        _.classes.deinit(alloc);
        if (an := _.attr_name) unsafe { alloc.free(an); }
        if (av := _.attr_val) unsafe { alloc.free(av); }
        if (et := _.ext_text) unsafe { alloc.free(et); }
        _.tag = null;
        _.id = null;
        _.attr_name = null;
        _.attr_val = null;
        _.ext_text = null;
    }

    pub fn matchesNode(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId): bool {
        const node = tree.get(node_id) orelse return false;
        if (!node.isElement()) return false;

        if (t := _.tag) {
            if (!std.mem.eql(u8, t, "*") && !node.hasTagName(t)) return false;
        }
        if (want_id := _.id) {
            const got_id = node.getAttr("id") orelse return false;
            if (!std.mem.eql(u8, got_id, want_id)) return false;
        }
        for (cls of _.classes.items) {
            const got_cls = node.getAttr("class") orelse return false;
            if (!containsWhitespaceToken(got_cls, cls, false)) return false;
        }
        if (an := _.attr_name) {
            const got_val = node.getAttr(an) orelse return false;
            if (want_val := _.attr_val) {
                if (!std.mem.eql(u8, got_val, want_val)) return false;
            }
        }

        if (_.ext_kind != MiniExtensionKind.None) {
            const needle = _.ext_text orelse "";
            const txt = if (_.ext_kind == MiniExtensionKind.OnlyText)
                (extractImmediateText(alloc, tree, node_id) catch return false)
            else
                (extractText(alloc, tree, node_id) catch return false);
            defer { unsafe { alloc.free(txt); } }
            const clean = trimHtmlWhitespace(txt);
            switch (_.ext_kind) {
                MiniExtensionKind.HasText, MiniExtensionKind.ContainsText => {
                    if (!containsStr(clean, needle, false)) return false;
                },
                MiniExtensionKind.OnlyText => {
                    if (!equalsStr(clean, needle, false)) return false;
                },
                MiniExtensionKind.StartsWithText => {
                    if (!std.mem.startsWith(u8, clean, needle)) return false;
                },
                MiniExtensionKind.EndsWithText => {
                    if (!std.mem.endsWith(u8, clean, needle)) return false;
                },
                MiniExtensionKind.None => {},
            }
        }
        return true;
    }
}

/// Fast lightweight CSS selector with text-matching pseudo-extensions.
pub struct MiniSelector {
    parts: std.ArrayListUnmanaged(MiniSelectorPart),

    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !MiniSelector {
        const s = trimHtmlWhitespace(input);
        if (s.len == 0) return error.EmptyMiniSelector;

        let sel = MiniSelector { parts: .empty };
        errdefer sel.deinit(alloc);

        let pos: usize = 0;
        let next_comb: MiniCombinator? = null;

        while (pos < s.len) {
            let part = MiniSelectorPart.init(next_comb);
            errdefer part.deinit(alloc);
            let parsed_any = false;

            while (pos < s.len) {
                const c = s[pos];
                if (isHtmlWhitespace(c) || c == '>' || c == '+' || c == '~') break;
                parsed_any = true;

                if (c == '*') {
                    pos += 1;
                    part.tag = try unsafe { alloc.dupe(u8, "*") };
                } else if (c == '#') {
                    pos += 1;
                    const start = pos;
                    while (pos < s.len && isMiniIdent(s[pos])) pos += 1;
                    if (pos == start) return error.InvalidMiniSelector;
                    part.id = try unsafe { alloc.dupe(u8, s[start..pos]) };
                } else if (c == '.') {
                    pos += 1;
                    const start = pos;
                    while (pos < s.len && isMiniIdent(s[pos])) pos += 1;
                    if (pos == start) return error.InvalidMiniSelector;
                    try part.classes.append(alloc, try unsafe { alloc.dupe(u8, s[start..pos]) });
                } else if (c == '[') {
                    pos += 1;
                    while (pos < s.len && isHtmlWhitespace(s[pos])) pos += 1;
                    const astart = pos;
                    while (pos < s.len && isMiniIdent(s[pos])) pos += 1;
                    if (pos == astart) return error.InvalidMiniSelector;
                    part.attr_name = try allocAsciiLower(alloc, s[astart..pos]);
                    while (pos < s.len && isHtmlWhitespace(s[pos])) pos += 1;
                    if (pos < s.len && s[pos] == '=') {
                        pos += 1;
                        while (pos < s.len && isHtmlWhitespace(s[pos])) pos += 1;
                        if (pos < s.len && (s[pos] == '"' || s[pos] == '\'')) {
                            const q = s[pos];
                            pos += 1;
                            const vstart = pos;
                            while (pos < s.len && s[pos] != q) pos += 1;
                            part.attr_val = try unsafe { alloc.dupe(u8, s[vstart..pos]) };
                            if (pos < s.len) pos += 1;
                        } else {
                            const vstart = pos;
                            while (pos < s.len && s[pos] != ']' && !isHtmlWhitespace(s[pos])) pos += 1;
                            part.attr_val = try unsafe { alloc.dupe(u8, s[vstart..pos]) };
                        }
                    }
                    while (pos < s.len && s[pos] != ']') pos += 1;
                    if (pos >= s.len) return error.InvalidMiniSelector;
                    pos += 1;
                } else if (c == ':') {
                    pos += 1;
                    const pstart = pos;
                    while (pos < s.len && isMiniIdent(s[pos])) pos += 1;
                    const pname = s[pstart..pos];
                    if (pos >= s.len || s[pos] != '(') return error.InvalidMiniSelector;
                    pos += 1;
                    const vstart = pos;
                    while (pos < s.len && s[pos] != ')') pos += 1;
                    if (pos >= s.len) return error.InvalidMiniSelector;
                    let arg = trimHtmlWhitespace(s[vstart..pos]);
                    pos += 1;
                    if (arg.len >= 2 && ((arg[0] == '"' && arg[arg.len - 1] == '"') ||
                        (arg[0] == '\'' && arg[arg.len - 1] == '\'')))
                    {
                        arg = arg[1..arg.len - 1];
                    }
                    if (std.ascii.eqlIgnoreCase(pname, "has-text")) {
                        part.ext_kind = MiniExtensionKind.HasText;
                    } else if (std.ascii.eqlIgnoreCase(pname, "only-text")) {
                        part.ext_kind = MiniExtensionKind.OnlyText;
                    } else if (std.ascii.eqlIgnoreCase(pname, "contains")) {
                        part.ext_kind = MiniExtensionKind.ContainsText;
                    } else if (std.ascii.eqlIgnoreCase(pname, "starts-with-text")) {
                        part.ext_kind = MiniExtensionKind.StartsWithText;
                    } else if (std.ascii.eqlIgnoreCase(pname, "ends-with-text")) {
                        part.ext_kind = MiniExtensionKind.EndsWithText;
                    } else {
                        return error.UnsupportedMiniExtension;
                    }
                    part.ext_text = try unsafe { alloc.dupe(u8, arg) };
                } else if (isMiniIdent(c)) {
                    const tstart = pos;
                    while (pos < s.len && isMiniIdent(s[pos])) pos += 1;
                    part.tag = try allocAsciiLower(alloc, s[tstart..pos]);
                } else {
                    return error.InvalidMiniSelector;
                }
            }

            if (!parsed_any) return error.InvalidMiniSelector;
            try sel.parts.append(alloc, part);

            const before = pos;
            while (pos < s.len && isHtmlWhitespace(s[pos])) pos += 1;
            const had_ws = pos > before;
            if (pos >= s.len) break;

            if (s[pos] == '>') {
                next_comb = MiniCombinator.Child;
                pos += 1;
                while (pos < s.len && isHtmlWhitespace(s[pos])) pos += 1;
            } else if (s[pos] == '+') {
                next_comb = MiniCombinator.NextSibling;
                pos += 1;
                while (pos < s.len && isHtmlWhitespace(s[pos])) pos += 1;
            } else if (s[pos] == '~') {
                next_comb = MiniCombinator.SubsequentSibling;
                pos += 1;
                while (pos < s.len && isHtmlWhitespace(s[pos])) pos += 1;
            } else if (had_ws) {
                next_comb = MiniCombinator.Descendant;
            } else {
                return error.InvalidMiniSelector;
            }
        }

        return sel;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*p of _.parts.items) p.deinit(alloc);
        _.parts.deinit(alloc);
    }

    pub fn matches(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId): bool {
        if (_.parts.items.len == 0) return false;
        return _.matchAt(alloc, tree, node_id, _.parts.items.len - 1);
    }

    fn matchAt(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId, idx: usize): bool {
        if (!_.parts.items[idx].matchesNode(alloc, tree, node_id)) return false;
        if (idx == 0) return true;
        const comb = _.parts.items[idx].combinator orelse return false;
        switch (comb) {
            MiniCombinator.Child => {
                const p = parentElementOf(tree, node_id) orelse return false;
                return _.matchAt(alloc, tree, p, idx - 1);
            },
            MiniCombinator.Descendant => {
                let cur = parentElementOf(tree, node_id);
                while (pid := cur) {
                    if (_.matchAt(alloc, tree, pid, idx - 1)) return true;
                    cur = parentElementOf(tree, pid);
                }
                return false;
            },
            MiniCombinator.NextSibling => {
                const prev = prevElementSibling(tree, node_id) orelse return false;
                return _.matchAt(alloc, tree, prev, idx - 1);
            },
            MiniCombinator.SubsequentSibling => {
                let cur = prevElementSibling(tree, node_id);
                while (sid := cur) {
                    if (_.matchAt(alloc, tree, sid, idx - 1)) return true;
                    cur = prevElementSibling(tree, sid);
                }
                return false;
            },
        }
    }

    pub fn selectDescendants(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId): !std.ArrayListUnmanaged(NodeId) {
        let out: std.ArrayListUnmanaged(NodeId) = .empty;
        errdefer out.deinit(alloc);
        let desc = try collectDescendants(alloc, tree, root_id, true);
        defer desc.deinit(alloc);
        for (nid of desc.items) {
            if (_.matches(alloc, tree, nid)) try out.append(alloc, nid);
        }
        return out;
    }
}

fn isMiniIdent(c: u8): bool {
    return std.ascii.isAlphanumeric(c) || c == '-' || c == '_';
}
