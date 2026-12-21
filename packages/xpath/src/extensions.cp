// Static XPath 1.0 AST analyzer, validator, constant folder, and compiled-expression cache.

const std = @import("std");
import { XPathError, NamespaceBinding } from "./types.cp";
import { ExprId, NULL_EXPR, Axis, BinaryOp, ExprKind, NodeTestKind, ExprArena, isReverseAxis } from "./ast.cp";
import { parseExpression } from "./parser.cp";

pub struct ExprStats {
    total_nodes: usize = 0,
    max_depth: usize = 0,
    location_paths: usize = 0,
    total_steps: usize = 0,
    predicate_count: usize = 0,
    function_calls: usize = 0,
    variable_refs: usize = 0,
    union_ops: usize = 0,
    uses_reverse_axis: bool = false,
    uses_descendant_axis: bool = false,
    uses_attributes: bool = false,
    uses_namespaces: bool = false,
    is_absolute: bool = false,
}

/// Computes static complexity and feature metrics for a parsed XPath AST.
pub fn analyzeExpression(arena: *const ExprArena): ExprStats {
    let stats = ExprStats{};
    if (arena.root == NULL_EXPR) return stats;
    analyzeRec(arena, arena.root, 1, &stats);
    return stats;
}

fn analyzeRec(arena: *const ExprArena, id: ExprId, depth: usize, stats: *ExprStats) {
    stats.total_nodes += 1;
    if (depth > stats.max_depth) stats.max_depth = depth;
    const e = arena.get(id);

    if (e.kind == ExprKind.VarRef) {
        stats.variable_refs += 1;
    } else if (e.kind == ExprKind.UnaryNeg) {
        if (e.lhs != NULL_EXPR) analyzeRec(arena, e.lhs, depth + 1, stats);
    } else if (e.kind == ExprKind.Binary) {
        if (e.bin_op == BinaryOp.Union) stats.union_ops += 1;
        if (e.lhs != NULL_EXPR) analyzeRec(arena, e.lhs, depth + 1, stats);
        if (e.rhs != NULL_EXPR) analyzeRec(arena, e.rhs, depth + 1, stats);
    } else if (e.kind == ExprKind.FunctionCall) {
        stats.function_calls += 1;
        let i: usize = 0;
        while (i < e.args.items.len) {
            analyzeRec(arena, e.args.items[i], depth + 1, stats);
            i += 1;
        }
    } else if (e.kind == ExprKind.LocationPath) {
        stats.location_paths += 1;
        if (e.is_absolute) stats.is_absolute = true;
        let s: usize = 0;
        while (s < e.steps.items.len) {
            const st = &e.steps.items[s];
            stats.total_steps += 1;
            if (isReverseAxis(st.axis)) stats.uses_reverse_axis = true;
            if (st.axis == Axis.Descendant or st.axis == Axis.DescendantOrSelf) stats.uses_descendant_axis = true;
            if (st.axis == Axis.Attribute) stats.uses_attributes = true;
            if (st.axis == Axis.Namespace or st.test_spec.prefix.len > 0) stats.uses_namespaces = true;
            let p: usize = 0;
            while (p < st.predicates.items.len) {
                stats.predicate_count += 1;
                analyzeRec(arena, st.predicates.items[p], depth + 1, stats);
                p += 1;
            }
            s += 1;
        }
    } else if (e.kind == ExprKind.FilterExpr) {
        if (e.lhs != NULL_EXPR) analyzeRec(arena, e.lhs, depth + 1, stats);
        let p: usize = 0;
        while (p < e.args.items.len) {
            stats.predicate_count += 1;
            analyzeRec(arena, e.args.items[p], depth + 1, stats);
            p += 1;
        }
    } else if (e.kind == ExprKind.PathExpr) {
        if (e.lhs != NULL_EXPR) analyzeRec(arena, e.lhs, depth + 1, stats);
        if (e.rhs != NULL_EXPR) analyzeRec(arena, e.rhs, depth + 1, stats);
    }
}

/// Checks whether a core XPath 1.0 function name exists and accepts `arity` arguments.
pub fn validateCoreFunctionArity(name: []const u8, arity: usize): bool {
    if (std.mem.eql(u8, name, "last") or std.mem.eql(u8, name, "position") or
        std.mem.eql(u8, name, "true") or std.mem.eql(u8, name, "false"))
    {
        return arity == 0;
    }
    if (std.mem.eql(u8, name, "local-name") or std.mem.eql(u8, name, "namespace-uri") or
        std.mem.eql(u8, name, "name") or std.mem.eql(u8, name, "string") or
        std.mem.eql(u8, name, "string-length") or std.mem.eql(u8, name, "normalize-space") or
        std.mem.eql(u8, name, "number"))
    {
        return arity <= 1;
    }
    if (std.mem.eql(u8, name, "count") or std.mem.eql(u8, name, "id") or
        std.mem.eql(u8, name, "boolean") or std.mem.eql(u8, name, "not") or
        std.mem.eql(u8, name, "lang") or std.mem.eql(u8, name, "sum") or
        std.mem.eql(u8, name, "floor") or std.mem.eql(u8, name, "ceiling") or
        std.mem.eql(u8, name, "round"))
    {
        return arity == 1;
    }
    if (std.mem.eql(u8, name, "starts-with") or std.mem.eql(u8, name, "contains") or
        std.mem.eql(u8, name, "substring-before") or std.mem.eql(u8, name, "substring-after"))
    {
        return arity == 2;
    }
    if (std.mem.eql(u8, name, "substring")) return arity == 2 or arity == 3;
    if (std.mem.eql(u8, name, "translate")) return arity == 3;
    if (std.mem.eql(u8, name, "concat")) return arity >= 2;
    return false;
}

pub fn isCoreFunctionName(name: []const u8): bool {
    return std.mem.eql(u8, name, "last") or std.mem.eql(u8, name, "position") or
        std.mem.eql(u8, name, "count") or std.mem.eql(u8, name, "id") or
        std.mem.eql(u8, name, "local-name") or std.mem.eql(u8, name, "namespace-uri") or
        std.mem.eql(u8, name, "name") or std.mem.eql(u8, name, "string") or
        std.mem.eql(u8, name, "concat") or std.mem.eql(u8, name, "starts-with") or
        std.mem.eql(u8, name, "contains") or std.mem.eql(u8, name, "substring-before") or
        std.mem.eql(u8, name, "substring-after") or std.mem.eql(u8, name, "substring") or
        std.mem.eql(u8, name, "string-length") or std.mem.eql(u8, name, "normalize-space") or
        std.mem.eql(u8, name, "translate") or std.mem.eql(u8, name, "boolean") or
        std.mem.eql(u8, name, "not") or std.mem.eql(u8, name, "true") or
        std.mem.eql(u8, name, "false") or std.mem.eql(u8, name, "lang") or
        std.mem.eql(u8, name, "number") or std.mem.eql(u8, name, "sum") or
        std.mem.eql(u8, name, "floor") or std.mem.eql(u8, name, "ceiling") or
        std.mem.eql(u8, name, "round");
}

/// Validates that all namespace prefixes, core function names, and arities in `arena` are well-formed.
pub fn validateExpression(arena: *const ExprArena, namespaces: []const NamespaceBinding): void ! XPathError {
    if (arena.root == NULL_EXPR) return XPathError.InvalidExpression;
    try validateRec(arena, arena.root, namespaces);
}

fn hasPrefix(namespaces: []const NamespaceBinding, prefix: []const u8): bool {
    if (prefix.len == 0 or std.mem.eql(u8, prefix, "xml")) return true;
    let i: usize = 0;
    while (i < namespaces.len) {
        if (std.mem.eql(u8, namespaces[i].prefix, prefix)) return true;
        i += 1;
    }
    return false;
}

fn validateRec(arena: *const ExprArena, id: ExprId, namespaces: []const NamespaceBinding): void ! XPathError {
    const e = arena.get(id);
    if (e.kind == ExprKind.UnaryNeg) {
        try validateRec(arena, e.lhs, namespaces);
    } else if (e.kind == ExprKind.Binary) {
        try validateRec(arena, e.lhs, namespaces);
        try validateRec(arena, e.rhs, namespaces);
    } else if (e.kind == ExprKind.FunctionCall) {
        if (e.prefix.len == 0 and isCoreFunctionName(e.text)) {
            if (!validateCoreFunctionArity(e.text, e.args.items.len)) return XPathError.InvalidArity;
        }
        let i: usize = 0;
        while (i < e.args.items.len) {
            try validateRec(arena, e.args.items[i], namespaces);
            i += 1;
        }
    } else if (e.kind == ExprKind.LocationPath) {
        let s: usize = 0;
        while (s < e.steps.items.len) {
            const st = &e.steps.items[s];
            if ((st.test_spec.kind == NodeTestKind.Name or st.test_spec.kind == NodeTestKind.PrefixWildcard) and
                st.test_spec.prefix.len > 0)
            {
                if (!hasPrefix(namespaces, st.test_spec.prefix)) return XPathError.UnboundPrefix;
            }
            let p: usize = 0;
            while (p < st.predicates.items.len) {
                try validateRec(arena, st.predicates.items[p], namespaces);
                p += 1;
            }
            s += 1;
        }
    } else if (e.kind == ExprKind.FilterExpr) {
        try validateRec(arena, e.lhs, namespaces);
        let p: usize = 0;
        while (p < e.args.items.len) {
            try validateRec(arena, e.args.items[p], namespaces);
            p += 1;
        }
    } else if (e.kind == ExprKind.PathExpr) {
        try validateRec(arena, e.lhs, namespaces);
        try validateRec(arena, e.rhs, namespaces);
    }
}

/// Performs bottom-up constant folding on pure numeric subexpressions in `arena`.
pub fn foldConstants(arena: *ExprArena): usize {
    if (arena.root == NULL_EXPR) return 0;
    let folded: usize = 0;
    foldRec(arena, arena.root, &folded);
    return folded;
}

fn foldRec(arena: *ExprArena, id: ExprId, folded: *usize) {
    const kind = arena.exprs.items[id].kind;
    if (kind == ExprKind.UnaryNeg) {
        const lhs_id = arena.exprs.items[id].lhs;
        foldRec(arena, lhs_id, folded);
        if (arena.exprs.items[lhs_id].kind == ExprKind.Number) {
            const val = -arena.exprs.items[lhs_id].num;
            arena.exprs.items[id].kind = ExprKind.Number;
            arena.exprs.items[id].num = val;
            arena.exprs.items[id].lhs = NULL_EXPR;
            folded.* += 1;
        }
    } else if (kind == ExprKind.Binary) {
        const lhs_id = arena.exprs.items[id].lhs;
        const rhs_id = arena.exprs.items[id].rhs;
        const op = arena.exprs.items[id].bin_op;
        foldRec(arena, lhs_id, folded);
        foldRec(arena, rhs_id, folded);
        if (arena.exprs.items[lhs_id].kind == ExprKind.Number and arena.exprs.items[rhs_id].kind == ExprKind.Number) {
            const ln = arena.exprs.items[lhs_id].num;
            const rn = arena.exprs.items[rhs_id].num;
            if (op == BinaryOp.Add or op == BinaryOp.Sub or op == BinaryOp.Mul or op == BinaryOp.Div or op == BinaryOp.Mod) {
                const res = if (op == BinaryOp.Add) ln + rn
                    else if (op == BinaryOp.Sub) ln - rn
                    else if (op == BinaryOp.Mul) ln * rn
                    else if (op == BinaryOp.Div) ln / rn
                    else @rem(ln, rn);
                arena.exprs.items[id].kind = ExprKind.Number;
                arena.exprs.items[id].num = res;
                arena.exprs.items[id].lhs = NULL_EXPR;
                arena.exprs.items[id].rhs = NULL_EXPR;
                folded.* += 1;
            }
        }
    } else if (kind == ExprKind.FunctionCall) {
        const argc = arena.exprs.items[id].args.items.len;
        let i: usize = 0;
        while (i < argc) {
            const aid = arena.exprs.items[id].args.items[i];
            foldRec(arena, aid, folded);
            i += 1;
        }
    } else if (kind == ExprKind.LocationPath) {
        const sc = arena.exprs.items[id].steps.items.len;
        let s: usize = 0;
        while (s < sc) {
            const pc = arena.exprs.items[id].steps.items[s].predicates.items.len;
            let p: usize = 0;
            while (p < pc) {
                const pid = arena.exprs.items[id].steps.items[s].predicates.items[p];
                foldRec(arena, pid, folded);
                p += 1;
            }
            s += 1;
        }
    } else if (kind == ExprKind.FilterExpr) {
        const lhs_id = arena.exprs.items[id].lhs;
        foldRec(arena, lhs_id, folded);
        const pc = arena.exprs.items[id].args.items.len;
        let p: usize = 0;
        while (p < pc) {
            const pid = arena.exprs.items[id].args.items[p];
            foldRec(arena, pid, folded);
            p += 1;
        }
    } else if (kind == ExprKind.PathExpr) {
        const lhs_id = arena.exprs.items[id].lhs;
        const rhs_id = arena.exprs.items[id].rhs;
        foldRec(arena, lhs_id, folded);
        foldRec(arena, rhs_id, folded);
    }
}

/// Extracts all unique variable names (`$var`) referenced in `arena`.
pub fn extractVariables(alloc: std.mem.Allocator, arena: *const ExprArena): ([][]const u8) ! XPathError {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(alloc);
    if (arena.root != NULL_EXPR) try collectVarsRec(alloc, arena, arena.root, &out);
    return out.toOwnedSlice(alloc) catch return XPathError.OutOfMemory;
}

fn appendUniqueStr(alloc: std.mem.Allocator, list: *std.ArrayList([]const u8), s: []const u8): void ! XPathError {
    let i: usize = 0;
    while (i < list.items.len) {
        if (std.mem.eql(u8, list.items[i], s)) return;
        i += 1;
    }
    list.append(alloc, s) catch return XPathError.OutOfMemory;
}

fn collectVarsRec(alloc: std.mem.Allocator, arena: *const ExprArena, id: ExprId, out: *std.ArrayList([]const u8)): void ! XPathError {
    const e = arena.get(id);
    if (e.kind == ExprKind.VarRef) {
        try appendUniqueStr(alloc, out, e.text);
    } else if (e.kind == ExprKind.UnaryNeg) {
        try collectVarsRec(alloc, arena, e.lhs, out);
    } else if (e.kind == ExprKind.Binary or e.kind == ExprKind.PathExpr) {
        try collectVarsRec(alloc, arena, e.lhs, out);
        try collectVarsRec(alloc, arena, e.rhs, out);
    } else if (e.kind == ExprKind.FunctionCall) {
        let i: usize = 0;
        while (i < e.args.items.len) {
            try collectVarsRec(alloc, arena, e.args.items[i], out);
            i += 1;
        }
    } else if (e.kind == ExprKind.FilterExpr) {
        try collectVarsRec(alloc, arena, e.lhs, out);
        let i: usize = 0;
        while (i < e.args.items.len) {
            try collectVarsRec(alloc, arena, e.args.items[i], out);
            i += 1;
        }
    } else if (e.kind == ExprKind.LocationPath) {
        let s: usize = 0;
        while (s < e.steps.items.len) {
            const st = &e.steps.items[s];
            let p: usize = 0;
            while (p < st.predicates.items.len) {
                try collectVarsRec(alloc, arena, st.predicates.items[p], out);
                p += 1;
            }
            s += 1;
        }
    }
}

/// Extracts all unique namespace prefixes referenced in `arena`.
pub fn extractPrefixes(alloc: std.mem.Allocator, arena: *const ExprArena): ([][]const u8) ! XPathError {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(alloc);
    if (arena.root != NULL_EXPR) try collectPrefixesRec(alloc, arena, arena.root, &out);
    return out.toOwnedSlice(alloc) catch return XPathError.OutOfMemory;
}

fn collectPrefixesRec(alloc: std.mem.Allocator, arena: *const ExprArena, id: ExprId, out: *std.ArrayList([]const u8)): void ! XPathError {
    const e = arena.get(id);
    if (e.kind == ExprKind.UnaryNeg) {
        try collectPrefixesRec(alloc, arena, e.lhs, out);
    } else if (e.kind == ExprKind.Binary or e.kind == ExprKind.PathExpr) {
        try collectPrefixesRec(alloc, arena, e.lhs, out);
        try collectPrefixesRec(alloc, arena, e.rhs, out);
    } else if (e.kind == ExprKind.FunctionCall) {
        if (e.prefix.len > 0) try appendUniqueStr(alloc, out, e.prefix);
        let i: usize = 0;
        while (i < e.args.items.len) {
            try collectPrefixesRec(alloc, arena, e.args.items[i], out);
            i += 1;
        }
    } else if (e.kind == ExprKind.FilterExpr) {
        try collectPrefixesRec(alloc, arena, e.lhs, out);
        let i: usize = 0;
        while (i < e.args.items.len) {
            try collectPrefixesRec(alloc, arena, e.args.items[i], out);
            i += 1;
        }
    } else if (e.kind == ExprKind.LocationPath) {
        let s: usize = 0;
        while (s < e.steps.items.len) {
            const st = &e.steps.items[s];
            if (st.test_spec.prefix.len > 0) try appendUniqueStr(alloc, out, st.test_spec.prefix);
            let p: usize = 0;
            while (p < st.predicates.items.len) {
                try collectPrefixesRec(alloc, arena, st.predicates.items[p], out);
                p += 1;
            }
            s += 1;
        }
    }
}

struct CacheEntry {
    key: []u8,
    arena: ExprArena,
}

/// Bounded compiled-expression cache for high-throughput repeated XPath evaluation.
pub struct XPathCache {
    alloc: std.mem.Allocator,
    max_entries: usize,
    entries: std.ArrayList(CacheEntry) = std.ArrayList(CacheEntry).empty,
    hits: usize = 0,
    misses: usize = 0,

    pub static fn init(alloc: std.mem.Allocator, max_entries: usize): XPathCache {
        return XPathCache{ .alloc = alloc, .max_entries = @max(max_entries, 1) };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            unsafe { _.alloc.free(_.entries.items[i].key); }
            _.entries.items[i].arena.deinit();
            i += 1;
        }
        _.entries.deinit(_.alloc);
    }

    pub fn getOrParse(*_, expr_str: []const u8): (*const ExprArena) ! XPathError {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, expr_str)) {
                _.hits += 1;
                return &_.entries.items[i].arena;
            }
            i += 1;
        }
        _.misses += 1;
        if (_.entries.items.len >= _.max_entries) {
            unsafe { _.alloc.free(_.entries.items[0].key); }
            _.entries.items[0].arena.deinit();
            * = _.entries.orderedRemove(0);
        }
        const key = unsafe { _.alloc.dupe(u8, expr_str) } catch return XPathError.OutOfMemory;
        errdefer { unsafe { _.alloc.free(key); } }
        let arena = try parseExpression(_.alloc, expr_str);
        errdefer arena.deinit();
        _.entries.append(_.alloc, CacheEntry{ .key = key, .arena = arena }) catch return XPathError.OutOfMemory;
        return &_.entries.items[_.entries.items.len - 1].arena;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}
