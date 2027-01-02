// Abstract Syntax Tree (AST) nodes and arena storage for MiniJinja.
// Ported from `minijinja@3.1.0/src/compiler/ast.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Span } from "../error.cp";
import { Value } from "../value/value_core.cp";

/// Sentinel index representing an absent AST node.
pub const NO_NODE: u32 = 0xFFFFFFFF;

/// Index into `AstArena.exprs`.
pub type ExprId = u32;
/// Index into `AstArena.stmts`.
pub type StmtId = u32;

/// Unary operator kinds (`not`, `-`).
pub enum UnaryOpKind {
    Not,
    Neg,
}

/// Binary operator kinds matching Jinja2/MiniJinja semantics.
pub enum BinOpKind {
    Eq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
    ScAnd,
    ScOr,
    Add,
    Sub,
    Mul,
    Div,
    FloorDiv,
    Rem,
    Pow,
    Concat,
    In,
}

/// Discriminant for all Jinja2/MiniJinja expression AST nodes.
pub enum ExprKind {
    Var,
    Const,
    UnaryOp,
    BinOp,
    IfExpr,
    Filter,
    Test,
    GetAttr,
    GetItem,
    Slice,
    Call,
    List,
    Map,
    Kwargs,
}

/// A single argument in a function/filter/test/macro call.
pub struct CallArg {
    /// Keyword name if this is a keyword argument (`key=val`), or `null` for positional.
    kw_name: ([]const u8)? = null,
    /// Expression evaluating the argument value.
    expr: ExprId = NO_NODE,
    /// True if `*args` or `**kwargs` (not standard in MiniJinja core, reserved).
    is_kwarg: bool = false,
}

/// Key-value pair in a map literal `{k: v}` or `{% with k = v %}`.
pub struct ExprPair {
    key: ExprId = NO_NODE,
    val: ExprId = NO_NODE,
}

/// Named key-expression pair (used in `with`, `kwargs`, `macro` defaults, `from import`).
pub struct NamedExpr {
    name: []const u8 = "",
    alias: ([]const u8)? = null,
    expr: ExprId = NO_NODE,
}

/// Expression AST node stored inside `AstArena.exprs`.
pub struct ExprNode {
    kind: ExprKind = ExprKind.Const,
    span: Span = Span.zero(),
    /// Variable name, attribute name, filter name, or test name.
    name: []const u8 = "",
    /// Constant literal value (for `ExprKind.Const`).
    const_val: Value = Value.none(),
    /// Unary operator kind (for `ExprKind.UnaryOp`).
    unary_op: UnaryOpKind = UnaryOpKind.Not,
    /// Binary operator kind (for `ExprKind.BinOp`).
    bin_op: BinOpKind = BinOpKind.Add,
    /// Primary child expression (operand, lhs, test_expr, target, callee, filter input).
    lhs: ExprId = NO_NODE,
    /// Secondary child expression (rhs, true_expr, subscript, slice start).
    rhs: ExprId = NO_NODE,
    /// Tertiary child expression (false_expr, slice stop).
    third: ExprId = NO_NODE,
    /// Fourth child expression (slice step).
    fourth: ExprId = NO_NODE,
    /// Slice range `[args_start .. args_start + args_len]` into `AstArena.call_args`.
    args_start: u32 = 0,
    args_len: u32 = 0,
    /// Slice range `[items_start .. items_start + items_len]` into `AstArena.expr_ids`.
    items_start: u32 = 0,
    items_len: u32 = 0,
    /// Slice range `[pairs_start .. pairs_start + pairs_len]` into `AstArena.expr_pairs`.
    pairs_start: u32 = 0,
    pairs_len: u32 = 0,
}

/// Discriminant for all Jinja2/MiniJinja statement AST nodes.
pub enum StmtKind {
    Template,
    EmitExpr,
    EmitRaw,
    ForLoop,
    IfCond,
    WithBlock,
    Set,
    SetBlock,
    AutoEscape,
    FilterBlock,
    Block,
    Extends,
    Include,
    Import,
    FromImport,
    Macro,
    CallBlock,
    Do,
    Continue,
    Break,
}

/// Statement AST node stored inside `AstArena.stmts`.
pub struct StmtNode {
    kind: StmtKind = StmtKind.EmitRaw,
    span: Span = Span.zero(),
    /// Raw text (for `EmitRaw`), block name, macro name, filter name, or import alias.
    name: []const u8 = "",
    /// Primary expression (`EmitExpr`, `IfCond.expr`, `ForLoop.iter`, `Set.expr`, `Extends.name`, `Include.name`, `Import.expr`, `AutoEscape.enabled`, `Do.call`, `CallBlock.call`).
    expr: ExprId = NO_NODE,
    /// Secondary expression (`ForLoop.target`, `Set.target`, `SetBlock.target`, `FilterBlock.filter`, `ForLoop.filter_expr` -> use `third_expr`).
    target: ExprId = NO_NODE,
    /// Optional filter expression on `{% for x in seq if cond %}` or `SetBlock.filter`.
    filter_expr: ExprId = NO_NODE,
    /// Main body statements range `[body_start .. body_start + body_len]` in `AstArena.stmt_ids`.
    body_start: u32 = 0,
    body_len: u32 = 0,
    /// Secondary body statements (`IfCond.false_body`, `ForLoop.else_body`) in `AstArena.stmt_ids`.
    else_start: u32 = 0,
    else_len: u32 = 0,
    /// Named assignments/imports/macro args range in `AstArena.named_exprs`.
    named_start: u32 = 0,
    named_len: u32 = 0,
    /// Boolean flags: `recursive` (`ForLoop`), `ignore_missing` (`Include`), `required` (`Block`).
    flag_a: bool = false,
    /// Boolean flags: `scoped` (`Block`), `with_context` (`Include`).
    flag_b: bool = false,
}

/// Arena owning all AST nodes, child lists, and constant `Value`s for a parsed template.
pub struct AstArena {
    exprs: ManagedVec<ExprNode>,
    stmts: ManagedVec<StmtNode>,
    expr_ids: ManagedVec<ExprId>,
    stmt_ids: ManagedVec<StmtId>,
    call_args: ManagedVec<CallArg>,
    expr_pairs: ManagedVec<ExprPair>,
    named_exprs: ManagedVec<NamedExpr>,
    owned_strings: ManagedVec<[]u8>,
    root_stmt: StmtId = NO_NODE,
    root_expr: ExprId = NO_NODE,

    pub static fn init(): AstArena {
        return AstArena.initAlloc(std.heap.page_allocator);
    }

    pub static fn initAlloc(alloc: std.mem.Allocator): AstArena {
        return AstArena{
            exprs: ManagedVec<ExprNode>.init(alloc),
            stmts: ManagedVec<StmtNode>.init(alloc),
            expr_ids: ManagedVec<ExprId>.init(alloc),
            stmt_ids: ManagedVec<StmtId>.init(alloc),
            call_args: ManagedVec<CallArg>.init(alloc),
            expr_pairs: ManagedVec<ExprPair>.init(alloc),
            named_exprs: ManagedVec<NamedExpr>.init(alloc),
            owned_strings: ManagedVec<[]u8>.init(alloc),
        };
    }

    /// Interns an owned string inside the arena so AST nodes can reference it safely.
    pub fn dupeStr(*_, alloc: std.mem.Allocator, s: []const u8): ([]const u8)! {
        const copy = unsafe { alloc.dupe(u8, s) }?;
        if (_.owned_strings.buf.len == 0) _.owned_strings.alloc = alloc;
        _.owned_strings.push(copy) catch e => {
            unsafe { alloc.free(copy); }
            return e;
        };
        return copy;
    }

    pub fn addExpr(*_, alloc: std.mem.Allocator, node: ExprNode): ExprId! {
        const id: ExprId = u32(_.exprs.items.len);
        if (_.exprs.buf.len == 0) _.exprs.alloc = alloc;
        _.exprs.push(node)?;
        return id;
    }

    pub fn addStmt(*_, alloc: std.mem.Allocator, node: StmtNode): StmtId! {
        const id: StmtId = u32(_.stmts.items.len);
        if (_.stmts.buf.len == 0) _.stmts.alloc = alloc;
        _.stmts.push(node)?;
        return id;
    }

    pub fn addExprIds(*_, alloc: std.mem.Allocator, ids: []const ExprId): [2]u32! {
        const start: u32 = u32(_.expr_ids.items.len);
        if (_.expr_ids.buf.len == 0) _.expr_ids.alloc = alloc;
        _.expr_ids.appendSlice(ids)?;
        const out: [2]u32 = [start, u32(ids.len)];
        return out;
    }

    pub fn addStmtIds(*_, alloc: std.mem.Allocator, ids: []const StmtId): [2]u32! {
        const start: u32 = u32(_.stmt_ids.items.len);
        if (_.stmt_ids.buf.len == 0) _.stmt_ids.alloc = alloc;
        _.stmt_ids.appendSlice(ids)?;
        const out: [2]u32 = [start, u32(ids.len)];
        return out;
    }

    pub fn addCallArgs(*_, alloc: std.mem.Allocator, args: []const CallArg): [2]u32! {
        const start: u32 = u32(_.call_args.items.len);
        if (_.call_args.buf.len == 0) _.call_args.alloc = alloc;
        _.call_args.appendSlice(args)?;
        const out: [2]u32 = [start, u32(args.len)];
        return out;
    }

    pub fn addExprPairs(*_, alloc: std.mem.Allocator, pairs: []const ExprPair): [2]u32! {
        const start: u32 = u32(_.expr_pairs.items.len);
        if (_.expr_pairs.buf.len == 0) _.expr_pairs.alloc = alloc;
        _.expr_pairs.appendSlice(pairs)?;
        const out: [2]u32 = [start, u32(pairs.len)];
        return out;
    }

    pub fn addNamedExprs(*_, alloc: std.mem.Allocator, list: []const NamedExpr): [2]u32! {
        const start: u32 = u32(_.named_exprs.items.len);
        if (_.named_exprs.buf.len == 0) _.named_exprs.alloc = alloc;
        _.named_exprs.appendSlice(list)?;
        const out: [2]u32 = [start, u32(list.len)];
        return out;
    }

    pub fn getExpr(id: ExprId): ExprNode {
        return _.exprs.items[usize(id)];
    }

    pub fn getStmt(id: StmtId): StmtNode {
        return _.stmts.items[usize(id)];
    }

    pub fn getExprSlice(start: u32, count: u32): []const ExprId {
        if (count == 0) return &.{};
        return _.expr_ids.items[usize(start) .. usize(start + count)];
    }

    pub fn getStmtSlice(start: u32, count: u32): []const StmtId {
        if (count == 0) return &.{};
        return _.stmt_ids.items[usize(start) .. usize(start + count)];
    }

    pub fn getCallArgsSlice(start: u32, count: u32): []const CallArg {
        if (count == 0) return &.{};
        return _.call_args.items[usize(start) .. usize(start + count)];
    }

    pub fn getExprPairsSlice(start: u32, count: u32): []const ExprPair {
        if (count == 0) return &.{};
        return _.expr_pairs.items[usize(start) .. usize(start + count)];
    }

    pub fn getNamedExprsSlice(start: u32, count: u32): []const NamedExpr {
        if (count == 0) return &.{};
        return _.named_exprs.items[usize(start) .. usize(start + count)];
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.exprs.items.len) : (i += 1) {
            _.exprs.items[i].const_val.deinit(alloc);
        }
        _.exprs.deinit();
        _.stmts.deinit();
        _.expr_ids.deinit();
        _.stmt_ids.deinit();
        _.call_args.deinit();
        _.expr_pairs.deinit();
        _.named_exprs.deinit();
        let j: usize = 0;
        while (j < _.owned_strings.items.len) : (j += 1) {
            unsafe { alloc.free(_.owned_strings.items[j]); }
        }
        _.owned_strings.deinit();
    }
}
