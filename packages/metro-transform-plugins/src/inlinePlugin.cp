// Inline plugin & createInlinePlatformChecks (port of inline-plugin.js and createInlinePlatformChecks.js).
// Inlines __DEV__, process.env.NODE_ENV, Platform.OS / React.Platform.OS / ReactNative.Platform.OS,
// and Platform.select({ ios, android, native, default }).

const std = @import("std");
import {
    ConstValue,
    ValueKind,
    Expr,
    ExprKind,
    Stmt,
    StmtKind,
    Program,
    Scope,
    BindingInfo,
    makeIdentifier,
    makeBoolLiteral,
    makeStringLiteral,
} from "./ast.cp";

pub struct InlinePlatformChecks {
    pub require_name: []const u8 = "require",

    pub static fn init(require_name: []const u8): InlinePlatformChecks {
        return InlinePlatformChecks{ require_name: require_name };
    }

    pub static fn isToplevelBinding(binding: BindingInfo?, is_wrapped_module: bool): bool {
        if (binding == null) return true;
        const b = binding.?;
        if (b.scope_depth == 0) return true;
        if (is_wrapped_module and b.scope_depth <= 1) return true;
        return false;
    }

    pub static fn checkRequireArgs(args: []*Expr, dependency_id: []const u8): bool {
        if (args.len == 0) return false;
        const a0 = args[0];
        if (a0.kind == ExprKind.Literal and a0.lit.kind == ValueKind.String and std.mem.eql(u8, a0.lit.str_val, dependency_id)) {
            return true;
        }
        // Metro dependencyMap form: require(_dependencyMap[0], "react-native")
        if (args.len >= 2 and a0.kind == ExprKind.Member and a0.property != null) {
            const prop = a0.property.?;
            const a1 = args[1];
            if (prop.kind == ExprKind.Literal and prop.lit.kind == ValueKind.Number and
                a1.kind == ExprKind.Literal and a1.lit.kind == ValueKind.String and
                std.mem.eql(u8, a1.lit.str_val, dependency_id))
            {
                return true;
            }
        }
        return false;
    }

    pub fn isRequireCall(_: *const InlinePlatformChecks, node: *const Expr, dependency_id: []const u8): bool {
        if (node.kind != ExprKind.Call) return false;
        const callee = node.callee orelse return false;
        if (callee.kind != ExprKind.Identifier) return false;
        if (!std.mem.eql(u8, callee.name, self.require_name)) return false;
        return checkRequireArgs(node.args, dependency_id);
    }

    pub static fn mapImportName(pattern: []const u8): []const u8 {
        if (std.mem.eql(u8, pattern, "ReactNative")) return "react-native";
        return pattern;
    }

    pub fn isImport(_: *const InlinePlatformChecks, node: *const Expr, patterns: []const []const u8): bool {
        for (pat of patterns) {
            const dep_id = mapImportName(pat);
            if (self.isRequireCall(node, dep_id)) return true;
        }
        return false;
    }

    pub fn isImportOrGlobal(
        _: *const InlinePlatformChecks,
        node: *const Expr,
        scope: *const Scope,
        patterns: []const []const u8,
        is_wrapped_module: bool,
    ): bool {
        if (node.kind == ExprKind.Identifier) {
            for (pat of patterns) {
                if (std.mem.eql(u8, node.name, pat)) {
                    if (isToplevelBinding(scope.getBinding(node.name), is_wrapped_module)) {
                        return true;
                    }
                }
            }
        }
        if (self.isImport(node, patterns)) return true;
        if (node.kind == ExprKind.Identifier) {
            if (binding := scope.getBinding(node.name)) {
                if (isToplevelBinding(binding, is_wrapped_module) and binding.init_expr != null) {
                    if (self.isImport(binding.init_expr.?, patterns)) return true;
                }
            }
        }
        return false;
    }

    pub fn isPlatformOS(_: *const InlinePlatformChecks, node: *const Expr, scope: *const Scope, is_wrapped_module: bool): bool {
        if (node.kind != ExprKind.Member or node.computed) return false;
        const prop = node.property orelse return false;
        const obj = node.object orelse return false;
        if (prop.kind != ExprKind.Identifier or !std.mem.eql(u8, prop.name, "OS")) return false;
        const pats: [1][]const u8 = ["Platform"];
        return self.isImportOrGlobal(obj, scope, pats[0..], is_wrapped_module);
    }

    pub fn isReactPlatformOS(_: *const InlinePlatformChecks, node: *const Expr, scope: *const Scope, is_wrapped_module: bool): bool {
        if (node.kind != ExprKind.Member or node.computed) return false;
        const prop = node.property orelse return false;
        const obj = node.object orelse return false;
        if (prop.kind != ExprKind.Identifier or !std.mem.eql(u8, prop.name, "OS")) return false;
        if (obj.kind != ExprKind.Member or obj.computed) return false;
        const obj_prop = obj.property orelse return false;
        const obj_obj = obj.object orelse return false;
        if (obj_prop.kind != ExprKind.Identifier or !std.mem.eql(u8, obj_prop.name, "Platform")) return false;
        const pats: [2][]const u8 = ["React", "ReactNative"];
        return self.isImportOrGlobal(obj_obj, scope, pats[0..], is_wrapped_module);
    }

    pub fn isPlatformNode(_: *const InlinePlatformChecks, node: *const Expr, scope: *const Scope, is_wrapped_module: bool): bool {
        return self.isPlatformOS(node, scope, is_wrapped_module) or self.isReactPlatformOS(node, scope, is_wrapped_module);
    }

    pub fn isPlatformSelect(_: *const InlinePlatformChecks, node: *const Expr, scope: *const Scope, is_wrapped_module: bool): bool {
        if (node.kind != ExprKind.Call) return false;
        const callee = node.callee orelse return false;
        if (callee.kind != ExprKind.Member or callee.computed) return false;
        const prop = callee.property orelse return false;
        const obj = callee.object orelse return false;
        if (prop.kind != ExprKind.Identifier or !std.mem.eql(u8, prop.name, "select")) return false;
        const pats: [1][]const u8 = ["Platform"];
        return self.isImportOrGlobal(obj, scope, pats[0..], is_wrapped_module);
    }

    pub fn isReactPlatformSelect(_: *const InlinePlatformChecks, node: *const Expr, scope: *const Scope, is_wrapped_module: bool): bool {
        if (node.kind != ExprKind.Call) return false;
        const callee = node.callee orelse return false;
        if (callee.kind != ExprKind.Member or callee.computed) return false;
        const prop = callee.property orelse return false;
        const obj = callee.object orelse return false;
        if (prop.kind != ExprKind.Identifier or !std.mem.eql(u8, prop.name, "select")) return false;
        if (obj.kind != ExprKind.Member or obj.computed) return false;
        const obj_prop = obj.property orelse return false;
        const obj_obj = obj.object orelse return false;
        if (obj_prop.kind != ExprKind.Identifier or !std.mem.eql(u8, obj_prop.name, "Platform")) return false;
        const pats: [2][]const u8 = ["React", "ReactNative"];
        return self.isImportOrGlobal(obj_obj, scope, pats[0..], is_wrapped_module);
    }

    pub fn isPlatformSelectNode(_: *const InlinePlatformChecks, node: *const Expr, scope: *const Scope, is_wrapped_module: bool): bool {
        return self.isPlatformSelect(node, scope, is_wrapped_module) or self.isReactPlatformSelect(node, scope, is_wrapped_module);
    }
}

pub fn createInlinePlatformChecks(require_name: []const u8): InlinePlatformChecks {
    return InlinePlatformChecks.init(require_name);
}

pub struct InlinePluginOptions {
    pub dev: bool = false,
    pub inline_platform: bool = true,
    pub is_wrapped: bool = false,
    pub platform: []const u8 = "ios",
    pub require_name: []const u8 = "require",
}

pub struct InlinePluginStats {
    pub dev_inlined: usize = 0;
    pub node_env_inlined: usize = 0;
    pub platform_os_inlined: usize = 0;
    pub platform_select_inlined: usize = 0;
}

fn isGlobalOrFlowDeclared(binding: BindingInfo?): bool {
    if (binding == null) return true;
    return binding.?.is_flow_declared;
}

fn isProcessEnvNodeEnv(node: *const Expr, scope: *const Scope): bool {
    if (node.kind != ExprKind.Member or node.computed) return false;
    const prop = node.property orelse return false;
    const obj = node.object orelse return false;
    if (prop.kind != ExprKind.Identifier or !std.mem.eql(u8, prop.name, "NODE_ENV")) return false;
    if (obj.kind != ExprKind.Member or obj.computed) return false;
    const obj_prop = obj.property orelse return false;
    const obj_obj = obj.object orelse return false;
    if (obj_prop.kind != ExprKind.Identifier or !std.mem.eql(u8, obj_prop.name, "env")) return false;
    if (obj_obj.kind != ExprKind.Identifier or !std.mem.eql(u8, obj_obj.name, "process")) return false;
    return scope.getBinding("process") == null;
}

fn hasStaticProperties(obj_expr: *const Expr): bool {
    if (obj_expr.kind != ExprKind.Object) return false;
    for (p of obj_expr.props) {
        if (p.computed or p.is_spread or p.is_getter_or_setter) return false;
    }
    return true;
}

fn findPropertyValue(obj_expr: *const Expr, key: []const u8): *Expr? {
    let i: usize = obj_expr.props.len;
    while (i > 0) {
        i -= 1;
        const p = obj_expr.props[i];
        if (std.mem.eql(u8, p.key, key)) {
            return p.value;
        }
    }
    return null;
}

fn transformInlineExpr(
    allocator: std.mem.Allocator,
    expr: *Expr,
    scope: *const Scope,
    checks: *const InlinePlatformChecks,
    opts: InlinePluginOptions,
    stats: *InlinePluginStats,
): !*Expr {
    switch (expr.kind) {
        ExprKind.Identifier => {
            if (!opts.dev and !expr.is_write_target and std.mem.eql(u8, expr.name, "__DEV__")) {
                if (isGlobalOrFlowDeclared(scope.getBinding("__DEV__"))) {
                    stats.dev_inlined += 1;
                    return makeBoolLiteral(allocator, opts.dev);
                }
            }
            return expr;
        },
        ExprKind.Member => {
            if (!expr.is_write_target) {
                if (opts.inline_platform and checks.isPlatformNode(expr, scope, opts.is_wrapped)) {
                    stats.platform_os_inlined += 1;
                    return makeStringLiteral(allocator, opts.platform);
                }
                if (!opts.dev and isProcessEnvNodeEnv(expr, scope)) {
                    stats.node_env_inlined += 1;
                    return makeStringLiteral(allocator, if (opts.dev) "development" else "production");
                }
            }
            if (o := expr.object) expr.object = try transformInlineExpr(allocator, o, scope, checks, opts, stats);
            if (expr.computed and expr.property != null) {
                expr.property = try transformInlineExpr(allocator, expr.property.?, scope, checks, opts, stats);
            }
            return expr;
        },
        ExprKind.Call => {
            if (opts.inline_platform and checks.isPlatformSelectNode(expr, scope, opts.is_wrapped) and expr.args.len > 0) {
                const arg0 = expr.args[0];
                if (hasStaticProperties(arg0)) {
                    stats.platform_select_inlined += 1;
                    const chosen = findPropertyValue(arg0, opts.platform) orelse
                        findPropertyValue(arg0, "native") orelse
                        findPropertyValue(arg0, "default") orelse
                        try makeIdentifier(allocator, "undefined");
                    return transformInlineExpr(allocator, chosen, scope, checks, opts, stats);
                }
            }
            if (c := expr.callee) expr.callee = try transformInlineExpr(allocator, c, scope, checks, opts, stats);
            let i: usize = 0;
            while (i < expr.args.len) : (i += 1) {
                expr.args[i] = try transformInlineExpr(allocator, expr.args[i], scope, checks, opts, stats);
            }
            return expr;
        },
        ExprKind.Unary => {
            if (l := expr.left) expr.left = try transformInlineExpr(allocator, l, scope, checks, opts, stats);
            return expr;
        },
        ExprKind.Binary, ExprKind.Logical => {
            if (l := expr.left) expr.left = try transformInlineExpr(allocator, l, scope, checks, opts, stats);
            if (r := expr.right) expr.right = try transformInlineExpr(allocator, r, scope, checks, opts, stats);
            return expr;
        },
        ExprKind.Conditional => {
            if (t := expr.test_expr) expr.test_expr = try transformInlineExpr(allocator, t, scope, checks, opts, stats);
            if (c := expr.consequent) expr.consequent = try transformInlineExpr(allocator, c, scope, checks, opts, stats);
            if (a := expr.alternate) expr.alternate = try transformInlineExpr(allocator, a, scope, checks, opts, stats);
            return expr;
        },
        ExprKind.Assignment => {
            if (l := expr.left) l.is_write_target = true;
            if (r := expr.right) expr.right = try transformInlineExpr(allocator, r, scope, checks, opts, stats);
            return expr;
        },
        ExprKind.Object => {
            let i: usize = 0;
            while (i < expr.props.len) : (i += 1) {
                expr.props[i].value = try transformInlineExpr(allocator, expr.props[i].value, scope, checks, opts, stats);
            }
            return expr;
        },
        else => return expr,
    }
}

fn transformInlineStmts(
    allocator: std.mem.Allocator,
    stmts: []*Stmt,
    scope: *const Scope,
    checks: *const InlinePlatformChecks,
    opts: InlinePluginOptions,
    stats: *InlinePluginStats,
): !void {
    for (s of stmts) {
        if (s.kind == StmtKind.Removed) continue;
        if (e := s.expr) s.expr = try transformInlineExpr(allocator, e, scope, checks, opts, stats);
        if (e := s.init_expr) s.init_expr = try transformInlineExpr(allocator, e, scope, checks, opts, stats);
        if (e := s.test_expr) s.test_expr = try transformInlineExpr(allocator, e, scope, checks, opts, stats);
        try transformInlineStmts(allocator, s.consequent_stmts, scope, checks, opts, stats);
        try transformInlineStmts(allocator, s.alternate_stmts, scope, checks, opts, stats);
        try transformInlineStmts(allocator, s.body_stmts, scope, checks, opts, stats);
    }
}

/// Apply the Metro inline plugin to a Program.
pub fn inlinePlugin(allocator: std.mem.Allocator, program: *Program, opts: InlinePluginOptions): !InlinePluginStats {
    const checks = createInlinePlatformChecks(opts.require_name);
    let stats = InlinePluginStats{};
    try transformInlineStmts(allocator, program.body.items, &program.scope, &checks, opts, &stats);
    return stats;
}
