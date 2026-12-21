// Core AST, Scope, Constant Evaluation, and Code Generation primitives for metro-transform-plugins.
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub err TransformPluginError { ReferenceError, InvalidSyntax, OutOfMemory }
pub enum ValueKind { Undefined, Null, Bool, Number, String }

pub struct ConstValue {
    pub kind: ValueKind = ValueKind.Undefined;
    pub bool_val: bool = false;
    pub num_val: f64 = 0.0;
    pub str_val: []const u8 = "";

    pub static fn undefinedVal(): ConstValue { return ConstValue{ kind: ValueKind.Undefined }; }
    pub static fn nullVal(): ConstValue { return ConstValue{ kind: ValueKind.Null }; }
    pub static fn boolVal(v: bool): ConstValue { return ConstValue{ kind: ValueKind.Bool, bool_val: v }; }
    pub static fn numberVal(v: f64): ConstValue { return ConstValue{ kind: ValueKind.Number, num_val: v }; }
    pub static fn stringVal(v: []const u8): ConstValue { return ConstValue{ kind: ValueKind.String, str_val: v }; }

    pub fn isTruthy(_: ConstValue): bool {
        return switch (self.kind) {
            ValueKind.Undefined, ValueKind.Null => false,
            ValueKind.Bool => self.bool_val,
            ValueKind.Number => self.num_val != 0.0 and !std.math.isNan(self.num_val),
            ValueKind.String => self.str_val.len > 0,
        };
    }

    pub fn isNullish(_: ConstValue): bool {
        return self.kind == ValueKind.Undefined or self.kind == ValueKind.Null;
    }

    pub fn typeofStr(_: ConstValue): []const u8 {
        return switch (self.kind) {
            ValueKind.Undefined => "undefined",
            ValueKind.Null => "object",
            ValueKind.Bool => "boolean",
            ValueKind.Number => "number",
            ValueKind.String => "string",
        };
    }

    pub fn strictEqual(_: ConstValue, other: ConstValue): bool {
        if (self.kind != other.kind) return false;
        return switch (self.kind) {
            ValueKind.Undefined, ValueKind.Null => true,
            ValueKind.Bool => self.bool_val == other.bool_val,
            ValueKind.Number => self.num_val == other.num_val,
            ValueKind.String => std.mem.eql(u8, self.str_val, other.str_val),
        };
    }

    pub fn toNumber(_: ConstValue): f64 {
        return switch (self.kind) {
            ValueKind.Undefined => std.math.nan(f64),
            ValueKind.Null => 0.0,
            ValueKind.Bool => if (self.bool_val) 1.0 else 0.0,
            ValueKind.Number => self.num_val,
            ValueKind.String => std.fmt.parseFloat(f64, self.str_val) catch std.math.nan(f64),
        };
    }
}

pub struct EvalResult {
    pub confident: bool = false;
    pub value: ConstValue = ConstValue.undefinedVal();
    pub static fn unconfident(): EvalResult { return EvalResult{ confident: false, value: ConstValue.nullVal() }; }
    pub static fn ok(v: ConstValue): EvalResult { return EvalResult{ confident: true, value: v }; }
}

pub enum ExprKind { Identifier, Literal, Unary, Binary, Logical, Conditional, Member, Call, Object, Assignment, Raw }

pub struct ObjectProp {
    pub key: []const u8 = "";
    pub is_string_key: bool = false;
    pub computed: bool = false;
    pub is_spread: bool = false;
    pub is_getter_or_setter: bool = false;
    pub value: *Expr = undefined;
}

pub struct Expr {
    pub kind: ExprKind = ExprKind.Raw;
    pub name: []const u8 = "";
    pub lit: ConstValue = ConstValue.undefinedVal();
    pub op: []const u8 = "";
    pub left: *Expr? = null;
    pub right: *Expr? = null;
    pub test_expr: *Expr? = null;
    pub consequent: *Expr? = null;
    pub alternate: *Expr? = null;
    pub object: *Expr? = null;
    pub property: *Expr? = null;
    pub computed: bool = false;
    pub callee: *Expr? = null;
    pub args: []*Expr = &.{};
    pub props: []ObjectProp = &.{};
    pub raw_code: []const u8 = "";
    pub is_write_target: bool = false;
    pub side_effect_unsafe: bool = false;
}

pub enum StmtKind { VarDecl, FuncDecl, IfStmt, ExprStmt, ImportDecl, ExportNamed, ExportDefault, ExportAll, RawStmt, Removed }
pub struct ImportSpec { pub local: []const u8 = ""; pub imported: []const u8 = ""; pub is_default: bool = false; pub is_namespace: bool = false; }
pub struct ExportSpec { pub local: []const u8 = ""; pub exported: []const u8 = ""; }
pub struct DestructProp { pub key: []const u8 = ""; pub local: []const u8 = ""; }

pub struct Stmt {
    pub kind: StmtKind = StmtKind.RawStmt;
    pub var_kind: []const u8 = "var";
    pub id: []const u8 = "";
    pub init_expr: *Expr? = null;
    pub destruct_props: []DestructProp = &.{};
    pub params: [][]const u8 = &.{};
    pub body_stmts: []*Stmt = &.{};
    pub test_expr: (*Expr)? = null;
    pub consequent_stmts: []*Stmt = &.{};
    pub alternate_stmts: []*Stmt = &.{};
    pub expr: (*Expr)? = null;
    pub source: []const u8 = "";
    pub import_specs: []ImportSpec = &.{};
    pub export_specs: []ExportSpec = &.{};
    pub is_type_only: bool = false;
    pub is_declaration: bool = false;
    pub raw_code: []const u8 = "";
    pub line: u32 = 1;
}

pub struct BindingInfo {
    pub name: []const u8 = "";
    pub kind: []const u8 = "var";
    pub scope_depth: u32 = 0;
    pub is_flow_declared: bool = false;
    pub referenced: bool = false;
    pub constant_violations: u32 = 0;
    pub init_expr: *Expr? = null;
}

pub struct Scope {
    pub bindings: std.ArrayList(BindingInfo) = std.ArrayList(BindingInfo).empty;
    pub globals: std.ArrayList([]const u8) = std.ArrayList([]const u8).empty;
    pub labels: std.ArrayList([]const u8) = std.ArrayList([]const u8).empty;
    pub references: std.ArrayList([]const u8) = std.ArrayList([]const u8).empty;
    pub uids: std.ArrayList([]const u8) = std.ArrayList([]const u8).empty;
    pub depth: u32 = 0;

    pub static fn init(depth: u32): Scope { return Scope{ depth: depth }; }
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        self.bindings.deinit(allocator);
        self.globals.deinit(allocator);
        self.labels.deinit(allocator);
        self.references.deinit(allocator);
        self.uids.deinit(allocator);
    }
    pub fn addBinding(*_, allocator: std.mem.Allocator, info: BindingInfo): !void { try self.bindings.append(allocator, info); }
    pub fn getBinding(_: *const Scope, name: []const u8): BindingInfo? {
        let i: usize = self.bindings.items.len;
        while (i > 0) { i -= 1; if (std.mem.eql(u8, self.bindings.items[i].name, name)) return self.bindings.items[i]; }
        return null;
    }
    pub fn hasBinding(_: *const Scope, name: []const u8): bool { return self.getBinding(name) != null; }
    static fn listHas(items: []const []const u8, name: []const u8): bool {
        for (it of items) { if (std.mem.eql(u8, it, name)) return true; }
        return false;
    }
    pub fn isNameUsed(_: *const Scope, name: []const u8): bool {
        return self.hasBinding(name) or listHas(self.globals.items, name) or listHas(self.labels.items, name) or listHas(self.references.items, name) or listHas(self.uids.items, name);
    }
    pub fn generateUid(*_, allocator: std.mem.Allocator, base: []const u8): ![]u8 {
        let cleaned = OwnedBytes.init(allocator);
        try cleaned.appendByte('_');
        for (ch of base) {
            if ((ch >= 'a' and ch <= 'z') or (ch >= 'A' and ch <= 'Z') or (ch >= '0' and ch <= '9') or ch == '_' or ch == '$') try cleaned.appendByte(ch);
        }
        if (cleaned.items.len == 1) try cleaned.appendSlice("ref");
        if (!self.isNameUsed(cleaned.items)) {
            const c = try unsafe { allocator.dupe(u8, cleaned.items) };
            try self.uids.append(allocator, c);
            return c;
        }
        let n: usize = 2;
        while (n < 10000) : (n += 1) {
            const c = try std.fmt.allocPrint(allocator, "{s}{d}", .{ cleaned.items, n });
            if (!self.isNameUsed(c)) { try self.uids.append(allocator, c); return c; }
            unsafe { allocator.free(c); }
        }
        return TransformPluginError.ReferenceError;
    }
}

pub struct Program {
    pub body: std.ArrayList(*Stmt) = std.ArrayList(*Stmt).empty;
    pub scope: Scope = Scope.init(0);
    pub is_wrapped_module: bool = false;
    pub define_params: std.ArrayList([]const u8) = std.ArrayList([]const u8).empty;
    pub static fn init(): Program { return Program{}; }
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        self.body.deinit(allocator);
        self.scope.deinit(allocator);
        self.define_params.deinit(allocator);
    }
}

pub fn isValidIdentifier(s: []const u8): bool {
    if (s.len == 0) return false;
    const c0 = s[0];
    if (!((c0 >= 'a' and c0 <= 'z') or (c0 >= 'A' and c0 <= 'Z') or c0 == '_' or c0 == '$')) return false;
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (!((c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_' or c == '$')) return false;
    }
    return true;
}

pub fn allocExpr(allocator: std.mem.Allocator, expr: Expr): (*Expr)! { let p = try unsafe { allocator.create(Expr) }; p.* = expr; return p; }
pub fn allocStmt(allocator: std.mem.Allocator, stmt: Stmt): (*Stmt)! { let p = try unsafe { allocator.create(Stmt) }; p.* = stmt; return p; }
pub fn makeIdentifier(allocator: std.mem.Allocator, name: []const u8): !*Expr { return allocExpr(allocator, Expr{ kind: ExprKind.Identifier, name: name }); }
pub fn makeLiteral(allocator: std.mem.Allocator, val: ConstValue): !*Expr { return allocExpr(allocator, Expr{ kind: ExprKind.Literal, lit: val }); }
pub fn makeStringLiteral(allocator: std.mem.Allocator, s: []const u8): !*Expr { return makeLiteral(allocator, ConstValue.stringVal(s)); }
pub fn makeBoolLiteral(allocator: std.mem.Allocator, b: bool): !*Expr { return makeLiteral(allocator, ConstValue.boolVal(b)); }
pub fn makeNumberLiteral(allocator: std.mem.Allocator, n: f64): !*Expr { return makeLiteral(allocator, ConstValue.numberVal(n)); }
pub fn makeMember(allocator: std.mem.Allocator, obj: *Expr, prop: *Expr, computed: bool): !*Expr {
    return allocExpr(allocator, Expr{ kind: ExprKind.Member, object: obj, property: prop, computed: computed });
}
pub fn makeCall(allocator: std.mem.Allocator, callee: *Expr, args: []*Expr): !*Expr {
    return allocExpr(allocator, Expr{ kind: ExprKind.Call, callee: callee, args: args });
}

pub fn cloneExpr(allocator: std.mem.Allocator, node: *const Expr): !*Expr {
    let cloned = node.*;
    if (l := node.left) cloned.left = try cloneExpr(allocator, l);
    if (r := node.right) cloned.right = try cloneExpr(allocator, r);
    if (t := node.test_expr) cloned.test_expr = try cloneExpr(allocator, t);
    if (c := node.consequent) cloned.consequent = try cloneExpr(allocator, c);
    if (a := node.alternate) cloned.alternate = try cloneExpr(allocator, a);
    if (o := node.object) cloned.object = try cloneExpr(allocator, o);
    if (p := node.property) cloned.property = try cloneExpr(allocator, p);
    if (c := node.callee) cloned.callee = try cloneExpr(allocator, c);
    if (node.args.len > 0) {
        let new_args = try unsafe { allocator.alloc(*Expr, node.args.len) };
        let i: usize = 0;
        while (i < node.args.len) : (i += 1) new_args[i] = try cloneExpr(allocator, node.args[i]);
        cloned.args = new_args;
    }
    if (node.props.len > 0) {
        let new_props = try unsafe { allocator.alloc(ObjectProp, node.props.len) };
        let i: usize = 0;
        while (i < node.props.len) : (i += 1) {
            new_props[i] = node.props[i];
            new_props[i].value = try cloneExpr(allocator, node.props[i].value);
        }
        cloned.props = new_props;
    }
    return allocExpr(allocator, cloned);
}

pub fn appendQuotedString(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (ch of s) {
        switch (ch) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\t' => try out.appendSlice(allocator, "\\t"),
            else => try out.append(allocator, ch),
        }
    }
    try out.append(allocator, '"');
}

pub fn renderExpr(allocator: std.mem.Allocator, out: *std.ArrayList(u8), expr: *const Expr): !void {
    switch (expr.kind) {
        ExprKind.Identifier => try out.appendSlice(allocator, expr.name),
        ExprKind.Literal => switch (expr.lit.kind) {
            ValueKind.Undefined => try out.appendSlice(allocator, "undefined"),
            ValueKind.Null => try out.appendSlice(allocator, "null"),
            ValueKind.Bool => try out.appendSlice(allocator, if (expr.lit.bool_val) "true" else "false"),
            ValueKind.Number => {
                const num = expr.lit.num_val;
                const formatted = if (num == @floor(num) and num >= -9007199254740991.0 and num <= 9007199254740991.0)
                    try std.fmt.allocPrint(allocator, "{d}", .{@as(i64, @intFromFloat(num))})
                else
                    try std.fmt.allocPrint(allocator, "{d}", .{num});
                defer { unsafe { allocator.free(formatted); } }
                try out.appendSlice(allocator, formatted);
            },
            ValueKind.String => try appendQuotedString(allocator, out, expr.lit.str_val),
        },
        ExprKind.Unary => {
            try out.appendSlice(allocator, expr.op);
            if (std.mem.eql(u8, expr.op, "typeof") or std.mem.eql(u8, expr.op, "void") or std.mem.eql(u8, expr.op, "delete")) try out.append(allocator, ' ');
            if (arg := expr.left) try renderExpr(allocator, out, arg);
        },
        ExprKind.Binary, ExprKind.Logical => {
            try out.append(allocator, '(');
            if (l := expr.left) try renderExpr(allocator, out, l);
            try out.append(allocator, ' ');
            try out.appendSlice(allocator, expr.op);
            try out.append(allocator, ' ');
            if (r := expr.right) try renderExpr(allocator, out, r);
            try out.append(allocator, ')');
        },
        ExprKind.Conditional => {
            try out.append(allocator, '(');
            if (t := expr.test_expr) try renderExpr(allocator, out, t);
            try out.appendSlice(allocator, " ? ");
            if (c := expr.consequent) try renderExpr(allocator, out, c);
            try out.appendSlice(allocator, " : ");
            if (a := expr.alternate) try renderExpr(allocator, out, a);
            try out.append(allocator, ')');
        },
        ExprKind.Member => {
            if (o := expr.object) try renderExpr(allocator, out, o);
            if (expr.computed) {
                try out.append(allocator, '[');
                if (p := expr.property) try renderExpr(allocator, out, p);
                try out.append(allocator, ']');
            } else {
                try out.append(allocator, '.');
                if (p := expr.property) try renderExpr(allocator, out, p);
            }
        },
        ExprKind.Call => {
            if (c := expr.callee) try renderExpr(allocator, out, c);
            try out.append(allocator, '(');
            let i: usize = 0;
            while (i < expr.args.len) : (i += 1) {
                if (i > 0) try out.appendSlice(allocator, ", ");
                try renderExpr(allocator, out, expr.args[i]);
            }
            try out.append(allocator, ')');
        },
        ExprKind.Object => {
            try out.appendSlice(allocator, "{ ");
            let i: usize = 0;
            while (i < expr.props.len) : (i += 1) {
                if (i > 0) try out.appendSlice(allocator, ", ");
                const p = expr.props[i];
                if (p.is_spread) {
                    try out.appendSlice(allocator, "...");
                    try renderExpr(allocator, out, p.value);
                } else {
                    if (p.is_string_key) try appendQuotedString(allocator, out, p.key) else try out.appendSlice(allocator, p.key);
                    try out.appendSlice(allocator, ": ");
                    try renderExpr(allocator, out, p.value);
                }
            }
            try out.appendSlice(allocator, " }");
        },
        ExprKind.Assignment => {
            if (l := expr.left) try renderExpr(allocator, out, l);
            try out.appendSlice(allocator, " = ");
            if (r := expr.right) try renderExpr(allocator, out, r);
        },
        ExprKind.Raw => try out.appendSlice(allocator, expr.raw_code),
    }
}

pub fn renderStmt(allocator: std.mem.Allocator, out: *std.ArrayList(u8), stmt: *const Stmt): !void {
    switch (stmt.kind) {
        StmtKind.Removed => { return; },
        StmtKind.RawStmt => { try out.appendSlice(allocator, stmt.raw_code); try out.append(allocator, '\n'); },
        StmtKind.ExprStmt => { if (e := stmt.expr) { try renderExpr(allocator, out, e); try out.appendSlice(allocator, ";\n"); } },
        StmtKind.VarDecl => {
            try out.appendSlice(allocator, stmt.var_kind);
            try out.append(allocator, ' ');
            if (stmt.destruct_props.len > 0) {
                try out.appendSlice(allocator, "{ ");
                let i: usize = 0;
                while (i < stmt.destruct_props.len) : (i += 1) {
                    if (i > 0) try out.appendSlice(allocator, ", ");
                    const dp = stmt.destruct_props[i];
                    try out.appendSlice(allocator, dp.key);
                    if (!std.mem.eql(u8, dp.key, dp.local)) { try out.appendSlice(allocator, ": "); try out.appendSlice(allocator, dp.local); }
                }
                try out.appendSlice(allocator, " }");
            } else {
                try out.appendSlice(allocator, stmt.id);
            }
            if (ie := stmt.init_expr) { try out.appendSlice(allocator, " = "); try renderExpr(allocator, out, ie); }
            try out.appendSlice(allocator, ";\n");
        },
        StmtKind.FuncDecl => {
            try out.appendSlice(allocator, "function ");
            try out.appendSlice(allocator, stmt.id);
            try out.append(allocator, '(');
            let i: usize = 0;
            while (i < stmt.params.len) : (i += 1) { if (i > 0) try out.appendSlice(allocator, ", "); try out.appendSlice(allocator, stmt.params[i]); }
            try out.appendSlice(allocator, ") {\n");
            for (s of stmt.body_stmts) try renderStmt(allocator, out, s);
            try out.appendSlice(allocator, "}\n");
        },
        StmtKind.IfStmt => {
            try out.appendSlice(allocator, "if (");
            if (t := stmt.test_expr) try renderExpr(allocator, out, t);
            try out.appendSlice(allocator, ") {\n");
            for (s of stmt.consequent_stmts) try renderStmt(allocator, out, s);
            if (stmt.alternate_stmts.len > 0) {
                try out.appendSlice(allocator, "} else {\n");
                for (s of stmt.alternate_stmts) try renderStmt(allocator, out, s);
            }
            try out.appendSlice(allocator, "}\n");
        },
        StmtKind.ImportDecl, StmtKind.ExportNamed, StmtKind.ExportDefault, StmtKind.ExportAll => {
            if (stmt.raw_code.len > 0) { try out.appendSlice(allocator, stmt.raw_code); try out.append(allocator, '\n'); }
        },
    }
}

pub fn renderProgram(allocator: std.mem.Allocator, prog: *const Program): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (stmt of prog.body.items) try renderStmt(allocator, &out, stmt);
    return out.toOwnedSlice(allocator);
}
