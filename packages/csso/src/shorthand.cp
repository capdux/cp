import { isSpace, strEq, eqIgnoreCase, startsWith, trim } from "cap:ascii";
import { Declaration, SelectorEntry, CssNode, NodeKind, StyleSheet, generateDeclarations } from "./ast.cp";
import { CleanStats } from "./restructure.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct DeclarationIndexer {
    pub next_id: u32 = 1,
    pub total_indexed: usize = 0,

    pub static fn init(): DeclarationIndexer {
        return DeclarationIndexer{ .next_id = 1, .total_indexed = 0 };
    }

    pub fn indexNodes(*_, nodes: *[]CssNode) {
        for (i of 0..nodes.len) {
            if (nodes[i].removed) continue;
            nodes[i].block_id = _.next_id;
            _.next_id += 1;
            for (di of 0..nodes[i].declarations.len) {
                nodes[i].declarations[di].id = _.next_id;
                _.next_id += 1;
                _.total_indexed += 1;
            }
            if (nodes[i].children.len > 0) {
                _.indexNodes(nodes[i].children);
            }
        }
    }
}

pub enum PropertyFamily {
    none,
    margin,
    padding,
    border,
    border_width,
    border_style,
    border_color,
    border_radius,
    background,
    font,
    outline,
    list_style,
    flex,
    transition,
    animation,
    overflow,
    gap,
    inset,
}

pub fn classifyPropertyFamily(prop: []const u8): PropertyFamily {
    if (strEq(prop, "margin") or startsWith(prop, "margin-")) return PropertyFamily.margin;
    if (strEq(prop, "padding") or startsWith(prop, "padding-")) return PropertyFamily.padding;
    if (strEq(prop, "border-width") or (startsWith(prop, "border-") and std.mem.endsWith(u8, prop, "-width"))) return PropertyFamily.border_width;
    if (strEq(prop, "border-style") or (startsWith(prop, "border-") and std.mem.endsWith(u8, prop, "-style"))) return PropertyFamily.border_style;
    if (strEq(prop, "border-color") or (startsWith(prop, "border-") and std.mem.endsWith(u8, prop, "-color"))) return PropertyFamily.border_color;
    if (strEq(prop, "border-radius") or (startsWith(prop, "border-") and std.mem.endsWith(u8, prop, "-radius"))) return PropertyFamily.border_radius;
    if (strEq(prop, "border") or startsWith(prop, "border-")) return PropertyFamily.border;
    if (strEq(prop, "background") or startsWith(prop, "background-")) return PropertyFamily.background;
    if (strEq(prop, "font") or startsWith(prop, "font-") or strEq(prop, "line-height")) return PropertyFamily.font;
    if (strEq(prop, "outline") or startsWith(prop, "outline-")) return PropertyFamily.outline;
    if (strEq(prop, "list-style") or startsWith(prop, "list-style-")) return PropertyFamily.list_style;
    if (strEq(prop, "flex") or startsWith(prop, "flex-")) return PropertyFamily.flex;
    if (strEq(prop, "transition") or startsWith(prop, "transition-")) return PropertyFamily.transition;
    if (strEq(prop, "animation") or startsWith(prop, "animation-")) return PropertyFamily.animation;
    if (strEq(prop, "overflow") or startsWith(prop, "overflow-")) return PropertyFamily.overflow;
    if (strEq(prop, "gap") or strEq(prop, "row-gap") or strEq(prop, "column-gap")) return PropertyFamily.gap;
    if (strEq(prop, "inset") or strEq(prop, "top") or strEq(prop, "right") or strEq(prop, "bottom") or strEq(prop, "left")) return PropertyFamily.inset;
    return PropertyFamily.none;
}

pub fn extractVendorPrefix(prop: []const u8): []const u8 {
    if (startsWith(prop, "-webkit-")) return "-webkit-";
    if (startsWith(prop, "-moz-")) return "-moz-";
    if (startsWith(prop, "-ms-")) return "-ms-";
    if (startsWith(prop, "-o-")) return "-o-";
    return "";
}

pub fn isShorthandProperty(prop: []const u8): bool {
    return strEq(prop, "margin") or
        strEq(prop, "padding") or
        strEq(prop, "border") or
        strEq(prop, "border-width") or
        strEq(prop, "border-style") or
        strEq(prop, "border-color") or
        strEq(prop, "border-radius") or
        strEq(prop, "background") or
        strEq(prop, "font") or
        strEq(prop, "outline") or
        strEq(prop, "list-style") or
        strEq(prop, "flex") or
        strEq(prop, "transition") or
        strEq(prop, "animation") or
        strEq(prop, "overflow") or
        strEq(prop, "gap") or
        strEq(prop, "inset");
}

pub fn shorthandOverridesLonghand(shorthand: []const u8, longhand: []const u8): bool {
    if (strEq(shorthand, longhand)) return true;
    if (strEq(shorthand, "margin") and startsWith(longhand, "margin-")) return true;
    if (strEq(shorthand, "padding") and startsWith(longhand, "padding-")) return true;
    if (strEq(shorthand, "border") and startsWith(longhand, "border-") and !std.mem.endsWith(u8, longhand, "-radius")) return true;
    if (strEq(shorthand, "border-radius") and startsWith(longhand, "border-") and std.mem.endsWith(u8, longhand, "-radius")) return true;
    if (strEq(shorthand, "background") and startsWith(longhand, "background-")) return true;
    if (strEq(shorthand, "font") and (startsWith(longhand, "font-") or strEq(longhand, "line-height"))) return true;
    if (strEq(shorthand, "outline") and startsWith(longhand, "outline-")) return true;
    if (strEq(shorthand, "list-style") and startsWith(longhand, "list-style-")) return true;
    if (strEq(shorthand, "flex") and (strEq(longhand, "flex-grow") or strEq(longhand, "flex-shrink") or strEq(longhand, "flex-basis"))) return true;
    if (strEq(shorthand, "overflow") and (strEq(longhand, "overflow-x") or strEq(longhand, "overflow-y"))) return true;
    if (strEq(shorthand, "gap") and (strEq(longhand, "row-gap") or strEq(longhand, "column-gap"))) return true;
    if (strEq(shorthand, "inset") and (strEq(longhand, "top") or strEq(longhand, "right") or strEq(longhand, "bottom") or strEq(longhand, "left"))) return true;
    return false;
}

pub fn arePropertiesConflicting(a: []const u8, b: []const u8): bool {
    if (strEq(a, b)) return true;
    const fa = classifyPropertyFamily(a);
    const fb = classifyPropertyFamily(b);
    if (fa != PropertyFamily.none and fa == fb) return true;
    if (shorthandOverridesLonghand(a, b) or shorthandOverridesLonghand(b, a)) return true;
    return false;
}

pub fn passShorthandOverrideElimination(nodes: *[]CssNode, stats: *CleanStats) {
    for (i of 0..nodes.len) {
        if (nodes[i].removed) continue;
        if (nodes[i].kind == NodeKind.atrule and nodes[i].children.len > 0) {
            passShorthandOverrideElimination(nodes[i].children, stats);
            continue;
        }
        let dlist = nodes[i].declarations;
        if (dlist.len < 2) continue;
        for (a of 0..dlist.len) {
            if (dlist[a].removed) continue;
            for (b of (a + 1)..dlist.len) {
                if (dlist[b].removed) continue;
                if (shorthandOverridesLonghand(dlist[b].property, dlist[a].property)) {
                    if (!dlist[a].important or dlist[b].important) {
                        dlist[a].removed = true;
                        stats.declarations_removed += 1;
                        break;
                    }
                }
            }
        }
    }
}

pub fn passCollapseBorderShorthand(alloc: std.mem.Allocator, nodes: *[]CssNode, stats: *CleanStats): !void {
    for (i of 0..nodes.len) {
        if (nodes[i].removed) continue;
        if (nodes[i].kind == NodeKind.atrule and nodes[i].children.len > 0) {
            try passCollapseBorderShorthand(alloc, nodes[i].children, stats);
            continue;
        }
        let dlist = nodes[i].declarations;
        if (dlist.len < 3) continue;
        let iw: usize? = null;
        let is: usize? = null;
        let ic: usize? = null;
        let has_border = false;
        for (k of 0..dlist.len) {
            const uk: usize = @intCast(k);
            if (dlist[uk].removed) continue;
            const p = dlist[uk].property;
            if (strEq(p, "border")) { has_border = true; break; }
            if (strEq(p, "border-width")) iw = uk
            else if (strEq(p, "border-style")) is = uk
            else if (strEq(p, "border-color")) ic = uk;
        }
        if (has_border or iw == null or is == null or ic == null) continue;
        const imp = dlist[iw.?].important;
        if (dlist[is.?].important != imp or dlist[ic.?].important != imp) continue;
        if (std.mem.indexOfScalar(u8, dlist[iw.?].value, ' ') != null) continue;
        if (std.mem.indexOfScalar(u8, dlist[is.?].value, ' ') != null) continue;
        if (std.mem.indexOfScalar(u8, dlist[ic.?].value, ' ') != null) continue;

        dlist[iw.?].property = "border";
        dlist[iw.?].value = try std.fmt.allocPrint(
            alloc,
            "{s} {s} {s}",
            .{ dlist[iw.?].value, dlist[is.?].value, dlist[ic.?].value },
        );
        dlist[is.?].removed = true;
        dlist[ic.?].removed = true;
        stats.declarations_removed += 2;
    }
}

pub fn passCollapseOverflowShorthand(alloc: std.mem.Allocator, nodes: *[]CssNode, stats: *CleanStats): !void {
    for (i of 0..nodes.len) {
        if (nodes[i].removed) continue;
        if (nodes[i].kind == NodeKind.atrule and nodes[i].children.len > 0) {
            try passCollapseOverflowShorthand(alloc, nodes[i].children, stats);
            continue;
        }
        let dlist = nodes[i].declarations;
        if (dlist.len < 2) continue;
        let ix: usize? = null;
        let iy: usize? = null;
        for (k of 0..dlist.len) {
            const uk: usize = @intCast(k);
            if (dlist[uk].removed) continue;
            if (strEq(dlist[uk].property, "overflow")) { ix = null; iy = null; break; }
            if (strEq(dlist[uk].property, "overflow-x")) ix = uk
            else if (strEq(dlist[uk].property, "overflow-y")) iy = uk;
        }
        if (ix == null or iy == null) continue;
        if (dlist[ix.?].important != dlist[iy.?].important) continue;
        if (strEq(dlist[ix.?].value, dlist[iy.?].value)) {
            dlist[ix.?].property = "overflow";
            dlist[iy.?].removed = true;
            stats.declarations_removed += 1;
        } else {
            dlist[ix.?].property = "overflow";
            dlist[ix.?].value = try std.fmt.allocPrint(alloc, "{s} {s}", .{ dlist[ix.?].value, dlist[iy.?].value });
            dlist[iy.?].removed = true;
            stats.declarations_removed += 1;
        }
    }
}

pub fn passCollapseGapShorthand(alloc: std.mem.Allocator, nodes: *[]CssNode, stats: *CleanStats): !void {
    for (i of 0..nodes.len) {
        if (nodes[i].removed) continue;
        if (nodes[i].kind == NodeKind.atrule and nodes[i].children.len > 0) {
            try passCollapseGapShorthand(alloc, nodes[i].children, stats);
            continue;
        }
        let dlist = nodes[i].declarations;
        if (dlist.len < 2) continue;
        let ir: usize? = null;
        let ic: usize? = null;
        for (k of 0..dlist.len) {
            const uk: usize = @intCast(k);
            if (dlist[uk].removed) continue;
            if (strEq(dlist[uk].property, "gap")) { ir = null; ic = null; break; }
            if (strEq(dlist[uk].property, "row-gap")) ir = uk
            else if (strEq(dlist[uk].property, "column-gap")) ic = uk;
        }
        if (ir == null or ic == null) continue;
        if (dlist[ir.?].important != dlist[ic.?].important) continue;
        if (strEq(dlist[ir.?].value, dlist[ic.?].value)) {
            dlist[ir.?].property = "gap";
            dlist[ic.?].removed = true;
            stats.declarations_removed += 1;
        } else {
            dlist[ir.?].property = "gap";
            dlist[ir.?].value = try std.fmt.allocPrint(alloc, "{s} {s}", .{ dlist[ir.?].value, dlist[ic.?].value });
            dlist[ic.?].removed = true;
            stats.declarations_removed += 1;
        }
    }
}

pub fn passDisjoinRuleset(alloc: std.mem.Allocator, sheet: *StyleSheet): !void {
    let expanded: std.ArrayList(CssNode) = .empty;
    for (node of sheet.nodes) {
        if (node.removed) continue;
        if (node.kind == NodeKind.rule and node.selectors.len > 1) {
            for (sel of node.selectors) {
                if (sel.removed) continue;
                let one_sel = try unsafe { alloc.alloc(SelectorEntry, 1) };
                one_sel[0] = sel;
                let decl_copy = try unsafe { alloc.dupe(Declaration, node.declarations) };
                try expanded.append(alloc, CssNode{
                    .kind = NodeKind.rule,
                    .selectors = one_sel,
                    .declarations = decl_copy,
                    .has_block = true,
                });
            }
        } else {
            try expanded.append(alloc, node);
        }
    }
    sheet.nodes = try expanded.toOwnedSlice(alloc);
}

pub fn passRejoinIdenticalBlocks(alloc: std.mem.Allocator, nodes: *[]CssNode, stats: *CleanStats): !void {
    let i: usize = 0;
    while (i < nodes.len) {
        if (nodes[i].removed or nodes[i].kind != NodeKind.rule) { i += 1; continue; }
        let sig_i: std.ArrayList(u8) = .empty;
        defer sig_i.deinit(alloc);
        try generateDeclarations(alloc, &sig_i, nodes[i].declarations);
        if (sig_i.items.len == 0) { i += 1; continue; }

        let j = i + 1;
        while (j < nodes.len) {
            if (nodes[j].removed) { j += 1; continue; }
            if (nodes[j].kind != NodeKind.rule) break;
            let sig_j: std.ArrayList(u8) = .empty;
            defer sig_j.deinit(alloc);
            try generateDeclarations(alloc, &sig_j, nodes[j].declarations);
            if (strEq(sig_i.items, sig_j.items)) {
                let safe = true;
                let k = i + 1;
                while (k < j) {
                    if (!nodes[k].removed and nodes[k].kind == NodeKind.rule) {
                        for (da of nodes[k].declarations) {
                            if (da.removed) continue;
                            for (db of nodes[j].declarations) {
                                if (!db.removed and arePropertiesConflicting(da.property, db.property)) {
                                    safe = false;
                                    break;
                                }
                            }
                            if (!safe) break;
                        }
                    }
                    if (!safe) break;
                    k += 1;
                }
                if (safe) {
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
                }
            }
            j += 1;
        }
        i += 1;
    }
}

pub fn passRemoveDuplicateSelectors(nodes: *[]CssNode) {
    for (i of 0..nodes.len) {
        if (nodes[i].removed) continue;
        if (nodes[i].kind == NodeKind.atrule and nodes[i].children.len > 0) {
            passRemoveDuplicateSelectors(nodes[i].children);
            continue;
        }
        if (nodes[i].kind != NodeKind.rule or nodes[i].selectors.len < 2) continue;
        for (a of 0..nodes[i].selectors.len) {
            if (nodes[i].selectors[a].removed) continue;
            for (b of (a + 1)..nodes[i].selectors.len) {
                if (!nodes[i].selectors[b].removed and strEq(nodes[i].selectors[a].raw, nodes[i].selectors[b].raw)) {
                    nodes[i].selectors[b].removed = true;
                }
            }
        }
    }
}

pub fn normalizeFontValue(alloc: std.mem.Allocator, val: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let it = std.mem.tokenizeAny(u8, val, " \t\r\n");
    let first = true;
    while (tok := it.next()) {
        if (!first) try out.appendByte(' ');
        first = false;
        if (eqIgnoreCase(tok, "bold")) {
            try out.appendSlice("700");
        } else if (eqIgnoreCase(tok, "normal")) {
            try out.appendSlice("400");
        } else {
            try out.appendSlice(tok);
        }
    }
    return out.toOwnedSlice();
}

pub fn compressTransitionTiming(val: []const u8): []const u8 {
    if (eqIgnoreCase(val, "cubic-bezier(0,0,1,1)") or eqIgnoreCase(val, "cubic-bezier(0, 0, 1, 1)")) return "linear";
    if (eqIgnoreCase(val, "cubic-bezier(0.25,0.1,0.25,1)") or eqIgnoreCase(val, "cubic-bezier(.25,.1,.25,1)")) return "ease";
    if (eqIgnoreCase(val, "cubic-bezier(0.42,0,1,1)") or eqIgnoreCase(val, "cubic-bezier(.42,0,1,1)")) return "ease-in";
    if (eqIgnoreCase(val, "cubic-bezier(0,0,0.58,1)") or eqIgnoreCase(val, "cubic-bezier(0,0,.58,1)")) return "ease-out";
    if (eqIgnoreCase(val, "cubic-bezier(0.42,0,0.58,1)") or eqIgnoreCase(val, "cubic-bezier(.42,0,.58,1)")) return "ease-in-out";
    return val;
}
