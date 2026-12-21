// packages/lalrpop/src/grammar_corpus_verify.cp
// Self-verification & cross-validation suite for lalrpop@0.23.2:
// - Cross-validates CombTable + DefaultReduceTable + DeduplicatedTable against uncompressed LRStateMachine
// - Cross-validates minimized LexerDfa against original LexerDfa on arbitrary inputs
// - Cross-validates LR(1) parser acceptance against Earley recognizer and CYK recognizer
// - Cross-validates AST pretty-printer roundtrip (parse -> format -> re-parse)

import { LalrpopError, strEq } from "./session.cp";
import { NormGrammar } from "./grammar_ast.cp";
import { parseLalrpopGrammar } from "./grammar_parser.cp";
import { formatAstGrammar } from "./ast_formatter.cp";
import { LexedToken, LexerDfa } from "./lexer_dfa.cp";
import { minimizeDfa } from "./lexer_advanced.cp";
import { LRStateMachine } from "./lr1_first_follow.cp";
import { CompiledParseTables } from "./lr1_codegen_table.cp";
import { DeduplicatedTable, DefaultReduceTable, CombTable } from "./lr1_table_compress.cp";
import { runLrParser } from "./lr1_codegen_ascent.cp";
import { earleyRecognize } from "./lr1_glr_earley.cp";
import { convertToCnf, cykRecognize } from "./lr1_cyk_cnf.cp";

/// Verify that `CombTable`, `DefaultReduceTable`, and `DeduplicatedTable` reproduce EVERY SINGLE
/// entry of `CompiledParseTables` with 0 discrepancies across all `(state, terminal)` and `(state, nt)` pairs!
pub fn verifyCompressedTablesExact(alloc: std.mem.Allocator, sm: *const LRStateMachine): LalrpopError!bool {
    let tables = try CompiledParseTables.build(alloc, sm);
    defer tables.deinit(alloc);

    let dedup_act = try DeduplicatedTable.compress(alloc, tables.action_table, tables.num_states, tables.num_terminals);
    defer dedup_act.deinit(alloc);

    let dedup_goto = try DeduplicatedTable.compress(alloc, tables.goto_table, tables.num_states, tables.num_nonterminals);
    defer dedup_goto.deinit(alloc);

    let def_red = try DefaultReduceTable.build(alloc, &tables);
    defer def_red.deinit(alloc);

    let comb = try CombTable.build(alloc, def_red.overrides, def_red.num_states, def_red.num_terminals);
    defer comb.deinit(alloc);

    let s: usize = 0;
    while (s < tables.num_states) {
        let t: usize = 0;
        while (t < tables.num_terminals) {
            let expected = tables.action_table[s * tables.num_terminals + t];
            if (dedup_act.get(s, t) != expected) return false;
            if (def_red.lookup(s, t) != expected) return false;
            let comb_val = comb.lookup(s, t);
            let combined = if (comb_val != 0) comb_val else def_red.default_action[s];
            if (combined != expected) return false;
            t += 1;
        }
        let n: usize = 0;
        while (n < tables.num_nonterminals) {
            let expected_g = tables.goto_table[s * tables.num_nonterminals + n];
            if (dedup_goto.get(s, n) != expected_g) return false;
            n += 1;
        }
        s += 1;
    }
    return true;
}

/// Verify that minimizing `dfa` produces the exact same token sequence on `input`.
pub fn verifyMinimizedDfaEquivalence(
    alloc: std.mem.Allocator,
    dfa: *const LexerDfa,
    input: []const u8,
): LalrpopError!bool {
    let min_dfa = try minimizeDfa(alloc, dfa);
    defer min_dfa.deinit(alloc);

    let t1 = try dfa.tokenize(alloc, input);
    defer { unsafe { alloc.free(t1); } }
    let t2 = try min_dfa.tokenize(alloc, input);
    defer { unsafe { alloc.free(t2); } }

    if (t1.len != t2.len) return false;
    let i: usize = 0;
    while (i < t1.len) {
        if (t1[i].token_id != t2[i].token_id) return false;
        if (!strEq(t1[i].text, t2[i].text)) return false;
        if (!t1[i].span.eq(t2[i].span)) return false;
        i += 1;
    }
    return true;
}

/// Cross-validate that LR(1) parser, Earley recognizer, and CYK recognizer all agree on `input`!
pub struct TripleValidationResult {
    lr_accepted: bool;
    earley_accepted: bool;
    cyk_accepted: bool;
    all_agree: bool;
}

pub fn crossValidateLrEarleyCyk(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    dfa: *const LexerDfa,
    sm: *const LRStateMachine,
    input: []const u8,
): LalrpopError!TripleValidationResult {
    let tokens = try dfa.tokenize(alloc, input);
    defer { unsafe { alloc.free(tokens); } }

    let lr_ok = true;
    let lr_res = runLrParser(alloc, grammar, sm, tokens) catch {
        lr_ok = false;
        return try finishTripleCheck(alloc, grammar, tokens, false);
    };
    lr_res.deinit(alloc);
    return try finishTripleCheck(alloc, grammar, tokens, lr_ok);
}

fn finishTripleCheck(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    tokens: []const LexedToken,
    lr_ok: bool,
): LalrpopError!TripleValidationResult {
    let earley_ok = try earleyRecognize(alloc, grammar, tokens);
    let cnf = try convertToCnf(alloc, grammar);
    defer cnf.deinit(alloc);
    let cyk_ok = try cykRecognize(alloc, &cnf, tokens);
    return TripleValidationResult {
        lr_accepted: lr_ok,
        earley_accepted: earley_ok,
        cyk_accepted: cyk_ok,
        all_agree: (lr_ok == earley_ok) && (earley_ok == cyk_ok),
    };
}

/// Verify that parsing a `.lalrpop` source, formatting it with `formatAstGrammar`, and re-parsing
/// preserves the exact number of nonterminals, alternatives, and match rules!
pub fn verifyAstRoundtrip(alloc: std.mem.Allocator, source: []const u8): LalrpopError!bool {
    let ast1 = try parseLalrpopGrammar(alloc, source);
    defer ast1.deinit(alloc);

    let formatted = try formatAstGrammar(alloc, &ast1);
    defer { unsafe { alloc.free(formatted); } }

    let ast2 = try parseLalrpopGrammar(alloc, formatted);
    defer ast2.deinit(alloc);

    if (ast1.nonterminals.len != ast2.nonterminals.len) return false;
    if (ast1.match_rules.len != ast2.match_rules.len) return false;
    let i: usize = 0;
    while (i < ast1.nonterminals.len) {
        if (!strEq(ast1.nonterminals[i].name, ast2.nonterminals[i].name)) return false;
        if (ast1.nonterminals[i].alternatives.len != ast2.nonterminals[i].alternatives.len) return false;
        i += 1;
    }
    return true;
}
