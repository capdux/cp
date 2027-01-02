// AST pretty-printer, tree formatter, and structural statistics for MiniJinja.
// Complements `minijinja@3.1.0/src/compiler/ast.rs` Debug/Display formatting.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { appendReprString } from "../value/value_ops.cp";
import {
    AstArena,
    ExprId,
    StmtId,
    NO_NODE,
    UnaryOpKind,
    BinOpKind,
    ExprKind,
    StmtKind,
} from "./ast.cp";

/// Structural node counts gathered from an `AstArena`.
pub struct AstStats {
    stmt_count: usize = 0,
    expr_count: usize = 0,
    emit_raw_count: usize = 0,
    emit_expr_count: usize = 0,
    if_count: usize = 0,
    for_count: usize = 0,
    block_count: usize = 0,
    macro_count: usize = 0,
    filter_count: usize = 0,
    test_count: usize = 0,
    call_count: usize = 0,
    max_depth: usize = 0,

    pub static fn analyze(arena: *const AstArena): AstStats {
        let stats = AstStats{
            stmt_count: arena.stmts.items.len,
            expr_count: arena.exprs.items.len,
        };
        let i: usize = 0;
        while (i < arena.stmts.items.len) : (i += 1) {
            switch (arena.stmts.items[i].kind) {
                .EmitRaw => stats.emit_raw_count += 1,
                .EmitExpr => stats.emit_expr_count += 1,
                .IfCond => stats.if_count += 1,
                .ForLoop => stats.for_count += 1,
                .Block => stats.block_count += 1,
                .Macro => stats.macro_count += 1,
                else => {},
            }
        }
        let j: usize = 0;
        while (j < arena.exprs.items.len) : (j += 1) {
            switch (arena.exprs.items[j].kind) {
                .Filter => stats.filter_count += 1,
                .Test => stats.test_count += 1,
                .Call => stats.call_count += 1,
                else => {},
            }
        }
        if (arena.root_stmt != NO_NODE) {
            stats.max_depth = measureStmtDepth(arena, arena.root_stmt, 1);
        } else if (arena.root_expr != NO_NODE) {
            stats.max_depth = measureExprDepth(arena, arena.root_expr, 1);
        }
        return stats;
    }
}

fn measureStmtDepth(arena: *const AstArena, stmt_id: StmtId, cur: usize): usize {
    if (stmt_id == NO_NODE) return cur;
    const st = arena.getStmt(stmt_id);
    let best = cur;
    const body = arena.getStmtSlice(st.body_start, st.body_len);
    let i: usize = 0;
    while (i < body.len) : (i += 1) {
        const d = measureStmtDepth(arena, body[i], cur + 1);
        if (d > best) best = d;
    }
    const els = arena.getStmtSlice(st.else_start, st.else_len);
    let j: usize = 0;
    while (j < els.len) : (j += 1) {
        const d = measureStmtDepth(arena, els[j], cur + 1);
        if (d > best) best = d;
    }
    if (st.expr != NO_NODE) {
        const d = measureExprDepth(arena, st.expr, cur + 1);
        if (d > best) best = d;
    }
    return best;
}

fn measureExprDepth(arena: *const AstArena, expr_id: ExprId, cur: usize): usize {
    if (expr_id == NO_NODE) return cur;
    const ex = arena.getExpr(expr_id);
    let best = cur;
    if (ex.lhs != NO_NODE) {
        const d = measureExprDepth(arena, ex.lhs, cur + 1);
        if (d > best) best = d;
    }
    if (ex.rhs != NO_NODE) {
        const d = measureExprDepth(arena, ex.rhs, cur + 1);
        if (d > best) best = d;
    }
    if (ex.third != NO_NODE) {
        const d = measureExprDepth(arena, ex.third, cur + 1);
        if (d > best) best = d;
    }
    return best;
}

/// Formats an entire parsed `AstArena` as an indented debug tree string.
pub fn formatAstTreeAlloc(alloc: std.mem.Allocator, arena: *const AstArena): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    if (arena.root_stmt != NO_NODE) {
        writeStmtTree(alloc, arena, arena.root_stmt, *out, 0)?;
    } else if (arena.root_expr != NO_NODE) {
        writeExprTree(alloc, arena, arena.root_expr, *out, 0)?;
    }
    return out.toOwnedSlice();
}

fn writePad(alloc: std.mem.Allocator, out: *OwnedBytes, depth: usize)! {
    let i: usize = 0;
    while (i < depth * 2) : (i += 1) {
        out.appendByte(' ')?;
    }
}

fn writeStmtTree(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    stmt_id: StmtId,
    out: *OwnedBytes,
    depth: usize,
)! {
    if (stmt_id == NO_NODE) return;
    const st = arena.getStmt(stmt_id);
    writePad(alloc, out, depth)?;

    switch (st.kind) {
        .Template => {
            out.appendSlice("Template {\n")?;
            writeStmtListTree(alloc, arena, st.body_start, st.body_len, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .EmitRaw => {
            out.appendSlice("EmitRaw(\"")?;
            out.appendSlice(st.name)?;
            out.appendSlice("\")\n")?;
        },
        .EmitExpr => {
            out.appendSlice("EmitExpr {\n")?;
            writeExprTree(alloc, arena, st.expr, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .IfCond => {
            out.appendSlice("IfCond {\n")?;
            writePad(alloc, out, depth + 1)?;
            out.appendSlice("cond:\n")?;
            writeExprTree(alloc, arena, st.expr, out, depth + 2)?;
            writePad(alloc, out, depth + 1)?;
            out.appendSlice("then:\n")?;
            writeStmtListTree(alloc, arena, st.body_start, st.body_len, out, depth + 2)?;
            if (st.else_len > 0) {
                writePad(alloc, out, depth + 1)?;
                out.appendSlice("else:\n")?;
                writeStmtListTree(alloc, arena, st.else_start, st.else_len, out, depth + 2)?;
            }
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .ForLoop => {
            out.appendSlice("ForLoop {\n")?;
            writePad(alloc, out, depth + 1)?;
            out.appendSlice("target:\n")?;
            writeExprTree(alloc, arena, st.target, out, depth + 2)?;
            writePad(alloc, out, depth + 1)?;
            out.appendSlice("iter:\n")?;
            writeExprTree(alloc, arena, st.expr, out, depth + 2)?;
            if (st.filter_expr != NO_NODE) {
                writePad(alloc, out, depth + 1)?;
                out.appendSlice("filter:\n")?;
                writeExprTree(alloc, arena, st.filter_expr, out, depth + 2)?;
            }
            writePad(alloc, out, depth + 1)?;
            out.appendSlice("body:\n")?;
            writeStmtListTree(alloc, arena, st.body_start, st.body_len, out, depth + 2)?;
            if (st.else_len > 0) {
                writePad(alloc, out, depth + 1)?;
                out.appendSlice("else:\n")?;
                writeStmtListTree(alloc, arena, st.else_start, st.else_len, out, depth + 2)?;
            }
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .WithBlock => {
            out.appendSlice("WithBlock {\n")?;
            writeStmtListTree(alloc, arena, st.body_start, st.body_len, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .Set => {
            out.appendSlice("Set {\n")?;
            writeExprTree(alloc, arena, st.target, out, depth + 1)?;
            writeExprTree(alloc, arena, st.expr, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .SetBlock => {
            out.appendSlice("SetBlock {\n")?;
            writeExprTree(alloc, arena, st.target, out, depth + 1)?;
            writeStmtListTree(alloc, arena, st.body_start, st.body_len, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .AutoEscape => {
            out.appendSlice("AutoEscape {\n")?;
            writeExprTree(alloc, arena, st.expr, out, depth + 1)?;
            writeStmtListTree(alloc, arena, st.body_start, st.body_len, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .FilterBlock => {
            out.appendSlice("FilterBlock {\n")?;
            writeExprTree(alloc, arena, st.filter_expr, out, depth + 1)?;
            writeStmtListTree(alloc, arena, st.body_start, st.body_len, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .Block => {
            out.appendSlice("Block(\"")?;
            out.appendSlice(st.name)?;
            out.appendSlice("\") {\n")?;
            writeStmtListTree(alloc, arena, st.body_start, st.body_len, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .Extends => {
            out.appendSlice("Extends {\n")?;
            writeExprTree(alloc, arena, st.expr, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .Include => {
            out.appendSlice("Include {\n")?;
            writeExprTree(alloc, arena, st.expr, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .Import => {
            out.appendSlice("Import(as=\"")?;
            out.appendSlice(st.name)?;
            out.appendSlice("\") {\n")?;
            writeExprTree(alloc, arena, st.expr, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .FromImport => {
            out.appendSlice("FromImport {\n")?;
            writeExprTree(alloc, arena, st.expr, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .Macro => {
            out.appendSlice("Macro(\"")?;
            out.appendSlice(st.name)?;
            out.appendSlice("\") {\n")?;
            writeStmtListTree(alloc, arena, st.body_start, st.body_len, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .CallBlock => {
            out.appendSlice("CallBlock {\n")?;
            writeExprTree(alloc, arena, st.expr, out, depth + 1)?;
            writeStmtListTree(alloc, arena, st.body_start, st.body_len, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .Do => {
            out.appendSlice("Do {\n")?;
            writeExprTree(alloc, arena, st.expr, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .Continue => out.appendSlice("Continue\n")?,
        .Break => out.appendSlice("Break\n")?,
    }
}

fn writeStmtListTree(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    start: u32,
    count: u32,
    out: *OwnedBytes,
    depth: usize,
)! {
    const list = arena.getStmtSlice(start, count);
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        writeStmtTree(alloc, arena, list[i], out, depth)?;
    }
}

fn writeExprTree(
    alloc: std.mem.Allocator,
    arena: *const AstArena,
    expr_id: ExprId,
    out: *OwnedBytes,
    depth: usize,
)! {
    if (expr_id == NO_NODE) return;
    const ex = arena.getExpr(expr_id);
    writePad(alloc, out, depth)?;

    switch (ex.kind) {
        .Var => {
            out.appendSlice("Var(")?;
            out.appendSlice(ex.name)?;
            out.appendSlice(")\n")?;
        },
        .Const => {
            out.appendSlice("Const(")?;
            appendReprString(alloc, out, ex.const_val)?;
            out.appendSlice(")\n")?;
        },
        .UnaryOp => {
            const op_s: []const u8 = if (ex.unary_op == UnaryOpKind.Not) "not" else "neg";
            out.appendSlice("UnaryOp(")?;
            out.appendSlice(op_s)?;
            out.appendSlice(") {\n")?;
            writeExprTree(alloc, arena, ex.lhs, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .BinOp => {
            out.appendSlice("BinOp(")?;
            out.appendSlice(binOpName(ex.bin_op))?;
            out.appendSlice(") {\n")?;
            writeExprTree(alloc, arena, ex.lhs, out, depth + 1)?;
            writeExprTree(alloc, arena, ex.rhs, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .IfExpr => {
            out.appendSlice("IfExpr {\n")?;
            writeExprTree(alloc, arena, ex.lhs, out, depth + 1)?;
            writeExprTree(alloc, arena, ex.rhs, out, depth + 1)?;
            if (ex.third != NO_NODE) writeExprTree(alloc, arena, ex.third, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .Filter => {
            out.appendSlice("Filter(")?;
            out.appendSlice(ex.name)?;
            out.appendSlice(") {\n")?;
            writeExprTree(alloc, arena, ex.lhs, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .Test => {
            out.appendSlice("Test(")?;
            out.appendSlice(ex.name)?;
            out.appendSlice(") {\n")?;
            writeExprTree(alloc, arena, ex.lhs, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .GetAttr => {
            out.appendSlice("GetAttr(.")?;
            out.appendSlice(ex.name)?;
            out.appendSlice(") {\n")?;
            writeExprTree(alloc, arena, ex.lhs, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .GetItem => {
            out.appendSlice("GetItem {\n")?;
            writeExprTree(alloc, arena, ex.lhs, out, depth + 1)?;
            writeExprTree(alloc, arena, ex.rhs, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .Slice => {
            out.appendSlice("Slice {\n")?;
            writeExprTree(alloc, arena, ex.lhs, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .Call => {
            out.appendSlice("Call {\n")?;
            writeExprTree(alloc, arena, ex.lhs, out, depth + 1)?;
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
        .List => {
            out.appendSlice("List [\n")?;
            const items = arena.getExprSlice(ex.items_start, ex.items_len);
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                writeExprTree(alloc, arena, items[i], out, depth + 1)?;
            }
            writePad(alloc, out, depth)?;
            out.appendSlice("]\n")?;
        },
        .Map, .Kwargs => {
            out.appendSlice(if (ex.kind == ExprKind.Kwargs) "Kwargs {\n" else "Map {\n")?;
            const pairs = arena.getExprPairsSlice(ex.pairs_start, ex.pairs_len);
            let i: usize = 0;
            while (i < pairs.len) : (i += 1) {
                writeExprTree(alloc, arena, pairs[i].key, out, depth + 1)?;
                writeExprTree(alloc, arena, pairs[i].val, out, depth + 1)?;
            }
            writePad(alloc, out, depth)?;
            out.appendSlice("}\n")?;
        },
    }
}

fn binOpName(op: BinOpKind): []const u8 {
    switch (op) {
        .Eq => return "==",
        .Ne => return "!=",
        .Lt => return "<",
        .Le => return "<=",
        .Gt => return ">",
        .Ge => return ">=",
        .ScAnd => return "and",
        .ScOr => return "or",
        .Add => return "+",
        .Sub => return "-",
        .Mul => return "*",
        .Div => return "/",
        .FloorDiv => return "//",
        .Rem => return "%",
        .Pow => return "**",
        .Concat => return "~",
        .In => return "in",
    }
}
