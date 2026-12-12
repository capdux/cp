// packages/lalrpop/src/parse_tree_eval.cp
// Concrete Parse Tree (CST) utilities for lalrpop@0.23.2:
// - S-expression serializer (`formatParseTreeSExpr`)
// - Indented tree pretty-printer (`formatParseTreePretty`)
// - JSON serializer (`formatParseTreeJson`)
// - Graphviz DOT tree exporter (`exportParseTreeDot`)
// - Rightmost derivation trace formatter (`formatDerivationSteps`)
// - Parse tree metrics (depth, leaf count, internal node count) & leaf text reconstruction

import { LalrpopError, StringBuf } from "./session.cp";
import { NormGrammar } from "./grammar_ast.cp";
import { ParseNode, ParseTreeResult } from "./lr1_codegen_ascent.cp";

pub struct ParseTreeMetrics {
    total_nodes: usize;
    leaf_nodes: usize;
    internal_nodes: usize;
    max_depth: usize;
    num_reductions: usize;
}

/// Compute structural metrics (depth, leaves, internal nodes) of a `ParseTreeResult`.
pub fn computeParseTreeMetrics(tree: *const ParseTreeResult): ParseTreeMetrics {
    if (tree.nodes.len == 0) {
        return ParseTreeMetrics {
            total_nodes: 0,
            leaf_nodes: 0,
            internal_nodes: 0,
            max_depth: 0,
            num_reductions: tree.reductions.len,
        };
    }
    let leaves: usize = 0;
    let internal: usize = 0;
    let i: usize = 0;
    while (i < tree.nodes.len) {
        if (tree.nodes[i].is_terminal) leaves += 1;
        else internal += 1;
        i += 1;
    }
    let depth = nodeDepth(tree.nodes, tree.root);
    return ParseTreeMetrics {
        total_nodes: tree.nodes.len,
        leaf_nodes: leaves,
        internal_nodes: internal,
        max_depth: depth,
        num_reductions: tree.reductions.len,
    };
}

fn nodeDepth(nodes: []const ParseNode, idx: usize): usize {
    if (idx >= nodes.len) return 0;
    let n = nodes[idx];
    if (n.children.len == 0) return 1;
    let max_c: usize = 0;
    let i: usize = 0;
    while (i < n.children.len) {
        let d = nodeDepth(nodes, n.children[i]);
        if (d > max_c) max_c = d;
        i += 1;
    }
    return 1 + max_c;
}

/// Format a `ParseTreeResult` as a compact S-expression (e.g. `(Expr (Term "1") "+" (Term "2"))`).
pub fn formatParseTreeSExpr(alloc: std.mem.Allocator, tree: *const ParseTreeResult): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);
    if (tree.nodes.len > 0) {
        try writeSExprNode(alloc, &sb, tree.nodes, tree.root);
    }
    return try sb.toOwnedSlice(alloc);
}

fn writeSExprNode(alloc: std.mem.Allocator, sb: *StringBuf, nodes: []const ParseNode, idx: usize): LalrpopError!void {
    if (idx >= nodes.len) return;
    let n = nodes[idx];
    if (n.is_terminal) {
        try sb.pushByte(alloc, '"');
        try sb.pushStr(alloc, n.text);
        try sb.pushByte(alloc, '"');
        return;
    }
    try sb.pushByte(alloc, '(');
    try sb.pushStr(alloc, n.text);
    let i: usize = 0;
    while (i < n.children.len) {
        try sb.pushByte(alloc, ' ');
        try writeSExprNode(alloc, sb, nodes, n.children[i]);
        i += 1;
    }
    try sb.pushByte(alloc, ')');
}

/// Format a `ParseTreeResult` as an indented multi-line ASCII tree.
pub fn formatParseTreePretty(alloc: std.mem.Allocator, tree: *const ParseTreeResult): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);
    if (tree.nodes.len > 0) {
        try writePrettyNode(alloc, &sb, tree.nodes, tree.root, 0);
    }
    return try sb.toOwnedSlice(alloc);
}

fn writePrettyNode(alloc: std.mem.Allocator, sb: *StringBuf, nodes: []const ParseNode, idx: usize, depth: usize): LalrpopError!void {
    if (idx >= nodes.len) return;
    let k: usize = 0;
    while (k < depth) {
        try sb.pushStr(alloc, "  ");
        k += 1;
    }
    let n = nodes[idx];
    if (n.is_terminal) {
        try sb.pushStr(alloc, "TOKEN \"");
        try sb.pushStr(alloc, n.text);
        try sb.pushStr(alloc, "\" [");
        try sb.pushUsize(alloc, n.span.start);
        try sb.pushStr(alloc, "..");
        try sb.pushUsize(alloc, n.span.end);
        try sb.pushStr(alloc, "]\n");
    } else {
        try sb.pushStr(alloc, n.text);
        try sb.pushStr(alloc, " (P");
        try sb.pushUsize(alloc, n.production_id);
        try sb.pushStr(alloc, ")\n");
        let i: usize = 0;
        while (i < n.children.len) {
            try writePrettyNode(alloc, sb, nodes, n.children[i], depth + 1);
            i += 1;
        }
    }
}

/// Serialize a `ParseTreeResult` to structured JSON.
pub fn formatParseTreeJson(alloc: std.mem.Allocator, tree: *const ParseTreeResult): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);
    if (tree.nodes.len == 0) {
        try sb.pushStr(alloc, "null");
    } else {
        try writeJsonNode(alloc, &sb, tree.nodes, tree.root);
    }
    return try sb.toOwnedSlice(alloc);
}

fn writeJsonEscaped(alloc: std.mem.Allocator, sb: *StringBuf, s: []const u8): LalrpopError!void {
    try sb.pushByte(alloc, '"');
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        if (c == '"') try sb.pushStr(alloc, "\\\"");
        else if (c == '\\') try sb.pushStr(alloc, "\\\\");
        else if (c == '\n') try sb.pushStr(alloc, "\\n");
        else if (c == '\t') try sb.pushStr(alloc, "\\t");
        else try sb.pushByte(alloc, c);
        i += 1;
    }
    try sb.pushByte(alloc, '"');
}

fn writeJsonNode(alloc: std.mem.Allocator, sb: *StringBuf, nodes: []const ParseNode, idx: usize): LalrpopError!void {
    if (idx >= nodes.len) {
        try sb.pushStr(alloc, "null");
        return;
    }
    let n = nodes[idx];
    if (n.is_terminal) {
        try sb.pushStr(alloc, "{\"kind\":\"token\",\"text\":");
        try writeJsonEscaped(alloc, sb, n.text);
        try sb.pushStr(alloc, ",\"start\":");
        try sb.pushUsize(alloc, n.span.start);
        try sb.pushStr(alloc, ",\"end\":");
        try sb.pushUsize(alloc, n.span.end);
        try sb.pushByte(alloc, '}');
        return;
    }
    try sb.pushStr(alloc, "{\"kind\":\"node\",\"rule\":");
    try writeJsonEscaped(alloc, sb, n.text);
    try sb.pushStr(alloc, ",\"prod\":");
    try sb.pushUsize(alloc, n.production_id);
    try sb.pushStr(alloc, ",\"children\":[");
    let i: usize = 0;
    while (i < n.children.len) {
        if (i > 0) try sb.pushByte(alloc, ',');
        try writeJsonNode(alloc, sb, nodes, n.children[i]);
        i += 1;
    }
    try sb.pushStr(alloc, "]}");
}

/// Export a `ParseTreeResult` as a Graphviz DOT graph.
pub fn exportParseTreeDot(alloc: std.mem.Allocator, tree: *const ParseTreeResult): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);
    try sb.pushStr(alloc, "digraph ParseTree {\n");
    let i: usize = 0;
    while (i < tree.nodes.len) {
        let n = tree.nodes[i];
        try sb.pushStr(alloc, "  N");
        try sb.pushUsize(alloc, i);
        try sb.pushStr(alloc, " [label=\"");
        try sb.pushStr(alloc, n.text);
        try sb.pushStr(alloc, "\"");
        if (n.is_terminal) try sb.pushStr(alloc, ", shape=ellipse");
        else try sb.pushStr(alloc, ", shape=box");
        try sb.pushStr(alloc, "];\n");
        let k: usize = 0;
        while (k < n.children.len) {
            try sb.pushStr(alloc, "  N");
            try sb.pushUsize(alloc, i);
            try sb.pushStr(alloc, " -> N");
            try sb.pushUsize(alloc, n.children[k]);
            try sb.pushStr(alloc, ";\n");
            k += 1;
        }
        i += 1;
    }
    try sb.pushStr(alloc, "}\n");
    return try sb.toOwnedSlice(alloc);
}

/// Reconstruct the concatenated leaf token text separated by spaces.
pub fn collectLeafTokens(alloc: std.mem.Allocator, tree: *const ParseTreeResult): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);
    let first = true;
    if (tree.nodes.len > 0) {
        try collectLeavesRec(alloc, &sb, tree.nodes, tree.root, &first);
    }
    return try sb.toOwnedSlice(alloc);
}

fn collectLeavesRec(alloc: std.mem.Allocator, sb: *StringBuf, nodes: []const ParseNode, idx: usize, first: *bool): LalrpopError!void {
    if (idx >= nodes.len) return;
    let n = nodes[idx];
    if (n.is_terminal) {
        if (!first.*) try sb.pushByte(alloc, ' ');
        first.* = false;
        try sb.pushStr(alloc, n.text);
        return;
    }
    let i: usize = 0;
    while (i < n.children.len) {
        try collectLeavesRec(alloc, sb, nodes, n.children[i], first);
        i += 1;
    }
}

/// Format the bottom-up LR reduction sequence (reverse rightmost derivation) step by step.
pub fn formatDerivationSteps(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    tree: *const ParseTreeResult,
): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);
    let i: usize = 0;
    while (i < tree.reductions.len) {
        let pid = tree.reductions[i];
        let p = grammar.productions[pid];
        try sb.pushStr(alloc, "Step ");
        try sb.pushUsize(alloc, i + 1);
        try sb.pushStr(alloc, ": reduce P");
        try sb.pushUsize(alloc, pid);
        try sb.pushStr(alloc, " (");
        try sb.pushStr(alloc, grammar.nonterminalName(p.lhs));
        try sb.pushStr(alloc, " ->");
        if (p.rhs.len == 0) {
            try sb.pushStr(alloc, " <epsilon>");
        } else {
            let s: usize = 0;
            while (s < p.rhs.len) {
                try sb.pushByte(alloc, ' ');
                try sb.pushStr(alloc, grammar.symbolName(p.rhs[s]));
                s += 1;
            }
        }
        try sb.pushStr(alloc, ")\n");
        i += 1;
    }
    return try sb.toOwnedSlice(alloc);
}
