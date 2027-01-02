// Template security sandbox & policy validator for MiniJinja.
// Enforces attribute access restrictions (e.g. blocking dunder `__*` / private `_*` names),
// filter/test/function allowlists, tag restrictions (`extends`, `include`, `import`),
// and static resource budgets (max AST nodes, max nesting depth, max fuel).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Span, Result } from "./error.cp";
import { SyntaxConfig, WhitespaceConfig } from "./syntax.cp";
import { startsWith } from "./utils.cp";
import { AstArena, ExprId, StmtId, NO_NODE, ExprKind, StmtKind } from "./compiler/ast.cp";
import { parseTemplateSource } from "./compiler/parser.cp";

/// Controls which attribute names are permitted in template `obj.attr` lookups.
pub enum AttributePolicy {
    /// Allow all attribute names.
    AllowAll,
    /// Block double-underscore attributes (`__class__`, `__globals__`, etc.).
    BlockDunder,
    /// Block all attributes starting with `_` (both private and dunder).
    BlockLeadingUnderscore,
}

/// Category of a sandbox policy violation detected during static validation.
pub enum ViolationKind {
    BlockedAttribute,
    DisallowedFilter,
    DisallowedTest,
    DisallowedFunction,
    DisallowedExtends,
    DisallowedInclude,
    DisallowedImport,
    DisallowedMacro,
    DisallowedAutoEscapeOff,
    MaxNodesExceeded,
    MaxDepthExceeded,
}

/// A single sandbox violation finding.
pub struct SandboxViolation {
    kind: ViolationKind,
    detail: []u8,
    span: Span = Span.zero(),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.detail); }
    }
}

/// Security sandbox policy for validating untrusted user-supplied MiniJinja templates.
pub struct SandboxPolicy {
    attribute_policy: AttributePolicy = AttributePolicy.BlockDunder,
    allow_extends: bool = false,
    allow_include: bool = false,
    allow_import: bool = false,
    allow_macros: bool = true,
    allow_autoescape_override: bool = false,
    max_ast_nodes: usize = 5000,
    max_nesting_depth: usize = 32,
    recommended_fuel: u64 = 50000,
    allowed_filters: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    allowed_tests: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    allowed_functions: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    /// When false, any filter/test/function is allowed unless explicitly listed in allowlist.
    strict_filter_allowlist: bool = false,
    strict_test_allowlist: bool = false,
    strict_function_allowlist: bool = false,

    /// Returns a strict default sandbox policy suitable for untrusted user templates.
    pub static fn strict(): SandboxPolicy {
        return SandboxPolicy{
            attribute_policy: AttributePolicy.BlockLeadingUnderscore,
            allow_extends: false,
            allow_include: false,
            allow_import: false,
            allow_macros: true,
            allow_autoescape_override: false,
            max_ast_nodes: 2000,
            max_nesting_depth: 16,
            recommended_fuel: 20000,
        };
    }

    /// Returns a relaxed policy that still blocks dunder attributes and bounds AST size.
    pub static fn standard(): SandboxPolicy {
        return SandboxPolicy{
            attribute_policy: AttributePolicy.BlockDunder,
            allow_extends: true,
            allow_include: true,
            allow_import: true,
            allow_macros: true,
            allow_autoescape_override: true,
            max_ast_nodes: 10000,
            max_nesting_depth: 64,
            recommended_fuel: 100000,
        };
    }

    pub fn allowFilter(*_, alloc: std.mem.Allocator, name: []const u8)! {
        _.strict_filter_allowlist = true;
        if (_.allowed_filters.len == 0 && _.allowed_filters.buf.len == 0) _.allowed_filters.alloc = alloc;
        _.allowed_filters.push(unsafe { alloc.dupe(u8, name) }?)?;
    }

    pub fn allowTest(*_, alloc: std.mem.Allocator, name: []const u8)! {
        _.strict_test_allowlist = true;
        if (_.allowed_tests.len == 0 && _.allowed_tests.buf.len == 0) _.allowed_tests.alloc = alloc;
        _.allowed_tests.push(unsafe { alloc.dupe(u8, name) }?)?;
    }

    pub fn allowFunction(*_, alloc: std.mem.Allocator, name: []const u8)! {
        _.strict_function_allowlist = true;
        if (_.allowed_functions.len == 0 && _.allowed_functions.buf.len == 0) _.allowed_functions.alloc = alloc;
        _.allowed_functions.push(unsafe { alloc.dupe(u8, name) }?)?;
    }

    pub fn isAttributeAllowed(attr_name: []const u8): bool {
        switch (_.attribute_policy) {
            .AllowAll => return true,
            .BlockDunder => return !startsWith(attr_name, "__"),
            .BlockLeadingUnderscore => return attr_name.len == 0 || attr_name[0] != '_',
        }
    }

    pub fn isFilterAllowed(name: []const u8): bool {
        if (!_.strict_filter_allowlist) return true;
        return sliceContains(_.allowed_filters.items, name);
    }

    pub fn isTestAllowed(name: []const u8): bool {
        if (!_.strict_test_allowlist) return true;
        return sliceContains(_.allowed_tests.items, name);
    }

    pub fn isFunctionAllowed(name: []const u8): bool {
        if (!_.strict_function_allowlist) return true;
        return sliceContains(_.allowed_functions.items, name);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.allowed_filters.items.len) : (i += 1) unsafe { alloc.free(_.allowed_filters.items[i]); }
        _.allowed_filters.deinit();
        let j: usize = 0;
        while (j < _.allowed_tests.items.len) : (j += 1) unsafe { alloc.free(_.allowed_tests.items[j]); }
        _.allowed_tests.deinit();
        let k: usize = 0;
        while (k < _.allowed_functions.items.len) : (k += 1) unsafe { alloc.free(_.allowed_functions.items[k]); }
        _.allowed_functions.deinit();
    }
}

fn sliceContains(list: []const []u8, target: []const u8): bool {
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        if (bytesEq(list[i], target)) return true;
    }
    return false;
}

/// Collection of sandbox validation violations.
pub struct SandboxReport {
    violations: ManagedVec<SandboxViolation>,

    pub static fn init(): SandboxReport {
        return SandboxReport{ violations: ManagedVec<SandboxViolation>.init(std.heap.page_allocator) };
    }

    pub static fn initAlloc(alloc: std.mem.Allocator): SandboxReport {
        return SandboxReport{ violations: ManagedVec<SandboxViolation>.init(alloc) };
    }

    pub fn isSafe(): bool {
        return _.violations.items.len == 0;
    }

    pub fn count(): usize {
        return _.violations.items.len;
    }

    pub fn add(*_, alloc: std.mem.Allocator, kind: ViolationKind, msg: []const u8, sp: Span)! {
        if (_.violations.len == 0 && _.violations.buf.len == 0) _.violations.alloc = alloc;
        _.violations.push(SandboxViolation{
            kind: kind,
            detail: unsafe { alloc.dupe(u8, msg) }?,
            span: sp,
        })?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.violations.items.len) : (i += 1) {
            _.violations.items[i].deinit(alloc);
        }
        _.violations.deinit();
    }
}

/// Parses and validates a template against `policy`, returning all policy violations found.
pub fn validateTemplateSafety(
    alloc: std.mem.Allocator,
    source: []const u8,
    policy: *const SandboxPolicy,
    syntax: SyntaxConfig,
    ws_config: WhitespaceConfig,
): Result(SandboxReport) {
    const ast_res = parseTemplateSource(alloc, source, syntax, ws_config);
    if (ast_res.isErr()) return Result(SandboxReport){ .Err = ast_res.unwrapErr() };
    let arena = ast_res.unwrap();
    defer arena.deinit(alloc);

    let report = SandboxReport.initAlloc(alloc);
    const total_nodes = arena.stmts.items.len + arena.exprs.items.len;
    if (total_nodes > policy.max_ast_nodes) {
        report.add(alloc, ViolationKind.MaxNodesExceeded, "template exceeds maximum AST node budget", Span.zero()) catch {
            report.deinit(alloc);
            return Result(SandboxReport){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
    }

    checkStmtSafety(alloc, &arena, arena.root_stmt, policy, *report, 0) catch {
        report.deinit(alloc);
        return Result(SandboxReport){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    };
    return Result(SandboxReport){ .Ok = report };
}

fn checkStmtSafety(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    stmt_id: StmtId,
    policy: *const SandboxPolicy,
    report: *SandboxReport,
    depth: usize,
)! {
    if (stmt_id == NO_NODE) return;
    if (depth > policy.max_nesting_depth) {
        report.add(alloc, ViolationKind.MaxDepthExceeded, "template nesting depth exceeds sandbox limit", arena.getStmt(stmt_id).span)?;
        return;
    }
    const st = arena.getStmt(stmt_id);
    switch (st.kind) {
        .Template => checkStmtListSafety(alloc, arena, st.body_start, st.body_len, policy, report, depth + 1)?,
        .EmitRaw, .Continue, .Break => {},
        .EmitExpr, .Do => checkExprSafety(alloc, arena, st.expr, policy, report, depth + 1)?,
        .IfCond => {
            checkExprSafety(alloc, arena, st.expr, policy, report, depth + 1)?;
            checkStmtListSafety(alloc, arena, st.body_start, st.body_len, policy, report, depth + 1)?;
            checkStmtListSafety(alloc, arena, st.else_start, st.else_len, policy, report, depth + 1)?;
        },
        .ForLoop => {
            checkExprSafety(alloc, arena, st.expr, policy, report, depth + 1)?;
            checkExprSafety(alloc, arena, st.filter_expr, policy, report, depth + 1)?;
            checkStmtListSafety(alloc, arena, st.body_start, st.body_len, policy, report, depth + 1)?;
            checkStmtListSafety(alloc, arena, st.else_start, st.else_len, policy, report, depth + 1)?;
        },
        .WithBlock => {
            const assigns = arena.getNamedExprsSlice(st.named_start, st.named_len);
            let i: usize = 0;
            while (i < assigns.len) : (i += 1) {
                checkExprSafety(alloc, arena, assigns[i].expr, policy, report, depth + 1)?;
            }
            checkStmtListSafety(alloc, arena, st.body_start, st.body_len, policy, report, depth + 1)?;
        },
        .Set => checkExprSafety(alloc, arena, st.expr, policy, report, depth + 1)?,
        .SetBlock => {
            checkExprSafety(alloc, arena, st.filter_expr, policy, report, depth + 1)?;
            checkStmtListSafety(alloc, arena, st.body_start, st.body_len, policy, report, depth + 1)?;
        },
        .AutoEscape => {
            if (!policy.allow_autoescape_override) {
                report.add(alloc, ViolationKind.DisallowedAutoEscapeOff, "{% autoescape %} override is disallowed by sandbox", st.span)?;
            }
            checkExprSafety(alloc, arena, st.expr, policy, report, depth + 1)?;
            checkStmtListSafety(alloc, arena, st.body_start, st.body_len, policy, report, depth + 1)?;
        },
        .FilterBlock => {
            checkExprSafety(alloc, arena, st.filter_expr, policy, report, depth + 1)?;
            checkStmtListSafety(alloc, arena, st.body_start, st.body_len, policy, report, depth + 1)?;
        },
        .Block => checkStmtListSafety(alloc, arena, st.body_start, st.body_len, policy, report, depth + 1)?,
        .Extends => {
            if (!policy.allow_extends) {
                report.add(alloc, ViolationKind.DisallowedExtends, "{% extends %} is disallowed by sandbox", st.span)?;
            }
            checkExprSafety(alloc, arena, st.expr, policy, report, depth + 1)?;
        },
        .Include => {
            if (!policy.allow_include) {
                report.add(alloc, ViolationKind.DisallowedInclude, "{% include %} is disallowed by sandbox", st.span)?;
            }
            checkExprSafety(alloc, arena, st.expr, policy, report, depth + 1)?;
        },
        .Import, .FromImport => {
            if (!policy.allow_import) {
                report.add(alloc, ViolationKind.DisallowedImport, "{% import %} is disallowed by sandbox", st.span)?;
            }
            checkExprSafety(alloc, arena, st.expr, policy, report, depth + 1)?;
        },
        .Macro => {
            if (!policy.allow_macros) {
                report.add(alloc, ViolationKind.DisallowedMacro, "{% macro %} is disallowed by sandbox", st.span)?;
            }
            checkStmtListSafety(alloc, arena, st.body_start, st.body_len, policy, report, depth + 1)?;
        },
        .CallBlock => {
            checkExprSafety(alloc, arena, st.expr, policy, report, depth + 1)?;
            checkStmtListSafety(alloc, arena, st.body_start, st.body_len, policy, report, depth + 1)?;
        },
    }
}

fn checkStmtListSafety(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    start: u32,
    count: u32,
    policy: *const SandboxPolicy,
    report: *SandboxReport,
    depth: usize,
)! {
    const list = arena.getStmtSlice(start, count);
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        checkStmtSafety(alloc, arena, list[i], policy, report, depth)?;
    }
}

fn checkExprSafety(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    expr_id: ExprId,
    policy: *const SandboxPolicy,
    report: *SandboxReport,
    depth: usize,
)! {
    if (expr_id == NO_NODE) return;
    if (depth > policy.max_nesting_depth) {
        report.add(alloc, ViolationKind.MaxDepthExceeded, "expression nesting depth exceeds sandbox limit", arena.getExpr(expr_id).span)?;
        return;
    }
    const ex = arena.getExpr(expr_id);
    switch (ex.kind) {
        .Const, .Var => {},
        .UnaryOp => checkExprSafety(alloc, arena, ex.lhs, policy, report, depth + 1)?,
        .BinOp => {
            checkExprSafety(alloc, arena, ex.lhs, policy, report, depth + 1)?;
            checkExprSafety(alloc, arena, ex.rhs, policy, report, depth + 1)?;
        },
        .IfExpr => {
            checkExprSafety(alloc, arena, ex.lhs, policy, report, depth + 1)?;
            checkExprSafety(alloc, arena, ex.rhs, policy, report, depth + 1)?;
            checkExprSafety(alloc, arena, ex.third, policy, report, depth + 1)?;
        },
        .Filter => {
            if (!policy.isFilterAllowed(ex.name)) {
                report.add(alloc, ViolationKind.DisallowedFilter, ex.name, ex.span)?;
            }
            checkExprSafety(alloc, arena, ex.lhs, policy, report, depth + 1)?;
            const args = arena.getCallArgsSlice(ex.args_start, ex.args_len);
            let i: usize = 0;
            while (i < args.len) : (i += 1) checkExprSafety(alloc, arena, args[i].expr, policy, report, depth + 1)?;
        },
        .Test => {
            if (!policy.isTestAllowed(ex.name)) {
                report.add(alloc, ViolationKind.DisallowedTest, ex.name, ex.span)?;
            }
            checkExprSafety(alloc, arena, ex.lhs, policy, report, depth + 1)?;
            const args = arena.getCallArgsSlice(ex.args_start, ex.args_len);
            let i: usize = 0;
            while (i < args.len) : (i += 1) checkExprSafety(alloc, arena, args[i].expr, policy, report, depth + 1)?;
        },
        .GetAttr => {
            if (!policy.isAttributeAllowed(ex.name)) {
                report.add(alloc, ViolationKind.BlockedAttribute, ex.name, ex.span)?;
            }
            checkExprSafety(alloc, arena, ex.lhs, policy, report, depth + 1)?;
        },
        .GetItem => {
            checkExprSafety(alloc, arena, ex.lhs, policy, report, depth + 1)?;
            checkExprSafety(alloc, arena, ex.rhs, policy, report, depth + 1)?;
        },
        .Slice => {
            checkExprSafety(alloc, arena, ex.lhs, policy, report, depth + 1)?;
            checkExprSafety(alloc, arena, ex.rhs, policy, report, depth + 1)?;
            checkExprSafety(alloc, arena, ex.third, policy, report, depth + 1)?;
            checkExprSafety(alloc, arena, ex.fourth, policy, report, depth + 1)?;
        },
        .Call => {
            if (ex.lhs != NO_NODE) {
                const callee = arena.getExpr(ex.lhs);
                if (callee.kind == ExprKind.Var && !policy.isFunctionAllowed(callee.name)) {
                    report.add(alloc, ViolationKind.DisallowedFunction, callee.name, ex.span)?;
                }
            }
            checkExprSafety(alloc, arena, ex.lhs, policy, report, depth + 1)?;
            const args = arena.getCallArgsSlice(ex.args_start, ex.args_len);
            let i: usize = 0;
            while (i < args.len) : (i += 1) checkExprSafety(alloc, arena, args[i].expr, policy, report, depth + 1)?;
        },
        .List => {
            const items = arena.getExprSlice(ex.items_start, ex.items_len);
            let i: usize = 0;
            while (i < items.len) : (i += 1) checkExprSafety(alloc, arena, items[i], policy, report, depth + 1)?;
        },
        .Map, .Kwargs => {
            const pairs = arena.getExprPairsSlice(ex.pairs_start, ex.pairs_len);
            let i: usize = 0;
            while (i < pairs.len) : (i += 1) {
                checkExprSafety(alloc, arena, pairs[i].key, policy, report, depth + 1)?;
                checkExprSafety(alloc, arena, pairs[i].val, policy, report, depth + 1)?;
            }
        },
    }
}
