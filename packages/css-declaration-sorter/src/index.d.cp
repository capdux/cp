// Type definitions for CP

import { strEq, isAlnum, trim } from "cap:ascii";
import { SHORTHAND_DATA } from "./shorthand_data.cp";
import { ALPHABETICAL_PROPERTIES } from "./orders/alphabetical.cp";
import { CONCENTRIC_CSS_PROPERTIES } from "./orders/concentric_css.cp";
import { SMACSS_PROPERTIES } from "./orders/smacss.cp";
import { FRAKTO_PROPERTIES } from "./orders/frakto.cp";
export enum Order {
    Alphabetical,
    ConcentricCss,
    Smacss,
    Frakto
}

export enum NodeType {
    Decl,
    Rule,
    AtRule,
    Comment
}

export class CssNode {
    node_type: NodeType,
    prop: &[]u8,
    val: &[]u8,
    raw_before: &[]u8,
    fn decl(prop: &[]u8, val: &[]u8): CssNode;
    fn rule(selector: &[]u8): CssNode;
    fn atRule(name: &[]u8): CssNode;
    fn comment(text: &[]u8, before: &[]u8): CssNode;
}

export class SorterOptions {
    order: Order,
    keep_overrides: bool,
    custom_comparator: PropComparator?,
}

export fn parseOrder(name: &[]u8): Order?;
export fn removeVendorPrefix(property: &[]u8): &[]u8;
export fn containsProp(list: &[]&[]u8, target: &[]u8): bool;
export fn isShorthandOverride(a_in: &[]u8, b_in: &[]u8): bool;
export fn getOrderProperties(order: Order): &[]&[]u8;
export fn orderIndex(order: Order, prop: &[]u8): isize;
export fn orderComparator(order: Order, a: &[]u8, b: &[]u8): i32;
export fn compareProps(opts: SorterOptions, a_in: &[]u8, b_in: &[]u8): i32;
export fn compareDifferentType(a: CssNode, b: CssNode): i32;
export fn compareNodes(opts: SorterOptions, a: CssNode, b: CssNode): i32;
export fn bubbleSort(nodes: []CssNode, opts: SorterOptions);
export fn sortDeclarations(nodes: []CssNode, opts: SorterOptions);
export fn sortCssBlock(allocator: std.mem.Allocator, block: &[]u8, opts: SorterOptions): ![]u8;
