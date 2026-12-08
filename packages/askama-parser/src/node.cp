// packages/askama-parser/src/node.cp — Template Node AST types and arena storage (mirrors askama_parser::node)
const std = @import("std");
import {
    Span,
    Ws,
    Whitespace,
} from "./span.cp";
import {
    ExprId,
} from "./expr.cp";
import {
    TargetId,
} from "./target.cp";

/// Handle index into `NodeArena`.
pub const NodeId = usize;

/// Template AST node kind (mirrors `askama_parser::node::Node<'a>`).
pub enum NodeKind {
    Lit,
    Comment,
    Expr,
    Call,
    Let,
    If,
    Match,
    Loop,
    Extends,
    BlockDef,
    Include,
    Import,
    Macro,
    Raw,
    Break,
    Continue,
    FilterBlock,
}

/// Conditional branch in `{% if %} ... {% else if %} ... {% else %} ... {% endif %}`.
/// Mirrors `askama_parser::node::Cond<'a>`.
pub struct CondBranch {
    pub ws: Ws,
    pub condExpr: ExprId?,
    pub bodyStart: usize,
    pub bodyLen: usize,
    pub span: Span,
}

/// Match arm in `{% match expr %} {% when pat %} ... {% endmatch %}`.
/// Mirrors `askama_parser::node::When<'a>`.
pub struct WhenArm {
    pub ws: Ws,
    pub target: TargetId?,
    pub isElse: bool,
    pub bodyStart: usize,
    pub bodyLen: usize,
    pub span: Span,
}

/// Macro parameter definition (`name` with optional default expression).
/// Mirrors `askama_parser::node::MacroArg<'a>`.
pub struct MacroArg {
    pub name: []const u8,
    pub defaultExpr: ExprId?,
    pub span: Span,
}

/// Arena-stored template AST node.
pub struct Node {
    pub kind: NodeKind,
    pub span: Span,
    pub ws: Ws,
    pub closeWs: Ws,
    /// Literal text, comment text, block/macro/filter/import name, or path string.
    pub text: []const u8,
    /// Secondary string (e.g., `import "path" as scope`, or `call scope::name`).
    pub auxText: []const u8,
    /// Leading/trailing whitespace slices for `Lit` nodes (`lws`, `val`, `rws`).
    pub lws: []const u8,
    pub rws: []const u8,
    /// Primary expression (Expr node, Loop iter, Match expr, Let value, FilterBlock filter).
    pub exprId: ExprId?,
    /// Optional secondary expression (e.g. `if` guard on `for` loop).
    pub guardExprId: ExprId?,
    /// Target pattern (Loop var, Let target).
    pub targetId: TargetId?,
    /// Child node slice in `NodeArena.children` (BlockDef body, Loop body, Macro body, FilterBlock body).
    pub bodyStart: usize,
    pub bodyLen: usize,
    /// Optional `else` body slice (for `{% for %} ... {% else %} ... {% endfor %}`).
    pub elseStart: usize,
    pub elseLen: usize,
    /// Branches slice in `NodeArena.branches` (for `If` nodes).
    pub branchesStart: usize,
    pub branchesLen: usize,
    /// Match arms slice in `NodeArena.arms` (for `Match` nodes).
    pub armsStart: usize,
    pub armsLen: usize,
    /// Macro args slice in `NodeArena.macroArgs` (for `Macro` nodes).
    pub macroArgsStart: usize,
    pub macroArgsLen: usize,
    /// Call expression args slice in `NodeArena.callArgs` (for `Call` nodes).
    pub callArgsStart: usize,
    pub callArgsLen: usize,

    pub static fn init(kind: NodeKind, span: Span): Node {
        return Node {
            kind: kind,
            span: span,
            ws: Ws.none(),
            closeWs: Ws.none(),
            text: "",
            auxText: "",
            lws: "",
            rws: "",
            exprId: null,
            guardExprId: null,
            targetId: null,
            bodyStart: 0,
            bodyLen: 0,
            elseStart: 0,
            elseLen: 0,
            branchesStart: 0,
            branchesLen: 0,
            armsStart: 0,
            armsLen: 0,
            macroArgsStart: 0,
            macroArgsLen: 0,
            callArgsStart: 0,
            callArgsLen: 0,
        };
    }

    pub fn isLiteral(): bool {
        return _.kind == .Lit;
    }

    pub fn isWhitespaceOnlyLit(): bool {
        return _.kind == .Lit and _.text.len == 0;
    }
}

/// Arena storing all template `Node`s and their variable-length child/branch/arm lists.
pub struct NodeArena {
    pub nodes: std.ArrayListUnmanaged(Node),
    pub children: std.ArrayListUnmanaged(NodeId),
    pub branches: std.ArrayListUnmanaged(CondBranch),
    pub arms: std.ArrayListUnmanaged(WhenArm),
    pub macroArgs: std.ArrayListUnmanaged(MacroArg),
    pub callArgs: std.ArrayListUnmanaged(ExprId),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): NodeArena {
        return NodeArena {
            nodes: std.ArrayListUnmanaged(Node).empty,
            children: std.ArrayListUnmanaged(NodeId).empty,
            branches: std.ArrayListUnmanaged(CondBranch).empty,
            arms: std.ArrayListUnmanaged(WhenArm).empty,
            macroArgs: std.ArrayListUnmanaged(MacroArg).empty,
            callArgs: std.ArrayListUnmanaged(ExprId).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.nodes.deinit(_.allocator);
        _.children.deinit(_.allocator);
        _.branches.deinit(_.allocator);
        _.arms.deinit(_.allocator);
        _.macroArgs.deinit(_.allocator);
        _.callArgs.deinit(_.allocator);
    }

    pub fn pushNode(*_, node: Node): NodeId? {
        const id = _.nodes.items.len;
        _.nodes.append(_.allocator, node) catch return null;
        return id;
    }

    pub fn get(id: NodeId): Node {
        return _.nodes.items[id];
    }

    pub fn bodyOf(id: NodeId): []const NodeId {
        const n = _.nodes.items[id];
        return _.children.items[n.bodyStart..n.bodyStart + n.bodyLen];
    }

    pub fn elseBodyOf(id: NodeId): []const NodeId {
        const n = _.nodes.items[id];
        return _.children.items[n.elseStart..n.elseStart + n.elseLen];
    }

    pub fn branchesOf(id: NodeId): []const CondBranch {
        const n = _.nodes.items[id];
        return _.branches.items[n.branchesStart..n.branchesStart + n.branchesLen];
    }

    pub fn branchBody(branch: CondBranch): []const NodeId {
        return _.children.items[branch.bodyStart..branch.bodyStart + branch.bodyLen];
    }

    pub fn armsOf(id: NodeId): []const WhenArm {
        const n = _.nodes.items[id];
        return _.arms.items[n.armsStart..n.armsStart + n.armsLen];
    }

    pub fn armBody(arm: WhenArm): []const NodeId {
        return _.children.items[arm.bodyStart..arm.bodyStart + arm.bodyLen];
    }

    pub fn macroArgsOf(id: NodeId): []const MacroArg {
        const n = _.nodes.items[id];
        return _.macroArgs.items[n.macroArgsStart..n.macroArgsStart + n.macroArgsLen];
    }

    pub fn callArgsOf(id: NodeId): []const ExprId {
        const n = _.nodes.items[id];
        return _.callArgs.items[n.callArgsStart..n.callArgsStart + n.callArgsLen];
    }

    pub fn count(): usize {
        return _.nodes.items.len;
    }
}
