// Type definitions for CP

export enum SelectorErrorKind {
    Ok = 0,
    EmptySelector = 1,
    DanglingCombinator = 2,
    EmptyNegation = 3,
    UnexpectedToken = 4,
    UnexpectedEof = 5,
    ExpectedIdent = 6,
    ExpectedAttributeName = 7,
    ExpectedAttributeOperator = 8,
    ExpectedAttributeValue = 9,
    ExpectedClosingBracket = 10,
    ExpectedClosingParen = 11,
    UnsupportedPseudoClass = 12,
    InvalidNthExpression = 13,
    ExpectedNamespace = 14
}

export class SelectorError {
    kind: SelectorErrorKind,
    offset: usize,
    token: &[]u8,
    fn ok(): SelectorError;
    fn init(kind: SelectorErrorKind, offset: usize, token: &[]u8): SelectorError;
    fn isOk(): bool;
    fn toError(): ScraperError;
    fn message(): &[]u8;
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
}

export { SelectorErrorKind, ScraperError, SelectorError };
export enum CaseSensitivity {
    CaseSensitive = 0,
    AsciiCaseInsensitive = 1
}

export fn eqWithCase(a: &[]u8, b: &[]u8, cs: CaseSensitivity): bool;
export enum NodeKind {
    Document = 0,
    Fragment = 1,
    Doctype = 2,
    Comment = 3,
    Text = 4,
    Element = 5,
    ProcessingInstruction = 6
}

export class Doctype {
    name: []u8,
    public_id: []u8,
    system_id: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Attr {
    name: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ElementData {
    tag_name: []u8,
    attrs: std.ArrayList(Attr),
    id_cache: (&[]u8)?,
    fn init(allocator: std.mem.Allocator, tag_name: &[]u8): !ElementData;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn name(): &[]u8;
    fn id(): (&[]u8)?;
    fn setAttr(_: auto, allocator: std.mem.Allocator, attr_name: &[]u8, attr_val: &[]u8, preserve_first: bool): !void;
    fn attr(attr_name: &[]u8): (&[]u8)?;
    fn hasClass(class_name: &[]u8, cs: CaseSensitivity): bool;
    fn hasId(target_id: &[]u8, cs: CaseSensitivity): bool;
    fn classesAlloc(allocator: std.mem.Allocator): ![]&[]u8;
}

export class ProcessingInstruction {
    target: []u8,
    data: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Node {
    kind: NodeKind,
    text_data: []u8,
    doctype: Doctype,
    element: ElementData,
    pi: ProcessingInstruction,
    fn makeDocument(): Node;
    fn makeFragment(): Node;
    fn makeText(allocator: std.mem.Allocator, txt: &[]u8): !Node;
    fn makeComment(allocator: std.mem.Allocator, txt: &[]u8): !Node;
    fn makeDoctype(allocator: std.mem.Allocator, name: &[]u8, pub_id: &[]u8, sys_id: &[]u8): !Node;
    fn makeElement(elem: ElementData): Node;
    fn makePI(allocator: std.mem.Allocator, target: &[]u8, data: &[]u8): !Node;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isDocument(): bool;
    fn isFragment(): bool;
    fn isDoctype(): bool;
    fn isComment(): bool;
    fn isText(): bool;
    fn isElement(): bool;
    fn isProcessingInstruction(): bool;
    fn asText(): (&[]u8)?;
    fn asComment(): (&[]u8)?;
    fn asElement(_: auto): (&ElementData)?;
}

export class TreeNode {
    id: usize,
    parent: usize,
    prev_sibling: usize,
    next_sibling: usize,
    first_child: usize,
    last_child: usize,
    value: Node,
}

export class DomTree {
    allocator: std.mem.Allocator,
    nodes: std.ArrayList(TreeNode),
    fn init(allocator: std.mem.Allocator, root_val: Node): !DomTree;
    fn deinit(_: auto);
    fn len(): usize;
    fn rootId(): usize;
    fn createNode(_: auto, val: Node): !usize;
    fn appendChild(_: auto, parent_id: usize, child_id: usize);
    fn appendNewChild(_: auto, parent_id: usize, val: Node): !usize;
    fn detach(_: auto, node_id: usize);
    fn appendText(_: auto, parent_id: usize, text: &[]u8): !void;
    fn prevElementSibling(node_id: usize): usize;
    fn nextElementSibling(node_id: usize): usize;
    fn parentElement(node_id: usize): usize;
}

export { CaseSensitivity, eqWithCase, NodeKind, Doctype, Attr, ElementData, ProcessingInstruction, Node, NONE_ID, TreeNode, DomTree };
export enum Combinator {
    Descendant = 0,
    Child = 1,
    NextSibling = 2,
    LaterSibling = 3
}

export enum AttrOp {
    Exists = 0,
    Equals = 1,
    Includes = 2,
    DashMatch = 3,
    Prefix = 4,
    Suffix = 5,
    Substring = 6
}

export enum PseudoKind {
    FirstChild = 0,
    LastChild = 1,
    OnlyChild = 2,
    FirstOfType = 3,
    LastOfType = 4,
    OnlyOfType = 5,
    Empty = 6,
    Root = 7,
    NthChild = 8,
    NthLastChild = 9,
    NthOfType = 10,
    NthLastOfType = 11,
    Not = 12,
    Is = 13,
    Where = 14,
    AnyLink = 15,
    Disabled = 16,
    Enabled = 17,
    Checked = 18
}

export class AnPlusB {
    a: i32,
    b: i32,
    fn matchesIndex(one_based_idx: usize): bool;
}

export enum SimpleKind {
    Universal = 0,
    Type = 1,
    Id = 2,
    Class = 3,
    Attribute = 4,
    Pseudo = 5
}

export class SimpleSelector {
    kind: SimpleKind,
    name: []u8,
    value: []u8,
    attr_op: AttrOp,
    case_sensitivity: CaseSensitivity,
    pseudo_kind: PseudoKind,
    nth: AnPlusB,
    sub_selector: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CompoundSelector {
    simples: std.ArrayList(SimpleSelector),
    fn init(): CompoundSelector;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ComplexSelector {
    compounds: std.ArrayList(CompoundSelector),
    combinators: std.ArrayList(Combinator),
    fn init(): ComplexSelector;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn specificity(): [3]u32;
}

export class Selector {
    allocator: std.mem.Allocator,
    source: []u8,
    selectors: std.ArrayList(ComplexSelector),
    fn parse(allocator: std.mem.Allocator, input: &[]u8): !Selector;
    fn parseWithError(allocator: std.mem.Allocator, input: &[]u8, err_out: &mut SelectorError): !Selector;
    fn deinit(_: auto);
    fn matchesNode(tree: &DomTree, node_id: usize): bool;
    fn len(): usize;
}

export fn parseAnPlusB(raw: &[]u8): AnPlusB?;
export { Combinator, AttrOp, PseudoKind, AnPlusB, SimpleKind, SimpleSelector, CompoundSelector, ComplexSelector, Selector, parseAnPlusB };
export fn isVoidElement(tag: &[]u8): bool;
export fn isRawTextElement(tag: &[]u8): bool;
export fn appendEscapedHtml(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8): !void;
export fn serializeNodeInto(allocator: std.mem.Allocator, tree: &DomTree, node_id: usize, out: &mut std.ArrayList(u8)): !void;
export class ElementRef {
    tree: &DomTree,
    node_id: usize,
    fn wrap(tree: &DomTree, node_id: usize): ElementRef?;
    fn value(): &ElementData;
    fn name(): &[]u8;
    fn id(): (&[]u8)?;
    fn attr(attr_name: &[]u8): (&[]u8)?;
    fn hasClass(class_name: &[]u8, cs: CaseSensitivity): bool;
    fn parentElement(): ElementRef?;
    fn prevSiblingElement(): ElementRef?;
    fn nextSiblingElement(): ElementRef?;
    fn hasChildren(): bool;
    fn childElementsAlloc(allocator: std.mem.Allocator): ![]ElementRef;
    fn matches(selector: &Selector): bool;
    fn selectAlloc(allocator: std.mem.Allocator, selector: &Selector): ![]ElementRef;
    fn selectFirst(allocator: std.mem.Allocator, selector: &Selector): !ElementRef?;
    fn textAlloc(allocator: std.mem.Allocator): ![]u8;
    fn htmlAlloc(allocator: std.mem.Allocator): ![]u8;
    fn innerHtmlAlloc(allocator: std.mem.Allocator): ![]u8;
}

export { isVoidElement, isRawTextElement, appendEscapedHtml, serializeNodeInto, ElementRef };
export enum QuirksMode {
    NoQuirks = 0,
    LimitedQuirks = 1,
    Quirks = 2
}

export class Html {
    allocator: std.mem.Allocator,
    errors: std.ArrayList([]u8),
    quirks_mode: QuirksMode,
    tree: DomTree,
    fn newDocument(allocator: std.mem.Allocator): !Html;
    fn newFragment(allocator: std.mem.Allocator): !Html;
    fn parseDocument(allocator: std.mem.Allocator, input: &[]u8): !Html;
    fn parseFragment(allocator: std.mem.Allocator, input: &[]u8): !Html;
    fn deinit(_: auto);
    fn rootElement(_: auto): ElementRef?;
    fn selectAlloc(_: auto, allocator: std.mem.Allocator, selector: &Selector): ![]ElementRef;
    fn selectFirst(_: auto, allocator: std.mem.Allocator, selector: &Selector): !ElementRef?;
    fn htmlAlloc(allocator: std.mem.Allocator): ![]u8;
}

export class HtmlTreeBuilder {
    allocator: std.mem.Allocator,
    doc: &mut Html,
    input: &[]u8,
    pos: usize,
    is_document: bool,
    open_stack: std.ArrayList(usize),
    fn init(allocator: std.mem.Allocator, doc: &mut Html, input: &[]u8, is_document: bool): HtmlTreeBuilder;
    fn deinit(_: auto);
    fn currentParent(): usize;
    fn addError(_: auto, msg: &[]u8): !void;
    fn startsWithAt(lit: &[]u8): bool;
    fn startsWithIgnoreCaseAt(lit: &[]u8): bool;
    fn parse(_: auto): !void;
}

export { QuirksMode, Html, HtmlTreeBuilder };
