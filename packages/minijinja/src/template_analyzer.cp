// Static template analyzer, linter, and template dependency graph for MiniJinja.
// Extracts blocks, macros, extends/include/import dependencies, filters, tests,
// functions used, and detects circular template inheritance/include cycles.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Span, Result } from "./error.cp";
import { SyntaxConfig, WhitespaceConfig } from "./syntax.cp";
import { AstArena, ExprId, StmtId, NO_NODE, ExprKind, StmtKind } from "./compiler/ast.cp";
import { parseTemplateSource } from "./compiler/parser.cp";
import { isBuiltinFilterName } from "./filters_format.cp";
import { isBuiltinTestName } from "./tests.cp";
import { isBuiltinFunctionName } from "./functions.cp";

/// Severity of a static template lint diagnostic.
pub enum LintSeverity {
    Info,
    Warning,
    Error,
}

/// A single static lint finding produced by `analyzeTemplate`.
pub struct LintDiagnostic {
    severity: LintSeverity = LintSeverity.Warning,
    code: []const u8 = "",
    message: []u8,
    span: Span = Span.zero(),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.message); }
    }
}

/// Owned list of unique strings collected during static template analysis.
pub struct StringSet {
    items: ManagedVec<[]u8>,

    pub static fn init(): StringSet {
        return StringSet{ items: ManagedVec<[]u8>.init(std.heap.page_allocator) };
    }

    pub fn contains(s: []const u8): bool {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (bytesEq(_.items.items[i], s)) return true;
        }
        return false;
    }

    pub fn add(*_, alloc: std.mem.Allocator, s: []const u8)! {
        if (_.contains(s)) return;
        if (_.items.len == 0 && _.items.buf.len == 0) _.items.alloc = alloc;
        const dup = unsafe { alloc.dupe(u8, s) }?;
        _.items.push(dup) catch e => {
            unsafe { alloc.free(dup); }
            return e;
        };
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            unsafe { alloc.free(_.items.items[i]); }
        }
        _.items.deinit();
    }
}

/// Complete static analysis result for a single MiniJinja template.
pub struct TemplateAnalysis {
    blocks_defined: StringSet = StringSet.init(),
    macros_defined: StringSet = StringSet.init(),
    extends_targets: StringSet = StringSet.init(),
    include_targets: StringSet = StringSet.init(),
    import_targets: StringSet = StringSet.init(),
    filters_used: StringSet = StringSet.init(),
    tests_used: StringSet = StringSet.init(),
    functions_used: StringSet = StringSet.init(),
    diagnostics: ManagedVec<LintDiagnostic> = ManagedVec<LintDiagnostic>.init(std.heap.page_allocator),

    pub static fn init(): TemplateAnalysis {
        return TemplateAnalysis{};
    }

    pub fn addDiag(*_, alloc: std.mem.Allocator, sev: LintSeverity, code: []const u8, msg: []const u8, sp: Span)! {
        if (_.diagnostics.len == 0 && _.diagnostics.buf.len == 0) _.diagnostics.alloc = alloc;
        _.diagnostics.push(LintDiagnostic{
            severity: sev,
            code: code,
            message: unsafe { alloc.dupe(u8, msg) }?,
            span: sp,
        })?;
    }

    pub fn warningCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.diagnostics.items.len) : (i += 1) {
            if (_.diagnostics.items[i].severity == LintSeverity.Warning) c += 1;
        }
        return c;
    }

    pub fn errorCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.diagnostics.items.len) : (i += 1) {
            if (_.diagnostics.items[i].severity == LintSeverity.Error) c += 1;
        }
        return c;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.blocks_defined.deinit(alloc);
        _.macros_defined.deinit(alloc);
        _.extends_targets.deinit(alloc);
        _.include_targets.deinit(alloc);
        _.import_targets.deinit(alloc);
        _.filters_used.deinit(alloc);
        _.tests_used.deinit(alloc);
        _.functions_used.deinit(alloc);
        let i: usize = 0;
        while (i < _.diagnostics.items.len) : (i += 1) {
            _.diagnostics.items[i].deinit(alloc);
        }
        _.diagnostics.deinit();
    }
}

/// Parses and statically analyzes a template source string.
pub fn analyzeTemplateSource(
    alloc: std.mem.Allocator,
    source: []const u8,
    syntax: SyntaxConfig,
    ws_config: WhitespaceConfig,
): Result(TemplateAnalysis) {
    const ast_res = parseTemplateSource(alloc, source, syntax, ws_config);
    if (ast_res.isErr()) return Result(TemplateAnalysis){ .Err = ast_res.unwrapErr() };
    let arena = ast_res.unwrap();
    defer arena.deinit(alloc);

    let analysis = TemplateAnalysis.init();
    analyzeStmt(alloc, &arena, arena.root_stmt, *analysis) catch {
        analysis.deinit(alloc);
        return Result(TemplateAnalysis){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(TemplateAnalysis){ .Ok = analysis };
}

fn analyzeStmt(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    stmt_id: StmtId,
    out: *TemplateAnalysis,
)! {
    if (stmt_id == NO_NODE) return;
    const st = arena.getStmt(stmt_id);

    switch (st.kind) {
        .Template => analyzeStmtList(alloc, arena, st.body_start, st.body_len, out)?,
        .EmitRaw, .Continue, .Break => {},
        .EmitExpr, .Do => analyzeExpr(alloc, arena, st.expr, out)?,
        .IfCond => {
            analyzeExpr(alloc, arena, st.expr, out)?;
            analyzeStmtList(alloc, arena, st.body_start, st.body_len, out)?;
            analyzeStmtList(alloc, arena, st.else_start, st.else_len, out)?;
        },
        .ForLoop => {
            analyzeExpr(alloc, arena, st.expr, out)?;
            analyzeExpr(alloc, arena, st.filter_expr, out)?;
            analyzeStmtList(alloc, arena, st.body_start, st.body_len, out)?;
            analyzeStmtList(alloc, arena, st.else_start, st.else_len, out)?;
        },
        .WithBlock => {
            const assigns = arena.getNamedExprsSlice(st.named_start, st.named_len);
            let i: usize = 0;
            while (i < assigns.len) : (i += 1) {
                analyzeExpr(alloc, arena, assigns[i].expr, out)?;
            }
            analyzeStmtList(alloc, arena, st.body_start, st.body_len, out)?;
        },
        .Set => analyzeExpr(alloc, arena, st.expr, out)?,
        .SetBlock => {
            analyzeExpr(alloc, arena, st.filter_expr, out)?;
            analyzeStmtList(alloc, arena, st.body_start, st.body_len, out)?;
        },
        .AutoEscape => {
            analyzeExpr(alloc, arena, st.expr, out)?;
            analyzeStmtList(alloc, arena, st.body_start, st.body_len, out)?;
        },
        .FilterBlock => {
            analyzeExpr(alloc, arena, st.filter_expr, out)?;
            analyzeStmtList(alloc, arena, st.body_start, st.body_len, out)?;
        },
        .Block => {
            if (out.blocks_defined.contains(st.name)) {
                out.addDiag(alloc, LintSeverity.Warning, "W001", "duplicate block definition in template", st.span)?;
            }
            out.blocks_defined.add(alloc, st.name)?;
            analyzeStmtList(alloc, arena, st.body_start, st.body_len, out)?;
        },
        .Extends => {
            if (out.extends_targets.len() > 0) {
                out.addDiag(alloc, LintSeverity.Error, "E001", "multiple {% extends %} statements in template", st.span)?;
            }
            if (st.expr != NO_NODE) {
                const ex = arena.getExpr(st.expr);
                if (ex.kind == ExprKind.Const) {
                    if (s := ex.const_val.asStr()) {
                        out.extends_targets.add(alloc, s)?;
                    }
                }
            }
            analyzeExpr(alloc, arena, st.expr, out)?;
        },
        .Include => {
            if (st.expr != NO_NODE) {
                const ex = arena.getExpr(st.expr);
                if (ex.kind == ExprKind.Const) {
                    if (s := ex.const_val.asStr()) {
                        out.include_targets.add(alloc, s)?;
                    }
                }
            }
            analyzeExpr(alloc, arena, st.expr, out)?;
        },
        .Import, .FromImport => {
            if (st.expr != NO_NODE) {
                const ex = arena.getExpr(st.expr);
                if (ex.kind == ExprKind.Const) {
                    if (s := ex.const_val.asStr()) {
                        out.import_targets.add(alloc, s)?;
                    }
                }
            }
            analyzeExpr(alloc, arena, st.expr, out)?;
        },
        .Macro => {
            out.macros_defined.add(alloc, st.name)?;
            const params = arena.getNamedExprsSlice(st.named_start, st.named_len);
            let i: usize = 0;
            while (i < params.len) : (i += 1) {
                analyzeExpr(alloc, arena, params[i].expr, out)?;
            }
            analyzeStmtList(alloc, arena, st.body_start, st.body_len, out)?;
        },
        .CallBlock => {
            analyzeExpr(alloc, arena, st.expr, out)?;
            analyzeStmtList(alloc, arena, st.body_start, st.body_len, out)?;
        },
    }
}

fn analyzeStmtList(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    start: u32,
    count: u32,
    out: *TemplateAnalysis,
)! {
    const list = arena.getStmtSlice(start, count);
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        analyzeStmt(alloc, arena, list[i], out)?;
    }
}

fn analyzeExpr(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    expr_id: ExprId,
    out: *TemplateAnalysis,
)! {
    if (expr_id == NO_NODE) return;
    const ex = arena.getExpr(expr_id);
    switch (ex.kind) {
        .Const, .Var => {},
        .UnaryOp => analyzeExpr(alloc, arena, ex.lhs, out)?,
        .BinOp => {
            analyzeExpr(alloc, arena, ex.lhs, out)?;
            analyzeExpr(alloc, arena, ex.rhs, out)?;
        },
        .IfExpr => {
            analyzeExpr(alloc, arena, ex.lhs, out)?;
            analyzeExpr(alloc, arena, ex.rhs, out)?;
            analyzeExpr(alloc, arena, ex.third, out)?;
        },
        .Filter => {
            out.filters_used.add(alloc, ex.name)?;
            if (!isBuiltinFilterName(ex.name)) {
                out.addDiag(alloc, LintSeverity.Info, "I001", "non-builtin filter referenced", ex.span)?;
            }
            analyzeExpr(alloc, arena, ex.lhs, out)?;
            const args = arena.getCallArgsSlice(ex.args_start, ex.args_len);
            let i: usize = 0;
            while (i < args.len) : (i += 1) {
                analyzeExpr(alloc, arena, args[i].expr, out)?;
            }
        },
        .Test => {
            out.tests_used.add(alloc, ex.name)?;
            if (!isBuiltinTestName(ex.name)) {
                out.addDiag(alloc, LintSeverity.Info, "I002", "non-builtin test referenced", ex.span)?;
            }
            analyzeExpr(alloc, arena, ex.lhs, out)?;
            const args = arena.getCallArgsSlice(ex.args_start, ex.args_len);
            let i: usize = 0;
            while (i < args.len) : (i += 1) {
                analyzeExpr(alloc, arena, args[i].expr, out)?;
            }
        },
        .GetAttr => analyzeExpr(alloc, arena, ex.lhs, out)?,
        .GetItem => {
            analyzeExpr(alloc, arena, ex.lhs, out)?;
            analyzeExpr(alloc, arena, ex.rhs, out)?;
        },
        .Slice => {
            analyzeExpr(alloc, arena, ex.lhs, out)?;
            analyzeExpr(alloc, arena, ex.rhs, out)?;
            analyzeExpr(alloc, arena, ex.third, out)?;
            analyzeExpr(alloc, arena, ex.fourth, out)?;
        },
        .Call => {
            if (ex.lhs != NO_NODE) {
                const callee = arena.getExpr(ex.lhs);
                if (callee.kind == ExprKind.Var) {
                    out.functions_used.add(alloc, callee.name)?;
                    if (!isBuiltinFunctionName(callee.name) &&
                        !bytesEq(callee.name, "super") &&
                        !bytesEq(callee.name, "caller"))
                    {
                        out.addDiag(alloc, LintSeverity.Info, "I003", "non-builtin function or macro called", ex.span)?;
                    }
                }
            }
            analyzeExpr(alloc, arena, ex.lhs, out)?;
            const args = arena.getCallArgsSlice(ex.args_start, ex.args_len);
            let i: usize = 0;
            while (i < args.len) : (i += 1) {
                analyzeExpr(alloc, arena, args[i].expr, out)?;
            }
        },
        .List => {
            const items = arena.getExprSlice(ex.items_start, ex.items_len);
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                analyzeExpr(alloc, arena, items[i], out)?;
            }
        },
        .Map, .Kwargs => {
            const pairs = arena.getExprPairsSlice(ex.pairs_start, ex.pairs_len);
            let i: usize = 0;
            while (i < pairs.len) : (i += 1) {
                analyzeExpr(alloc, arena, pairs[i].key, out)?;
                analyzeExpr(alloc, arena, pairs[i].val, out)?;
            }
        },
    }
}

/// Directed edge representing a template dependency (`from` depends on `to`).
pub struct DepEdge {
    from: []u8,
    to: []u8,
}

/// Template dependency graph supporting cycle detection across `extends`/`include`/`import`.
pub struct TemplateDepGraph {
    nodes: StringSet = StringSet.init(),
    edges: ManagedVec<DepEdge> = ManagedVec<DepEdge>.init(std.heap.page_allocator),

    pub static fn init(): TemplateDepGraph {
        return TemplateDepGraph{};
    }

    pub fn addDependency(*_, alloc: std.mem.Allocator, from_tpl: []const u8, to_tpl: []const u8)! {
        _.nodes.add(alloc, from_tpl)?;
        _.nodes.add(alloc, to_tpl)?;
        const f_copy = unsafe { alloc.dupe(u8, from_tpl) }?;
        errdefer { unsafe { alloc.free(f_copy); } }
        const t_copy = unsafe { alloc.dupe(u8, to_tpl) }?;
        errdefer { unsafe { alloc.free(t_copy); } }
        if (_.edges.len == 0 && _.edges.buf.len == 0) _.edges.alloc = alloc;
        _.edges.push(DepEdge{ from: f_copy, to: t_copy })?;
    }

    /// Detects whether the template dependency graph contains any cycle using 3-color DFS.
    pub fn hasCycle(alloc: std.mem.Allocator): bool! {
        const n = _.nodes.len();
        if (n == 0) return false;
        // 0 = unvisited, 1 = visiting, 2 = done
        let color = unsafe { alloc.alloc(u8, n) }?;
        defer { unsafe { alloc.free(color); } }
        @memset(color, 0);

        let i: usize = 0;
        while (i < n) : (i += 1) {
            if (color[i] == 0) {
                if (_.dfsHasCycle(i, color)) return true;
            }
        }
        return false;
    }

    fn nodeIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.nodes.items.items.len) : (i += 1) {
            if (bytesEq(_.nodes.items.items[i], name)) return i;
        }
        return null;
    }

    fn dfsHasCycle(u: usize, color: []u8): bool {
        color[u] = 1;
        const u_name = _.nodes.items.items[u];
        let e: usize = 0;
        while (e < _.edges.items.len) : (e += 1) {
            if (bytesEq(_.edges.items[e].from, u_name)) {
                if (v := _.nodeIndex(_.edges.items[e].to)) {
                    if (color[v] == 1) return true;
                    if (color[v] == 0 && _.dfsHasCycle(v, color)) return true;
                }
            }
        }
        color[u] = 2;
        return false;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.nodes.deinit(alloc);
        let i: usize = 0;
        while (i < _.edges.items.len) : (i += 1) {
            unsafe { alloc.free(_.edges.items[i].from); }
            unsafe { alloc.free(_.edges.items[i].to); }
        }
        _.edges.deinit();
    }
}
