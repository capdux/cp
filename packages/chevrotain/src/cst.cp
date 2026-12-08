// Chevrotain Concrete Syntax Tree (CST): CstNode, CstElement, CstChildrenDictionary,
// CstTree arena, BaseCstVisitor, BaseCstVisitorWithDefaults, validateVisitor, and generateCstDts.
import { strEq } from "cap:ascii";
import {
    IToken,
    INVALID_OFFSET,
    tokenName,
} from "./tokens.cp";
import {
    INVALID_PROD_ID,
    ProdKind,
    Production,
    GrammarModel,
} from "./gast.cp";
const std = @import("std");

/// Invalid CST node ID sentinel.
pub const INVALID_CST_NODE_ID: usize = std.math.maxInt(usize);

/// Source location metadata tracked on each `CstNode`.
pub struct CstNodeLocation {
    startOffset: usize = INVALID_OFFSET,
    endOffset: usize = INVALID_OFFSET,
    startLine: usize = 0,
    endLine: usize = 0,
    startColumn: usize = 0,
    endColumn: usize = 0,

    static fn empty(): CstNodeLocation {
        return CstNodeLocation{
            startOffset: INVALID_OFFSET,
            endOffset: INVALID_OFFSET,
            startLine: 0,
            endLine: 0,
            startColumn: 0,
            endColumn: 0,
        };
    }

    static fn fromToken(tok: IToken): CstNodeLocation {
        return CstNodeLocation{
            startOffset: tok.startOffset,
            endOffset: tok.endOffset,
            startLine: tok.startLine,
            endLine: tok.endLine,
            startColumn: tok.startColumn,
            endColumn: tok.endColumn,
        };
    }

    fn isInitialized(): bool {
        return _.startOffset != INVALID_OFFSET;
    }
}

/// Updates `curr_loc` with `new_loc` tracking offsets only (mirrors `setNodeLocationOnlyOffset`).
pub fn setNodeLocationOnlyOffset(
    curr_loc: *CstNodeLocation,
    new_start_offset: usize,
    new_end_offset: usize,
) {
    if (new_start_offset == INVALID_OFFSET || new_end_offset == INVALID_OFFSET) return;
    if (curr_loc.startOffset == INVALID_OFFSET) {
        curr_loc.startOffset = new_start_offset;
        curr_loc.endOffset = new_end_offset;
    } else if (curr_loc.endOffset < new_end_offset) {
        curr_loc.endOffset = new_end_offset;
    }
}

/// Updates `curr_loc` with full offset/line/column info (mirrors `setNodeLocationFull`).
pub fn setNodeLocationFull(
    curr_loc: *CstNodeLocation,
    new_loc: CstNodeLocation,
) {
    if (new_loc.startOffset == INVALID_OFFSET || new_loc.endOffset == INVALID_OFFSET) return;
    if (curr_loc.startOffset == INVALID_OFFSET) {
        curr_loc.startOffset = new_loc.startOffset;
        curr_loc.startColumn = new_loc.startColumn;
        curr_loc.startLine = new_loc.startLine;
        curr_loc.endOffset = new_loc.endOffset;
        curr_loc.endColumn = new_loc.endColumn;
        curr_loc.endLine = new_loc.endLine;
    } else if (curr_loc.endOffset < new_loc.endOffset) {
        curr_loc.endOffset = new_loc.endOffset;
        curr_loc.endColumn = new_loc.endColumn;
        curr_loc.endLine = new_loc.endLine;
    }
}

/// Discriminator for a child element inside `CstNode.children`.
pub enum CstElementKind {
    Token,
    Node,
}

/// A single CST child element: either a terminal `IToken` or a non-terminal `CstNode` ID.
pub struct CstElement {
    kind: CstElementKind = .Token,
    token: IToken = IToken{},
    node_id: usize = INVALID_CST_NODE_ID,

    static fn fromToken(tok: IToken): CstElement {
        return CstElement{
            kind: .Token,
            token: tok,
            node_id: INVALID_CST_NODE_ID,
        };
    }

    static fn fromNodeId(id: usize): CstElement {
        return CstElement{
            kind: .Node,
            token: IToken{},
            node_id: id,
        };
    }

    fn isToken(): bool {
        return _.kind == .Token;
    }

    fn isNode(): bool {
        return _.kind == .Node;
    }
}

/// Single named bucket in a `CstChildrenDictionary` (e.g. `"Identifier": [tok1, tok2]`).
pub struct CstChildrenEntry {
    key: string = "",
    elements: std.ArrayListUnmanaged(CstElement) = .empty,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.elements.deinit(allocator);
    }
}

/// Dictionary mapping terminal/non-terminal labels to ordered lists of `CstElement`.
pub struct CstChildrenDictionary {
    entries: std.ArrayListUnmanaged(CstChildrenEntry) = .empty,

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*e of _.entries.items) {
            e.deinit(allocator);
        }
        _.entries.deinit(allocator);
    }

    fn addElement(*_, allocator: std.mem.Allocator, key: string, elem: CstElement)! {
        for (*e of _.entries.items) {
            if (strEq(e.key, key)) {
                try e.elements.append(allocator, elem);
                return;
            }
        }
        let entry = CstChildrenEntry{ key: key, elements: .empty };
        try entry.elements.append(allocator, elem);
        try _.entries.append(allocator, entry);
    }

    fn has(key: string): bool {
        for (e of _.entries.items) {
            if (strEq(e.key, key)) return true;
        }
        return false;
    }

    fn get(key: string): []const CstElement {
        for (e of _.entries.items) {
            if (strEq(e.key, key)) return e.elements.items;
        }
        return [];
    }

    fn count(key: string): usize {
        return _.get(key).len;
    }

    fn firstToken(key: string): IToken? {
        const elems = _.get(key);
        for (el of elems) {
            if (el.isToken()) return el.token;
        }
        return null;
    }

    fn firstNodeId(key: string): usize? {
        const elems = _.get(key);
        for (el of elems) {
            if (el.isNode()) return el.node_id;
        }
        return null;
    }

    fn keyCount(): usize {
        return _.entries.items.len;
    }
}

/// A single Concrete Syntax Tree node corresponding to a grammar rule invocation.
pub struct CstNode {
    id: usize = INVALID_CST_NODE_ID,
    name: string = "",
    children: CstChildrenDictionary = CstChildrenDictionary{},
    recoveredNode: bool = false,
    location: CstNodeLocation = CstNodeLocation.empty(),

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.children.deinit(allocator);
    }
}

/// Adds a terminal token directly to a `CstNode` (mirrors `addTerminalToCst`).
pub fn addTerminalToCst(
    allocator: std.mem.Allocator,
    node: *CstNode,
    token: IToken,
    token_type_name: string,
)! {
    try node.children.addElement(allocator, token_type_name, CstElement.fromToken(token));
}

/// Adds a non-terminal child `CstNode` ID directly to a `CstNode` (mirrors `addNoneTerminalToCst`).
pub fn addNoneTerminalToCst(
    allocator: std.mem.Allocator,
    node: *CstNode,
    rule_name: string,
    child_node_id: usize,
)! {
    try node.children.addElement(allocator, rule_name, CstElement.fromNodeId(child_node_id));
}

/// Alias with corrected spelling.
pub fn addNonTerminalToCst(
    allocator: std.mem.Allocator,
    node: *CstNode,
    rule_name: string,
    child_node_id: usize,
)! {
    try addNoneTerminalToCst(allocator, node, rule_name, child_node_id);
}

/// Arena-backed Concrete Syntax Tree owning all `CstNode` instances produced by a parse.
pub struct CstTree {
    allocator: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(CstNode) = .empty,
    root_id: usize = INVALID_CST_NODE_ID,

    static fn init(allocator: std.mem.Allocator): CstTree {
        return CstTree{
            allocator: allocator,
            nodes: .empty,
            root_id: INVALID_CST_NODE_ID,
        };
    }

    fn deinit(*_) {
        for (*n of _.nodes.items) {
            n.deinit(_.allocator);
        }
        _.nodes.deinit(_.allocator);
    }

    fn clear(*_) {
        for (*n of _.nodes.items) {
            n.deinit(_.allocator);
        }
        _.nodes.clearRetainingCapacity();
        _.root_id = INVALID_CST_NODE_ID;
    }

    fn createNode(*_, rule_name: string): usize! {
        const id = _.nodes.items.len;
        try _.nodes.append(_.allocator, CstNode{
            id: id,
            name: rule_name,
            children: CstChildrenDictionary{},
            recoveredNode: false,
            location: CstNodeLocation.empty(),
        });
        return id;
    }

    fn getNode(id: usize): CstNode? {
        if (id >= _.nodes.items.len) return null;
        return _.nodes.items[id];
    }

    fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    fn addTerminal(*_, parent_id: usize, token: IToken, label: string, track_full_loc: bool, track_offset_loc: bool)! {
        if (parent_id >= _.nodes.items.len) return;
        try addTerminalToCst(_.allocator, &_.nodes.items[parent_id], token, label);
        if (track_full_loc) {
            setNodeLocationFull(&_.nodes.items[parent_id].location, CstNodeLocation.fromToken(token));
        } else if (track_offset_loc) {
            setNodeLocationOnlyOffset(&_.nodes.items[parent_id].location, token.startOffset, token.endOffset);
        }
    }

    fn addChildNode(*_, parent_id: usize, child_id: usize, label: string, track_full_loc: bool, track_offset_loc: bool)! {
        if (parent_id >= _.nodes.items.len || child_id >= _.nodes.items.len) return;
        try addNoneTerminalToCst(_.allocator, &_.nodes.items[parent_id], label, child_id);
        const child_loc = _.nodes.items[child_id].location;
        if (track_full_loc) {
            setNodeLocationFull(&_.nodes.items[parent_id].location, child_loc);
        } else if (track_offset_loc) {
            setNodeLocationOnlyOffset(&_.nodes.items[parent_id].location, child_loc.startOffset, child_loc.endOffset);
        }
    }

    fn markRecovered(*_, node_id: usize) {
        if (node_id < _.nodes.items.len) {
            _.nodes.items[node_id].recoveredNode = true;
        }
    }

    /// Formats the CST tree into an indented human-readable representation for debugging/testing.
    fn formatToString(allocator: std.mem.Allocator): string! {
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(allocator);
        if (_.root_id != INVALID_CST_NODE_ID && _.root_id < _.nodes.items.len) {
            try _.formatNodeRecursive(allocator, *buf, _.root_id, 0);
        }
        return try buf.toOwnedSlice(allocator);
    }

    fn formatNodeRecursive(
        allocator: std.mem.Allocator,
        buf: *std.ArrayListUnmanaged(u8),
        node_id: usize,
        depth: usize,
    )! {
        if (node_id >= _.nodes.items.len) return;
        const node = _.nodes.items[node_id];
        try writeIndentSpaces(allocator, buf, depth * 2);
        try buf.appendSlice(allocator, node.name);
        if (node.recoveredNode) {
            try buf.appendSlice(allocator, " [recovered]");
        }
        try buf.append(allocator, '\n');

        for (entry of node.children.entries.items) {
            for (el of entry.elements.items) {
                if (el.isToken()) {
                    try writeIndentSpaces(allocator, buf, (depth + 1) * 2);
                    const line = try std.fmt.allocPrint(allocator, "{s}: \"{s}\"\n", .{ entry.key, el.token.image });
                    defer allocator.free(line);
                    try buf.appendSlice(allocator, line);
                } else {
                    try _.formatNodeRecursive(allocator, buf, el.node_id, depth + 1);
                }
            }
        }
    }
}

fn writeIndentSpaces(allocator: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), count: usize)! {
    let i: usize = 0;
    while (i < count) : (i += 1) {
        try buf.append(allocator, ' ');
    }
}

// ============================================================================
// CST Visitor & Validation (mirrors `parse/cst/cst_visitor.ts`)
// ============================================================================

/// Value returned by a CST visitor handler (generic tagged value for calculators, AST builders, etc.).
pub enum CstVisitResultKind {
    Void,
    Int,
    Float,
    Bool,
    String,
    Ptr,
}

pub struct CstVisitValue {
    kind: CstVisitResultKind = .Void,
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    bool_val: bool = false,
    str_val: string = "",
    ptr_val: *!? = null,

    static fn none(): CstVisitValue { return CstVisitValue{ kind: .Void }; }
    static fn fromInt(v: i64): CstVisitValue { return CstVisitValue{ kind: .Int, int_val: v }; }
    static fn fromFloat(v: f64): CstVisitValue { return CstVisitValue{ kind: .Float, float_val: v }; }
    static fn fromBool(v: bool): CstVisitValue { return CstVisitValue{ kind: .Bool, bool_val: v }; }
    static fn fromString(v: string): CstVisitValue { return CstVisitValue{ kind: .String, str_val: v }; }
    static fn fromPtr(p: *!?): CstVisitValue { return CstVisitValue{ kind: .Ptr, ptr_val: p }; }
}

/// Callback signature for a single rule visitor method.
pub type CstRuleVisitFn = fn (
    visitor: *const BaseCstVisitor,
    tree: *const CstTree,
    node: *const CstNode,
    param: *!?,
) CstVisitValue;

/// Binding between a grammar rule name and its visitor function.
pub struct CstVisitorMethod {
    rule_name: string = "",
    handler: CstRuleVisitFn,
}

/// Validation diagnostic produced by `validateVisitor`.
pub struct CstVisitorValidationError {
    message: string = "",
    rule_name: string = "",
    is_missing: bool = true,
}

/// Base CST visitor matching upstream `BaseCstVisitor` and `BaseCstVisitorWithDefaults`.
pub struct BaseCstVisitor {
    allocator: std.mem.Allocator,
    grammar_rule_names: std.ArrayListUnmanaged(string) = .empty,
    methods: std.ArrayListUnmanaged(CstVisitorMethod) = .empty,
    with_defaults: bool = false,
    user_ctx: *!? = null,

    static fn init(allocator: std.mem.Allocator, rule_names: []const string): BaseCstVisitor! {
        let v = BaseCstVisitor{
            allocator: allocator,
            grammar_rule_names: .empty,
            methods: .empty,
            with_defaults: false,
            user_ctx: null,
        };
        for (rn of rule_names) {
            try v.grammar_rule_names.append(allocator, rn);
        }
        return v;
    }

    static fn initWithDefaults(allocator: std.mem.Allocator, rule_names: []const string): BaseCstVisitor! {
        let v = try BaseCstVisitor.init(allocator, rule_names);
        v.with_defaults = true;
        return v;
    }

    fn deinit(*_) {
        _.grammar_rule_names.deinit(_.allocator);
        _.methods.deinit(_.allocator);
    }

    /// Registers a handler function for `rule_name` (replaces existing handler if present).
    fn registerHandler(*_, rule_name: string, handler: CstRuleVisitFn)! {
        for (*m of _.methods.items) {
            if (strEq(m.rule_name, rule_name)) {
                m.handler = handler;
                return;
            }
        }
        try _.methods.append(_.allocator, CstVisitorMethod{
            rule_name: rule_name,
            handler: handler,
        });
    }

    /// Looks up a registered handler for `rule_name`.
    fn findHandler(rule_name: string): CstRuleVisitFn? {
        for (m of _.methods.items) {
            if (strEq(m.rule_name, rule_name)) return m.handler;
        }
        return null;
    }

    /// Visits `node_id` in `tree` with optional `param`, dispatching to the registered rule handler
    /// or falling back to default child traversal when `with_defaults == true`.
    fn visit(tree: *const CstTree, node_id: usize, param: *!?): CstVisitValue {
        if (node_id >= tree.nodes.items.len) return CstVisitValue.none();
        const node_ptr = &tree.nodes.items[node_id];
        if (handler := _.findHandler(node_ptr.name)) {
            return handler(_, tree, node_ptr, param);
        }
        if (_.with_defaults) {
            return _.visitChildrenDefault(tree, node_ptr, param);
        }
        return CstVisitValue.none();
    }

    /// Default visitor action: traverses all child `CstNode` elements in order.
    fn visitChildrenDefault(tree: *const CstTree, node: *const CstNode, param: *!?): CstVisitValue {
        let last = CstVisitValue.none();
        for (entry of node.children.entries.items) {
            for (el of entry.elements.items) {
                if (el.isNode()) {
                    last = _.visit(tree, el.node_id, param);
                }
            }
        }
        return last;
    }

    /// Validates that all grammar rules have handlers (unless `with_defaults == true`)
    /// and that no redundant handlers reference non-existent grammar rules.
    fn validateVisitor(allocator: std.mem.Allocator): ([]CstVisitorValidationError)! {
        return try validateVisitorImpl(allocator, _);
    }
}

/// Alias constructor helper matching upstream `BaseCstVisitorWithDefaults`.
pub struct BaseCstVisitorWithDefaults {
    static fn init(allocator: std.mem.Allocator, rule_names: []const string): BaseCstVisitor! {
        return try BaseCstVisitor.initWithDefaults(allocator, rule_names);
    }
}

/// Standalone `validateVisitor` function matching upstream `validateVisitor`.
pub fn validateVisitor(
    allocator: std.mem.Allocator,
    visitor: *const BaseCstVisitor,
): ([]CstVisitorValidationError)! {
    return try validateVisitorImpl(allocator, visitor);
}

fn validateVisitorImpl(
    allocator: std.mem.Allocator,
    visitor: *const BaseCstVisitor,
): ([]CstVisitorValidationError)! {
    let errs: std.ArrayListUnmanaged(CstVisitorValidationError) = .empty;
    errdefer errs.deinit(allocator);

    // 1. Check for missing handlers (only when with_defaults is false)
    if (!visitor.with_defaults) {
        for (rname of visitor.grammar_rule_names.items) {
            if (visitor.findHandler(rname) == null) {
                try errs.append(allocator, CstVisitorValidationError{
                    message: "Missing visitor method for grammar rule",
                    rule_name: rname,
                    is_missing: true,
                });
            }
        }
    }

    // 2. Check for redundant handlers referencing non-existent grammar rules
    for (m of visitor.methods.items) {
        let found = false;
        for (rname of visitor.grammar_rule_names.items) {
            if (strEq(rname, m.rule_name)) {
                found = true;
                break;
            }
        }
        if (!found) {
            try errs.append(allocator, CstVisitorValidationError{
                message: "Redundant visitor method does not match any grammar rule",
                rule_name: m.rule_name,
                is_missing: false,
            });
        }
    }

    return try errs.toOwnedSlice(allocator);
}

// ============================================================================
// CST TypeScript Declaration Generator (mirrors `@chevrotain/cst-dts-gen`)
// ============================================================================

/// Generates `.d.ts` CST node and visitor interface declarations for a `GrammarModel`.
pub fn generateCstDts(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
): string! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(allocator);

    try buf.appendSlice(allocator, "import type { CstNode, ICstVisitor, IToken } from \"chevrotain\";\n\n");

    for (rid of model.rules.items) {
        const rule = model.nodes.items[rid];
        const header = try std.fmt.allocPrint(
            allocator,
            "export interface {s}CstNode extends CstNode {{\n  name: \"{s}\";\n  children: {s}CstChildren;\n}}\n\n",
            .{ rule.name, rule.name, rule.name },
        );
        defer allocator.free(header);
        try buf.appendSlice(allocator, header);

        const ch_hdr = try std.fmt.allocPrint(allocator, "export type {s}CstChildren = {{\n", .{rule.name});
        defer allocator.free(ch_hdr);
        try buf.appendSlice(allocator, ch_hdr);

        let term_names: std.ArrayListUnmanaged(string) = .empty;
        defer term_names.deinit(allocator);
        let sub_names: std.ArrayListUnmanaged(string) = .empty;
        defer sub_names.deinit(allocator);

        try collectRuleChildNames(allocator, model, rid, *term_names, *sub_names);

        for (tn of term_names.items) {
            const line = try std.fmt.allocPrint(allocator, "  {s}?: IToken[];\n", .{tn});
            defer allocator.free(line);
            try buf.appendSlice(allocator, line);
        }
        for (sn of sub_names.items) {
            const line = try std.fmt.allocPrint(allocator, "  {s}?: {s}CstNode[];\n", .{ sn, sn });
            defer allocator.free(line);
            try buf.appendSlice(allocator, line);
        }
        try buf.appendSlice(allocator, "};\n\n");
    }

    try buf.appendSlice(allocator, "export interface ICstNodeVisitor<IN, OUT> extends ICstVisitor<IN, OUT> {\n");
    for (rid of model.rules.items) {
        const rule = model.nodes.items[rid];
        const line = try std.fmt.allocPrint(
            allocator,
            "  {s}(children: {s}CstChildren, param?: IN): OUT;\n",
            .{ rule.name, rule.name },
        );
        defer allocator.free(line);
        try buf.appendSlice(allocator, line);
    }
    try buf.appendSlice(allocator, "}\n");

    return try buf.toOwnedSlice(allocator);
}

fn collectRuleChildNames(
    allocator: std.mem.Allocator,
    model: *const GrammarModel,
    prod_id: usize,
    term_names: *std.ArrayListUnmanaged(string),
    sub_names: *std.ArrayListUnmanaged(string),
)! {
    if (prod_id >= model.nodes.items.len) return;
    const prod = model.nodes.items[prod_id];

    if (prod.kind == .Terminal) {
        const tn = tokenName(prod.terminalType);
        for (e of term_names.items) {
            if (strEq(e, tn)) return;
        }
        try term_names.append(allocator, tn);
        return;
    }
    if (prod.kind == .NonTerminal) {
        for (e of sub_names.items) {
            if (strEq(e, prod.name)) return;
        }
        try sub_names.append(allocator, prod.name);
        return;
    }
    if (prod.kind == .RepetitionWithSeparator || prod.kind == .RepetitionMandatoryWithSeparator) {
        const sn = tokenName(prod.separator);
        let seen = false;
        for (e of term_names.items) {
            if (strEq(e, sn)) {
                seen = true;
                break;
            }
        }
        if (!seen) try term_names.append(allocator, sn);
    }

    for (cid of prod.definition.items) {
        try collectRuleChildNames(allocator, model, cid, term_names, sub_names);
    }
}
