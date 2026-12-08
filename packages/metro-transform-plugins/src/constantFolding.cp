// Constant folding plugin for metro-transform-plugins (port of constant-folding-plugin.js).
const std = @import("std");
import { ConstValue, ValueKind, EvalResult, Expr, ExprKind, Stmt, StmtKind, Program, makeLiteral, allocStmt } from "./ast.cp";

pub struct ConstantFoldingStats {
    pub expressions_folded: usize = 0;
    pub branches_stripped: usize = 0;
    pub functions_removed: usize = 0;
    pub vars_hoisted: usize = 0;
    pub passes: usize = 0;
}

pub fn isSideEffectSafe(expr: *const Expr): bool {
    if (expr.side_effect_unsafe) return false;
    return switch (expr.kind) {
        ExprKind.Assignment, ExprKind.Call => false,
        ExprKind.Unary => !std.mem.eql(u8, expr.op, "delete") and (if (a := expr.left) isSideEffectSafe(a) else true),
        ExprKind.Binary, ExprKind.Logical => (if (l := expr.left) isSideEffectSafe(l) else true) and (if (r := expr.right) isSideEffectSafe(r) else true),
        ExprKind.Conditional => (if (t := expr.test_expr) isSideEffectSafe(t) else true) and (if (c := expr.consequent) isSideEffectSafe(c) else true) and (if (a := expr.alternate) isSideEffectSafe(a) else true),
        ExprKind.Member => (if (o := expr.object) isSideEffectSafe(o) else true) and (if (p := expr.property) isSideEffectSafe(p) else true),
        ExprKind.Object => blk: {
            for (p of expr.props) { if (!isSideEffectSafe(p.value)) break :blk false; }
            break :blk true;
        },
        ExprKind.Identifier, ExprKind.Literal, ExprKind.Raw => true,
    };
}

pub fn evaluateExpr(allocator: std.mem.Allocator, expr: *const Expr): !EvalResult {
    if (expr.kind == ExprKind.Unary and std.mem.eql(u8, expr.op, "void")) {
        if (arg := expr.left) { if (arg.kind == ExprKind.Literal) return EvalResult.ok(ConstValue.undefinedVal()); }
        return EvalResult.unconfident();
    }
    if (!isSideEffectSafe(expr)) return EvalResult.unconfident();
    switch (expr.kind) {
        ExprKind.Literal => return EvalResult.ok(expr.lit),
        ExprKind.Identifier => return if (std.mem.eql(u8, expr.name, "undefined")) EvalResult.ok(ConstValue.undefinedVal()) else EvalResult.unconfident(),
        ExprKind.Unary => {
            const sub = try evaluateExpr(allocator, expr.left orelse return EvalResult.unconfident());
            if (!sub.confident) return EvalResult.unconfident();
            if (std.mem.eql(u8, expr.op, "!")) return EvalResult.ok(ConstValue.boolVal(!sub.value.isTruthy()));
            if (std.mem.eql(u8, expr.op, "-")) return EvalResult.ok(ConstValue.numberVal(-sub.value.toNumber()));
            if (std.mem.eql(u8, expr.op, "+")) return EvalResult.ok(ConstValue.numberVal(sub.value.toNumber()));
            if (std.mem.eql(u8, expr.op, "~")) {
                const n = sub.value.toNumber();
                if (std.math.isNan(n) or std.math.isInf(n)) return EvalResult.ok(ConstValue.numberVal(-1.0));
                return EvalResult.ok(ConstValue.numberVal(@floatFromInt(~@as(i32, @intFromFloat(@trunc(n))))));
            }
            if (std.mem.eql(u8, expr.op, "typeof")) return EvalResult.ok(ConstValue.stringVal(sub.value.typeofStr()));
            return EvalResult.unconfident();
        },
        ExprKind.Binary => {
            const lv = try evaluateExpr(allocator, expr.left orelse return EvalResult.unconfident());
            const rv = try evaluateExpr(allocator, expr.right orelse return EvalResult.unconfident());
            if (!lv.confident or !rv.confident) return EvalResult.unconfident();
            const a = lv.value;
            const b = rv.value;
            if (std.mem.eql(u8, expr.op, "+")) {
                if (a.kind == ValueKind.String and b.kind == ValueKind.String) {
                    const parts: [2][]const u8 = [a.str_val, b.str_val];
                    return EvalResult.ok(ConstValue.stringVal(try std.mem.concat(allocator, u8, parts[0..])));
                }
                if (a.kind == ValueKind.Number and b.kind == ValueKind.Number) return EvalResult.ok(ConstValue.numberVal(a.num_val + b.num_val));
                return EvalResult.unconfident();
            }
            if (std.mem.eql(u8, expr.op, "-")) return EvalResult.ok(ConstValue.numberVal(a.toNumber() - b.toNumber()));
            if (std.mem.eql(u8, expr.op, "*")) return EvalResult.ok(ConstValue.numberVal(a.toNumber() * b.toNumber()));
            if (std.mem.eql(u8, expr.op, "/")) { const d = b.toNumber(); return if (d == 0.0) EvalResult.unconfident() else EvalResult.ok(ConstValue.numberVal(a.toNumber() / d)); }
            if (std.mem.eql(u8, expr.op, "%")) { const d = b.toNumber(); return if (d == 0.0) EvalResult.unconfident() else EvalResult.ok(ConstValue.numberVal(@rem(a.toNumber(), d))); }
            if (std.mem.eql(u8, expr.op, "===")) return EvalResult.ok(ConstValue.boolVal(a.strictEqual(b)));
            if (std.mem.eql(u8, expr.op, "!==")) return EvalResult.ok(ConstValue.boolVal(!a.strictEqual(b)));
            if (std.mem.eql(u8, expr.op, "==")) {
                if (a.isNullish() and b.isNullish()) return EvalResult.ok(ConstValue.boolVal(true));
                return EvalResult.ok(ConstValue.boolVal(if (a.kind == b.kind) a.strictEqual(b) else a.toNumber() == b.toNumber()));
            }
            if (std.mem.eql(u8, expr.op, "!=")) {
                if (a.isNullish() and b.isNullish()) return EvalResult.ok(ConstValue.boolVal(false));
                return EvalResult.ok(ConstValue.boolVal(if (a.kind == b.kind) !a.strictEqual(b) else a.toNumber() != b.toNumber()));
            }
            if (std.mem.eql(u8, expr.op, "<")) return EvalResult.ok(ConstValue.boolVal(if (a.kind == ValueKind.String and b.kind == ValueKind.String) std.mem.order(u8, a.str_val, b.str_val) == .lt else a.toNumber() < b.toNumber()));
            if (std.mem.eql(u8, expr.op, "<=")) return EvalResult.ok(ConstValue.boolVal(if (a.kind == ValueKind.String and b.kind == ValueKind.String) std.mem.order(u8, a.str_val, b.str_val) != .gt else a.toNumber() <= b.toNumber()));
            if (std.mem.eql(u8, expr.op, ">")) return EvalResult.ok(ConstValue.boolVal(if (a.kind == ValueKind.String and b.kind == ValueKind.String) std.mem.order(u8, a.str_val, b.str_val) == .gt else a.toNumber() > b.toNumber()));
            if (std.mem.eql(u8, expr.op, ">=")) return EvalResult.ok(ConstValue.boolVal(if (a.kind == ValueKind.String and b.kind == ValueKind.String) std.mem.order(u8, a.str_val, b.str_val) != .lt else a.toNumber() >= b.toNumber()));
            if (std.mem.eql(u8, expr.op, "|")) return EvalResult.ok(ConstValue.numberVal(@floatFromInt(@as(i32, @intFromFloat(@trunc(a.toNumber()))) | @as(i32, @intFromFloat(@trunc(b.toNumber()))))));
            if (std.mem.eql(u8, expr.op, "&")) return EvalResult.ok(ConstValue.numberVal(@floatFromInt(@as(i32, @intFromFloat(@trunc(a.toNumber()))) & @as(i32, @intFromFloat(@trunc(b.toNumber()))))));
            if (std.mem.eql(u8, expr.op, "^")) return EvalResult.ok(ConstValue.numberVal(@floatFromInt(@as(i32, @intFromFloat(@trunc(a.toNumber()))) ^ @as(i32, @intFromFloat(@trunc(b.toNumber()))))));
            return EvalResult.unconfident();
        },
        ExprKind.Logical => {
            const lv = try evaluateExpr(allocator, expr.left orelse return EvalResult.unconfident());
            const r_node = expr.right orelse return EvalResult.unconfident();
            if (!lv.confident) return EvalResult.unconfident();
            if (std.mem.eql(u8, expr.op, "&&")) return if (!lv.value.isTruthy()) lv else evaluateExpr(allocator, r_node);
            if (std.mem.eql(u8, expr.op, "||")) return if (lv.value.isTruthy()) lv else evaluateExpr(allocator, r_node);
            if (std.mem.eql(u8, expr.op, "??")) return if (!lv.value.isNullish()) lv else evaluateExpr(allocator, r_node);
            return EvalResult.unconfident();
        },
        ExprKind.Conditional => {
            const tv = try evaluateExpr(allocator, expr.test_expr orelse return EvalResult.unconfident());
            if (!tv.confident) return EvalResult.unconfident();
            const branch = if (tv.value.isTruthy()) expr.consequent else expr.alternate;
            return if (b := branch) evaluateExpr(allocator, b) else EvalResult.unconfident();
        },
        else => return EvalResult.unconfident(),
    }
}

pub fn foldExpr(allocator: std.mem.Allocator, expr: *Expr, stats: *ConstantFoldingStats, stripped: *bool): !*Expr {
    switch (expr.kind) {
        ExprKind.Unary => {
            if (arg := expr.left) expr.left = try foldExpr(allocator, arg, stats, stripped);
            const res = try evaluateExpr(allocator, expr);
            if (res.confident) { stats.expressions_folded += 1; return makeLiteral(allocator, res.value); }
            return expr;
        },
        ExprKind.Binary => {
            if (l := expr.left) expr.left = try foldExpr(allocator, l, stats, stripped);
            if (r := expr.right) expr.right = try foldExpr(allocator, r, stats, stripped);
            const res = try evaluateExpr(allocator, expr);
            if (res.confident) { stats.expressions_folded += 1; return makeLiteral(allocator, res.value); }
            return expr;
        },
        ExprKind.Logical => {
            if (l := expr.left) expr.left = try foldExpr(allocator, l, stats, stripped);
            if (r := expr.right) expr.right = try foldExpr(allocator, r, stats, stripped);
            if (l := expr.left) {
                const lv = try evaluateExpr(allocator, l);
                if (lv.confident) {
                    stats.expressions_folded += 1;
                    if (std.mem.eql(u8, expr.op, "||")) return if (lv.value.isTruthy()) l else (expr.right orelse l);
                    if (std.mem.eql(u8, expr.op, "&&")) return if (lv.value.isTruthy()) (expr.right orelse l) else l;
                    if (std.mem.eql(u8, expr.op, "??")) return if (lv.value.isNullish()) (expr.right orelse l) else l;
                }
            }
            return expr;
        },
        ExprKind.Conditional => {
            if (t := expr.test_expr) expr.test_expr = try foldExpr(allocator, t, stats, stripped);
            if (c := expr.consequent) expr.consequent = try foldExpr(allocator, c, stats, stripped);
            if (a := expr.alternate) expr.alternate = try foldExpr(allocator, a, stats, stripped);
            if (t := expr.test_expr) {
                const tv = try evaluateExpr(allocator, t);
                if (tv.confident) {
                    stripped.* = true;
                    stats.branches_stripped += 1;
                    return (if (tv.value.isTruthy()) expr.consequent else expr.alternate) orelse expr;
                }
            }
            return expr;
        },
        ExprKind.Call => {
            if (c := expr.callee) expr.callee = try foldExpr(allocator, c, stats, stripped);
            let i: usize = 0;
            while (i < expr.args.len) : (i += 1) expr.args[i] = try foldExpr(allocator, expr.args[i], stats, stripped);
            return expr;
        },
        ExprKind.Member => {
            if (o := expr.object) expr.object = try foldExpr(allocator, o, stats, stripped);
            if (p := expr.property) expr.property = try foldExpr(allocator, p, stats, stripped);
            return expr;
        },
        ExprKind.Assignment => {
            if (r := expr.right) expr.right = try foldExpr(allocator, r, stats, stripped);
            return expr;
        },
        ExprKind.Object => {
            let i: usize = 0;
            while (i < expr.props.len) : (i += 1) expr.props[i].value = try foldExpr(allocator, expr.props[i].value, stats, stripped);
            return expr;
        },
        else => return expr,
    }
}

fn collectHoistedVars(allocator: std.mem.Allocator, stmts: []*Stmt, hoisted: *std.ArrayList([]const u8)): !void {
    for (s of stmts) {
        if (s.kind == StmtKind.VarDecl and std.mem.eql(u8, s.var_kind, "var") and s.id.len > 0) {
            let found = false;
            for (h of hoisted.items) { if (std.mem.eql(u8, h, s.id)) { found = true; break; } }
            if (!found) try hoisted.append(allocator, s.id);
        } else if (s.kind == StmtKind.IfStmt) {
            try collectHoistedVars(allocator, s.consequent_stmts, hoisted);
            try collectHoistedVars(allocator, s.alternate_stmts, hoisted);
        }
    }
}

fn isIdentifierReferencedInExpr(expr: *const Expr, name: []const u8): bool {
    return switch (expr.kind) {
        ExprKind.Identifier => std.mem.eql(u8, expr.name, name),
        ExprKind.Unary => if (l := expr.left) isIdentifierReferencedInExpr(l, name) else false,
        ExprKind.Binary, ExprKind.Logical, ExprKind.Assignment => (if (x := expr.left) isIdentifierReferencedInExpr(x, name) else false) or (if (x := expr.right) isIdentifierReferencedInExpr(x, name) else false),
        ExprKind.Conditional => (if (x := expr.test_expr) isIdentifierReferencedInExpr(x, name) else false) or (if (x := expr.consequent) isIdentifierReferencedInExpr(x, name) else false) or (if (x := expr.alternate) isIdentifierReferencedInExpr(x, name) else false),
        ExprKind.Member => (if (x := expr.object) isIdentifierReferencedInExpr(x, name) else false) or (if (expr.computed and expr.property != null) isIdentifierReferencedInExpr(expr.property.?, name) else false),
        ExprKind.Call => blk: {
            if (c := expr.callee) { if (isIdentifierReferencedInExpr(c, name)) break :blk true; }
            for (arg of expr.args) { if (isIdentifierReferencedInExpr(arg, name)) break :blk true; }
            break :blk false;
        },
        ExprKind.Object => blk: {
            for (p of expr.props) { if (isIdentifierReferencedInExpr(p.value, name)) break :blk true; }
            break :blk false;
        },
        else => false,
    };
}

fn isIdentifierReferencedInStmts(stmts: []*Stmt, name: []const u8, skip_stmt: *const Stmt?): bool {
    for (s of stmts) {
        if ((skip_stmt != null and s == skip_stmt.?) or s.kind == StmtKind.Removed) continue;
        if (e := s.expr) { if (isIdentifierReferencedInExpr(e, name)) return true; }
        if (e := s.init_expr) { if (isIdentifierReferencedInExpr(e, name)) return true; }
        if (e := s.test_expr) { if (isIdentifierReferencedInExpr(e, name)) return true; }
        if (isIdentifierReferencedInStmts(s.consequent_stmts, name, skip_stmt)) return true;
        if (isIdentifierReferencedInStmts(s.alternate_stmts, name, skip_stmt)) return true;
        if (isIdentifierReferencedInStmts(s.body_stmts, name, skip_stmt)) return true;
    }
    return false;
}

pub fn constantFoldingPlugin(allocator: std.mem.Allocator, program: *Program): !ConstantFoldingStats {
    let stats = ConstantFoldingStats{};
    let keep_going = true;
    while (keep_going and stats.passes < 16) {
        keep_going = false;
        stats.passes += 1;
        let stripped = false;
        let next_body = std.ArrayList(*Stmt).empty;
        errdefer next_body.deinit(allocator);

        for (stmt of program.body.items) {
            if (stmt.kind == StmtKind.Removed) continue;
            if (e := stmt.expr) stmt.expr = try foldExpr(allocator, e, &stats, &stripped);
            if (e := stmt.init_expr) stmt.init_expr = try foldExpr(allocator, e, &stats, &stripped);
            if (stmt.kind == StmtKind.IfStmt and stmt.test_expr != null) {
                stmt.test_expr = try foldExpr(allocator, stmt.test_expr.?, &stats, &stripped);
                const tv = try evaluateExpr(allocator, stmt.test_expr.?);
                if (tv.confident) {
                    stripped = true;
                    stats.branches_stripped += 1;
                    const kept = if (tv.value.isTruthy()) stmt.consequent_stmts else stmt.alternate_stmts;
                    const dropped = if (tv.value.isTruthy()) stmt.alternate_stmts else stmt.consequent_stmts;
                    let hoisted = std.ArrayList([]const u8).empty;
                    defer hoisted.deinit(allocator);
                    try collectHoistedVars(allocator, dropped, &hoisted);
                    for (h_name of hoisted.items) {
                        if (isIdentifierReferencedInStmts(program.body.items, h_name, stmt)) {
                            try next_body.append(allocator, try allocStmt(allocator, Stmt{ kind: StmtKind.VarDecl, var_kind: "var", id: h_name }));
                            stats.vars_hoisted += 1;
                        }
                    }
                    for (k of kept) try next_body.append(allocator, k);
                    continue;
                }
            }
            try next_body.append(allocator, stmt);
        }

        program.body.deinit(allocator);
        program.body = next_body;

        for (stmt of program.body.items) {
            if (stmt.kind == StmtKind.FuncDecl and stmt.id.len > 0) {
                if (!isIdentifierReferencedInStmts(program.body.items, stmt.id, stmt)) {
                    stmt.kind = StmtKind.Removed;
                    stats.functions_removed += 1;
                    stripped = true;
                }
            }
        }
        if (stripped) keep_going = true;
    }
    return stats;
}
