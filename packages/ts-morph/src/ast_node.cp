// Arena-backed AST node representation (AstNode, AstTree) and ts-morph Node traversal handle.
import { SyntaxKind, ModifierFlags, NodeFlags, syntaxKindName } from "./syntax_kind.cp";
import { LineMap, LineAndColumn, CommentRange } from "./scanner.cp";
const std = @import("std");

/// Index into `AstTree.nodes`.
pub type NodeId = u32;

/// Sentinel value indicating no AST node.
pub const NO_NODE: NodeId = std.math.maxInt(u32);

/// Syntax error / warning emitted during parsing.
pub struct ParseDiagnostic {
    pos: usize = 0,
    length: usize = 0,
    line: usize = 1,
    column: usize = 1,
    code: u32 = 1005,
    message: string = "",
}

/// Compact flat AST node stored in `AstTree.nodes`.
pub struct AstNode {
    kind: SyntaxKind = .Unknown,
    parent: NodeId = NO_NODE,
    /// Full start offset including leading trivia.
    full_start: usize = 0,
    /// Token start offset excluding leading trivia.
    start: usize = 0,
    /// Exclusive end offset.
    end: usize = 0,
    /// Modifier bitmask (`ModifierFlags`).
    modifier_flags: u32 = ModifierFlags.None,
    /// Node bitmask (`NodeFlags`).
    node_flags: u32 = NodeFlags.None,
    /// Primary name node (for declarations, properties, methods, parameters, etc.).
    name_node: NodeId = NO_NODE,
    /// Type annotation node (for variables, parameters, properties, return types, type aliases).
    type_node: NodeId = NO_NODE,
    /// Initializer / expression / body / right-hand-side node.
    extra_node: NodeId = NO_NODE,
    /// Secondary expression / left-hand-side / operator / module-specifier node.
    aux_node: NodeId = NO_NODE,
    /// Operator token kind (for BinaryExpression / PrefixUnary / PostfixUnary).
    operator_kind: SyntaxKind = .Unknown,
    /// Index of first child in `AstTree.children_pool`.
    children_start: u32 = 0,
    /// Number of direct children in `AstTree.children_pool`.
    children_count: u32 = 0,
}

/// Arena owning all AST nodes, child links, comments, line map, and parse diagnostics for a SourceFile.
pub struct AstTree {
    alloc: std.mem.Allocator,
    source_text: []u8,
    line_map: LineMap,
    nodes: std.ArrayListUnmanaged(AstNode) = std.ArrayListUnmanaged(AstNode).empty,
    children_pool: std.ArrayListUnmanaged(NodeId) = std.ArrayListUnmanaged(NodeId).empty,
    comments: std.ArrayListUnmanaged(CommentRange) = std.ArrayListUnmanaged(CommentRange).empty,
    diagnostics: std.ArrayListUnmanaged(ParseDiagnostic) = std.ArrayListUnmanaged(ParseDiagnostic).empty,
    root_id: NodeId = NO_NODE,

    pub static fn init(alloc: std.mem.Allocator, text: string): AstTree! {
        const dup = try unsafe { alloc.dupe(u8, text) };
        errdefer { unsafe { alloc.free(dup); } }
        let lmap = try LineMap.build(alloc, dup);
        errdefer lmap.deinit(alloc);
        return AstTree{
            alloc: alloc,
            source_text: dup,
            line_map: lmap,
        };
    }

    pub fn deinit(*_) {
        _.diagnostics.deinit(_.alloc);
        _.comments.deinit(_.alloc);
        _.children_pool.deinit(_.alloc);
        _.nodes.deinit(_.alloc);
        _.line_map.deinit(_.alloc);
        unsafe { _.alloc.free(_.source_text); }
    }

    pub fn addNode(*_, node: AstNode): NodeId! {
        const id: NodeId = @intCast(_.nodes.items.len);
        try _.nodes.append(_.alloc, node);
        return id;
    }

    pub fn setChildren(*_, parent_id: NodeId, child_ids: []const NodeId): !void {
        if (parent_id == NO_NODE or parent_id >= _.nodes.items.len) return;
        const start_idx: u32 = @intCast(_.children_pool.items.len);
        for (cid of child_ids) {
            try _.children_pool.append(_.alloc, cid);
            if (cid != NO_NODE and cid < _.nodes.items.len) {
                _.nodes.items[cid].parent = parent_id;
            }
        }
        _.nodes.items[parent_id].children_start = start_idx;
        _.nodes.items[parent_id].children_count = @intCast(child_ids.len);
    }

    pub fn setChild1(*_, parent_id: NodeId, a: NodeId): !void {
        if (parent_id == NO_NODE or parent_id >= _.nodes.items.len) return;
        const start_idx: u32 = @intCast(_.children_pool.items.len);
        try _.children_pool.append(_.alloc, a);
        if (a != NO_NODE and a < _.nodes.items.len) {
            _.nodes.items[a].parent = parent_id;
        }
        _.nodes.items[parent_id].children_start = start_idx;
        _.nodes.items[parent_id].children_count = 1;
    }

    pub fn setChild2(*_, parent_id: NodeId, a: NodeId, b: NodeId): !void {
        if (parent_id == NO_NODE or parent_id >= _.nodes.items.len) return;
        const start_idx: u32 = @intCast(_.children_pool.items.len);
        try _.children_pool.append(_.alloc, a);
        try _.children_pool.append(_.alloc, b);
        if (a != NO_NODE and a < _.nodes.items.len) {
            _.nodes.items[a].parent = parent_id;
        }
        if (b != NO_NODE and b < _.nodes.items.len) {
            _.nodes.items[b].parent = parent_id;
        }
        _.nodes.items[parent_id].children_start = start_idx;
        _.nodes.items[parent_id].children_count = 2;
    }

    pub fn getNode(id: NodeId): AstNode? {
        if (id == NO_NODE or id >= _.nodes.items.len) return null;
        return _.nodes.items[id];
    }

    pub fn getNodePtr(*_, id: NodeId): *AstNode? {
        if (id == NO_NODE or id >= _.nodes.items.len) return null;
        return &_.nodes.items[id];
    }

    pub fn getChildIds(id: NodeId): []const NodeId {
        if (id == NO_NODE or id >= _.nodes.items.len) return [];
        const n = _.nodes.items[id];
        const s: usize = @intCast(n.children_start);
        const c: usize = @intCast(n.children_count);
        if (s + c > _.children_pool.items.len) return [];
        return _.children_pool.items[s .. s + c];
    }

    pub fn getRootNode(*_): Node? {
        if (_.root_id == NO_NODE) return null;
        return Node{ tree: _, id: _.root_id };
    }

    pub fn getNodeCount(): usize {
        return _.nodes.items.len;
    }

    pub fn getSourceText(): string {
        return _.source_text;
    }

    pub fn getLineAndColumnAtPos(pos: usize): LineAndColumn {
        return _.line_map.getLineAndColumnAtPos(pos);
    }

    pub fn getPosOfLineAndColumn(line: usize, column: usize): usize {
        return _.line_map.getPosOfLineAndColumn(line, column, _.source_text.len);
    }
}

/// Traversal handle mirroring ts-morph's `Node` class.
pub struct Node {
    tree: *AstTree,
    id: NodeId,

    pub fn isValid(): bool {
        return _.id != NO_NODE and _.id < _.tree.nodes.items.len;
    }

    pub fn raw(): AstNode {
        if (!_.isValid()) return AstNode{};
        return _.tree.nodes.items[_.id];
    }

    pub fn getKind(): SyntaxKind {
        return _.raw().kind;
    }

    pub fn getKindName(): string {
        return syntaxKindName(_.getKind());
    }

    pub fn getPos(): usize {
        return _.raw().full_start;
    }

    pub fn getStart(): usize {
        return _.raw().start;
    }

    pub fn getEnd(): usize {
        return _.raw().end;
    }

    pub fn getWidth(): usize {
        const r = _.raw();
        return if (r.end >= r.start) (r.end - r.start) else 0;
    }

    pub fn getFullWidth(): usize {
        const r = _.raw();
        return if (r.end >= r.full_start) (r.end - r.full_start) else 0;
    }

    pub fn getText(): string {
        const r = _.raw();
        const src = _.tree.source_text;
        if (r.start >= src.len or r.end > src.len or r.start > r.end) return "";
        return src[r.start..r.end];
    }

    pub fn getFullText(): string {
        const r = _.raw();
        const src = _.tree.source_text;
        if (r.full_start >= src.len or r.end > src.len or r.full_start > r.end) return "";
        return src[r.full_start..r.end];
    }

    pub fn getStartLineNumber(): usize {
        return _.tree.line_map.getLineNumberAtPos(_.getStart());
    }

    pub fn getEndLineNumber(): usize {
        const end = _.getEnd();
        const pos = if (end > _.getStart()) (end - 1) else end;
        return _.tree.line_map.getLineNumberAtPos(pos);
    }

    pub fn getStartLinePos(): usize {
        return _.tree.line_map.getLineStartPos(_.getStart());
    }

    pub fn getModifierFlags(): u32 {
        return _.raw().modifier_flags;
    }

    pub fn getNodeFlags(): u32 {
        return _.raw().node_flags;
    }

    pub fn hasModifier(flag: u32): bool {
        return (_.raw().modifier_flags & flag) != 0;
    }

    pub fn hasNodeFlag(flag: u32): bool {
        return (_.raw().node_flags & flag) != 0;
    }

    pub fn getParent(): Node? {
        const p = _.raw().parent;
        if (p == NO_NODE) return null;
        return Node{ tree: _.tree, id: p };
    }

    pub fn getParentIfKind(kind: SyntaxKind): Node? {
        if (p := _.getParent()) {
            if (p.getKind() == kind) return p;
        }
        return null;
    }

    pub fn getChildCount(): usize {
        return @intCast(_.raw().children_count);
    }

    pub fn getChildIds(): []const NodeId {
        return _.tree.getChildIds(_.id);
    }

    pub fn getChildAtIndex(index: usize): Node? {
        const ids = _.getChildIds();
        if (index >= ids.len) return null;
        return Node{ tree: _.tree, id: ids[index] };
    }

    pub fn getFirstChild(): Node? {
        return _.getChildAtIndex(0);
    }

    pub fn getLastChild(): Node? {
        const ids = _.getChildIds();
        if (ids.len == 0) return null;
        return Node{ tree: _.tree, id: ids[ids.len - 1] };
    }

    pub fn getFirstChildByKind(kind: SyntaxKind): Node? {
        for (cid of _.getChildIds()) {
            const child = Node{ tree: _.tree, id: cid };
            if (child.getKind() == kind) return child;
        }
        return null;
    }

    pub fn getChildren(alloc: std.mem.Allocator): ![]Node {
        const ids = _.getChildIds();
        let out = try unsafe { alloc.alloc(Node, ids.len) };
        let i: usize = 0;
        while (i < ids.len) : (i += 1) {
            out[i] = Node{ tree: _.tree, id: ids[i] };
        }
        return out;
    }

    pub fn getChildrenOfKind(alloc: std.mem.Allocator, kind: SyntaxKind): ![]Node {
        let out = std.ArrayListUnmanaged(Node).empty;
        errdefer out.deinit(alloc);
        for (cid of _.getChildIds()) {
            const child = Node{ tree: _.tree, id: cid };
            if (child.getKind() == kind) {
                try out.append(alloc, child);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn getChildIndex(): usize? {
        const parent = _.getParent() orelse return null;
        const siblings = parent.getChildIds();
        let i: usize = 0;
        while (i < siblings.len) : (i += 1) {
            if (siblings[i] == _.id) return i;
        }
        return null;
    }

    pub fn getNextSibling(): Node? {
        const parent = _.getParent() orelse return null;
        const idx = _.getChildIndex() orelse return null;
        return parent.getChildAtIndex(idx + 1);
    }

    pub fn getPreviousSibling(): Node? {
        const parent = _.getParent() orelse return null;
        const idx = _.getChildIndex() orelse return null;
        if (idx == 0) return null;
        return parent.getChildAtIndex(idx - 1);
    }

    /// Collect all descendant nodes in pre-order depth-first order.
    pub fn getDescendants(alloc: std.mem.Allocator): ![]Node {
        let out = std.ArrayListUnmanaged(Node).empty;
        errdefer out.deinit(alloc);
        try collectDescendantsRec(_.tree, _.id, alloc, &out, null);
        return try out.toOwnedSlice(alloc);
    }

    /// Collect all descendant nodes matching `kind`.
    pub fn getDescendantsOfKind(alloc: std.mem.Allocator, kind: SyntaxKind): ![]Node {
        let out = std.ArrayListUnmanaged(Node).empty;
        errdefer out.deinit(alloc);
        try collectDescendantsRec(_.tree, _.id, alloc, &out, kind);
        return try out.toOwnedSlice(alloc);
    }

    /// Return the first descendant node matching `kind` in pre-order traversal.
    pub fn getFirstDescendantByKind(kind: SyntaxKind): Node? {
        return findFirstDescendantRec(_.tree, _.id, kind);
    }

    /// Collect all ancestor nodes from immediate parent up to root.
    pub fn getAncestors(alloc: std.mem.Allocator): ![]Node {
        let out = std.ArrayListUnmanaged(Node).empty;
        errdefer out.deinit(alloc);
        let cur = _.getParent();
        while (p := cur) {
            try out.append(alloc, p);
            cur = p.getParent();
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Return the nearest ancestor matching `kind`.
    pub fn getFirstAncestorByKind(kind: SyntaxKind): Node? {
        let cur = _.getParent();
        while (p := cur) {
            if (p.getKind() == kind) return p;
            cur = p.getParent();
        }
        return null;
    }

    /// Invoke a callback on every descendant in pre-order. Return `false` from callback to stop.
    pub fn forEachDescendant(ctx: anytype, comptime cb: fn (@TypeOf(ctx), Node) bool): bool {
        return forEachDescendantRec(_.tree, _.id, ctx, cb);
    }

    /// Return leading comments immediately preceding this node (within its full_start..start range).
    pub fn getLeadingCommentRanges(alloc: std.mem.Allocator): ![]CommentRange {
        const r = _.raw();
        let out = std.ArrayListUnmanaged(CommentRange).empty;
        errdefer out.deinit(alloc);
        for (c of _.tree.comments.items) {
            if (c.pos >= r.full_start and c.end <= r.start) {
                try out.append(alloc, c);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Return trailing comments on the same line immediately after `end`.
    pub fn getTrailingCommentRanges(alloc: std.mem.Allocator): ![]CommentRange {
        const end_pos = _.getEnd();
        const end_line = _.getEndLineNumber();
        let out = std.ArrayListUnmanaged(CommentRange).empty;
        errdefer out.deinit(alloc);
        for (c of _.tree.comments.items) {
            if (c.pos >= end_pos and _.tree.line_map.getLineNumberAtPos(c.pos) == end_line) {
                try out.append(alloc, c);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Return the indentation text at the beginning of this node's start line.
    pub fn getIndentationText(): string {
        const line_start = _.getStartLinePos();
        const src = _.tree.source_text;
        let i = line_start;
        while (i < src.len and (src[i] == ' ' or src[i] == '\t')) {
            i += 1;
        }
        return src[line_start..i];
    }

    /// Return the primary name child node (if any).
    pub fn getNameNode(): Node? {
        const nid = _.raw().name_node;
        if (nid == NO_NODE) return null;
        return Node{ tree: _.tree, id: nid };
    }

    /// Return the type annotation child node (if any).
    pub fn getTypeNode(): Node? {
        const tid = _.raw().type_node;
        if (tid == NO_NODE) return null;
        return Node{ tree: _.tree, id: tid };
    }

    /// Return the extra (initializer/body/rhs) child node (if any).
    pub fn getExtraNode(): Node? {
        const eid = _.raw().extra_node;
        if (eid == NO_NODE) return null;
        return Node{ tree: _.tree, id: eid };
    }

    /// Return the aux (lhs/module-specifier) child node (if any).
    pub fn getAuxNode(): Node? {
        const aid = _.raw().aux_node;
        if (aid == NO_NODE) return null;
        return Node{ tree: _.tree, id: aid };
    }

    // Type-guard predicates mirroring `Node.isXxx(node)` in ts-morph
    pub fn isSourceFile(): bool { return _.getKind() == .SourceFile; }
    pub fn isClassDeclaration(): bool { return _.getKind() == .ClassDeclaration; }
    pub fn isInterfaceDeclaration(): bool { return _.getKind() == .InterfaceDeclaration; }
    pub fn isFunctionDeclaration(): bool { return _.getKind() == .FunctionDeclaration; }
    pub fn isTypeAliasDeclaration(): bool { return _.getKind() == .TypeAliasDeclaration; }
    pub fn isEnumDeclaration(): bool { return _.getKind() == .EnumDeclaration; }
    pub fn isEnumMember(): bool { return _.getKind() == .EnumMember; }
    pub fn isVariableStatement(): bool { return _.getKind() == .VariableStatement; }
    pub fn isVariableDeclaration(): bool { return _.getKind() == .VariableDeclaration; }
    pub fn isModuleDeclaration(): bool { return _.getKind() == .ModuleDeclaration; }
    pub fn isImportDeclaration(): bool { return _.getKind() == .ImportDeclaration; }
    pub fn isImportSpecifier(): bool { return _.getKind() == .ImportSpecifier; }
    pub fn isExportDeclaration(): bool { return _.getKind() == .ExportDeclaration; }
    pub fn isExportSpecifier(): bool { return _.getKind() == .ExportSpecifier; }
    pub fn isExportAssignment(): bool { return _.getKind() == .ExportAssignment; }
    pub fn isPropertyDeclaration(): bool { return _.getKind() == .PropertyDeclaration; }
    pub fn isPropertySignature(): bool { return _.getKind() == .PropertySignature; }
    pub fn isMethodDeclaration(): bool { return _.getKind() == .MethodDeclaration; }
    pub fn isMethodSignature(): bool { return _.getKind() == .MethodSignature; }
    pub fn isConstructorDeclaration(): bool { return _.getKind() == .Constructor; }
    pub fn isGetAccessorDeclaration(): bool { return _.getKind() == .GetAccessor; }
    pub fn isSetAccessorDeclaration(): bool { return _.getKind() == .SetAccessor; }
    pub fn isParameterDeclaration(): bool { return _.getKind() == .Parameter; }
    pub fn isTypeParameterDeclaration(): bool { return _.getKind() == .TypeParameter; }
    pub fn isDecorator(): bool { return _.getKind() == .Decorator; }
    pub fn isIdentifier(): bool { return _.getKind() == .Identifier; }
    pub fn isStringLiteral(): bool { return _.getKind() == .StringLiteral; }
    pub fn isNumericLiteral(): bool { return _.getKind() == .NumericLiteral; }
    pub fn isCallExpression(): bool { return _.getKind() == .CallExpression; }
    pub fn isNewExpression(): bool { return _.getKind() == .NewExpression; }
    pub fn isPropertyAccessExpression(): bool { return _.getKind() == .PropertyAccessExpression; }
    pub fn isBinaryExpression(): bool { return _.getKind() == .BinaryExpression; }
    pub fn isArrowFunction(): bool { return _.getKind() == .ArrowFunction; }
    pub fn isObjectLiteralExpression(): bool { return _.getKind() == .ObjectLiteralExpression; }
    pub fn isArrayLiteralExpression(): bool { return _.getKind() == .ArrayLiteralExpression; }
    pub fn isJSDoc(): bool { return _.getKind() == .JSDoc; }
    pub fn isReturnStatement(): bool { return _.getKind() == .ReturnStatement; }
    pub fn isIfStatement(): bool { return _.getKind() == .IfStatement; }
    pub fn isBlock(): bool { return _.getKind() == .Block; }
}

fn collectDescendantsRec(
    tree: *AstTree,
    parent_id: NodeId,
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(Node),
    filter: SyntaxKind?,
): !void {
    const child_ids = tree.getChildIds(parent_id);
    for (cid of child_ids) {
        const n = Node{ tree: tree, id: cid };
        if (fk := filter) {
            if (n.getKind() == fk) {
                try out.append(alloc, n);
            }
        } else {
            try out.append(alloc, n);
        }
        try collectDescendantsRec(tree, cid, alloc, out, filter);
    }
}

fn findFirstDescendantRec(tree: *AstTree, parent_id: NodeId, kind: SyntaxKind): Node? {
    const child_ids = tree.getChildIds(parent_id);
    for (cid of child_ids) {
        const n = Node{ tree: tree, id: cid };
        if (n.getKind() == kind) return n;
        if (found := findFirstDescendantRec(tree, cid, kind)) {
            return found;
        }
    }
    return null;
}

fn forEachDescendantRec(
    tree: *AstTree,
    parent_id: NodeId,
    ctx: anytype,
    comptime cb: fn (@TypeOf(ctx), Node) bool,
): bool {
    const child_ids = tree.getChildIds(parent_id);
    for (cid of child_ids) {
        const n = Node{ tree: tree, id: cid };
        if (!cb(ctx, n)) return false;
        if (!forEachDescendantRec(tree, cid, ctx, cb)) return false;
    }
    return true;
}
