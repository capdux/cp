// Source: npm/css-declaration-sorter@7.4.0 (https://github.com/Siilwyn/css-declaration-sorter, ISC) | Upstream LOC: 2625 -> CP LOC: 2710 (103.2%)
const std = @import("std");
import { strEq, isAlnum, trim } from "cap:ascii";
import { SHORTHAND_DATA } from "./shorthand_data.cp";
import { ALPHABETICAL_PROPERTIES } from "./orders/alphabetical.cp";
import { CONCENTRIC_CSS_PROPERTIES } from "./orders/concentric_css.cp";
import { SMACSS_PROPERTIES } from "./orders/smacss.cp";
import { FRAKTO_PROPERTIES } from "./orders/frakto.cp";

pub enum Order {
    Alphabetical,
    ConcentricCss,
    Smacss,
    Frakto,
}

pub enum NodeType {
    Decl,
    Rule,
    AtRule,
    Comment,
}

pub struct CssNode {
    pub node_type: NodeType = NodeType.Decl,
    pub prop: []const u8 = "",
    pub val: []const u8 = "",
    pub raw_before: []const u8 = "",

    pub static fn decl(prop: []const u8, val: []const u8): CssNode {
        return CssNode{ node_type: NodeType.Decl, prop: prop, val: val };
    }
    pub static fn rule(selector: []const u8): CssNode {
        return CssNode{ node_type: NodeType.Rule, prop: selector };
    }
    pub static fn atRule(name: []const u8): CssNode {
        return CssNode{ node_type: NodeType.AtRule, prop: name };
    }
    pub static fn comment(text: []const u8, before: []const u8): CssNode {
        return CssNode{ node_type: NodeType.Comment, prop: text, raw_before: before };
    }
}

pub type PropComparator = fn (a: []const u8, b: []const u8) i32;

pub struct SorterOptions {
    pub order: Order = Order.Alphabetical,
    pub keep_overrides: bool = false,
    pub custom_comparator: PropComparator? = null,
}

pub fn parseOrder(name: []const u8): Order? {
    if (strEq(name, "alphabetical")) return Order.Alphabetical;
    if (strEq(name, "concentric-css")) return Order.ConcentricCss;
    if (strEq(name, "smacss")) return Order.Smacss;
    if (strEq(name, "frakto")) return Order.Frakto;
    return null;
}

pub fn removeVendorPrefix(property: []const u8): []const u8 {
    if (property.len < 3 || property[0] != '-') return property;
    let i: usize = 1;
    while (i < property.len && (isAlnum(property[i]) || property[i] == '_')) {
        i += 1;
    }
    if (i > 1 && i < property.len && property[i] == '-') {
        return property[i + 1 ..];
    }
    return property;
}

fn containsProp(list: []const ([]const u8), target: []const u8): bool {
    for (i of 0..list.len) {
        if (strEq(list[i], target)) return true;
    }
    return false;
}

pub fn isShorthandOverride(a_in: []const u8, b_in: []const u8): bool {
    const a = removeVendorPrefix(a_in);
    const b = removeVendorPrefix(b_in);
    for (i of 0..SHORTHAND_DATA.len) {
        const entry = SHORTHAND_DATA[i];
        if (strEq(entry.shorthand, a) && containsProp(entry.longhands, b)) return true;
        if (strEq(entry.shorthand, b) && containsProp(entry.longhands, a)) return true;
    }
    return false;
}

pub fn getOrderProperties(order: Order): []const ([]const u8) {
    return switch (order) {
        Order.Alphabetical => ALPHABETICAL_PROPERTIES[0..],
        Order.ConcentricCss => CONCENTRIC_CSS_PROPERTIES[0..],
        Order.Smacss => SMACSS_PROPERTIES[0..],
        Order.Frakto => FRAKTO_PROPERTIES[0..],
    };
}

pub fn orderIndex(order: Order, prop: []const u8): isize {
    const props = getOrderProperties(order);
    for (i of 0..props.len) {
        if (strEq(props[i], prop)) return @intCast(i);
    }
    return -1;
}

pub fn orderComparator(order: Order, a: []const u8, b: []const u8): i32 {
    const b_idx = orderIndex(order, b);
    if (b_idx == -1) return 0;
    const a_idx = orderIndex(order, a);
    if (a_idx < b_idx) return -1;
    if (a_idx > b_idx) return 1;
    return 0;
}

pub fn compareProps(opts: SorterOptions, a_in: []const u8, b_in: []const u8): i32 {
    const a = if (opts.keep_overrides) removeVendorPrefix(a_in) else a_in;
    const b = if (opts.keep_overrides) removeVendorPrefix(b_in) else b_in;
    if (opts.keep_overrides && isShorthandOverride(a, b)) return 0;
    if (opts.custom_comparator != null) return opts.custom_comparator.?(a, b);
    return orderComparator(opts.order, a, b);
}

pub fn compareDifferentType(a: CssNode, b: CssNode): i32 {
    if (b.node_type == NodeType.AtRule || a.node_type == NodeType.AtRule) return 0;
    if (a.node_type == NodeType.Decl) return -1;
    if (b.node_type == NodeType.Decl) return 1;
    return 0;
}

pub fn compareNodes(opts: SorterOptions, a: CssNode, b: CssNode): i32 {
    if (a.node_type == NodeType.Decl && b.node_type == NodeType.Decl) {
        return compareProps(opts, a.prop, b.prop);
    }
    return compareDifferentType(a, b);
}

pub fn bubbleSort(nodes: []CssNode, opts: SorterOptions) {
    if (nodes.len < 2) return;
    let upper_index: usize = nodes.len - 1;
    while (upper_index > 0) {
        let swap_index: usize = 0;
        for (i of 0..upper_index) {
            if (compareNodes(opts, nodes[i], nodes[i + 1]) > 0) {
                const tmp = nodes[i + 1];
                nodes[i + 1] = nodes[i];
                nodes[i] = tmp;
                swap_index = i;
            }
        }
        upper_index = swap_index;
    }
}

pub fn sortDeclarations(nodes: []CssNode, opts: SorterOptions) {
    bubbleSort(nodes, opts);
}

pub fn sortCssBlock(allocator: std.mem.Allocator, block: []const u8, opts: SorterOptions): ![]u8 {
    let nodes: std.ArrayList(CssNode) = .empty;
    defer nodes.deinit(allocator);

    let it = std.mem.splitScalar(u8, block, ';');
    while (part := it.next()) {
        const trimmed = trim(part);
        if (trimmed.len == 0) continue;
        const colon = std.mem.indexOfScalar(u8, trimmed, ':');
        if (colon == null) continue;
        const prop = trim(trimmed[0..colon.?]);
        const val = trim(trimmed[colon.? + 1 ..]);
        if (prop.len > 0) {
            try nodes.append(allocator, CssNode.decl(prop, val));
        }
    }

    sortDeclarations(nodes.items, opts);

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (i of 0..nodes.items.len) {
        if (i > 0) try out.append(allocator, ' ');
        try out.appendSlice(allocator, nodes.items[i].prop);
        try out.appendSlice(allocator, ": ");
        try out.appendSlice(allocator, nodes.items[i].val);
        try out.append(allocator, ';');
    }
    return out.toOwnedSlice(allocator);
}
