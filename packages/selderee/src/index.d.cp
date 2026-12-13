// Type definitions for CP

import { Specificity, compareSpecificity, AttrMatcher, AttrModifier, CombinatorKind, SimpleSelector, CompoundSelector, parse } from "../../parseley/src/index.cp";
export enum AttrMatcher {
    eq,
    includes,
    dash_match,
    prefix,
    suffix,
    substring
}

export enum AttrModifier {
    i,
    s
}

export enum CombinatorKind {
    descendant,
    adjacent,
    child,
    sibling,
    column
}

export fn compareSpecificity(a: Specificity, b: Specificity): i8;
export class SelectorEntry {
    selector: &[]u8,
    value: &[]u8,
}

export class DecisionTreeOptions {
    ignoreCase: bool,
}

export class ValueContainer {
    index: usize,
    specificity: Specificity,
    value: &[]u8,
}

export enum DecisionTreeNodeKind {
    Terminal,
    TagName,
    AttrPresence,
    AttrValue,
    PseudoClass,
    PushElement,
    PopElement
}

export class VariantNode {
    value: &[]u8,
    cont: []DecisionTreeNode,
}

export class MatcherNode {
    matcher: AttrMatcher,
    value: &[]u8,
    modifier: AttrModifier?,
    cont: []DecisionTreeNode,
    fn matches(actual: &[]u8): bool;
}

export class DecisionTreeNode {
    kind: DecisionTreeNodeKind,
    name: &[]u8,
    combinator: CombinatorKind,
    valueContainer: ValueContainer,
    variants: []VariantNode,
    matchers: []MatcherNode,
    cont: []DecisionTreeNode,
}

export fn eqlCase(a: &[]u8, b: &[]u8, ci: bool): bool;
export fn startsWithCase(haystack: &[]u8, prefix: &[]u8, ci: bool): bool;
export fn endsWithCase(haystack: &[]u8, suffix: &[]u8, ci: bool): bool;
export fn containsCase(haystack: &[]u8, needle: &[]u8, ci: bool): bool;
export fn evalAttrPredicate(matcher: AttrMatcher, expected: &[]u8, modifier: AttrModifier?, actual: &[]u8): bool;
export class Step {
    kind: DecisionTreeNodeKind,
    name: &[]u8,
    value: &[]u8,
    matcher: AttrMatcher,
    modifier: AttrModifier?,
    combinator: CombinatorKind,
}

export fn flattenCompound(allocator: std.mem.Allocator, comp: CompoundSelector, steps: &mut std.ArrayList(Step)): !void;
export fn buildChain(allocator: std.mem.Allocator, steps: &[]Step, vctr: ValueContainer): ![]DecisionTreeNode;
export fn insertBranch(allocator: std.mem.Allocator, nodes: &mut std.ArrayList(DecisionTreeNode), steps: &[]Step, vctr: ValueContainer): !void;
export class DecisionTree {
    arena: std.heap.ArenaAllocator,
    branches: []DecisionTreeNode,
    fn init(allocator: std.mem.Allocator, entries: &[]SelectorEntry, opts: DecisionTreeOptions): !DecisionTree;
    fn deinit(_: auto);
}

export class LineTemplate {
    mid_head: &[]u8,
    mid_body: &[]u8,
    tail_head: &[]u8,
    tail_body: &[]u8,
}

export fn matcherStr(m: AttrMatcher): &[]u8;
export fn combStr(c: CombinatorKind): &[]u8;
export fn prefixItems(allocator: std.mem.Allocator, tpl: LineTemplate, items: &[][]u8): ![]u8;
export fn treeifyNode(allocator: std.mem.Allocator, node: &DecisionTreeNode): ![]u8;
export fn treeifyArray(allocator: std.mem.Allocator, nodes: &[]DecisionTreeNode, tpl: LineTemplate): ![]u8;
export fn treeify(allocator: std.mem.Allocator, nodes: &[]DecisionTreeNode): ![]u8;
export class DomAttr {
    name: &[]u8,
    value: &[]u8,
}

export class DomElement {
    tagName: &[]u8,
    attrs: &[]DomAttr,
    parent: (&DomElement)?,
    prevSibling: (&DomElement)?,
    hasChildren: bool,
    isFirstChild: bool,
    isLastChild: bool,
    fn getAttr(name: &[]u8): (&[]u8)?;
    fn hasAttr(name: &[]u8): bool;
}

export fn checkPseudoClass(el: &DomElement, name: &[]u8): bool;
export fn evalNodes(allocator: std.mem.Allocator, nodes: &[]DecisionTreeNode, stack: &mut std.ArrayList(*const DomElement), out: &mut std.ArrayList(ValueContainer)): !void;
export fn evaluateTree(allocator: std.mem.Allocator, branches: &[]DecisionTreeNode, el: &DomElement): ![]ValueContainer;
export fn comparatorPreferFirst(acc: ValueContainer, next: ValueContainer): bool;
export fn comparatorPreferLast(acc: ValueContainer, next: ValueContainer): bool;
export class Picker {
    branches: &[]DecisionTreeNode,
    fn init(branches: &[]DecisionTreeNode): Picker;
    fn pickAll(allocator: std.mem.Allocator, el: &DomElement): ![]ValueContainer;
    fn pick1(allocator: std.mem.Allocator, el: &DomElement, prefer_first: bool): !(&[]u8)?;
}

