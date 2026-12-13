// Type definitions for CP

export class Attr {
    name: []u8,
    value: []u8,
    fn init(alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !Attr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Attr;
    fn setValue(_: auto, alloc: std.mem.Allocator, new_val: &[]u8): !void;
    fn nameEquals(other_name: &[]u8): bool;
}

export fn isHtmlWhitespace(c: u8): bool;
export fn trimHtmlWhitespace(s: &[]u8): &[]u8;
export fn allocAsciiLower(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn containsStr(haystack: &[]u8, needle: &[]u8, case_insensitive: bool): bool;
export fn startsWithStr(haystack: &[]u8, prefix: &[]u8, case_insensitive: bool): bool;
export fn endsWithStr(haystack: &[]u8, suffix: &[]u8, case_insensitive: bool): bool;
export fn equalsStr(a: &[]u8, b: &[]u8, case_insensitive: bool): bool;
export fn containsWhitespaceToken(list: &[]u8, token: &[]u8, case_insensitive: bool): bool;
export fn escapeHtmlText(alloc: std.mem.Allocator, text: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn escapeHtmlAttr(alloc: std.mem.Allocator, val: &[]u8, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn lookupNamedEntity(name: &[]u8): (&[]u8)?;
export fn decodeHtmlEntities(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn isVoidTag(tag: &[]u8): bool;
export fn isRawTextTag(tag: &[]u8): bool;
export fn isBlockTag(tag: &[]u8): bool;
export class NodeId {
    value: usize,
    fn init(v: usize): NodeId;
    fn eql(other: NodeId): bool;
}

export enum NodeKind {
    Document,
    Fragment,
    Doctype,
    Comment,
    Text,
    Element,
    ProcessingInstruction
}

export enum Namespace {
    Html,
    Svg,
    MathMl
}

export class Element {
    name: []u8,
    namespace: Namespace,
    attrs: std.ArrayListUnmanaged(Attr),
    fn init(alloc: std.mem.Allocator, tag_name: &[]u8): !Element;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Element;
    fn tagName(): &[]u8;
    fn rename(_: auto, alloc: std.mem.Allocator, new_name: &[]u8): !void;
    fn getAttr(attr_name: &[]u8): (&[]u8)?;
    fn hasAttr(attr_name: &[]u8): bool;
    fn id(): (&[]u8)?;
    fn setAttr(_: auto, alloc: std.mem.Allocator, attr_name: &[]u8, val: &[]u8): !void;
    fn removeAttr(_: auto, alloc: std.mem.Allocator, attr_name: &[]u8): bool;
    fn removeAttrs(_: auto, alloc: std.mem.Allocator, names: &[]&[]u8);
    fn retainAttrs(_: auto, alloc: std.mem.Allocator, names: &[]&[]u8);
    fn removeAllAttrs(_: auto, alloc: std.mem.Allocator);
    fn hasClass(class_str: &[]u8): bool;
    fn addClass(_: auto, alloc: std.mem.Allocator, class_str: &[]u8): !void;
    fn removeClass(_: auto, alloc: std.mem.Allocator, class_str: &[]u8): !void;
    fn toggleClass(_: auto, alloc: std.mem.Allocator, cls: &[]u8): !void;
}

export class NodeData {
    kind: NodeKind,
    text: []u8,
    doctype_name: []u8,
    doctype_public_id: []u8,
    doctype_system_id: []u8,
    element: Element?,
    fn document(): NodeData;
    fn fragment(): NodeData;
    fn textNode(alloc: std.mem.Allocator, s: &[]u8): !NodeData;
    fn commentNode(alloc: std.mem.Allocator, s: &[]u8): !NodeData;
    fn doctypeNode(alloc: std.mem.Allocator, name: &[]u8, pub_id: &[]u8, sys_id: &[]u8): !NodeData;
    fn elementNode(el: Element): NodeData;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !NodeData;
    fn isElement(): bool;
    fn isText(): bool;
    fn isComment(): bool;
    fn isDocument(): bool;
    fn isFragment(): bool;
}

export class TreeNode {
    id: NodeId,
    parent: NodeId?,
    prev_sibling: NodeId?,
    next_sibling: NodeId?,
    first_child: NodeId?,
    last_child: NodeId?,
    data: NodeData,
    fn init(id: NodeId, data: NodeData): TreeNode;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isElement(): bool;
    fn isText(): bool;
    fn isComment(): bool;
    fn tagName(): (&[]u8)?;
    fn hasTagName(target: &[]u8): bool;
    fn getAttr(attr_name: &[]u8): (&[]u8)?;
    fn hasAttr(attr_name: &[]u8): bool;
    fn setAttr(_: auto, alloc: std.mem.Allocator, attr_name: &[]u8, val: &[]u8): !void;
    fn removeAttr(_: auto, alloc: std.mem.Allocator, attr_name: &[]u8): bool;
    fn removeAttrs(_: auto, alloc: std.mem.Allocator, names: &[]&[]u8);
    fn retainAttrs(_: auto, alloc: std.mem.Allocator, names: &[]&[]u8);
    fn removeAllAttrs(_: auto, alloc: std.mem.Allocator);
    fn rename(_: auto, alloc: std.mem.Allocator, new_name: &[]u8): !void;
    fn hasClass(class_str: &[]u8): bool;
    fn addClass(_: auto, alloc: std.mem.Allocator, class_str: &[]u8): !void;
    fn removeClass(_: auto, alloc: std.mem.Allocator, class_str: &[]u8): !void;
    fn toggleClass(_: auto, alloc: std.mem.Allocator, cls: &[]u8): !void;
}

export enum ValidationErrorKind {
    InvalidNodeId,
    BrokenParentLink,
    BrokenSiblingLink,
    BrokenFirstChild,
    BrokenLastChild,
    CycleDetected
}

export class ValidationError {
    kind: ValidationErrorKind,
    node_id: NodeId,
}

export class Tree {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(TreeNode),
    fn init(alloc: std.mem.Allocator, root_data: NodeData): !Tree;
    fn deinit(_: auto);
    fn rootId(): NodeId;
    fn nodeCount(): usize;
    fn isValidId(id: NodeId): bool;
    fn get(id: NodeId): (&TreeNode)?;
    fn getMut(_: auto, id: NodeId): (&mut TreeNode)?;
    fn createNode(_: auto, data: NodeData): !NodeId;
    fn createElement(_: auto, tag_name: &[]u8): !NodeId;
    fn createText(_: auto, text: &[]u8): !NodeId;
    fn createComment(_: auto, text: &[]u8): !NodeId;
    fn removeFromParent(_: auto, child_id: NodeId);
    fn appendChild(_: auto, parent_id: NodeId, child_id: NodeId);
    fn prependChild(_: auto, parent_id: NodeId, child_id: NodeId);
    fn insertBefore(_: auto, ref_id: NodeId, new_id: NodeId);
    fn insertAfter(_: auto, ref_id: NodeId, new_id: NodeId);
    fn removeChildren(_: auto, parent_id: NodeId);
    fn reparentChildren(_: auto, from_id: NodeId, to_id: NodeId);
    fn reparentChildrenBefore(_: auto, from_id: NodeId, ref_id: NodeId);
    fn replaceWith(_: auto, target_id: NodeId, replacement_id: NodeId);
    fn unwrapNode(_: auto, target_id: NodeId);
    fn stripElements(_: auto, root_id: NodeId, names: &[]&[]u8): !void;
    fn collectMatchingDescendants(_: auto, parent_id: NodeId, names: &[]&[]u8, out: &mut std.ArrayListUnmanaged(NodeId)): !void;
    fn cloneSubtreeFrom(_: auto, src_tree: &Tree, src_id: NodeId): !NodeId;
    fn appendTextCoalesced(_: auto, parent_id: NodeId, text: &[]u8): !NodeId;
    fn htmlRootId(): NodeId?;
    fn validate(): ValidationError?;
}

export fn parentOf(tree: &Tree, id: NodeId): NodeId?;
export fn parentElementOf(tree: &Tree, id: NodeId): NodeId?;
export fn firstElementChild(tree: &Tree, id: NodeId): NodeId?;
export fn lastElementChild(tree: &Tree, id: NodeId): NodeId?;
export fn prevElementSibling(tree: &Tree, id: NodeId): NodeId?;
export fn nextElementSibling(tree: &Tree, id: NodeId): NodeId?;
export fn collectAncestors(alloc: std.mem.Allocator, tree: &Tree, id: NodeId, max_depth: usize?): !std.ArrayListUnmanaged(NodeId);
export fn collectChildren(alloc: std.mem.Allocator, tree: &Tree, id: NodeId, elements_only: bool): !std.ArrayListUnmanaged(NodeId);
export fn collectDescendants(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId, elements_only: bool): !std.ArrayListUnmanaged(NodeId);
export fn collectPrevSiblings(alloc: std.mem.Allocator, tree: &Tree, id: NodeId, elements_only: bool): !std.ArrayListUnmanaged(NodeId);
export fn collectNextSiblings(alloc: std.mem.Allocator, tree: &Tree, id: NodeId, elements_only: bool): !std.ArrayListUnmanaged(NodeId);
export fn elementIndexFromStart(tree: &Tree, id: NodeId): usize;
export fn elementIndexFromEnd(tree: &Tree, id: NodeId): usize;
export fn elementIndexOfTypeFromStart(tree: &Tree, id: NodeId): usize;
export fn elementIndexOfTypeFromEnd(tree: &Tree, id: NodeId): usize;
export fn isDescendantOf(tree: &Tree, node_id: NodeId, ancestor_id: NodeId): bool;
export fn isEmptyNode(tree: &Tree, node_id: NodeId): bool;
export fn nodeDepth(tree: &Tree, node_id: NodeId): usize;
export fn serializeOuterHtml(alloc: std.mem.Allocator, tree: &Tree, id: NodeId): ![]u8;
export fn serializeInnerHtml(alloc: std.mem.Allocator, tree: &Tree, id: NodeId): ![]u8;
export fn extractText(alloc: std.mem.Allocator, tree: &Tree, id: NodeId): ![]u8;
export fn extractImmediateText(alloc: std.mem.Allocator, tree: &Tree, id: NodeId): ![]u8;
export fn formatText(alloc: std.mem.Allocator, tree: &Tree, id: NodeId): ![]u8;
export enum QuirksMode {
    NoQuirks,
    LimitedQuirks,
    Quirks
}

export class ParseResult {
    tree: Tree,
    quirks_mode: QuirksMode,
}

export fn parseHtmlDocument(alloc: std.mem.Allocator, html: &[]u8): !ParseResult;
export fn parseHtmlFragment(alloc: std.mem.Allocator, html: &[]u8): !Tree;
export enum Combinator {
    Descendant,
    Child,
    NextSibling,
    SubsequentSibling
}

export enum AttrOperator {
    Exists,
    Equals,
    Includes,
    DashMatch,
    Prefix,
    Suffix,
    Substring
}

export enum PseudoKind {
    FirstChild,
    LastChild,
    OnlyChild,
    NthChild,
    NthLastChild,
    FirstOfType,
    LastOfType,
    OnlyOfType,
    NthOfType,
    NthLastOfType,
    Empty,
    Root,
    Enabled,
    Disabled,
    Checked,
    Link,
    AnyLink,
    Not,
    Is,
    Where,
    Has,
    Contains,
    ContainsOwn
}

export enum SimpleSelectorKind {
    Universal,
    Tag,
    Id,
    Class,
    Attr,
    Pseudo
}

export class NthExpr {
    a: i32,
    b: i32,
    fn matches(index_1based: usize): bool;
}

export class SimpleSelector {
    kind: SimpleSelectorKind,
    name: []u8,
    attr_op: AttrOperator,
    attr_val: []u8,
    case_insensitive: bool,
    pseudo_kind: PseudoKind,
    nth: NthExpr,
    sub_selector: (&mut SelectorList)?,
    fn initKind(kind: SimpleSelectorKind): SimpleSelector;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CompoundSelector {
    simples: std.ArrayListUnmanaged(SimpleSelector),
    fn init(): CompoundSelector;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ComplexSegment {
    combinator: Combinator?,
    compound: CompoundSelector,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ComplexSelector {
    segments: std.ArrayListUnmanaged(ComplexSegment),
    fn init(): ComplexSelector;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn bareTagName(): (&[]u8)?;
}

export class SelectorList {
    selectors: std.ArrayListUnmanaged(ComplexSelector),
    bare_tags_only: bool,
    fn init(): SelectorList;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parseSelectorList(alloc: std.mem.Allocator, input: &[]u8): !SelectorList;
export fn parseNthExpr(raw: &[]u8): !NthExpr;
export class Matcher {
    list: SelectorList,
    fn init(alloc: std.mem.Allocator, sel: &[]u8): !Matcher;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn matches(alloc: std.mem.Allocator, tree: &Tree, node_id: NodeId): bool;
    fn selectDescendants(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId): !std.ArrayListUnmanaged(NodeId);
    fn selectFirstDescendant(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId): !NodeId?;
}

export fn matchSelectorList(alloc: std.mem.Allocator, tree: &Tree, node_id: NodeId, list: &SelectorList): bool;
export fn matchesSelector(alloc: std.mem.Allocator, tree: &Tree, node_id: NodeId, sel: &[]u8): !bool;
export enum MiniCombinator {
    Descendant,
    Child,
    NextSibling,
    SubsequentSibling
}

export enum MiniExtensionKind {
    None,
    HasText,
    OnlyText,
    ContainsText,
    StartsWithText,
    EndsWithText
}

export class MiniSelectorPart {
    combinator: MiniCombinator?,
    tag: ([]u8)?,
    id: ([]u8)?,
    classes: std.ArrayListUnmanaged([]u8),
    attr_name: ([]u8)?,
    attr_val: ([]u8)?,
    ext_kind: MiniExtensionKind,
    ext_text: ([]u8)?,
    fn init(comb: MiniCombinator?): MiniSelectorPart;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn matchesNode(alloc: std.mem.Allocator, tree: &Tree, node_id: NodeId): bool;
}

export class MiniSelector {
    parts: std.ArrayListUnmanaged(MiniSelectorPart),
    fn parse(alloc: std.mem.Allocator, input: &[]u8): !MiniSelector;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn matches(alloc: std.mem.Allocator, tree: &Tree, node_id: NodeId): bool;
    fn matchAt(alloc: std.mem.Allocator, tree: &Tree, node_id: NodeId, idx: usize): bool;
    fn selectDescendants(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId): !std.ArrayListUnmanaged(NodeId);
}

export enum HeadingStyle {
    Atx,
    Setext
}

export enum BulletMarker {
    Dash,
    Asterisk,
    Plus
}

export enum CodeBlockStyle {
    Fenced,
    Indented
}

export class MdConfig {
    heading_style: HeadingStyle,
    bullet_marker: BulletMarker,
    code_block_style: CodeBlockStyle,
    hr_str: &[]u8,
    strong_delimiter: &[]u8,
    em_delimiter: &[]u8,
    include_tables: bool,
    escape_misc: bool,
    skip_tags: &[]&[]u8,
    fn defaultConfig(): MdConfig;
    fn shouldSkipTag(tag: &[]u8): bool;
}

export fn computeBacktickFenceLen(code: &[]u8, min_len: usize): usize;
export fn collapseInlineWhitespace(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
export fn escapeMdText(alloc: std.mem.Allocator, text: &[]u8, escape_misc: bool): ![]u8;
export fn formatMdUrl(alloc: std.mem.Allocator, url: &[]u8): ![]u8;
export fn prefixLines(alloc: std.mem.Allocator, text: &[]u8, prefix: &[]u8): ![]u8;
export fn normalizeMdOutput(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn extractCodeLanguage(class_attr: (&[]u8)?): (&[]u8)?;
export fn headingLevel(tag: &[]u8): u8?;
export fn serializeToMarkdown(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId, cfg: MdConfig): ![]u8;
export class NodeRef {
    id: NodeId,
    tree: &mut Tree,
    fn init(id: NodeId, tree: &mut Tree): NodeRef;
    fn node(): (&TreeNode)?;
    fn nodeMut(): (&mut TreeNode)?;
    fn isElement(): bool;
    fn isText(): bool;
    fn isComment(): bool;
    fn nodeName(): (&[]u8)?;
    fn hasTagName(tag: &[]u8): bool;
    fn parent(): NodeRef?;
    fn parentElement(): NodeRef?;
    fn firstChild(): NodeRef?;
    fn lastChild(): NodeRef?;
    fn firstElementChild(): NodeRef?;
    fn lastElementChild(): NodeRef?;
    fn prevSibling(): NodeRef?;
    fn nextSibling(): NodeRef?;
    fn prevElementSibling(): NodeRef?;
    fn nextElementSibling(): NodeRef?;
    fn hasChildren(): bool;
    fn depth(): usize;
    fn isDescendantOf(ancestor_id: NodeId): bool;
    fn children(alloc: std.mem.Allocator): !std.ArrayListUnmanaged(NodeRef);
    fn elementChildren(alloc: std.mem.Allocator): !std.ArrayListUnmanaged(NodeRef);
    fn ancestors(alloc: std.mem.Allocator, max_depth: usize?): !std.ArrayListUnmanaged(NodeRef);
    fn descendants(alloc: std.mem.Allocator): !std.ArrayListUnmanaged(NodeRef);
    fn attr(name: &[]u8): (&[]u8)?;
    fn attrOr(name: &[]u8, default_val: &[]u8): &[]u8;
    fn hasAttr(name: &[]u8): bool;
    fn idAttr(): (&[]u8)?;
    fn setAttr(name: &[]u8, val: &[]u8): !void;
    fn removeAttr(name: &[]u8): bool;
    fn removeAttrs(names: &[]&[]u8);
    fn retainAttrs(names: &[]&[]u8);
    fn removeAllAttrs();
    fn rename(new_name: &[]u8): !void;
    fn hasClass(class_str: &[]u8): bool;
    fn addClass(class_str: &[]u8): !void;
    fn removeClass(class_str: &[]u8): !void;
    fn toggleClass(cls: &[]u8): !void;
    fn html(alloc: std.mem.Allocator): ![]u8;
    fn innerHtml(alloc: std.mem.Allocator): ![]u8;
    fn text(alloc: std.mem.Allocator): ![]u8;
    fn immediateText(alloc: std.mem.Allocator): ![]u8;
    fn formattedText(alloc: std.mem.Allocator): ![]u8;
    fn md(alloc: std.mem.Allocator): ![]u8;
    fn mdWithConfig(alloc: std.mem.Allocator, cfg: MdConfig): ![]u8;
    fn removeFromParent();
    fn removeChildren();
    fn stripElements(names: &[]&[]u8): !void;
    fn setText(new_text: &[]u8): !void;
    fn setHtml(frag_html: &[]u8): !void;
    fn appendHtml(frag_html: &[]u8): !void;
    fn prependHtml(frag_html: &[]u8): !void;
    fn beforeHtml(frag_html: &[]u8): !void;
    fn afterHtml(frag_html: &[]u8): !void;
    fn replaceWithHtml(frag_html: &[]u8): !void;
    fn is(alloc: std.mem.Allocator, sel: &[]u8): !bool;
    fn isMatcher(alloc: std.mem.Allocator, m: &Matcher): bool;
    fn selectIds(alloc: std.mem.Allocator, sel: &[]u8): !std.ArrayListUnmanaged(NodeId);
    fn selectSingle(alloc: std.mem.Allocator, sel: &[]u8): !NodeRef?;
}

export class Selection {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(NodeRef),
    fn empty(alloc: std.mem.Allocator): Selection;
    fn fromNode(alloc: std.mem.Allocator, node: NodeRef): !Selection;
    fn fromIds(alloc: std.mem.Allocator, tree: &mut Tree, ids: &[]NodeId): !Selection;
    fn deinit(_: auto);
    fn length(): usize;
    fn isEmpty(): bool;
    fn exists(): bool;
    fn get(index: usize): NodeRef?;
    fn first(): !Selection;
    fn last(): !Selection;
    fn eq(index: usize): !Selection;
    fn attr(name: &[]u8): (&[]u8)?;
    fn attrOr(name: &[]u8, default_val: &[]u8): &[]u8;
    fn hasAttr(name: &[]u8): bool;
    fn setAttr(name: &[]u8, val: &[]u8): !void;
    fn removeAttr(name: &[]u8);
    fn removeAttrs(names: &[]&[]u8);
    fn retainAttrs(names: &[]&[]u8);
    fn removeAllAttrs();
    fn rename(new_name: &[]u8): !void;
    fn stripElements(names: &[]&[]u8): !void;
    fn hasClass(class_str: &[]u8): bool;
    fn addClass(class_str: &[]u8): !void;
    fn removeClass(class_str: &[]u8): !void;
    fn toggleClass(cls: &[]u8): !void;
    fn text(alloc: std.mem.Allocator): ![]u8;
    fn formattedText(alloc: std.mem.Allocator): ![]u8;
    fn immediateText(alloc: std.mem.Allocator): ![]u8;
    fn html(alloc: std.mem.Allocator): ![]u8;
    fn innerHtml(alloc: std.mem.Allocator): ![]u8;
    fn md(alloc: std.mem.Allocator): ![]u8;
    fn mdWithConfig(alloc: std.mem.Allocator, cfg: MdConfig): ![]u8;
    fn setText(new_text: &[]u8): !void;
    fn setHtml(frag_html: &[]u8): !void;
    fn appendHtml(frag_html: &[]u8): !void;
    fn prependHtml(frag_html: &[]u8): !void;
    fn beforeHtml(frag_html: &[]u8): !void;
    fn afterHtml(frag_html: &[]u8): !void;
    fn replaceWithHtml(frag_html: &[]u8): !void;
    fn remove();
    fn removeChildren();
    fn appendUnique(list: &mut std.ArrayListUnmanaged(NodeRef), alloc: std.mem.Allocator, node: NodeRef): !void;
    fn select(sel: &[]u8): !Selection;
    fn selectMatcher(m: &Matcher): !Selection;
    fn selectSingle(sel: &[]u8): !Selection;
    fn filter(sel: &[]u8): !Selection;
    fn filterMatcher(m: &Matcher): !Selection;
    fn not(sel: &[]u8): !Selection;
    fn is(sel: &[]u8): !bool;
    fn has(sel: &[]u8): !Selection;
    fn parent(): !Selection;
    fn parents(): !Selection;
    fn closest(sel: &[]u8): !Selection;
    fn children(): !Selection;
    fn nextSibling(): !Selection;
    fn prevSibling(): !Selection;
    fn nextAll(): !Selection;
    fn prevAll(): !Selection;
    fn siblings(): !Selection;
}

export class Document {
    alloc: std.mem.Allocator,
    tree: Tree,
    quirks_mode: QuirksMode,
    fn fromHtml(alloc: std.mem.Allocator, src_html: &[]u8): !Document;
    fn fragment(alloc: std.mem.Allocator, src_html: &[]u8): !Document;
    fn empty(alloc: std.mem.Allocator): !Document;
    fn deinit(_: auto);
    fn root(_: auto): NodeRef;
    fn htmlRoot(_: auto): NodeRef?;
    fn head(_: auto): !NodeRef?;
    fn body(_: auto): !NodeRef?;
    fn html(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn innerHtml(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn text(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn formattedText(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn select(_: auto, sel: &[]u8): !Selection;
    fn selectMatcher(_: auto, m: &Matcher): !Selection;
    fn selectSingle(_: auto, sel: &[]u8): !Selection;
    fn trySelect(_: auto, sel: &[]u8): Selection?;
    fn selectMini(_: auto, mini_sel: &[]u8): !Selection;
    fn md(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn mdWithConfig(_: auto, alloc: std.mem.Allocator, cfg: MdConfig): ![]u8;
    fn validate(): ValidationError?;
}

export class NamedEntity {
    name: &[]u8,
    utf8: &[]u8,
}

export fn lookupHtml5Entity(name: &[]u8): (&[]u8)?;
export fn decodeHtml5EntitiesFull(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export class TreeStats {
    total_nodes: usize,
    element_count: usize,
    text_count: usize,
    comment_count: usize,
    max_depth: usize,
    total_text_bytes: usize,
    total_attrs: usize,
    fn zero(): TreeStats;
}

export fn computeTreeStats(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId): !TreeStats;
export class ValidationReport {
    ok: bool,
    reachable_nodes: usize,
    orphan_nodes: usize,
    duplicate_ids: usize,
    first_error: ValidationError?,
}

export fn validateTreeFull(alloc: std.mem.Allocator, tree: &Tree): !ValidationReport;
export fn normalizeTextNodes(tree: &mut Tree, root_id: NodeId): !usize;
export fn removeComments(tree: &mut Tree, root_id: NodeId): usize;
export fn removeWhitespaceNodes(tree: &mut Tree, root_id: NodeId): usize;
export fn wrapNode(tree: &mut Tree, target_id: NodeId, wrapper_tag: &[]u8): !NodeId;
export fn wrapInner(tree: &mut Tree, target_id: NodeId, wrapper_tag: &[]u8): !NodeId;
export fn wrapWithHtml(tree: &mut Tree, target_id: NodeId, wrapper_html: &[]u8): !NodeId?;
export fn deepEqualSubtrees(tree_a: &Tree, id_a: NodeId, tree_b: &Tree, id_b: NodeId): bool;
export fn findElementById(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId, target_id: &[]u8): !NodeId?;
export fn findElementsByTag(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId, tag: &[]u8): !std.ArrayListUnmanaged(NodeId);
export fn findElementsByClass(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId, class_name: &[]u8): !std.ArrayListUnmanaged(NodeId);
export fn unionSelections(alloc: std.mem.Allocator, a: &Selection, b: &Selection): !Selection;
export fn intersectSelections(alloc: std.mem.Allocator, a: &Selection, b: &Selection): !Selection;
export fn diffSelections(alloc: std.mem.Allocator, a: &Selection, b: &Selection): !Selection;
export fn sliceSelection(alloc: std.mem.Allocator, sel: &Selection, start: usize, end_opt: usize?): !Selection;
export fn nextUntil(alloc: std.mem.Allocator, sel: &Selection, stop_sel: &[]u8): !Selection;
export fn prevUntil(alloc: std.mem.Allocator, sel: &Selection, stop_sel: &[]u8): !Selection;
export fn parentsUntil(alloc: std.mem.Allocator, sel: &Selection, stop_sel: &[]u8): !Selection;
export fn contentsOf(alloc: std.mem.Allocator, sel: &Selection): !Selection;
export fn wrapEachHtml(sel: &Selection, wrapper_html: &[]u8): !void;
export fn unwrapEach(sel: &Selection);
export fn collectAttrValues(alloc: std.mem.Allocator, sel: &Selection, attr_name: &[]u8): !std.ArrayListUnmanaged([]u8);
export fn collectNodeTexts(alloc: std.mem.Allocator, sel: &Selection): !std.ArrayListUnmanaged([]u8);
export fn normalizedCharCount(alloc: std.mem.Allocator, tree: &Tree, node_id: NodeId): !usize;
export fn wordCount(alloc: std.mem.Allocator, tree: &Tree, node_id: NodeId): !usize;
export fn linkDensity(alloc: std.mem.Allocator, tree: &Tree, node_id: NodeId): !f64;
export fn tableContextName(tree: &Tree, node_id: NodeId): (&[]u8)?;
export class Specificity {
    ids: u32,
    classes: u32,
    types: u32,
    fn zero(): Specificity;
    fn add(other: Specificity): Specificity;
    fn order(other: Specificity): std.math.Order;
    fn eql(other: Specificity): bool;
    fn toScore(): u64;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export fn simpleSpecificity(s: &SimpleSelector): Specificity;
export fn compoundSpecificity(comp: &CompoundSelector): Specificity;
export fn complexSpecificity(complex: &ComplexSelector): Specificity;
export fn maxListSpecificity(list: &SelectorList): Specificity;
export fn selectorListToCss(alloc: std.mem.Allocator, list: &SelectorList): ![]u8;
export fn effectiveLang(tree: &Tree, node_id: NodeId): (&[]u8)?;
export fn matchesLang(tree: &Tree, node_id: NodeId, target_lang: &[]u8): bool;
export fn effectiveDir(tree: &Tree, node_id: NodeId): &[]u8;
export enum TableAlignment {
    Default,
    Left,
    Center,
    Right
}

export fn escapeTableCell(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export class MdTableRow {
    cells: std.ArrayListUnmanaged([]u8),
    fn init(): MdTableRow;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MdTableBuilder {
    alloc: std.mem.Allocator,
    alignments: std.ArrayListUnmanaged(TableAlignment),
    rows: std.ArrayListUnmanaged(MdTableRow),
    fn init(alloc: std.mem.Allocator): MdTableBuilder;
    fn deinit(_: auto);
    fn setAlignment(_: auto, col: usize, align_val: TableAlignment): !void;
    fn addRow(_: auto, row: MdTableRow): !void;
    fn maxCols(): usize;
    fn render(alloc: std.mem.Allocator): ![]u8;
}

export class MdRefLink {
    id: usize,
    url: []u8,
    title: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MdLinkCollector {
    alloc: std.mem.Allocator,
    links: std.ArrayListUnmanaged(MdRefLink),
    fn init(alloc: std.mem.Allocator): MdLinkCollector;
    fn deinit(_: auto);
    fn addLink(_: auto, raw_url: &[]u8, title_opt: (&[]u8)?): !usize;
    fn renderFooter(alloc: std.mem.Allocator): ![]u8;
}

export class MdLineBuffer {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    prefixes: std.ArrayListUnmanaged([]const u8),
    at_line_start: bool,
    consecutive_newlines: usize,
    fn init(alloc: std.mem.Allocator): MdLineBuffer;
    fn deinit(_: auto);
    fn pushPrefix(_: auto, prefix: &[]u8): !void;
    fn popPrefix(_: auto);
    fn writePrefixes(_: auto): !void;
    fn writeStr(_: auto, s: &[]u8): !void;
    fn newline(_: auto): !void;
    fn blankLine(_: auto): !void;
    fn toOwnedSlice(_: auto): ![]u8;
}

export class RichMdOptions {
    base: MdConfig,
    reference_links: bool,
    smart_escape: bool,
    render_task_lists: bool,
    render_definition_lists: bool,
    fn defaultOptions(): RichMdOptions;
}

export fn escapeMdSmart(alloc: std.mem.Allocator, text: &[]u8, at_line_start: bool): ![]u8;
export fn isAutolinkUrl(url: &[]u8): bool;
export fn serializeToMarkdownRich(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId, opts: RichMdOptions): ![]u8;
export class SanitizePolicy {
    remove_tags: &[]&[]u8,
    allowed_attrs: &[]&[]u8,
    strip_comments: bool,
    strip_event_handlers: bool,
    strip_javascript_urls: bool,
    prune_empty_elements: bool,
    fn defaultPolicy(): SanitizePolicy;
    fn shouldRemoveTag(tag: &[]u8): bool;
    fn isAttrAllowed(attr_name: &[]u8): bool;
}

export class SanitizeReport {
    removed_elements: usize,
    removed_comments: usize,
    removed_attrs: usize,
    pruned_empty: usize,
    fn zero(): SanitizeReport;
}

export fn isUnsafeUrl(raw_url: &[]u8): bool;
export fn sanitizeSubtree(alloc: std.mem.Allocator, tree: &mut Tree, root_id: NodeId, policy: SanitizePolicy): !SanitizeReport;
export fn pruneEmptySubtree(alloc: std.mem.Allocator, tree: &mut Tree, root_id: NodeId): !usize;
export fn resolveUrl(alloc: std.mem.Allocator, base_url: &[]u8, rel: &[]u8): ![]u8;
export fn resolveRelativeUrlsInTree(alloc: std.mem.Allocator, tree: &mut Tree, root_id: NodeId, base_url: &[]u8): !usize;
export enum DomPatchKind {
    NodeKindChanged,
    TagChanged,
    TextChanged,
    AttrAdded,
    AttrRemoved,
    AttrChanged,
    ChildAdded,
    ChildRemoved
}

export class DomPatch {
    kind: DomPatchKind,
    node_a: NodeId?,
    node_b: NodeId?,
    detail: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DomDiffResult {
    patches: std.ArrayListUnmanaged(DomPatch),
    fn init(): DomDiffResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isEqual(): bool;
    fn count(): usize;
}

export fn diffSubtrees(alloc: std.mem.Allocator, tree_a: &Tree, id_a: NodeId, tree_b: &Tree, id_b: NodeId): !DomDiffResult;
export fn nodeToJson(alloc: std.mem.Allocator, tree: &Tree, id: NodeId): ![]u8;
export fn nodeCssPath(alloc: std.mem.Allocator, tree: &Tree, node_id: NodeId): ![]u8;
export fn nodeXPath(alloc: std.mem.Allocator, tree: &Tree, node_id: NodeId): ![]u8;
export class ExtractedLink {
    href: []u8,
    text: []u8,
    title: ([]u8)?,
    rel: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn extractLinks(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId): !std.ArrayListUnmanaged(ExtractedLink);
export class ExtractedImage {
    src: []u8,
    alt: []u8,
    title: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn extractImages(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId): !std.ArrayListUnmanaged(ExtractedImage);
export class ExtractedMeta {
    key: []u8,
    content: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn extractMetaTags(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId): !std.ArrayListUnmanaged(ExtractedMeta);
export class ExtractedTableRow {
    is_header: bool,
    cells: std.ArrayListUnmanaged([]u8),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn extractTableData(alloc: std.mem.Allocator, tree: &Tree, table_id: NodeId): !std.ArrayListUnmanaged(ExtractedTableRow);
export class HeadingOutlineItem {
    level: u8,
    text: []u8,
    id_attr: ([]u8)?,
    node_id: NodeId,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn extractHeadingsOutline(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId): !std.ArrayListUnmanaged(HeadingOutlineItem);
export class ExtractedFormField {
    tag: []u8,
    name: []u8,
    field_type: []u8,
    value: []u8,
    required: bool,
    disabled: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ExtractedForm {
    action: []u8,
    method: []u8,
    fields: std.ArrayListUnmanaged(ExtractedFormField),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn extractForms(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId): !std.ArrayListUnmanaged(ExtractedForm);
export fn extractTextBlocks(alloc: std.mem.Allocator, tree: &Tree, root_id: NodeId): !std.ArrayListUnmanaged([]u8);
