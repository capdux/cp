// packages/lalrpop/src/lalrpop_presets.cp
// Standard reference `.lalrpop` grammar templates, live arithmetic CST evaluator,
// and multi-grammar benchmark/verification suite for lalrpop@0.23.2.

import { LalrpopError, Configuration, AlgorithmMode, strEq, StringBuf } from "./session.cp";
import { ParseNode, ParseTreeResult } from "./lr1_codegen_ascent.cp";
import { CompiledGrammar, processGrammarSource } from "./build_driver.cp";

/// Classic LALRPOP Tutorial Calculator grammar (unambiguous left-associative `+`, `-`, `*`, `/`, parens).
pub const GRAMMAR_CALCULATOR: []const u8 =
    "grammar;\n" ++
    "pub Expr: i64 = {\n" ++
    "    <l:Expr> \"+\" <r:Factor> => l + r,\n" ++
    "    <l:Expr> \"-\" <r:Factor> => l - r,\n" ++
    "    Factor,\n" ++
    "};\n" ++
    "Factor: i64 = {\n" ++
    "    <l:Factor> \"*\" <r:Term> => l * r,\n" ++
    "    <l:Factor> \"/\" <r:Term> => l / r,\n" ++
    "    Term,\n" ++
    "};\n" ++
    "Term: i64 = {\n" ++
    "    Num,\n" ++
    "    \"(\" <Expr> \")\",\n" ++
    "};\n" ++
    "Num: i64 = r\"[0-9]+\" => i64::from_str(<>).unwrap();\n";

/// Ambiguous arithmetic grammar (deliberately triggers Shift/Reduce conflicts for conflict testing).
pub const GRAMMAR_AMBIGUOUS_EXPR: []const u8 =
    "grammar;\n" ++
    "pub Expr: i64 = {\n" ++
    "    Expr \"+\" Expr => 0,\n" ++
    "    Expr \"*\" Expr => 0,\n" ++
    "    r\"[0-9]+\" => 0,\n" ++
    "};\n";

/// S-Expression grammar with Kleene `*` EBNF desugaring.
pub const GRAMMAR_SEXPR: []const u8 =
    "grammar;\n" ++
    "pub SExpr: () = {\n" ++
    "    Atom,\n" ++
    "    \"(\" SExpr* \")\",\n" ++
    "};\n" ++
    "Atom: () = {\n" ++
    "    r\"[a-zA-Z_][a-zA-Z0-9_]*\",\n" ++
    "    r\"[0-9]+\",\n" ++
    "};\n";

/// Mini JSON grammar (objects, arrays, strings, numbers, booleans, null).
pub const GRAMMAR_JSON: []const u8 =
    "grammar;\n" ++
    "pub Value: () = {\n" ++
    "    \"null\",\n" ++
    "    \"true\",\n" ++
    "    \"false\",\n" ++
    "    r\"[0-9]+\",\n" ++
    "    \"[\" Elements? \"]\",\n" ++
    "    \"{\" Members? \"}\",\n" ++
    "};\n" ++
    "Elements: () = {\n" ++
    "    Value,\n" ++
    "    Elements \",\" Value,\n" ++
    "};\n" ++
    "Members: () = {\n" ++
    "    Pair,\n" ++
    "    Members \",\" Pair,\n" ++
    "};\n" ++
    "Pair: () = r\"[a-zA-Z_][a-zA-Z0-9_]*\" \":\" Value;\n";

/// Balanced parentheses & brackets grammar.
pub const GRAMMAR_BALANCED_PARENS: []const u8 =
    "grammar;\n" ++
    "pub Balanced: () = {\n" ++
    "    \"(\" Balanced \")\" Balanced,\n" ++
    "    \"[\" Balanced \"]\" Balanced,\n" ++
    "    ,\n" ++
    "};\n";

/// Boolean logic expression grammar (`||`, `&&`, `!`, `true`, `false`, parens).
pub const GRAMMAR_BOOL_LOGIC: []const u8 =
    "grammar;\n" ++
    "pub OrExpr: bool = {\n" ++
    "    OrExpr \"||\" AndExpr,\n" ++
    "    AndExpr,\n" ++
    "};\n" ++
    "AndExpr: bool = {\n" ++
    "    AndExpr \"&&\" NotExpr,\n" ++
    "    NotExpr,\n" ++
    "};\n" ++
    "NotExpr: bool = {\n" ++
    "    \"!\" NotExpr,\n" ++
    "    AtomBool,\n" ++
    "};\n" ++
    "AtomBool: bool = {\n" ++
    "    \"true\",\n" ++
    "    \"false\",\n" ++
    "    \"(\" OrExpr \")\",\n" ++
    "};\n";

/// Classic LALR(1) vs Canonical LR(1) distinguishing grammar (Aho-Lam-Sethi-Ullman G1):
/// LR(1) has 0 conflicts, while LALR(1) merges states and introduces a Reduce/Reduce conflict!
pub const GRAMMAR_LR1_NOT_LALR1: []const u8 =
    "grammar;\n" ++
    "pub S: () = {\n" ++
    "    \"a\" E \"c\",\n" ++
    "    \"a\" F \"d\",\n" ++
    "    \"b\" F \"c\",\n" ++
    "    \"b\" E \"d\",\n" ++
    "};\n" ++
    "E: () = \"e\";\n" ++
    "F: () = \"e\";\n";

/// Parameterized Macro `Comma<T>` grammar testing macro expansion.
pub const GRAMMAR_MACRO_COMMA: []const u8 =
    "grammar;\n" ++
    "pub List: () = \"[\" Comma<Item> \"]\";\n" ++
    "Item: () = r\"[0-9]+\";\n" ++
    "Comma<T>: () = {\n" ++
    "    T,\n" ++
    "    Comma<T> \",\" T,\n" ++
    "};\n";

// ============================================================================
// Live Arithmetic Evaluator over Concrete Parse Trees from `GRAMMAR_CALCULATOR`
// ============================================================================

/// Evaluate a concrete parse tree produced by `GRAMMAR_CALCULATOR` into an exact `i64` result!
pub fn evalCalculatorParseTree(tree: *const ParseTreeResult): LalrpopError!i64 {
    if (tree.nodes.len == 0) return LalrpopError.RuntimeParseError;
    return try evalCalcNode(tree.nodes, tree.root);
}

fn evalCalcNode(nodes: []const ParseNode, idx: usize): LalrpopError!i64 {
    if (idx >= nodes.len) return LalrpopError.RuntimeParseError;
    let n = nodes[idx];
    if (n.is_terminal) {
        return parseI64Decimal(n.text);
    }
    if (n.children.len == 1) {
        return try evalCalcNode(nodes, n.children[0]);
    }
    if (n.children.len == 3) {
        // Parenthesized expression: "(" Expr ")"
        if (nodes[n.children[0]].is_terminal && strEq(nodes[n.children[0]].text, "(")) {
            return try evalCalcNode(nodes, n.children[1]);
        }
        // Binary operation: Left op Right
        let lhs = try evalCalcNode(nodes, n.children[0]);
        let op = nodes[n.children[1]].text;
        let rhs = try evalCalcNode(nodes, n.children[2]);
        if (strEq(op, "+")) return lhs + rhs;
        if (strEq(op, "-")) return lhs - rhs;
        if (strEq(op, "*")) return lhs * rhs;
        if (strEq(op, "/")) {
            if (rhs == 0) return LalrpopError.RuntimeParseError;
            return @divTrunc(lhs, rhs);
        }
    }
    return LalrpopError.RuntimeParseError;
}

fn parseI64Decimal(s: []const u8): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] >= '0' && s[i] <= '9') {
            acc = acc * 10 + @as(i64, @intCast(s[i] - '0'));
        }
        i += 1;
    }
    return acc;
}

/// Evaluate a concrete parse tree produced by `GRAMMAR_BOOL_LOGIC` into an exact `bool` result!
pub fn evalBoolLogicParseTree(tree: *const ParseTreeResult): LalrpopError!bool {
    if (tree.nodes.len == 0) return LalrpopError.RuntimeParseError;
    return try evalBoolNode(tree.nodes, tree.root);
}

fn evalBoolNode(nodes: []const ParseNode, idx: usize): LalrpopError!bool {
    if (idx >= nodes.len) return LalrpopError.RuntimeParseError;
    let n = nodes[idx];
    if (n.is_terminal) {
        return strEq(n.text, "true");
    }
    if (n.children.len == 1) {
        return try evalBoolNode(nodes, n.children[0]);
    }
    if (n.children.len == 2) {
        let v = try evalBoolNode(nodes, n.children[1]);
        return !v;
    }
    if (n.children.len == 3) {
        if (nodes[n.children[0]].is_terminal && strEq(nodes[n.children[0]].text, "(")) {
            return try evalBoolNode(nodes, n.children[1]);
        }
        let lhs = try evalBoolNode(nodes, n.children[0]);
        let op = nodes[n.children[1]].text;
        let rhs = try evalBoolNode(nodes, n.children[2]);
        if (strEq(op, "||")) return lhs || rhs;
        if (strEq(op, "&&")) return lhs && rhs;
    }
    return LalrpopError.RuntimeParseError;
}

// ============================================================================
// Preset Compilation & Verification Summary
// ============================================================================

pub struct PresetCompileSummary {
    name: []const u8;
    num_states: usize;
    num_conflicts: usize;
    num_lexer_states: usize;
    code_bytes: usize;
}

pub fn compilePreset(alloc: std.mem.Allocator, name: []const u8, src: []const u8, algo: AlgorithmMode): LalrpopError!PresetCompileSummary {
    let cfg = Configuration.init();
    cfg.setAlgorithm(algo);
    let comp = try processGrammarSource(alloc, cfg, src);
    defer comp.deinit(alloc);
    return PresetCompileSummary {
        name: name,
        num_states: comp.numStates(),
        num_conflicts: comp.numConflicts(),
        num_lexer_states: comp.lexer.numStates(),
        code_bytes: comp.generated_code.len,
    };
}
