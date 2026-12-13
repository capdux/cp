// Type definitions for CP

export error ModelError { OutOfMemory, InvalidRange, InvalidContent, InvalidSchema, InvalidSyntax, ReplaceError, UnknownNodeType, UnknownMarkType, InvalidJson, InvalidDom, NotFound }

export enum AttrKind {
    Null,
    Bool,
    Int,
    Float,
    String
}

export class AttrValue {
    kind: AttrKind,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    str_val: &[]u8,
    owns_str: bool,
    fn initNull(): AttrValue;
    fn initBool(v: bool): AttrValue;
    fn initInt(v: i64): AttrValue;
    fn initFloat(v: f64): AttrValue;
    fn initString(allocator: std.mem.Allocator, s: &[]u8): !AttrValue;
    fn initStaticString(s: &[]u8): AttrValue;
    fn clone(allocator: std.mem.Allocator): !AttrValue;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn eq(other: AttrValue): bool;
    fn isNull(): bool;
    fn asInt(): i64?;
    fn asString(): (&[]u8)?;
    fn asBool(): bool?;
    fn writeJson(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export fn writeJsonString(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export class AttrEntry {
    key: []u8,
    value: AttrValue,
}

export class Attrs {
    entries: std.ArrayList(AttrEntry),
    fn init(): Attrs;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(key: &[]u8): AttrValue?;
    fn getInt(key: &[]u8, fallback: i64): i64;
    fn getString(key: &[]u8): (&[]u8)?;
    fn getBool(key: &[]u8, fallback: bool): bool;
    fn has(key: &[]u8): bool;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: AttrValue): !void;
    fn setInt(_: auto, allocator: std.mem.Allocator, key: &[]u8, v: i64): !void;
    fn setBool(_: auto, allocator: std.mem.Allocator, key: &[]u8, v: bool): !void;
    fn setString(_: auto, allocator: std.mem.Allocator, key: &[]u8, v: &[]u8): !void;
    fn setNull(_: auto, allocator: std.mem.Allocator, key: &[]u8): !void;
    fn remove(_: auto, allocator: std.mem.Allocator, key: &[]u8): bool;
    fn clone(allocator: std.mem.Allocator): !Attrs;
    fn eq(other: Attrs): bool;
    fn writeJson(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export fn compareDeep(a: Attrs, b: Attrs): bool;
export fn compareStringsIgnoreCase(a: &[]u8, b: &[]u8): bool;
export class Mark {
    type_name: []u8,
    rank: usize,
    excludes: []u8,
    attrs: Attrs,
    fn init(allocator: std.mem.Allocator, type_name: &[]u8, rank: usize, excludes: &[]u8, attrs: Attrs): !Mark;
    fn clone(allocator: std.mem.Allocator): !Mark;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn eq(other: Mark): bool;
    fn excludesType(other_type_name: &[]u8): bool;
    fn isInSet(set: &[]Mark): bool;
    fn addToSet(allocator: std.mem.Allocator, set: &[]Mark): ![]Mark;
    fn removeFromSet(allocator: std.mem.Allocator, set: &[]Mark): ![]Mark;
    fn writeJson(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn sameSet(a: &[]Mark, b: &[]Mark): bool;
    fn setFrom(allocator: std.mem.Allocator, marks: &[]Mark): ![]Mark;
}

export fn cloneMarkSet(allocator: std.mem.Allocator, set: &[]Mark): ![]Mark;
export fn freeMarkSet(allocator: std.mem.Allocator, set: []Mark);
export fn markTypeInSet(type_name: &[]u8, set: &[]Mark): Mark?;
export fn removeMarkTypeFromSet(allocator: std.mem.Allocator, type_name: &[]u8, set: &[]Mark): ![]Mark;
export class MatchEdge {
    type_name: []u8,
    next_state: usize,
}

export class ContentState {
    valid_end: bool,
    edges: std.ArrayList(MatchEdge),
    fn init(valid_end: bool): ContentState;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class TypeGroupEntry {
    name: &[]u8,
    members: &[]&[]u8,
    is_text: bool,
    is_inline: bool,
    has_required_attrs: bool,
}

export class ContentAutomaton {
    states: std.ArrayList(ContentState),
    inline_content: bool,
    fn init(): ContentAutomaton;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !ContentAutomaton;
    fn startMatch(automaton: &ContentAutomaton): ContentMatch;
    fn parse(allocator: std.mem.Allocator, expr: &[]u8, groups: &[]TypeGroupEntry): !ContentAutomaton;
}

export class ContentMatch {
    automaton: &ContentAutomaton,
    state_idx: usize,
    fn validEnd(): bool;
    fn inlineContent(): bool;
    fn edgeCount(): usize;
    fn edgeTypeName(idx: usize): (&[]u8)?;
    fn edgeNext(idx: usize): ContentMatch?;
    fn matchType(type_name: &[]u8): ContentMatch?;
    fn matchTypeSequence(type_names: &[]&[]u8): ContentMatch?;
    fn defaultType(): (&[]u8)?;
    fn compatible(other: ContentMatch): bool;
    fn fillBeforeTypes(allocator: std.mem.Allocator, after_types: &[]&[]u8, to_end: bool): !([][]u8)?;
    fn searchFill(allocator: std.mem.Allocator, state: usize, after_types: &[]&[]u8, to_end: bool, seen: &mut std.ArrayList(usize), acc: &mut std.ArrayList([]const u8)): !bool;
}

export class AttributeSpec {
    name: &[]u8,
    has_default: bool,
    default_val: AttrValue,
}

export class Attribute {
    name: []u8,
    has_default: bool,
    default_val: AttrValue,
    fn init(allocator: std.mem.Allocator, spec: AttributeSpec): !Attribute;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isRequired(): bool;
}

export class NodeSpec {
    name: &[]u8,
    content: &[]u8,
    marks: (&[]u8)?,
    group: &[]u8,
    inline_node: bool,
    atom: bool,
    attrs: &[]AttributeSpec,
    selectable: bool,
    draggable: bool,
    code: bool,
    whitespace_pre: bool,
    defining_as_context: bool,
    defining_for_content: bool,
    isolating: bool,
    table_role: &[]u8,
    dom_tag: &[]u8,
}

export class MarkSpec {
    name: &[]u8,
    attrs: &[]AttributeSpec,
    inclusive: bool,
    excludes: (&[]u8)?,
    group: &[]u8,
    spanning: bool,
    code: bool,
    dom_tag: &[]u8,
}

export class SchemaSpec {
    nodes: &[]NodeSpec,
    marks: &[]MarkSpec,
    top_node: &[]u8,
}

export class NodeType {
    name: []u8,
    content_expr: []u8,
    marks_expr: []u8,
    has_marks_expr: bool,
    group: []u8,
    table_role: []u8,
    dom_tag: []u8,
    is_block: bool,
    is_inline: bool,
    is_text: bool,
    is_leaf: bool,
    is_atom: bool,
    selectable: bool,
    draggable: bool,
    code: bool,
    whitespace_pre: bool,
    defining_as_context: bool,
    defining_for_content: bool,
    isolating: bool,
    attrs: std.ArrayList(Attribute),
    default_attrs: Attrs,
    has_required_attrs: bool,
    automaton: ContentAutomaton,
    allowed_marks: std.ArrayList([]u8),
    allows_all_marks: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn contentMatch(): ContentMatch;
    fn inlineContent(): bool;
    fn isTextblock(): bool;
    fn isInGroup(grp: &[]u8): bool;
    fn computeAttrs(allocator: std.mem.Allocator, provided: Attrs?): !Attrs;
    fn allowsMarkType(mark_type_name: &[]u8): bool;
    fn allowsMarks(marks: &[]Mark): bool;
    fn allowedMarks(allocator: std.mem.Allocator, marks: &[]Mark): ![]Mark;
    fn validContent(child_type_names: &[]&[]u8): bool;
}

export class MarkType {
    name: []u8,
    rank: usize,
    group: []u8,
    excludes: []u8,
    dom_tag: []u8,
    inclusive: bool,
    spanning: bool,
    code: bool,
    attrs: std.ArrayList(Attribute),
    default_attrs: Attrs,
    has_required_attrs: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn create(allocator: std.mem.Allocator, provided: Attrs?): !Mark;
    fn isInSet(set: &[]Mark): Mark?;
    fn removeFromSet(allocator: std.mem.Allocator, set: &[]Mark): ![]Mark;
    fn excludesMark(other: &MarkType): bool;
    fn isInGroup(grp: &[]u8): bool;
}

export class Schema {
    top_node_name: []u8,
    nodes: std.ArrayList(NodeType),
    marks: std.ArrayList(MarkType),
    fn init(allocator: std.mem.Allocator, spec: SchemaSpec): !Schema;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn nodeType(name: &[]u8): (&NodeType)?;
    fn markType(name: &[]u8): (&MarkType)?;
    fn topNodeType(): (&NodeType)?;
    fn mark(allocator: std.mem.Allocator, name: &[]u8, attrs: Attrs?): !Mark;
}

export fn createBasicSchema(allocator: std.mem.Allocator): !Schema;
export class ChildIndexResult {
    index: usize,
    offset: usize,
}

export class ChildLookup {
    node: (&Node)?,
    index: usize,
    offset: usize,
}

export class DiffEndResult {
    a: usize,
    b: usize,
}

export class Fragment {
    content: []Node,
    size: usize,
    fn empty(): Fragment;
    fn fromSlice(allocator: std.mem.Allocator, nodes: &[]Node): !Fragment;
    fn clone(allocator: std.mem.Allocator): !Fragment;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn childCount(): usize;
    fn child(index: usize): !&Node;
    fn maybeChild(index: usize): (&Node)?;
    fn firstChild(): (&Node)?;
    fn lastChild(): (&Node)?;
    fn eq(other: Fragment): bool;
    fn findIndex(pos: usize, round: i32): ChildIndexResult;
    fn cut(allocator: std.mem.Allocator, from_pos: usize, to_opt: usize?): !Fragment;
    fn append(allocator: std.mem.Allocator, other: Fragment): !Fragment;
    fn replaceChild(allocator: std.mem.Allocator, index: usize, node: Node): !Fragment;
    fn addToStart(allocator: std.mem.Allocator, node: Node): !Fragment;
    fn addToEnd(allocator: std.mem.Allocator, node: Node): !Fragment;
    fn textBetween(allocator: std.mem.Allocator, from_pos: usize, to: usize, block_separator: (&[]u8)?, leaf_text: (&[]u8)?): ![]u8;
    fn collectText(allocator: std.mem.Allocator, from_pos: usize, to: usize, block_separator: (&[]u8)?, leaf_text: (&[]u8)?, out: &mut std.ArrayList(u8), first: &mut bool): !void;
    fn writeJson(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn findDiffStart(other: Fragment, start_pos: usize): usize?;
    fn findDiffEnd(other: Fragment, start_pos_a: usize, start_pos_b: usize): DiffEndResult?;
}

export class Node {
    type_name: []u8,
    is_block_node: bool,
    is_inline_node: bool,
    is_text_node: bool,
    is_leaf_node: bool,
    is_atom_node: bool,
    inline_content: bool,
    attrs: Attrs,
    content: Fragment,
    marks: []Mark,
    text: []u8,
    fn create(allocator: std.mem.Allocator, schema: &Schema, type_name: &[]u8, attrs: Attrs?, content: Fragment?, marks: (&[]Mark)?): !Node;
    fn createText(allocator: std.mem.Allocator, text_str: &[]u8, marks: (&[]Mark)?): !Node;
    fn createAndFill(allocator: std.mem.Allocator, schema: &Schema, type_name: &[]u8, attrs: Attrs?, content: Fragment?, marks: (&[]Mark)?): !Node?;
    fn clone(allocator: std.mem.Allocator): !Node;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isText(): bool;
    fn isBlock(): bool;
    fn isInline(): bool;
    fn isLeaf(): bool;
    fn isAtom(): bool;
    fn isTextblock(): bool;
    fn nodeSize(): usize;
    fn childCount(): usize;
    fn child(index: usize): !&Node;
    fn maybeChild(index: usize): (&Node)?;
    fn firstChild(): (&Node)?;
    fn lastChild(): (&Node)?;
    fn eq(other: Node): bool;
    fn sameMarkup(other: Node): bool;
    fn hasMarkup(type_name: &[]u8, attrs: Attrs?, marks: (&[]Mark)?): bool;
    fn copy(allocator: std.mem.Allocator, content: Fragment?): !Node;
    fn mark(allocator: std.mem.Allocator, marks: &[]Mark): !Node;
    fn cutText(allocator: std.mem.Allocator, from_pos: usize, to: usize): !Node;
    fn cut(allocator: std.mem.Allocator, from_pos: usize, to_opt: usize?): !Node;
    fn textContent(allocator: std.mem.Allocator): ![]u8;
    fn textBetween(allocator: std.mem.Allocator, from_pos: usize, to: usize, block_separator: (&[]u8)?, leaf_text: (&[]u8)?): ![]u8;
    fn childAfter(pos: usize): ChildLookup;
    fn childBefore(pos: usize): ChildLookup;
    fn nodeAt(pos: usize): (&Node)?;
    fn rangeHasMark(from_pos: usize, to: usize, mark_type_name: &[]u8): bool;
    fn canReplace(schema: &Schema, from_idx: usize, to_idx: usize, replacement: Fragment, start_idx: usize, end_idx_opt: usize?): bool;
    fn canReplaceWith(schema: &Schema, from_idx: usize, to_idx: usize, type_name: &[]u8, marks: (&[]Mark)?): bool;
    fn canAppend(schema: &Schema, other: Node): bool;
    fn check(schema: &Schema): !void;
    fn writeJson(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
    fn toDebugString(allocator: std.mem.Allocator): ![]u8;
    fn writeDebugString(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class PathStep {
    node: &Node,
    index: usize,
    offset: usize,
}

export class ResolvedPos {
    pos: usize,
    path: []PathStep,
    parent_offset: usize,
    depth: usize,
    fn resolve(allocator: std.mem.Allocator, root_doc: &Node, pos: usize): !ResolvedPos;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !ResolvedPos;
    fn resolveDepth(val: i32?): usize;
    fn parent(): &Node;
    fn doc(): &Node;
    fn node(depth_opt: i32?): &Node;
    fn index(depth_opt: i32?): usize;
    fn indexAfter(depth_opt: i32?): usize;
    fn start(depth_opt: i32?): usize;
    fn end(depth_opt: i32?): usize;
    fn before(depth_opt: i32?): !usize;
    fn after(depth_opt: i32?): !usize;
    fn textOffset(): usize;
    fn nodeAfter(): (&Node)?;
    fn nodeBefore(): (&Node)?;
    fn posAtIndex(idx: usize, depth_opt: i32?): usize;
    fn marks(allocator: std.mem.Allocator): ![]Mark;
    fn sharedDepth(other_pos: usize): usize;
    fn sameParent(other: ResolvedPos): bool;
    fn blockRange(other: ResolvedPos): NodeRange?;
    fn min(other: ResolvedPos): ResolvedPos;
    fn max(other: ResolvedPos): ResolvedPos;
}

export class NodeRange {
    from_pos: usize,
    to_pos: usize,
    depth: usize,
    parent: &Node,
    start_index: usize,
    end_index: usize,
    start_pos: usize,
    end_pos: usize,
    fn start(): usize;
    fn end(): usize;
    fn startIndex(): usize;
    fn endIndex(): usize;
}

export fn resolvePos(allocator: std.mem.Allocator, doc: &Node, pos: usize): !ResolvedPos;
export class Slice {
    content: Fragment,
    open_start: usize,
    open_end: usize,
    fn empty(): Slice;
    fn init(allocator: std.mem.Allocator, content: Fragment, open_start: usize, open_end: usize): !Slice;
    fn clone(allocator: std.mem.Allocator): !Slice;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn size(): usize;
    fn eq(other: Slice): bool;
    fn maxOpen(allocator: std.mem.Allocator, fragment: Fragment, open_isolating: bool): !Slice;
    fn writeJson(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export fn sliceNode(allocator: std.mem.Allocator, doc: &Node, from_pos: usize, to: usize, include_parents: bool): !Slice;
export fn replaceNode(allocator: std.mem.Allocator, doc: &Node, from_pos: usize, to: usize, slice: Slice): !Node;
export fn replaceResolved(allocator: std.mem.Allocator, r_from: &ResolvedPos, r_to: &ResolvedPos, slice: Slice): !Node;
export enum DomNodeKind {
    Element,
    Text,
    DocumentFragment
}

export class DomAttr {
    name: []u8,
    value: []u8,
}

export class DomNode {
    kind: DomNodeKind,
    tag: []u8,
    text: []u8,
    attrs: std.ArrayList(DomAttr),
    children: std.ArrayList(DomNode),
    fn createElement(allocator: std.mem.Allocator, tag_name: &[]u8): !DomNode;
    fn createText(allocator: std.mem.Allocator, text_val: &[]u8): !DomNode;
    fn createFragment(): DomNode;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setAttr(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn getAttr(name: &[]u8): (&[]u8)?;
    fn appendChild(_: auto, allocator: std.mem.Allocator, child: DomNode): !void;
    fn toHtml(allocator: std.mem.Allocator): ![]u8;
    fn writeHtml(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export fn parseHtmlFragment(allocator: std.mem.Allocator, html: &[]u8): !DomNode;
export class ParseRule {
    tag: &[]u8,
    node_name: &[]u8,
    mark_name: &[]u8,
    priority: i32,
    preserve_whitespace: bool,
    ignore: bool,
}

export class ParseOptions {
    preserve_whitespace: bool,
    top_node: &[]u8,
}

export class DOMParser {
    schema: &Schema,
    rules: std.ArrayList(ParseRule),
    fn fromSchema(allocator: std.mem.Allocator, schema: &Schema): !DOMParser;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addRule(_: auto, allocator: std.mem.Allocator, rule: ParseRule): !void;
    fn parseHtml(allocator: std.mem.Allocator, html: &[]u8, options: ParseOptions): !Node;
    fn parse(allocator: std.mem.Allocator, dom: &DomNode, options: ParseOptions): !Node;
    fn parseSliceHtml(allocator: std.mem.Allocator, html: &[]u8): !Slice;
    fn findRule(tag: &[]u8): ParseRule?;
    fn parseDomNodeList(allocator: std.mem.Allocator, doms: &[]DomNode, active_marks: &[]Mark, preserve_ws: bool, out: &mut std.ArrayList(Node)): !void;
}

export class DOMSerializer {
    schema: &Schema,
    fn fromSchema(schema: &Schema): DOMSerializer;
    fn serializeFragment(allocator: std.mem.Allocator, frag: Fragment): !DomNode;
    fn serializeNode(allocator: std.mem.Allocator, node: Node): !DomNode;
    fn serializeToHtml(allocator: std.mem.Allocator, doc: Node): ![]u8;
    fn tagForNode(node: Node): &[]u8;
    fn tagForMark(mark: Mark): &[]u8;
}

export fn nodeFromJson(allocator: std.mem.Allocator, schema: &Schema, json_str: &[]u8): !Node;
export fn fragmentFromJson(allocator: std.mem.Allocator, schema: &Schema, json_str: &[]u8): !Fragment;
export fn markFromJson(allocator: std.mem.Allocator, schema: &Schema, json_str: &[]u8): !Mark;
export fn sliceFromJson(allocator: std.mem.Allocator, schema: &Schema, json_str: &[]u8): !Slice;
