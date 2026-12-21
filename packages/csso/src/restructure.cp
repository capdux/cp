import { isSpace, isAlnum, strEq, eqIgnoreCase, startsWith } from "cap:ascii";
import {
    Declaration,
    SelectorEntry,
    CssNode,
    NodeKind,
    StyleSheet,
    UsageData,
    sliceContainsStr,
    generateDeclarations,
} from "./ast.cp";
import { compressFourSided } from "./replace.cp";
const std = @import("std");

pub enum CommentsMode {
    exclamation,
    first_exclamation,
    none,
}

pub struct CleanStats {
    pub rules_removed: usize = 0,
    pub declarations_removed: usize = 0,
    pub comments_removed: usize = 0,
}

fn selectorMatchesUsage(sel: []const u8, usage: UsageData): bool {
    let i: usize = 0;
    while (i < sel.len) {
        const c = sel[i];
        if (c == '#') {
            i += 1;
            const s = i;
            while (i < sel.len and (isAlnum(sel[i]) or sel[i] == '-' or sel[i] == '_')) i += 1;
            const name = sel[s..i];
            if (usage.blacklist_ids.len > 0 and sliceContainsStr(usage.blacklist_ids, name, false)) return false;
            if (usage.has_whitelist and usage.ids.len > 0 and !sliceContainsStr(usage.ids, name, false)) return false;
            continue;
        }
        if (c == '.') {
            i += 1;
            const s = i;
            while (i < sel.len and (isAlnum(sel[i]) or sel[i] == '-' or sel[i] == '_')) i += 1;
            const name = sel[s..i];
            if (usage.blacklist_classes.len > 0 and sliceContainsStr(usage.blacklist_classes, name, false)) return false;
            if (usage.has_whitelist and usage.classes.len > 0 and !sliceContainsStr(usage.classes, name, false)) return false;
            continue;
        }
        i += 1;
    }
    return true;
}

pub fn cleanPass(nodes: *[]CssNode, comments_mode: CommentsMode, usage: UsageData?, stats: *CleanStats, seen_first_comment: *bool) {
    let seen_charset = false;
    for (i of 0..nodes.len) {
        if (nodes[i].removed) continue;
        switch (nodes[i].kind) {
            .comment => {
                const keep = switch (comments_mode) {
                    .none => false,
                    .exclamation => nodes[i].important_comment,
                    .first_exclamation => blk: {
                        if (nodes[i].important_comment and !seen_first_comment.*) {
                            seen_first_comment.* = true;
                            break :blk true;
                        }
                        break :blk false;
                    },
                };
                if (!keep) {
                    nodes[i].removed = true;
                    stats.comments_removed += 1;
                }
            },
            .rule => {
                if (usage != null) {
                    for (si of 0..nodes[i].selectors.len) {
                        if (!selectorMatchesUsage(nodes[i].selectors[si].raw, usage.?)) {
                            nodes[i].selectors[si].removed = true;
                        }
                    }
                }
                let active_sel: usize = 0;
                for (s of nodes[i].selectors) {
                    if (!s.removed) active_sel += 1;
                }
                let active_decl: usize = 0;
                for (d of nodes[i].declarations) {
                    if (!d.removed) active_decl += 1;
                }
                if (active_sel == 0 or active_decl == 0) {
                    nodes[i].removed = true;
                    stats.rules_removed += 1;
                }
            },
            .atrule => {
                if (eqIgnoreCase(nodes[i].at_name, "charset")) {
                    if (seen_charset or i > 0) {
                        nodes[i].removed = true;
                        stats.rules_removed += 1;
                    } else {
                        seen_charset = true;
                    }
                    continue;
                }
                if (nodes[i].has_block) {
                    if (nodes[i].children.len > 0) {
                        cleanPass(nodes[i].children, comments_mode, usage, stats, seen_first_comment);
                        let alive: usize = 0;
                        for (k of nodes[i].children) {
                            if (!k.removed) alive += 1;
                        }
                        if (alive == 0) {
                            nodes[i].removed = true;
                            stats.rules_removed += 1;
                        }
                    } else if (nodes[i].declarations.len == 0) {
                        nodes[i].removed = true;
                        stats.rules_removed += 1;
                    }
                }
            },
        }
    }
}

fn isVendorPrefixed(prop: []const u8): bool {
    return startsWith(prop, "-webkit-") or startsWith(prop, "-moz-") or startsWith(prop, "-ms-") or startsWith(prop, "-o-");
}

fn hasSameDeclarations(alloc: std.mem.Allocator, a: []const Declaration, b: []const Declaration): !bool {
    let sa: std.ArrayList(u8) = .empty;
    defer sa.deinit(alloc);
    let sb: std.ArrayList(u8) = .empty;
    defer sb.deinit(alloc);
    try generateDeclarations(alloc, &sa, a);
    try generateDeclarations(alloc, &sb, b);
    return strEq(sa.items, sb.items);
}

fn hasSameSelectors(a: []const SelectorEntry, b: []const SelectorEntry): bool {
    let ca: usize = 0;
    let cb: usize = 0;
    for (s of a) { if (!s.removed) ca += 1; }
    for (s of b) { if (!s.removed) cb += 1; }
    if (ca != cb or ca == 0) return false;
    for (sa of a) {
        if (sa.removed) continue;
        let found = false;
        for (sb of b) {
            if (!sb.removed and strEq(sa.raw, sb.raw)) { found = true; break; }
        }
        if (!found) return false;
    }
    return true;
}

fn declarationsOverlap(a: []const Declaration, b: []const Declaration): bool {
    for (da of a) {
        if (da.removed) continue;
        for (db of b) {
            if (db.removed) continue;
            if (strEq(da.property, db.property)) return true;
            if (startsWith(da.property, "margin") and startsWith(db.property, "margin")) return true;
            if (startsWith(da.property, "padding") and startsWith(db.property, "padding")) return true;
            if (startsWith(da.property, "border") and startsWith(db.property, "border")) return true;
            if (startsWith(da.property, "background") and startsWith(db.property, "background")) return true;
            if (startsWith(da.property, "font") and startsWith(db.property, "font")) return true;
        }
    }
    return false;
}

pub fn passMergeAtrule(alloc: std.mem.Allocator, nodes: *[]CssNode, force_media_merge: bool): !void {
    let i: usize = 0;
    while (i < nodes.len) {
        if (nodes[i].removed or nodes[i].kind != NodeKind.atrule or !nodes[i].has_block) {
            i += 1;
            continue;
        }
        if (eqIgnoreCase(nodes[i].at_name, "media") or eqIgnoreCase(nodes[i].at_name, "supports")) {
            let j: usize = i + 1;
            while (j < nodes.len) {
                if (nodes[j].removed) { j += 1; continue; }
                if (nodes[j].kind == NodeKind.atrule and
                    eqIgnoreCase(nodes[j].at_name, nodes[i].at_name) and
                    strEq(nodes[j].at_prelude, nodes[i].at_prelude))
                {
                    let combined: std.ArrayList(CssNode) = .empty;
                    try combined.appendSlice(alloc, nodes[i].children);
                    try combined.appendSlice(alloc, nodes[j].children);
                    nodes[i].children = try combined.toOwnedSlice(alloc);
                    nodes[j].removed = true;
                    j += 1;
                    continue;
                }
                if (!force_media_merge) break;
                j += 1;
            }
        }
        i += 1;
    }
}

pub fn passRestructBlock(nodes: *[]CssNode, stats: *CleanStats) {
    for (i of 0..nodes.len) {
        if (nodes[i].removed) continue;
        if (nodes[i].kind == NodeKind.atrule and nodes[i].children.len > 0) {
            passRestructBlock(nodes[i].children, stats);
            continue;
        }
        if (nodes[i].declarations.len < 2) continue;
        let dlist = nodes[i].declarations;
        for (a of 0..dlist.len) {
            if (dlist[a].removed) continue;
            for (b of (a + 1)..dlist.len) {
                if (dlist[b].removed) continue;
                if (!strEq(dlist[a].property, dlist[b].property)) continue;
                if (isVendorPrefixed(dlist[a].property)) continue;
                if (dlist[a].important and !dlist[b].important) {
                    dlist[b].removed = true;
                    stats.declarations_removed += 1;
                } else {
                    dlist[a].removed = true;
                    stats.declarations_removed += 1;
                    break;
                }
            }
        }
    }
}

fn tryCollapseFourSideShorthand(alloc: std.mem.Allocator, decls: *[]Declaration, prefix: []const u8, stats: *CleanStats): !void {
    const p_top = try std.fmt.allocPrint(alloc, "{s}-top", .{prefix});
    defer { unsafe { alloc.free(p_top); } }
    const p_right = try std.fmt.allocPrint(alloc, "{s}-right", .{prefix});
    defer { unsafe { alloc.free(p_right); } }
    const p_bottom = try std.fmt.allocPrint(alloc, "{s}-bottom", .{prefix});
    defer { unsafe { alloc.free(p_bottom); } }
    const p_left = try std.fmt.allocPrint(alloc, "{s}-left", .{prefix});
    defer { unsafe { alloc.free(p_left); } }

    let i_top: usize? = null;
    let i_right: usize? = null;
    let i_bottom: usize? = null;
    let i_left: usize? = null;

    for (i of 0..decls.len) {
        const ui: usize = @intCast(i);
        if (decls[ui].removed) continue;
        const prop = decls[ui].property;
        if (strEq(prop, prefix)) return;
        if (strEq(prop, p_top)) i_top = ui
        else if (strEq(prop, p_right)) i_right = ui
        else if (strEq(prop, p_bottom)) i_bottom = ui
        else if (strEq(prop, p_left)) i_left = ui;
    }

    if (i_top == null or i_right == null or i_bottom == null or i_left == null) return;
    const imp = decls[i_top.?].important;
    if (decls[i_right.?].important != imp or decls[i_bottom.?].important != imp or decls[i_left.?].important != imp) return;

    const toks: [4][]const u8 = .{
        decls[i_top.?].value,
        decls[i_right.?].value,
        decls[i_bottom.?].value,
        decls[i_left.?].value,
    };
    const collapsed = (try compressFourSided(alloc, &toks)) orelse return;
    decls[i_top.?].property = try unsafe { alloc.dupe(u8, prefix) };
    decls[i_top.?].value = collapsed;
    decls[i_right.?].removed = true;
    decls[i_bottom.?].removed = true;
    decls[i_left.?].removed = true;
    stats.declarations_removed += 3;
}

pub fn passRestructShorthand(alloc: std.mem.Allocator, nodes: *[]CssNode, stats: *CleanStats): !void {
    for (i of 0..nodes.len) {
        if (nodes[i].removed) continue;
        if (nodes[i].kind == NodeKind.atrule and nodes[i].children.len > 0) {
            try passRestructShorthand(alloc, nodes[i].children, stats);
            continue;
        }
        if (nodes[i].declarations.len >= 4) {
            try tryCollapseFourSideShorthand(alloc, nodes[i].declarations, "margin", stats);
            try tryCollapseFourSideShorthand(alloc, nodes[i].declarations, "padding", stats);
        }
    }
}

pub fn passInitialMergeRuleset(alloc: std.mem.Allocator, nodes: *[]CssNode, stats: *CleanStats): !void {
    let i: usize = 0;
    while (i < nodes.len) {
        if (nodes[i].removed) { i += 1; continue; }
        if (nodes[i].kind == NodeKind.atrule and nodes[i].children.len > 0) {
            try passInitialMergeRuleset(alloc, nodes[i].children, stats);
            i += 1;
            continue;
        }
        if (nodes[i].kind != NodeKind.rule) { i += 1; continue; }

        let j = i + 1;
        while (j < nodes.len and nodes[j].removed) j += 1;
        if (j < nodes.len and nodes[j].kind == NodeKind.rule) {
            if (hasSameSelectors(nodes[i].selectors, nodes[j].selectors)) {
                let merged: std.ArrayList(Declaration) = .empty;
                try merged.appendSlice(alloc, nodes[i].declarations);
                try merged.appendSlice(alloc, nodes[j].declarations);
                nodes[i].declarations = try merged.toOwnedSlice(alloc);
                nodes[j].removed = true;
                stats.rules_removed += 1;
                continue;
            }
            if (try hasSameDeclarations(alloc, nodes[i].declarations, nodes[j].declarations)) {
                let sels: std.ArrayList(SelectorEntry) = .empty;
                try sels.appendSlice(alloc, nodes[i].selectors);
                for (sj of nodes[j].selectors) {
                    if (sj.removed) continue;
                    let dup = false;
                    for (si of sels.items) {
                        if (!si.removed and strEq(si.raw, sj.raw)) { dup = true; break; }
                    }
                    if (!dup) try sels.append(alloc, sj);
                }
                nodes[i].selectors = try sels.toOwnedSlice(alloc);
                nodes[j].removed = true;
                stats.rules_removed += 1;
                continue;
            }
        }
        i += 1;
    }
}

pub fn passMergeRuleset(alloc: std.mem.Allocator, nodes: *[]CssNode, stats: *CleanStats): !void {
    for (i of 0..nodes.len) {
        if (nodes[i].removed) continue;
        if (nodes[i].kind == NodeKind.atrule and nodes[i].children.len > 0) {
            try passMergeRuleset(alloc, nodes[i].children, stats);
            continue;
        }
        if (nodes[i].kind != NodeKind.rule) continue;

        let j = i + 1;
        while (j < nodes.len) {
            if (nodes[j].removed) { j += 1; continue; }
            if (nodes[j].kind != NodeKind.rule) break;
            if (hasSameSelectors(nodes[i].selectors, nodes[j].selectors)) {
                let safe = true;
                let k = i + 1;
                while (k < j) {
                    if (!nodes[k].removed and nodes[k].kind == NodeKind.rule) {
                        if (declarationsOverlap(nodes[k].declarations, nodes[j].declarations)) {
                            safe = false;
                            break;
                        }
                    }
                    k += 1;
                }
                if (safe) {
                    let merged: std.ArrayList(Declaration) = .empty;
                    try merged.appendSlice(alloc, nodes[i].declarations);
                    try merged.appendSlice(alloc, nodes[j].declarations);
                    nodes[i].declarations = try merged.toOwnedSlice(alloc);
                    nodes[j].removed = true;
                    stats.rules_removed += 1;
                }
            }
            j += 1;
        }
    }
}

pub fn restructurePass(alloc: std.mem.Allocator, sheet: *StyleSheet, force_media_merge: bool, stats: *CleanStats): !void {
    try passMergeAtrule(alloc, sheet.nodes, force_media_merge);
    try passInitialMergeRuleset(alloc, sheet.nodes, stats);
    passRestructBlock(sheet.nodes, stats);
    try passRestructShorthand(alloc, sheet.nodes, stats);
    try passMergeRuleset(alloc, sheet.nodes, stats);
    passRestructBlock(sheet.nodes, stats);
    try passInitialMergeRuleset(alloc, sheet.nodes, stats);
}
