// packages/askama-parser/src/printer.cp — AST formatting, whitespace normalization, and template dependency analysis
const std = @import("std");
import {
    Whitespace,
    Ws,
} from "./span.cp";
import {
    ExprId,
    ExprKind,
    ExprArena,
} from "./expr.cp";
import {
    TargetId,
    TargetKind,
    TargetArena,
} from "./target.cp";
import {
    NodeId,
    NodeKind,
    Node,
} from "./node.cp";
import {
    Ast,
} from "./parser.cp";

/// Summary statistics extracted from a parsed `Ast`.
pub struct TemplateStats {
    pub totalNodes: usize,
    pub totalExprs: usize,
    pub totalTargets: usize,
    pub litNodes: usize,
    pub exprTags: usize,
    pub commentNodes: usize,
    pub ifNodes: usize,
    pub loopNodes: usize,
    pub matchNodes: usize,
    pub blockDefs: usize,
    pub macroDefs: usize,
    pub includeCount: usize,
    pub importCount: usize,
    pub hasExtends: bool,

    pub static fn collect(ast: *const Ast): TemplateStats {
        let stats = TemplateStats {
            totalNodes: ast.nodeCount(),
            totalExprs: ast.exprCount(),
            totalTargets: ast.targetCount(),
            litNodes: 0,
            exprTags: 0,
            commentNodes: 0,
            ifNodes: 0,
            loopNodes: 0,
            matchNodes: 0,
            blockDefs: 0,
            macroDefs: 0,
            includeCount: 0,
            importCount: 0,
            hasExtends: false,
        };
        let i: usize = 0;
        while (i < ast.nodes.nodes.items.len) {
            switch (ast.nodes.nodes.items[i].kind) {
                .Lit => { stats.litNodes += 1; },
                .Expr => { stats.exprTags += 1; },
                .Comment => { stats.commentNodes += 1; },
                .If => { stats.ifNodes += 1; },
                .Loop => { stats.loopNodes += 1; },
                .Match => { stats.matchNodes += 1; },
                .BlockDef => { stats.blockDefs += 1; },
                .Macro => { stats.macroDefs += 1; },
                .Include => { stats.includeCount += 1; },
                .Import => { stats.importCount += 1; },
                .Extends => { stats.hasExtends = true; },
                else => {},
            }
            i += 1;
        }
        return stats;
    }
}

/// Format an `ExprId` as a canonical S-expression string for debugging and testing.
pub fn formatExprSexp(
    exprs: *const ExprArena,
    targets: *const TargetArena,
    id: ExprId,
    out: *std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
): bool {
    const n = exprs.get(id);
    switch (n.kind) {
        .BoolLit, .NumLit, .Var, .Path => {
            out.appendSlice(allocator, n.text) catch return false;
        },
        .Wildcard => {
            out.appendSlice(allocator, "_") catch return false;
        },
        .StrLit => {
            out.append(allocator, '"') catch return false;
            out.appendSlice(allocator, n.text) catch return false;
            out.append(allocator, '"') catch return false;
        },
        .CharLit => {
            out.append(allocator, '\'') catch return false;
            out.appendSlice(allocator, n.text) catch return false;
            out.append(allocator, '\'') catch return false;
        },
        .Group => {
            out.appendSlice(allocator, "(group ") catch return false;
            if (inner := n.lhs) {
                if (!formatExprSexp(exprs, targets, inner, out, allocator)) return false;
            }
            out.append(allocator, ')') catch return false;
        },
        .Unary => {
            out.append(allocator, '(') catch return false;
            out.appendSlice(allocator, n.unaryOp.asStr()) catch return false;
            out.append(allocator, ' ') catch return false;
            if (inner := n.lhs) {
                if (!formatExprSexp(exprs, targets, inner, out, allocator)) return false;
            }
            out.append(allocator, ')') catch return false;
        },
        .BinOp => {
            out.append(allocator, '(') catch return false;
            out.appendSlice(allocator, n.binOp.asStr()) catch return false;
            out.append(allocator, ' ') catch return false;
            if (l := n.lhs) {
                if (!formatExprSexp(exprs, targets, l, out, allocator)) return false;
            }
            out.append(allocator, ' ') catch return false;
            if (r := n.rhs) {
                if (!formatExprSexp(exprs, targets, r, out, allocator)) return false;
            }
            out.append(allocator, ')') catch return false;
        },
        .Filter => {
            out.appendSlice(allocator, "(filter ") catch return false;
            out.appendSlice(allocator, n.text) catch return false;
            const args = exprs.argsOf(id);
            let i: usize = 0;
            while (i < args.len) {
                out.append(allocator, ' ') catch return false;
                if (!formatExprSexp(exprs, targets, args[i], out, allocator)) return false;
                i += 1;
            }
            out.append(allocator, ')') catch return false;
        },
        .Attr => {
            out.appendSlice(allocator, "(attr ") catch return false;
            if (l := n.lhs) {
                if (!formatExprSexp(exprs, targets, l, out, allocator)) return false;
            }
            out.append(allocator, ' ') catch return false;
            out.appendSlice(allocator, n.text) catch return false;
            out.append(allocator, ')') catch return false;
        },
        .Index => {
            out.appendSlice(allocator, "(index ") catch return false;
            if (l := n.lhs) {
                if (!formatExprSexp(exprs, targets, l, out, allocator)) return false;
            }
            out.append(allocator, ' ') catch return false;
            if (r := n.rhs) {
                if (!formatExprSexp(exprs, targets, r, out, allocator)) return false;
            }
            out.append(allocator, ')') catch return false;
        },
        .Call => {
            out.appendSlice(allocator, "(call ") catch return false;
            if (l := n.lhs) {
                if (!formatExprSexp(exprs, targets, l, out, allocator)) return false;
            }
            const args = exprs.argsOf(id);
            let i: usize = 0;
            while (i < args.len) {
                out.append(allocator, ' ') catch return false;
                if (!formatExprSexp(exprs, targets, args[i], out, allocator)) return false;
                i += 1;
            }
            out.append(allocator, ')') catch return false;
        },
        .Range => {
            out.append(allocator, '(') catch return false;
            out.appendSlice(allocator, n.rangeKind.asStr()) catch return false;
            if (l := n.lhs) {
                out.append(allocator, ' ') catch return false;
                if (!formatExprSexp(exprs, targets, l, out, allocator)) return false;
            }
            if (r := n.rhs) {
                out.append(allocator, ' ') catch return false;
                if (!formatExprSexp(exprs, targets, r, out, allocator)) return false;
            }
            out.append(allocator, ')') catch return false;
        },
        .Try => {
            out.appendSlice(allocator, "(try ") catch return false;
            if (l := n.lhs) {
                if (!formatExprSexp(exprs, targets, l, out, allocator)) return false;
            }
            out.append(allocator, ')') catch return false;
        },
        .As => {
            out.appendSlice(allocator, "(as ") catch return false;
            if (l := n.lhs) {
                if (!formatExprSexp(exprs, targets, l, out, allocator)) return false;
            }
            out.append(allocator, ' ') catch return false;
            out.appendSlice(allocator, n.text) catch return false;
            out.append(allocator, ')') catch return false;
        },
        .Concat => {
            out.appendSlice(allocator, "(~") catch return false;
            const args = exprs.argsOf(id);
            let i: usize = 0;
            while (i < args.len) {
                out.append(allocator, ' ') catch return false;
                if (!formatExprSexp(exprs, targets, args[i], out, allocator)) return false;
                i += 1;
            }
            out.append(allocator, ')') catch return false;
        },
        .Array, .Tuple => {
            out.appendSlice(allocator, if (n.kind == .Array) "(array" else "(tuple") catch return false;
            const args = exprs.argsOf(id);
            let i: usize = 0;
            while (i < args.len) {
                out.append(allocator, ' ') catch return false;
                if (!formatExprSexp(exprs, targets, args[i], out, allocator)) return false;
                i += 1;
            }
            out.append(allocator, ')') catch return false;
        },
        .ArrayRepeat => {
            out.appendSlice(allocator, "(repeat ") catch return false;
            if (l := n.lhs) {
                if (!formatExprSexp(exprs, targets, l, out, allocator)) return false;
            }
            out.append(allocator, ' ') catch return false;
            if (r := n.rhs) {
                if (!formatExprSexp(exprs, targets, r, out, allocator)) return false;
            }
            out.append(allocator, ')') catch return false;
        },
        .LetCond => {
            out.appendSlice(allocator, "(let ") catch return false;
            if (tid := n.targetId) {
                if (!formatTargetSexp(targets, tid, out, allocator)) return false;
            }
            out.append(allocator, ' ') catch return false;
            if (l := n.lhs) {
                if (!formatExprSexp(exprs, targets, l, out, allocator)) return false;
            }
            out.append(allocator, ')') catch return false;
        },
        .RustMacro => {
            out.appendSlice(allocator, "(macro! ") catch return false;
            out.appendSlice(allocator, n.text) catch return false;
            out.append(allocator, ')') catch return false;
        },
        else => {
            out.appendSlice(allocator, "(expr)") catch return false;
        },
    }
    return true;
}

/// Format a `TargetId` as a canonical S-expression string.
pub fn formatTargetSexp(
    targets: *const TargetArena,
    id: TargetId,
    out: *std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
): bool {
    const n = targets.get(id);
    switch (n.kind) {
        .Name, .Path, .NumLit, .BoolLit => {
            out.appendSlice(allocator, n.text) catch return false;
        },
        .StrLit => {
            out.append(allocator, '"') catch return false;
            out.appendSlice(allocator, n.text) catch return false;
            out.append(allocator, '"') catch return false;
        },
        .CharLit => {
            out.append(allocator, '\'') catch return false;
            out.appendSlice(allocator, n.text) catch return false;
            out.append(allocator, '\'') catch return false;
        },
        .Placeholder => {
            out.appendSlice(allocator, "_") catch return false;
        },
        .Rest => {
            out.appendSlice(allocator, "..") catch return false;
        },
        .Or => {
            out.appendSlice(allocator, "(or") catch return false;
            const ch = targets.childrenOf(id);
            let i: usize = 0;
            while (i < ch.len) {
                out.append(allocator, ' ') catch return false;
                if (!formatTargetSexp(targets, ch[i], out, allocator)) return false;
                i += 1;
            }
            out.append(allocator, ')') catch return false;
        },
        .Tuple => {
            out.appendSlice(allocator, "(tuple") catch return false;
            if (n.text.len > 0) {
                out.append(allocator, ' ') catch return false;
                out.appendSlice(allocator, n.text) catch return false;
            }
            const ch = targets.childrenOf(id);
            let i: usize = 0;
            while (i < ch.len) {
                out.append(allocator, ' ') catch return false;
                if (!formatTargetSexp(targets, ch[i], out, allocator)) return false;
                i += 1;
            }
            out.append(allocator, ')') catch return false;
        },
        .Array => {
            out.appendSlice(allocator, "(array") catch return false;
            const ch = targets.childrenOf(id);
            let i: usize = 0;
            while (i < ch.len) {
                out.append(allocator, ' ') catch return false;
                if (!formatTargetSexp(targets, ch[i], out, allocator)) return false;
                i += 1;
            }
            out.append(allocator, ')') catch return false;
        },
        .Struct => {
            out.appendSlice(allocator, "(struct ") catch return false;
            out.appendSlice(allocator, n.text) catch return false;
            const fs = targets.fieldsOf(id);
            let i: usize = 0;
            while (i < fs.len) {
                out.append(allocator, ' ') catch return false;
                out.appendSlice(allocator, fs[i].fieldName) catch return false;
                out.append(allocator, ':') catch return false;
                if (!formatTargetSexp(targets, fs[i].target, out, allocator)) return false;
                i += 1;
            }
            out.append(allocator, ')') catch return false;
        },
        .Ref => {
            out.appendSlice(allocator, "(& ") catch return false;
            const ch = targets.childrenOf(id);
            if (ch.len > 0) {
                if (!formatTargetSexp(targets, ch[0], out, allocator)) return false;
            }
            out.append(allocator, ')') catch return false;
        },
        .Mut => {
            out.appendSlice(allocator, "(mut ") catch return false;
            const ch = targets.childrenOf(id);
            if (ch.len > 0) {
                if (!formatTargetSexp(targets, ch[0], out, allocator)) return false;
            }
            out.append(allocator, ')') catch return false;
        },
    }
    return true;
}

/// Apply whitespace control (`Suppress`, `Minimize`, `Preserve`) to a `Lit` node's
/// leading/trailing whitespace based on adjacent tag `Ws` modifiers.
pub fn applyWhitespaceControl(ws: Whitespace, rawWs: []const u8): []const u8 {
    return switch (ws) {
        .Preserve => rawWs,
        .Suppress => "",
        .Minimize => if (rawWs.len == 0) "" else if (containsNewline(rawWs)) "\n" else " ",
    };
}

fn containsNewline(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '\n') return true;
        i += 1;
    }
    return false;
}
