import { isAlnum, isSpace, strEq, eqIgnoreCase, trim } from "cap:ascii";
import { CssNode, NodeKind, StyleSheet, UsageData, SelectorEntry, sliceContainsStr } from "./ast.cp";
const std = @import("std");

pub struct ScopeGroup {
    pub classes: []const []const u8 = &.{},
    pub ids: []const []const u8 = &.{},
}

pub struct UsageIndex {
    pub whitelist_tags: []const []const u8 = &.{},
    pub whitelist_ids: []const []const u8 = &.{},
    pub whitelist_classes: []const []const u8 = &.{},
    pub blacklist_tags: []const []const u8 = &.{},
    pub blacklist_ids: []const []const u8 = &.{},
    pub blacklist_classes: []const []const u8 = &.{},
    pub scopes: []const ScopeGroup = &.{},
    pub has_whitelist_tags: bool = false,
    pub has_whitelist_ids: bool = false,
    pub has_whitelist_classes: bool = false,

    pub static fn fromData(data: UsageData, scopes: []const ScopeGroup): UsageIndex {
        return UsageIndex{
            .whitelist_tags = data.tags,
            .whitelist_ids = data.ids,
            .whitelist_classes = data.classes,
            .blacklist_tags = data.blacklist_tags,
            .blacklist_ids = data.blacklist_ids,
            .blacklist_classes = data.blacklist_classes,
            .scopes = scopes,
            .has_whitelist_tags = data.has_whitelist and data.tags.len > 0,
            .has_whitelist_ids = data.has_whitelist and data.ids.len > 0,
            .has_whitelist_classes = data.has_whitelist and data.classes.len > 0,
        };
    }

    pub fn isTagAllowed(tag: []const u8): bool {
        if (_.blacklist_tags.len > 0 and sliceContainsStr(_.blacklist_tags, tag, true)) return false;
        if (_.has_whitelist_tags and !sliceContainsStr(_.whitelist_tags, tag, true)) return false;
        return true;
    }

    pub fn isIdAllowed(id_name: []const u8): bool {
        if (_.blacklist_ids.len > 0 and sliceContainsStr(_.blacklist_ids, id_name, false)) return false;
        if (_.has_whitelist_ids and !sliceContainsStr(_.whitelist_ids, id_name, false)) return false;
        return true;
    }

    pub fn isClassAllowed(cls_name: []const u8): bool {
        if (_.blacklist_classes.len > 0 and sliceContainsStr(_.blacklist_classes, cls_name, false)) return false;
        if (_.has_whitelist_classes and !sliceContainsStr(_.whitelist_classes, cls_name, false)) return false;
        return true;
    }

    pub fn scopeIdForClass(cls_name: []const u8): usize? {
        for (i of 0.._.scopes.len) {
            if (sliceContainsStr(_.scopes[i].classes, cls_name, false)) return i;
        }
        return null;
    }

    pub fn scopeIdForId(id_name: []const u8): usize? {
        for (i of 0.._.scopes.len) {
            if (sliceContainsStr(_.scopes[i].ids, id_name, false)) return i;
        }
        return null;
    }

    pub fn isSelectorAllowed(sel: []const u8): bool {
        let i: usize = 0;
        let quote: u8 = 0;
        let bracket: usize = 0;
        let paren: usize = 0;
        while (i < sel.len) {
            const c = sel[i];
            if (quote != 0) {
                if (c == '\\' and i + 1 < sel.len) { i += 2; continue; }
                if (c == quote) quote = 0;
                i += 1;
                continue;
            }
            if (c == '"' or c == '\'') { quote = c; i += 1; continue; }
            if (c == '[') { bracket += 1; i += 1; continue; }
            if (c == ']') { if (bracket > 0) bracket -= 1; i += 1; continue; }
            if (bracket > 0) { i += 1; continue; }
            if (c == '(') { paren += 1; i += 1; continue; }
            if (c == ')') { if (paren > 0) paren -= 1; i += 1; continue; }
            if (c == '#') {
                i += 1;
                const s = i;
                while (i < sel.len and (isAlnum(sel[i]) or sel[i] == '-' or sel[i] == '_')) i += 1;
                if (i > s and !_.isIdAllowed(sel[s..i])) return false;
                continue;
            }
            if (c == '.') {
                i += 1;
                const s = i;
                while (i < sel.len and (isAlnum(sel[i]) or sel[i] == '-' or sel[i] == '_')) i += 1;
                if (i > s and !_.isClassAllowed(sel[s..i])) return false;
                continue;
            }
            if (c == ':') {
                i += 1;
                if (i < sel.len and sel[i] == ':') i += 1;
                while (i < sel.len and (isAlnum(sel[i]) or sel[i] == '-' or sel[i] == '_')) i += 1;
                continue;
            }
            if (paren == 0 and (isAlnum(c) or c == '-' or c == '_')) {
                const s = i;
                while (i < sel.len and (isAlnum(sel[i]) or sel[i] == '-' or sel[i] == '_')) i += 1;
                if (i > s and !_.isTagAllowed(sel[s..i])) return false;
                continue;
            }
            i += 1;
        }
        return true;
    }

    pub fn selectorScopeId(sel: []const u8): usize? {
        if (_.scopes.len == 0) return null;
        let i: usize = 0;
        while (i < sel.len) {
            if (sel[i] == '.') {
                i += 1;
                const s = i;
                while (i < sel.len and (isAlnum(sel[i]) or sel[i] == '-' or sel[i] == '_')) i += 1;
                if (i > s) {
                    const sid = _.scopeIdForClass(sel[s..i]);
                    if (sid != null) return sid;
                }
                continue;
            }
            if (sel[i] == '#') {
                i += 1;
                const s = i;
                while (i < sel.len and (isAlnum(sel[i]) or sel[i] == '-' or sel[i] == '_')) i += 1;
                if (i > s) {
                    const sid = _.scopeIdForId(sel[s..i]);
                    if (sid != null) return sid;
                }
                continue;
            }
            i += 1;
        }
        return null;
    }
}

pub struct CommentChunk {
    pub leading_comment: ([]const u8)? = null,
    pub nodes: []CssNode,
}

pub fn splitIntoCommentChunks(alloc: std.mem.Allocator, nodes: []CssNode, preserve_exclamation: bool): ![]CommentChunk {
    let chunks: std.ArrayList(CommentChunk) = .empty;
    let cur: std.ArrayList(CssNode) = .empty;
    let cur_comment: ([]const u8)? = null;

    for (n of nodes) {
        if (n.removed) continue;
        if (n.kind == NodeKind.comment) {
            if (!preserve_exclamation or !n.important_comment) continue;
            if (cur.items.len > 0 or cur_comment != null) {
                try chunks.append(alloc, CommentChunk{
                    .leading_comment = cur_comment,
                    .nodes = try cur.toOwnedSlice(alloc),
                });
                cur = .empty;
            }
            cur_comment = n.text;
            continue;
        }
        try cur.append(alloc, n);
    }

    if (cur.items.len > 0 or cur_comment != null) {
        try chunks.append(alloc, CommentChunk{
            .leading_comment = cur_comment,
            .nodes = try cur.toOwnedSlice(alloc),
        });
    }
    return chunks.toOwnedSlice(alloc);
}

pub struct StyleSheetMetrics {
    pub rule_count: usize = 0,
    pub atrule_count: usize = 0,
    pub declaration_count: usize = 0,
    pub selector_count: usize = 0,
    pub comment_count: usize = 0,
    pub important_count: usize = 0,
}

pub fn collectMetricsNodes(nodes: []const CssNode, m: *StyleSheetMetrics) {
    for (n of nodes) {
        if (n.removed) continue;
        switch (n.kind) {
            .comment => m.comment_count += 1,
            .rule => {
                m.rule_count += 1;
                for (s of n.selectors) {
                    if (!s.removed) m.selector_count += 1;
                }
                for (d of n.declarations) {
                    if (!d.removed) {
                        m.declaration_count += 1;
                        if (d.important) m.important_count += 1;
                    }
                }
            },
            .atrule => {
                m.atrule_count += 1;
                for (d of n.declarations) {
                    if (!d.removed) {
                        m.declaration_count += 1;
                        if (d.important) m.important_count += 1;
                    }
                }
                if (n.children.len > 0) {
                    collectMetricsNodes(n.children, m);
                }
            },
        }
    }
}

pub fn analyzeStyleSheet(sheet: StyleSheet): StyleSheetMetrics {
    let m = StyleSheetMetrics{};
    collectMetricsNodes(sheet.nodes, &m);
    return m;
}

pub fn filterNodesByUsageIndex(nodes: *[]CssNode, idx: UsageIndex): usize {
    let removed: usize = 0;
    for (i of 0..nodes.len) {
        if (nodes[i].removed) continue;
        switch (nodes[i].kind) {
            .comment => {},
            .rule => {
                let alive_sel: usize = 0;
                for (si of 0..nodes[i].selectors.len) {
                    if (nodes[i].selectors[si].removed) continue;
                    if (!idx.isSelectorAllowed(nodes[i].selectors[si].raw)) {
                        nodes[i].selectors[si].removed = true;
                    } else {
                        alive_sel += 1;
                    }
                }
                if (alive_sel == 0) {
                    nodes[i].removed = true;
                    removed += 1;
                }
            },
            .atrule => {
                if (nodes[i].children.len > 0) {
                    removed += filterNodesByUsageIndex(nodes[i].children, idx);
                    let alive_child: usize = 0;
                    for (k of nodes[i].children) {
                        if (!k.removed) alive_child += 1;
                    }
                    if (alive_child == 0) {
                        nodes[i].removed = true;
                        removed += 1;
                    }
                }
            },
        }
    }
    return removed;
}

pub fn hasUnsafePseudoClass(sel: []const u8): bool {
    const trimmed = trim(sel);
    if (trimmed.len == 0) return false;
    return std.mem.indexOf(u8, trimmed, ":nth-child") != null or
        std.mem.indexOf(u8, trimmed, ":nth-of-type") != null or
        std.mem.indexOf(u8, trimmed, ":first-child") != null or
        std.mem.indexOf(u8, trimmed, ":last-child") != null or
        std.mem.indexOf(u8, trimmed, ":not(") != null or
        std.mem.indexOf(u8, trimmed, ":has(") != null;
}

pub fn canMergeSelectorEntries(a: SelectorEntry, b: SelectorEntry, idx: UsageIndex?): bool {
    if (a.removed or b.removed) return false;
    if (idx != null) {
        const sa = idx.?.selectorScopeId(a.raw);
        const sb = idx.?.selectorScopeId(b.raw);
        if (sa != null and sb != null and sa.? != sb.?) return false;
    }
    return true;
}
