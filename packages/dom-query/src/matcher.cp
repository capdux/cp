// CSS Selector Matcher engine for DOM Tree nodes.
// Mirrors crates.io/dom_query matcher.rs and node/selector.rs.
const std = @import("std");
import {
    containsStr,
    startsWithStr,
    endsWithStr,
    equalsStr,
    containsWhitespaceToken,
} from "./entities.cp";
import { NodeId, NodeKind } from "./node_data.cp";
import { Tree } from "./tree.cp";
import {
    parentElementOf,
    prevElementSibling,
    nextElementSibling,
    collectDescendants,
    elementIndexFromStart,
    elementIndexFromEnd,
    elementIndexOfTypeFromStart,
    elementIndexOfTypeFromEnd,
    isEmptyNode,
} from "./traversal.cp";
import { extractText, extractImmediateText } from "./text_formatting.cp";
import {
    Combinator,
    AttrOperator,
    PseudoKind,
    SimpleSelectorKind,
    SimpleSelector,
    CompoundSelector,
    ComplexSegment,
    ComplexSelector,
    SelectorList,
    parseSelectorList,
} from "./selector_parser.cp";

/// Compiled CSS selector matcher with bare-tag fast path.
pub struct Matcher {
    list: SelectorList,

    pub static fn init(alloc: std.mem.Allocator, sel: []const u8): !Matcher {
        return Matcher { list: try parseSelectorList(alloc, sel) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.list.deinit(alloc);
    }

    /// Test whether `node_id` in `tree` matches this selector list.
    pub fn matches(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId): bool {
        const node = tree.get(node_id) orelse return false;
        if (!node.isElement()) return false;

        if (_.list.bare_tags_only) {
            const tag = node.tagName() orelse return false;
            let i: usize = 0;
            while (i < _.list.selectors.items.len) {
                if (bt := _.list.selectors.items[i].bareTagName()) {
                    if (std.ascii.eqlIgnoreCase(tag, bt)) return true;
                }
                i += 1;
            }
            return false;
        }

        const list_copy = _.list;
        return matchSelectorList(alloc, tree, node_id, &list_copy);
    }

    /// Select all descendant elements under `root_id` matching this Matcher (in document order).
    pub fn selectDescendants(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId): !std.ArrayListUnmanaged(NodeId) {
        let out: std.ArrayListUnmanaged(NodeId) = .empty;
        errdefer out.deinit(alloc);
        let desc = try collectDescendants(alloc, tree, root_id, true);
        defer desc.deinit(alloc);
        for (nid of desc.items) {
            if (_.matches(alloc, tree, nid)) {
                try out.append(alloc, nid);
            }
        }
        return out;
    }

    /// Select the first descendant element under `root_id` matching this Matcher.
    pub fn selectFirstDescendant(alloc: std.mem.Allocator, tree: *const Tree, root_id: NodeId): !NodeId? {
        let desc = try collectDescendants(alloc, tree, root_id, true);
        defer desc.deinit(alloc);
        for (nid of desc.items) {
            if (_.matches(alloc, tree, nid)) return nid;
        }
        return null;
    }
}

pub fn matchSelectorList(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId, list: *const SelectorList): bool {
    let i: usize = 0;
    while (i < list.selectors.items.len) {
        if (matchComplex(alloc, tree, node_id, &list.selectors.items[i])) return true;
        i += 1;
    }
    return false;
}

fn matchComplex(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId, complex: *const ComplexSelector): bool {
    const segs = complex.segments.items;
    if (segs.len == 0) return false;
    return matchComplexAt(alloc, tree, node_id, segs, segs.len - 1);
}

fn matchComplexAt(
    alloc: std.mem.Allocator,
    tree: *const Tree,
    node_id: NodeId,
    segs: []const ComplexSegment,
    idx: usize,
): bool {
    if (!matchCompound(alloc, tree, node_id, &segs[idx].compound)) return false;
    if (idx == 0) return true;

    const comb = segs[idx].combinator orelse return false;
    switch (comb) {
        Combinator.Child => {
            const p = parentElementOf(tree, node_id) orelse return false;
            return matchComplexAt(alloc, tree, p, segs, idx - 1);
        },
        Combinator.Descendant => {
            let cur = parentElementOf(tree, node_id);
            while (pid := cur) {
                if (matchComplexAt(alloc, tree, pid, segs, idx - 1)) return true;
                cur = parentElementOf(tree, pid);
            }
            return false;
        },
        Combinator.NextSibling => {
            const prev = prevElementSibling(tree, node_id) orelse return false;
            return matchComplexAt(alloc, tree, prev, segs, idx - 1);
        },
        Combinator.SubsequentSibling => {
            let cur = prevElementSibling(tree, node_id);
            while (sid := cur) {
                if (matchComplexAt(alloc, tree, sid, segs, idx - 1)) return true;
                cur = prevElementSibling(tree, sid);
            }
            return false;
        },
    }
}

fn matchCompound(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId, comp: *const CompoundSelector): bool {
    let i: usize = 0;
    while (i < comp.simples.items.len) {
        if (!matchSimple(alloc, tree, node_id, &comp.simples.items[i])) return false;
        i += 1;
    }
    return true;
}

fn matchSimple(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId, s: *const SimpleSelector): bool {
    const node = tree.get(node_id) orelse return false;
    if (!node.isElement()) return false;

    switch (s.kind) {
        SimpleSelectorKind.Universal => return true,
        SimpleSelectorKind.Tag => return node.hasTagName(s.name),
        SimpleSelectorKind.Id => {
            const id_val = node.getAttr("id") orelse return false;
            return std.mem.eql(u8, id_val, s.name);
        },
        SimpleSelectorKind.Class => {
            const cls = node.getAttr("class") orelse return false;
            return containsWhitespaceToken(cls, s.name, false);
        },
        SimpleSelectorKind.Attr => {
            const val = node.getAttr(s.name) orelse return false;
            const ci = s.case_insensitive;
            return switch (s.attr_op) {
                AttrOperator.Exists => true,
                AttrOperator.Equals => equalsStr(val, s.attr_val, ci),
                AttrOperator.Includes => containsWhitespaceToken(val, s.attr_val, ci),
                AttrOperator.DashMatch => equalsStr(val, s.attr_val, ci) ||
                    (val.len > s.attr_val.len && startsWithStr(val, s.attr_val, ci) && val[s.attr_val.len] == '-'),
                AttrOperator.Prefix => s.attr_val.len > 0 && startsWithStr(val, s.attr_val, ci),
                AttrOperator.Suffix => s.attr_val.len > 0 && endsWithStr(val, s.attr_val, ci),
                AttrOperator.Substring => s.attr_val.len > 0 && containsStr(val, s.attr_val, ci),
            };
        },
        SimpleSelectorKind.Pseudo => return matchPseudo(alloc, tree, node_id, s),
    }
}

fn matchPseudo(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId, s: *const SimpleSelector): bool {
    const node = tree.get(node_id) orelse return false;
    switch (s.pseudo_kind) {
        PseudoKind.FirstChild => return prevElementSibling(tree, node_id) == null,
        PseudoKind.LastChild => return nextElementSibling(tree, node_id) == null,
        PseudoKind.OnlyChild => return prevElementSibling(tree, node_id) == null && nextElementSibling(tree, node_id) == null,
        PseudoKind.NthChild => return s.nth.matches(elementIndexFromStart(tree, node_id)),
        PseudoKind.NthLastChild => return s.nth.matches(elementIndexFromEnd(tree, node_id)),
        PseudoKind.FirstOfType => return elementIndexOfTypeFromStart(tree, node_id) == 1,
        PseudoKind.LastOfType => return elementIndexOfTypeFromEnd(tree, node_id) == 1,
        PseudoKind.OnlyOfType => return elementIndexOfTypeFromStart(tree, node_id) == 1 && elementIndexOfTypeFromEnd(tree, node_id) == 1,
        PseudoKind.NthOfType => return s.nth.matches(elementIndexOfTypeFromStart(tree, node_id)),
        PseudoKind.NthLastOfType => return s.nth.matches(elementIndexOfTypeFromEnd(tree, node_id)),
        PseudoKind.Empty => return isEmptyNode(tree, node_id),
        PseudoKind.Root => return parentElementOf(tree, node_id) == null,
        PseudoKind.Disabled => return node.hasAttr("disabled"),
        PseudoKind.Enabled => return !node.hasAttr("disabled") && isFormControlTag(node.tagName() orelse ""),
        PseudoKind.Checked => return node.hasAttr("checked") || node.hasAttr("selected"),
        PseudoKind.Link, PseudoKind.AnyLink => {
            const tag = node.tagName() orelse return false;
            return (std.mem.eql(u8, tag, "a") || std.mem.eql(u8, tag, "area") || std.mem.eql(u8, tag, "link")) && node.hasAttr("href");
        },
        PseudoKind.Not => {
            const sub = s.sub_selector orelse return false;
            return !matchSelectorList(alloc, tree, node_id, sub);
        },
        PseudoKind.Is, PseudoKind.Where => {
            const sub = s.sub_selector orelse return false;
            return matchSelectorList(alloc, tree, node_id, sub);
        },
        PseudoKind.Has => {
            const sub = s.sub_selector orelse return false;
            let desc = collectDescendants(alloc, tree, node_id, true) catch return false;
            defer desc.deinit(alloc);
            for (cid of desc.items) {
                if (matchSelectorList(alloc, tree, cid, sub)) return true;
            }
            return false;
        },
        PseudoKind.Contains => {
            const txt = extractText(alloc, tree, node_id) catch return false;
            defer { unsafe { alloc.free(txt); } }
            return containsStr(txt, s.attr_val, false);
        },
        PseudoKind.ContainsOwn => {
            const txt = extractImmediateText(alloc, tree, node_id) catch return false;
            defer { unsafe { alloc.free(txt); } }
            return containsStr(txt, s.attr_val, false);
        },
    }
}

fn isFormControlTag(tag: []const u8): bool {
    return std.mem.eql(u8, tag, "button") ||
        std.mem.eql(u8, tag, "input") ||
        std.mem.eql(u8, tag, "select") ||
        std.mem.eql(u8, tag, "textarea") ||
        std.mem.eql(u8, tag, "option") ||
        std.mem.eql(u8, tag, "optgroup") ||
        std.mem.eql(u8, tag, "fieldset");
}

/// Convenience helper: parse selector string and test if `node_id` matches.
pub fn matchesSelector(alloc: std.mem.Allocator, tree: *const Tree, node_id: NodeId, sel: []const u8): !bool {
    let m = try Matcher.init(alloc, sel);
    defer m.deinit(alloc);
    return m.matches(alloc, tree, node_id);
}
