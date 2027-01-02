// Undeclared variable analysis for MiniJinja ASTs.
// Walks a parsed `AstArena` tracking lexical scopes (`for`, `set`, `with`, `macro`, `import`,
// `from ... import`, built-in `loop`/`self`/`super`/`caller`/`varargs`/`kwargs`) and collects
// all referenced top-level or nested undeclared variable names.
// Ported from `minijinja@3.1.0/src/compiler/meta.rs`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { bytesEq } from "cap:bin";
import {
    AstArena,
    ExprId,
    StmtId,
    NO_NODE,
    ExprKind,
    StmtKind,
} from "./ast.cp";

/// Owned list of unique undeclared variable names found in a template or expression.
pub struct UndeclaredVars {
    names: ManagedVec<[]u8>,

    pub static fn init(): UndeclaredVars {
        return UndeclaredVars{ names: ManagedVec<[]u8>.init(std.heap.page_allocator) };
    }

    pub static fn initAlloc(alloc: std.mem.Allocator): UndeclaredVars {
        return UndeclaredVars{ names: ManagedVec<[]u8>.init(alloc) };
    }

    pub fn contains(name: []const u8): bool {
        let i: usize = 0;
        while (i < _.names.items.len) : (i += 1) {
            if (bytesEq(_.names.items[i], name)) return true;
        }
        return false;
    }

    pub fn insert(*_, alloc: std.mem.Allocator, name: []const u8)! {
        if (_.contains(name)) return;
        const copy = unsafe { alloc.dupe(u8, name) }?;
        if (_.names.buf.len == 0) _.names.alloc = alloc;
        _.names.push(copy) catch e => {
            unsafe { alloc.free(copy); }
            return e;
        };
    }

    pub fn items(): []const []u8 {
        return _.names.items;
    }

    pub fn len(): usize {
        return _.names.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.names.items.len) : (i += 1) {
            unsafe { alloc.free(_.names.items[i]); }
        }
        _.names.deinit();
    }
}

/// Internal scope tracker used during undeclared-variable AST traversal.
struct MetaVisitor {
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    nested: bool,
    scopes: ManagedVec<ManagedVec<[]const u8> >,
    out: UndeclaredVars = UndeclaredVars.init(),

    fn pushScope(*_)! {
        _.scopes.push(ManagedVec<[]const u8>.init(_.alloc))?;
    }

    fn popScope(*_) {
        if (_.scopes.items.len > 0) {
            let top = _.scopes.pop().?;
            top.deinit();
        }
    }

    fn declare(*_, name: []const u8)! {
        if (_.scopes.items.len == 0) return;
        const idx = _.scopes.items.len - 1;
        _.scopes.items[idx].push(name)?;
    }

    fn isDeclared(name: []const u8): bool {
        if (bytesEq(name, "loop") || bytesEq(name, "self") || bytesEq(name, "super") ||
            bytesEq(name, "caller") || bytesEq(name, "varargs") || bytesEq(name, "kwargs") ||
            bytesEq(name, "true") || bytesEq(name, "false") || bytesEq(name, "none"))
        {
            return true;
        }
        let i = _.scopes.items.len;
        while (i > 0) {
            i -= 1;
            const frame = _.scopes.items[i].items;
            let j: usize = 0;
            while (j < frame.len) : (j += 1) {
                if (bytesEq(frame[j], name)) return true;
            }
        }
        return false;
    }

    fn declareTarget(*_, target_id: ExprId)! {
        if (target_id == NO_NODE) return;
        const node = _.arena.getExpr(target_id);
        switch (node.kind) {
            .Var => _.declare(node.name)?,
            .List => {
                const items = _.arena.getExprSlice(node.items_start, node.items_len);
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    _.declareTarget(items[i])?;
                }
            },
            else => {},
        }
    }

    fn visitStmt(*_, stmt_id: StmtId)! {
        if (stmt_id == NO_NODE) return;
        const st = _.arena.getStmt(stmt_id);
        switch (st.kind) {
            .Template => {
                const body = _.arena.getStmtSlice(st.body_start, st.body_len);
                let i: usize = 0;
                while (i < body.len) : (i += 1) {
                    _.visitStmt(body[i])?;
                }
            },
            .EmitRaw, .Continue, .Break => {},
            .EmitExpr, .Extends, .Include, .Do => _.visitExpr(st.expr)?,
            .IfCond => {
                _.visitExpr(st.expr)?;
                _.pushScope()?;
                _.visitStmtList(st.body_start, st.body_len)?;
                _.popScope();
                _.pushScope()?;
                _.visitStmtList(st.else_start, st.else_len)?;
                _.popScope();
            },
            .ForLoop => {
                _.visitExpr(st.expr)?;
                _.pushScope()?;
                _.declareTarget(st.target)?;
                _.visitExpr(st.filter_expr)?;
                _.visitStmtList(st.body_start, st.body_len)?;
                _.popScope();
                _.pushScope()?;
                _.visitStmtList(st.else_start, st.else_len)?;
                _.popScope();
            },
            .WithBlock => {
                const assigns = _.arena.getNamedExprsSlice(st.named_start, st.named_len);
                let i: usize = 0;
                while (i < assigns.len) : (i += 1) {
                    _.visitExpr(assigns[i].expr)?;
                }
                _.pushScope()?;
                let j: usize = 0;
                while (j < assigns.len) : (j += 1) {
                    _.declare(assigns[j].name)?;
                }
                _.visitStmtList(st.body_start, st.body_len)?;
                _.popScope();
            },
            .Set => {
                _.visitExpr(st.expr)?;
                _.declareTarget(st.target)?;
            },
            .SetBlock => {
                _.visitStmtList(st.body_start, st.body_len)?;
                _.visitExpr(st.filter_expr)?;
                _.declareTarget(st.target)?;
            },
            .AutoEscape => {
                _.visitExpr(st.expr)?;
                _.visitStmtList(st.body_start, st.body_len)?;
            },
            .FilterBlock => {
                _.visitExpr(st.filter_expr)?;
                _.visitStmtList(st.body_start, st.body_len)?;
            },
            .Block => {
                _.pushScope()?;
                _.visitStmtList(st.body_start, st.body_len)?;
                _.popScope();
            },
            .Import => {
                _.visitExpr(st.expr)?;
                _.declare(st.name)?;
            },
            .FromImport => {
                _.visitExpr(st.expr)?;
                const imports = _.arena.getNamedExprsSlice(st.named_start, st.named_len);
                let i: usize = 0;
                while (i < imports.len) : (i += 1) {
                    const bind_name = imports[i].alias ?? imports[i].name;
                    _.declare(bind_name)?;
                }
            },
            .Macro => {
                const params = _.arena.getNamedExprsSlice(st.named_start, st.named_len);
                let i: usize = 0;
                while (i < params.len) : (i += 1) {
                    _.visitExpr(params[i].expr)?;
                }
                _.declare(st.name)?;
                _.pushScope()?;
                let j: usize = 0;
                while (j < params.len) : (j += 1) {
                    _.declare(params[j].name)?;
                }
                _.visitStmtList(st.body_start, st.body_len)?;
                _.popScope();
            },
            .CallBlock => {
                _.visitExpr(st.expr)?;
                const params = _.arena.getNamedExprsSlice(st.named_start, st.named_len);
                _.pushScope()?;
                let i: usize = 0;
                while (i < params.len) : (i += 1) {
                    _.declare(params[i].name)?;
                }
                _.visitStmtList(st.body_start, st.body_len)?;
                _.popScope();
            },
        }
    }

    fn visitStmtList(*_, start: u32, count: u32)! {
        const list = _.arena.getStmtSlice(start, count);
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            _.visitStmt(list[i])?;
        }
    }

    fn visitExpr(*_, expr_id: ExprId)! {
        if (expr_id == NO_NODE) return;
        const ex = _.arena.getExpr(expr_id);
        switch (ex.kind) {
            .Const => {},
            .Var => {
                if (!_.isDeclared(ex.name)) {
                    _.out.insert(_.alloc, ex.name)?;
                }
            },
            .UnaryOp => _.visitExpr(ex.lhs)?,
            .BinOp => {
                _.visitExpr(ex.lhs)?;
                _.visitExpr(ex.rhs)?;
            },
            .IfExpr => {
                _.visitExpr(ex.lhs)?;
                _.visitExpr(ex.rhs)?;
                _.visitExpr(ex.third)?;
            },
            .Filter, .Test => {
                _.visitExpr(ex.lhs)?;
                const args = _.arena.getCallArgsSlice(ex.args_start, ex.args_len);
                let i: usize = 0;
                while (i < args.len) : (i += 1) {
                    _.visitExpr(args[i].expr)?;
                }
            },
            .GetAttr => {
                if (_.nested) {
                    if (chain := _.tryBuildNestedPath(expr_id)) {
                        defer { unsafe { _.alloc.free(chain); } }
                        // Check root var is undeclared
                        const root_name = _.findChainRoot(expr_id);
                        if (root_name.len > 0 && !_.isDeclared(root_name)) {
                            _.out.insert(_.alloc, chain)?;
                            return;
                        }
                    }
                }
                _.visitExpr(ex.lhs)?;
            },
            .GetItem => {
                _.visitExpr(ex.lhs)?;
                _.visitExpr(ex.rhs)?;
            },
            .Slice => {
                _.visitExpr(ex.lhs)?;
                _.visitExpr(ex.rhs)?;
                _.visitExpr(ex.third)?;
                _.visitExpr(ex.fourth)?;
            },
            .Call => {
                _.visitExpr(ex.lhs)?;
                const args = _.arena.getCallArgsSlice(ex.args_start, ex.args_len);
                let i: usize = 0;
                while (i < args.len) : (i += 1) {
                    _.visitExpr(args[i].expr)?;
                }
            },
            .List => {
                const items = _.arena.getExprSlice(ex.items_start, ex.items_len);
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    _.visitExpr(items[i])?;
                }
            },
            .Map, .Kwargs => {
                const pairs = _.arena.getExprPairsSlice(ex.pairs_start, ex.pairs_len);
                let i: usize = 0;
                while (i < pairs.len) : (i += 1) {
                    _.visitExpr(pairs[i].key)?;
                    _.visitExpr(pairs[i].val)?;
                }
            },
        }
    }

    fn findChainRoot(expr_id: ExprId): []const u8 {
        let cur = expr_id;
        while (cur != NO_NODE) {
            const ex = _.arena.getExpr(cur);
            if (ex.kind == ExprKind.Var) return ex.name;
            if (ex.kind == ExprKind.GetAttr) {
                cur = ex.lhs;
                continue;
            }
            return "";
        }
        return "";
    }

    fn tryBuildNestedPath(expr_id: ExprId): ([]u8)? {
        let parts = ManagedVec<[]const u8>.init(_.alloc);

        let cur = expr_id;
        while (cur != NO_NODE) {
            const ex = _.arena.getExpr(cur);
            if (ex.kind == ExprKind.Var) {
                parts.push(ex.name) catch return null;
                break;
            } else if (ex.kind == ExprKind.GetAttr) {
                parts.push(ex.name) catch return null;
                cur = ex.lhs;
            } else {
                return null;
            }
        }
        if (parts.items.len == 0) return null;
        let buf = OwnedBytes.init(_.alloc);
        let i = parts.items.len;
        while (i > 0) {
            i -= 1;
            if (buf.items.len > 0) buf.appendByte('.') catch {
                buf.deinit();
                return null;
            };
            buf.appendSlice(parts.items[i]) catch {
                buf.deinit();
                return null;
            };
        }
        return buf.toOwnedSlice() catch {
            buf.deinit();
            return null;
        };
    }

    fn deinit(*_) {
        while (_.scopes.items.len > 0) {
            _.popScope();
        }
        _.scopes.deinit();
    }
}

/// Finds all undeclared variables in a parsed template `AstArena`.
/// When `nested` is true, attribute chains like `user.profile.name` are reported as `"user.profile.name"`.
pub fn findUndeclaredInTemplate(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    nested: bool,
): UndeclaredVars! {
    let vis = MetaVisitor{
        alloc: alloc,
        arena: arena,
        nested: nested,
        scopes: ManagedVec<ManagedVec<[]const u8> >.init(alloc),
        out: UndeclaredVars.initAlloc(alloc),
    };
    defer vis.deinit();
    errdefer vis.out.deinit(alloc);

    vis.pushScope()?;
    vis.visitStmt(arena.root_stmt)?;
    vis.popScope();
    return vis.out;
}

/// Finds all undeclared variables in a parsed standalone expression `AstArena`.
pub fn findUndeclaredInExpr(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    nested: bool,
): UndeclaredVars! {
    let vis = MetaVisitor{
        alloc: alloc,
        arena: arena,
        nested: nested,
        scopes: ManagedVec<ManagedVec<[]const u8> >.init(alloc),
        out: UndeclaredVars.initAlloc(alloc),
    };
    defer vis.deinit();
    errdefer vis.out.deinit(alloc);

    vis.pushScope()?;
    vis.visitExpr(arena.root_expr)?;
    vis.popScope();
    return vis.out;
}
