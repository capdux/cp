// KaTeX AST Serializer, Inspector, Validator & Chemistry Helper
// Pure CP utilities for AST round-tripping, inspection, and \ce chemistry formatting
const std = @import("std");
import { Mode } from "./types.cp";
import { SettingsOptions } from "./settings.cp";
import { NodePool, ParseNode, NodeType, NO_NODE } from "./nodes.cp";
import { Parser } from "./parser.cp";
import { Settings } from "./settings.cp";
import { isAsciiAlpha, isAsciiDigit } from "./utils.cp";

pub struct AstStats {
    totalNodes: usize = 0,
    maxDepth: usize = 0,
    fracCount: usize = 0,
    sqrtCount: usize = 0,
    supSubCount: usize = 0,
    arrayCount: usize = 0,
    opCount: usize = 0,
    symbolCount: usize = 0,
}

/// Collect structural statistics from a parsed KaTeX AST.
pub fn inspectAst(pool: *const NodePool, roots: []const u32): AstStats {
    let stats = AstStats{};
    for (rid of roots) {
        walkStats(pool, rid, 1, &stats);
    }
    return stats;
}

fn walkStats(pool: *const NodePool, id: u32, depth: usize, stats: *AstStats) {
    if (id == NO_NODE) return;
    stats.totalNodes += 1;
    if (depth > stats.maxDepth) stats.maxDepth = depth;
    const n = pool.get(id);
    switch (n.kind) {
        .genfrac => stats.fracCount += 1,
        .sqrt => stats.sqrtCount += 1,
        .supsub => stats.supSubCount += 1,
        .array => stats.arrayCount += 1,
        .op, .operatorname => stats.opCount += 1,
        .mathord, .textord, .atom => stats.symbolCount += 1,
        else => {},
    }
    walkStats(pool, n.base, depth + 1, stats);
    walkStats(pool, n.sup, depth + 1, stats);
    walkStats(pool, n.sub, depth + 1, stats);
    walkStats(pool, n.numer, depth + 1, stats);
    walkStats(pool, n.denom, depth + 1, stats);
    walkStats(pool, n.index, depth + 1, stats);
    walkStats(pool, n.bodyNode, depth + 1, stats);
    walkStats(pool, n.below, depth + 1, stats);
    for (cid of n.children.items) {
        walkStats(pool, cid, depth + 1, stats);
    }
    for (row of n.rows.items) {
        for (cid of row.cells.items) {
            walkStats(pool, cid, depth + 1, stats);
        }
    }
}

/// Serialize a KaTeX AST back into canonical LaTeX source.
pub fn astToTex(allocator: std.mem.Allocator, pool: *const NodePool, roots: []const u32): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    for (rid of roots) {
        try writeNodeTex(allocator, pool, rid, &out);
    }
    return try out.toOwnedSlice(allocator);
}

fn writeNodeTex(allocator: std.mem.Allocator, pool: *const NodePool, id: u32, out: *std.ArrayListUnmanaged(u8)): anyerror!void {
    if (id == NO_NODE) return;
    const n = pool.get(id);
    switch (n.kind) {
        .ordgroup => {
            try out.append(allocator, '{');
            for (cid of n.children.items) {
                try writeNodeTex(allocator, pool, cid, out);
            }
            try out.append(allocator, '}');
        },
        .mathord, .textord, .atom, .spacing => {
            try out.appendSlice(allocator, n.text);
        },
        .supsub => {
            try writeNodeTex(allocator, pool, n.base, out);
            if (n.sub != NO_NODE) {
                try out.append(allocator, '_');
                try writeNodeTex(allocator, pool, n.sub, out);
            }
            if (n.sup != NO_NODE) {
                try out.append(allocator, '^');
                try writeNodeTex(allocator, pool, n.sup, out);
            }
        },
        .genfrac => {
            if (n.hasBarLine) {
                try out.appendSlice(allocator, "\\frac{");
            } else {
                try out.appendSlice(allocator, "\\binom{");
            }
            try writeNodeTex(allocator, pool, n.numer, out);
            try out.appendSlice(allocator, "}{");
            try writeNodeTex(allocator, pool, n.denom, out);
            try out.append(allocator, '}');
        },
        .sqrt => {
            try out.appendSlice(allocator, "\\sqrt");
            if (n.index != NO_NODE) {
                try out.append(allocator, '[');
                try writeNodeTex(allocator, pool, n.index, out);
                try out.append(allocator, ']');
            }
            try out.append(allocator, '{');
            try writeNodeTex(allocator, pool, n.bodyNode, out);
            try out.append(allocator, '}');
        },
        .accent, .accentUnder => {
            try out.appendSlice(allocator, n.label);
            try out.append(allocator, '{');
            try writeNodeTex(allocator, pool, n.base, out);
            try out.append(allocator, '}');
        },
        .op => {
            try out.appendSlice(allocator, n.text);
        },
        .operatorname => {
            try out.appendSlice(allocator, "\\operatorname{");
            try writeNodeTex(allocator, pool, n.bodyNode, out);
            try out.append(allocator, '}');
        },
        .leftright => {
            try out.appendSlice(allocator, "\\left");
            try out.appendSlice(allocator, n.delim);
            for (cid of n.children.items) {
                try writeNodeTex(allocator, pool, cid, out);
            }
            try out.appendSlice(allocator, "\\right");
            try out.appendSlice(allocator, n.rightDelim);
        },
        .color => {
            try out.appendSlice(allocator, "\\textcolor{");
            try out.appendSlice(allocator, n.color);
            try out.appendSlice(allocator, "}{");
            for (cid of n.children.items) {
                try writeNodeTex(allocator, pool, cid, out);
            }
            try out.append(allocator, '}');
        },
        .font => {
            try out.append(allocator, '\\');
            try out.appendSlice(allocator, n.font);
            try out.append(allocator, '{');
            try writeNodeTex(allocator, pool, n.bodyNode, out);
            try out.append(allocator, '}');
        },
        .overline => {
            try out.appendSlice(allocator, "\\overline{");
            try writeNodeTex(allocator, pool, n.bodyNode, out);
            try out.append(allocator, '}');
        },
        .underline => {
            try out.appendSlice(allocator, "\\underline{");
            try writeNodeTex(allocator, pool, n.bodyNode, out);
            try out.append(allocator, '}');
        },
        .array => {
            try out.appendSlice(allocator, "\\begin{");
            try out.appendSlice(allocator, n.label);
            try out.appendSlice(allocator, "}");
            let rIdx: usize = 0;
            while (rIdx < n.rows.items.len) {
                if (rIdx > 0) try out.appendSlice(allocator, " \\\\ ");
                const row = &n.rows.items[rIdx];
                let cIdx: usize = 0;
                while (cIdx < row.cells.items.len) {
                    if (cIdx > 0) try out.appendSlice(allocator, " & ");
                    try writeNodeTex(allocator, pool, row.cells.items[cIdx], out);
                    cIdx += 1;
                }
                rIdx += 1;
            }
            try out.appendSlice(allocator, "\\end{");
            try out.appendSlice(allocator, n.label);
            try out.append(allocator, '}');
        },
        .text, .hbox => {
            try out.appendSlice(allocator, "\\text{");
            try writeNodeTex(allocator, pool, n.bodyNode, out);
            try out.append(allocator, '}');
        },
        else => {
            if (n.bodyNode != NO_NODE) {
                try writeNodeTex(allocator, pool, n.bodyNode, out);
            }
        },
    }
}

/// Validate a TeX expression without generating HTML/MathML output.
pub fn validateTex(allocator: std.mem.Allocator, expression: []const u8, opts: SettingsOptions): bool {
    const settings = Settings.init(opts);
    let parser = Parser.init(allocator, expression, settings) catch return false;
    defer parser.deinit();
    const roots = parser.parse() catch return false;
    allocator.free(roots);
    return true;
}

/// Convert a simple chemical formula (like `H2O`, `CO2 + C -> 2 CO`, `SO4^2-`) into LaTeX math.
pub fn formatChemicalFormula(allocator: std.mem.Allocator, formula: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    let prevWasElement = false;
    while (i < formula.len) {
        // Reaction arrows: <->, <=>, ->, <-
        if (i + 3 <= formula.len && std.mem.eql(u8, formula[i .. i + 3], "<=>")) {
            try out.appendSlice(allocator, "\\rightleftharpoons ");
            prevWasElement = false;
            i += 3;
            continue;
        }
        if (i + 3 <= formula.len && std.mem.eql(u8, formula[i .. i + 3], "<->")) {
            try out.appendSlice(allocator, "\\leftrightarrow ");
            prevWasElement = false;
            i += 3;
            continue;
        }
        if (i + 2 <= formula.len && std.mem.eql(u8, formula[i .. i + 2], "->")) {
            try out.appendSlice(allocator, "\\rightarrow ");
            prevWasElement = false;
            i += 2;
            continue;
        }
        if (i + 2 <= formula.len && std.mem.eql(u8, formula[i .. i + 2], "<-")) {
            try out.appendSlice(allocator, "\\leftarrow ");
            prevWasElement = false;
            i += 2;
            continue;
        }

        const c = formula[i];
        if (isAsciiAlpha(c)) {
            const start = i;
            i += 1;
            while (i < formula.len && (formula[i] >= 'a' && formula[i] <= 'z')) {
                i += 1;
            }
            try out.appendSlice(allocator, "\\mathrm{");
            try out.appendSlice(allocator, formula[start..i]);
            try out.append(allocator, '}');
            prevWasElement = true;
            continue;
        }

        if (isAsciiDigit(c) && prevWasElement) {
            const start = i;
            while (i < formula.len && isAsciiDigit(formula[i])) {
                i += 1;
            }
            try out.appendSlice(allocator, "_{");
            try out.appendSlice(allocator, formula[start..i]);
            try out.append(allocator, '}');
            prevWasElement = false;
            continue;
        }

        if (c == '^') {
            i += 1;
            const start = i;
            while (i < formula.len && formula[i] != ' ') {
                i += 1;
            }
            try out.appendSlice(allocator, "^{");
            try out.appendSlice(allocator, formula[start..i]);
            try out.append(allocator, '}');
            prevWasElement = false;
            continue;
        }

        if (c == ' ') {
            try out.appendSlice(allocator, "\\,");
            prevWasElement = false;
            i += 1;
            continue;
        }

        try out.append(allocator, c);
        if (c == ')') {
            prevWasElement = true;
        } else {
            prevWasElement = false;
        }
        i += 1;
    }

    return try out.toOwnedSlice(allocator);
}
