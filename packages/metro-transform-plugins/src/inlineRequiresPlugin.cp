// Inline requires plugin (port of inline-requires-plugin.js).
// Transforms top-level `var foo = require("bar")`, `var { a, b } = require("bar")`, and
// `var a = require("bar").a` into lazily evaluated inlined require calls at reference sites,
// with optional call memoization and exclusion rules.

const std = @import("std");
import {
    ConstValue,
    ValueKind,
    Expr,
    ExprKind,
    Stmt,
    StmtKind,
    Program,
    DestructProp,
    isValidIdentifier,
    allocExpr,
    allocStmt,
    makeIdentifier,
    makeStringLiteral,
    makeMember,
    cloneExpr,
} from "./ast.cp";

pub struct IgnoredMemberEntry {
    pub module_name: []const u8 = "";
    pub member_name: []const u8 = "";
}

pub struct InlineRequiresOptions {
    pub ignored_requires: []const []const u8 = &.{};
    pub inlineable_calls: []const []const u8 = &.{};
    pub non_memoized_modules: []const []const u8 = &.{};
    pub ignored_member_expressions: []const IgnoredMemberEntry = &.{};
    pub memoize_calls: bool = false;
}

pub struct InlineRequiresStats {
    pub declarations_inlined: usize = 0;
    pub destructured_inlined: usize = 0;
    pub member_inlined: usize = 0;
    pub references_replaced: usize = 0;
    pub memo_vars_created: usize = 0;
}

struct InlineableRequire {
    stmt_idx: usize = 0;
    var_name: []const u8 = "";
    module_name: []const u8 = "";
    require_fn_name: []const u8 = "";
    init_expr: *Expr = undefined;
    is_destructured: bool = false;
    destruct_props: []DestructProp = &.{};
    member_key: ([]const u8)? = null;
}

fn strInSlice(slice: []const []const u8, needle: []const u8): bool {
    for (s of slice) {
        if (std.mem.eql(u8, s, needle)) return true;
    }
    return false;
}

fn isExcludedMember(opts: InlineRequiresOptions, module_name: []const u8, key: []const u8): bool {
    for (entry of opts.ignored_member_expressions) {
        if (std.mem.eql(u8, entry.module_name, module_name) and std.mem.eql(u8, entry.member_name, key)) {
            return true;
        }
    }
    return false;
}

fn isInlineableCall(expr: *const Expr, opts: InlineRequiresOptions): struct { fn_name: []const u8, module_name: []const u8 }? {
    if (expr.kind != ExprKind.Call) return null;
    const callee = expr.callee orelse return null;
    if (callee.kind != ExprKind.Identifier) return null;
    if (!strInSlice(opts.inlineable_calls, callee.name) and !std.mem.eql(u8, callee.name, "require")) {
        return null;
    }
    if (expr.args.len == 0) return null;
    const arg0 = expr.args[0];
    if (arg0.kind == ExprKind.Literal and arg0.lit.kind == ValueKind.String) {
        return .{ .fn_name = callee.name, .module_name = arg0.lit.str_val };
    }
    // Dependency-map form: require(_dependencyMap[0], "module-name")
    if (expr.args.len >= 2) {
        const arg1 = expr.args[1];
        if (arg1.kind == ExprKind.Literal and arg1.lit.kind == ValueKind.String) {
            return .{ .fn_name = callee.name, .module_name = arg1.lit.str_val };
        }
    }
    return null;
}

fn countIdentifierRefsInExpr(expr: *const Expr, name: []const u8, has_write: *bool): usize {
    switch (expr.kind) {
        ExprKind.Identifier => {
            if (std.mem.eql(u8, expr.name, name)) {
                if (expr.is_write_target) has_write.* = true;
                return 1;
            }
            return 0;
        },
        ExprKind.Unary => return if (l := expr.left) countIdentifierRefsInExpr(l, name, has_write) else 0,
        ExprKind.Binary, ExprKind.Logical => {
            const lc = if (l := expr.left) countIdentifierRefsInExpr(l, name, has_write) else 0;
            const rc = if (r := expr.right) countIdentifierRefsInExpr(r, name, has_write) else 0;
            return lc + rc;
        },
        ExprKind.Assignment => {
            if (l := expr.left) {
                if (l.kind == ExprKind.Identifier and std.mem.eql(u8, l.name, name)) {
                    has_write.* = true;
                }
            }
            return if (r := expr.right) countIdentifierRefsInExpr(r, name, has_write) else 0;
        },
        ExprKind.Conditional => {
            const t = if (x := expr.test_expr) countIdentifierRefsInExpr(x, name, has_write) else 0;
            const c = if (x := expr.consequent) countIdentifierRefsInExpr(x, name, has_write) else 0;
            const a = if (x := expr.alternate) countIdentifierRefsInExpr(x, name, has_write) else 0;
            return t + c + a;
        },
        ExprKind.Member => {
            const o = if (x := expr.object) countIdentifierRefsInExpr(x, name, has_write) else 0;
            const p = if (expr.computed and expr.property != null) countIdentifierRefsInExpr(expr.property.?, name, has_write) else 0;
            return o + p;
        },
        ExprKind.Call => {
            let total: usize = 0;
            if (c := expr.callee) total += countIdentifierRefsInExpr(c, name, has_write);
            for (arg of expr.args) total += countIdentifierRefsInExpr(arg, name, has_write);
            return total;
        },
        ExprKind.Object => {
            let total: usize = 0;
            for (p of expr.props) total += countIdentifierRefsInExpr(p.value, name, has_write);
            return total;
        },
        else => return 0,
    }
}

fn countIdentifierRefsInStmts(stmts: []*Stmt, name: []const u8, skip_idx: usize, has_write: *bool): usize {
    let total: usize = 0;
    let i: usize = 0;
    while (i < stmts.len) : (i += 1) {
        if (i == skip_idx) continue;
        const s = stmts[i];
        if (s.kind == StmtKind.Removed) continue;
        if (e := s.expr) total += countIdentifierRefsInExpr(e, name, has_write);
        if (e := s.init_expr) total += countIdentifierRefsInExpr(e, name, has_write);
        if (e := s.test_expr) total += countIdentifierRefsInExpr(e, name, has_write);
        total += countIdentifierRefsInStmts(s.consequent_stmts, name, std.math.maxInt(usize), has_write);
        total += countIdentifierRefsInStmts(s.alternate_stmts, name, std.math.maxInt(usize), has_write);
        total += countIdentifierRefsInStmts(s.body_stmts, name, std.math.maxInt(usize), has_write);
    }
    return total;
}

fn buildReplacementExpr(
    allocator: std.mem.Allocator,
    base_init: *const Expr,
    memo_var: ([]const u8)?,
    member_key: ([]const u8)?,
): !*Expr {
    let core_expr: *Expr = undefined;
    if (mv := memo_var) {
        const mv_id1 = try makeIdentifier(allocator, mv);
        const mv_id2 = try makeIdentifier(allocator, mv);
        const cloned = try cloneExpr(allocator, base_init);
        const assign = try allocExpr(allocator, Expr{
            kind: ExprKind.Assignment,
            left: mv_id2,
            right: cloned,
        });
        core_expr = try allocExpr(allocator, Expr{
            kind: ExprKind.Logical,
            op: "||",
            left: mv_id1,
            right: assign,
        });
    } else {
        core_expr = try cloneExpr(allocator, base_init);
    }

    if (key := member_key) {
        if (isValidIdentifier(key)) {
            const prop = try makeIdentifier(allocator, key);
            return makeMember(allocator, core_expr, prop, false);
        } else {
            const prop = try makeStringLiteral(allocator, key);
            return makeMember(allocator, core_expr, prop, true);
        }
    }
    return core_expr;
}

fn replaceIdentifierInExpr(
    allocator: std.mem.Allocator,
    expr: *Expr,
    target_name: []const u8,
    base_init: *const Expr,
    memo_var: ([]const u8)?,
    member_key: ([]const u8)?,
    replaced: *usize,
): !*Expr {
    switch (expr.kind) {
        ExprKind.Identifier => {
            if (std.mem.eql(u8, expr.name, target_name)) {
                replaced.* += 1;
                return buildReplacementExpr(allocator, base_init, memo_var, member_key);
            }
            return expr;
        },
        ExprKind.Unary => {
            if (l := expr.left) expr.left = try replaceIdentifierInExpr(allocator, l, target_name, base_init, memo_var, member_key, replaced);
            return expr;
        },
        ExprKind.Binary, ExprKind.Logical => {
            if (l := expr.left) expr.left = try replaceIdentifierInExpr(allocator, l, target_name, base_init, memo_var, member_key, replaced);
            if (r := expr.right) expr.right = try replaceIdentifierInExpr(allocator, r, target_name, base_init, memo_var, member_key, replaced);
            return expr;
        },
        ExprKind.Assignment => {
            if (r := expr.right) expr.right = try replaceIdentifierInExpr(allocator, r, target_name, base_init, memo_var, member_key, replaced);
            return expr;
        },
        ExprKind.Conditional => {
            if (t := expr.test_expr) expr.test_expr = try replaceIdentifierInExpr(allocator, t, target_name, base_init, memo_var, member_key, replaced);
            if (c := expr.consequent) expr.consequent = try replaceIdentifierInExpr(allocator, c, target_name, base_init, memo_var, member_key, replaced);
            if (a := expr.alternate) expr.alternate = try replaceIdentifierInExpr(allocator, a, target_name, base_init, memo_var, member_key, replaced);
            return expr;
        },
        ExprKind.Member => {
            if (o := expr.object) expr.object = try replaceIdentifierInExpr(allocator, o, target_name, base_init, memo_var, member_key, replaced);
            if (expr.computed and expr.property != null) {
                expr.property = try replaceIdentifierInExpr(allocator, expr.property.?, target_name, base_init, memo_var, member_key, replaced);
            }
            return expr;
        },
        ExprKind.Call => {
            if (c := expr.callee) expr.callee = try replaceIdentifierInExpr(allocator, c, target_name, base_init, memo_var, member_key, replaced);
            let i: usize = 0;
            while (i < expr.args.len) : (i += 1) {
                expr.args[i] = try replaceIdentifierInExpr(allocator, expr.args[i], target_name, base_init, memo_var, member_key, replaced);
            }
            return expr;
        },
        ExprKind.Object => {
            let i: usize = 0;
            while (i < expr.props.len) : (i += 1) {
                expr.props[i].value = try replaceIdentifierInExpr(allocator, expr.props[i].value, target_name, base_init, memo_var, member_key, replaced);
            }
            return expr;
        },
        else => return expr,
    }
}

fn replaceIdentifierInStmts(
    allocator: std.mem.Allocator,
    stmts: []*Stmt,
    skip_idx: usize,
    target_name: []const u8,
    base_init: *const Expr,
    memo_var: ([]const u8)?,
    member_key: ([]const u8)?,
    replaced: *usize,
): !void {
    let i: usize = 0;
    while (i < stmts.len) : (i += 1) {
        if (i == skip_idx) continue;
        const s = stmts[i];
        if (s.kind == StmtKind.Removed) continue;
        if (e := s.expr) s.expr = try replaceIdentifierInExpr(allocator, e, target_name, base_init, memo_var, member_key, replaced);
        if (e := s.init_expr) s.init_expr = try replaceIdentifierInExpr(allocator, e, target_name, base_init, memo_var, member_key, replaced);
        if (e := s.test_expr) s.test_expr = try replaceIdentifierInExpr(allocator, e, target_name, base_init, memo_var, member_key, replaced);
        try replaceIdentifierInStmts(allocator, s.consequent_stmts, std.math.maxInt(usize), target_name, base_init, memo_var, member_key, replaced);
        try replaceIdentifierInStmts(allocator, s.alternate_stmts, std.math.maxInt(usize), target_name, base_init, memo_var, member_key, replaced);
        try replaceIdentifierInStmts(allocator, s.body_stmts, std.math.maxInt(usize), target_name, base_init, memo_var, member_key, replaced);
    }
}

/// Apply the Metro inline-requires plugin to a Program.
pub fn inlineRequiresPlugin(
    allocator: std.mem.Allocator,
    program: *Program,
    opts: InlineRequiresOptions,
): !InlineRequiresStats {
    let stats = InlineRequiresStats{};
    let candidates = std.ArrayList(InlineableRequire).empty;
    defer candidates.deinit(allocator);

    let i: usize = 0;
    while (i < program.body.items.len) : (i += 1) {
        const stmt = program.body.items[i];
        if (stmt.kind != StmtKind.VarDecl) continue;
        const init_e = stmt.init_expr orelse continue;

        // Case 1: var foo = require("bar") or var { a, b } = require("bar")
        if (call_info := isInlineableCall(init_e, opts)) {
            if (strInSlice(opts.ignored_requires, call_info.module_name)) continue;
            try candidates.append(allocator, InlineableRequire{
                stmt_idx: i,
                var_name: stmt.id,
                module_name: call_info.module_name,
                require_fn_name: call_info.fn_name,
                init_expr: init_e,
                is_destructured: stmt.destruct_props.len > 0,
                destruct_props: stmt.destruct_props,
            });
            continue;
        }

        // Case 2: var a = require("bar").a
        if (init_e.kind == ExprKind.Member and !init_e.computed and init_e.object != null and init_e.property != null and stmt.destruct_props.len == 0) {
            const prop = init_e.property.?;
            if (prop.kind == ExprKind.Identifier) {
                if (call_info := isInlineableCall(init_e.object.?, opts)) {
                    if (strInSlice(opts.ignored_requires, call_info.module_name)) continue;
                    if (isExcludedMember(opts, call_info.module_name, prop.name)) continue;
                    try candidates.append(allocator, InlineableRequire{
                        stmt_idx: i,
                        var_name: stmt.id,
                        module_name: call_info.module_name,
                        require_fn_name: call_info.fn_name,
                        init_expr: init_e.object.?,
                        is_destructured: false,
                        member_key: prop.name,
                    });
                }
            }
        }
    }

    let memo_decls = std.ArrayList(*Stmt).empty;
    defer memo_decls.deinit(allocator);

    for (cand of candidates.items) {
        if (cand.is_destructured) {
            let can_inline = true;
            let total_refs: usize = 0;
            for (dp of cand.destruct_props) {
                if (isExcludedMember(opts, cand.module_name, dp.key)) {
                    can_inline = false;
                    break;
                }
                let has_write = false;
                total_refs += countIdentifierRefsInStmts(program.body.items, dp.local, cand.stmt_idx, &has_write);
                if (has_write) {
                    can_inline = false;
                    break;
                }
            }
            if (!can_inline) continue;

            let memo_var: ([]const u8)? = null;
            if (opts.memoize_calls and total_refs > 0 and !strInSlice(opts.non_memoized_modules, cand.module_name)) {
                const mv = try program.scope.generateUid(allocator, cand.module_name);
                memo_var = mv;
                try memo_decls.append(allocator, try allocStmt(allocator, Stmt{
                    kind: StmtKind.VarDecl,
                    var_kind: "var",
                    id: mv,
                }));
                stats.memo_vars_created += 1;
            }

            for (dp of cand.destruct_props) {
                try replaceIdentifierInStmts(
                    allocator,
                    program.body.items,
                    cand.stmt_idx,
                    dp.local,
                    cand.init_expr,
                    memo_var,
                    dp.key,
                    &stats.references_replaced,
                );
            }
            program.body.items[cand.stmt_idx].kind = StmtKind.Removed;
            stats.destructured_inlined += 1;
        } else {
            let has_write = false;
            const ref_count = countIdentifierRefsInStmts(program.body.items, cand.var_name, cand.stmt_idx, &has_write);
            if (has_write) continue;

            let memo_var: ([]const u8)? = null;
            if (opts.memoize_calls and ref_count > 0 and !strInSlice(opts.non_memoized_modules, cand.module_name)) {
                const mv = try program.scope.generateUid(allocator, cand.module_name);
                memo_var = mv;
                try memo_decls.append(allocator, try allocStmt(allocator, Stmt{
                    kind: StmtKind.VarDecl,
                    var_kind: "var",
                    id: mv,
                }));
                stats.memo_vars_created += 1;
            }

            try replaceIdentifierInStmts(
                allocator,
                program.body.items,
                cand.stmt_idx,
                cand.var_name,
                cand.init_expr,
                memo_var,
                cand.member_key,
                &stats.references_replaced,
            );
            program.body.items[cand.stmt_idx].kind = StmtKind.Removed;
            if (cand.member_key != null) {
                stats.member_inlined += 1;
            } else {
                stats.declarations_inlined += 1;
            }
        }
    }

    if (memo_decls.items.len > 0) {
        let next_body = std.ArrayList(*Stmt).empty;
        errdefer next_body.deinit(allocator);
        for (md of memo_decls.items) try next_body.append(allocator, md);
        for (s of program.body.items) {
            if (s.kind != StmtKind.Removed) try next_body.append(allocator, s);
        }
        program.body.deinit(allocator);
        program.body = next_body;
    }

    return stats;
}
