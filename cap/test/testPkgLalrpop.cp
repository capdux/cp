// cap/test/testPkgLalrpop.cp — Comprehensive end-to-end verification suite for lalrpop@0.23.2
import { test, expect } from "cap:test";
import {
    Configuration,
    AlgorithmMode,
    CodegenMode,
    strEq,
    parseLalrpopGrammar,
    processGrammarSource,
    GRAMMAR_CALCULATOR,
    GRAMMAR_AMBIGUOUS_EXPR,
    GRAMMAR_SEXPR,
    GRAMMAR_JSON,
    GRAMMAR_BOOL_LOGIC,
    GRAMMAR_LR1_NOT_LALR1,
    GRAMMAR_MACRO_COMMA,
    evalCalculatorParseTree,
    evalBoolLogicParseTree,
    verifyCompressedTablesExact,
    verifyMinimizedDfaEquivalence,
    crossValidateLrEarleyCyk,
    verifyAstRoundtrip,
    classifyGrammar,
    GrammarClass,
    buildWithLaneTable,
    checkRegexEquivalence,
    checkRegexPairOverlap,
    expandRegexShorthands,
    isDfaLanguageInfinite,
    formatParseTreeSExpr,
    generateCompressedRustParser,
    generateCpParserCode,
    isGeneratedOutputUpToDate,
    runGlrParser,
    IncrementalLrParser,
    runLrWithDebugTrace,
    convertToCnf,
    buildCykSppfForest,
    parseCliArgs,
    BatchGrammarInput,
    processGrammarBatch,
    extractGrammarOutline,
    findSymbolDefinition,
} from "lalrpop";

const std = @import("std");

test("lalrpop: End-to-end Calculator compilation, live parsing, CST evaluation & triple verification", () => {
    const alloc = std.testing.allocator;
    let cfg = Configuration.init();
    cfg.setEmitReport(true);

    let comp = try processGrammarSource(alloc, cfg, GRAMMAR_CALCULATOR);
    defer comp.deinit(alloc);

    expect(comp.hasConflicts()).toBe(false);
    expect(comp.numStates() >= 10).toBe(true);
    expect(comp.generated_code.len > 100).toBe(true);
    expect(isGeneratedOutputUpToDate(GRAMMAR_CALCULATOR, comp.generated_code)).toBe(true);

    // Parse and evaluate "(1 + 2) * (3 + 4) - 5" == 3 * 7 - 5 == 16
    let tree = try comp.parseInput(alloc, "(1 + 2) * (3 + 4) - 5");
    defer tree.deinit(alloc);
    let val = try evalCalculatorParseTree(&tree);
    expect(val).toBe(@as(i64, 16));

    // S-expression formatting
    let sexpr = try formatParseTreeSExpr(alloc, &tree);
    defer alloc.free(sexpr);
    expect(sexpr.len > 10).toBe(true);

    // Verify compressed CombTable + DefaultReduce + DeduplicatedTable match 100% identically
    expect(try verifyCompressedTablesExact(alloc, &comp.state_machine)).toBe(true);

    // Verify minimized DFA matches original DFA
    expect(try verifyMinimizedDfaEquivalence(alloc, &comp.lexer, "(10 + 20) * 3")).toBe(true);

    // Cross-validate LR(1) == Earley == CYK on both valid and invalid inputs
    let valid_chk = try crossValidateLrEarleyCyk(alloc, &comp.grammar, &comp.lexer, &comp.state_machine, "1 + 2 * 3");
    expect(valid_chk.all_agree).toBe(true);
    expect(valid_chk.lr_accepted).toBe(true);

    let invalid_chk = try crossValidateLrEarleyCyk(alloc, &comp.grammar, &comp.lexer, &comp.state_machine, "1 + * 3");
    expect(invalid_chk.all_agree).toBe(true);
    expect(invalid_chk.lr_accepted).toBe(false);

    // Incremental parser with checkpoint/rollback
    let inc = try IncrementalLrParser.init(alloc, &comp.grammar, &comp.state_machine);
    defer inc.deinit(alloc);
    let toks = try comp.lexer.tokenize(alloc, "4 + 5");
    defer alloc.free(toks);
    let _ok0 = try inc.feedToken(toks[0].token_id);
    let cp = inc.saveCheckpoint();
    let _ok1 = try inc.feedToken(toks[1].token_id);
    inc.rollback(cp);
    let _ok1b = try inc.feedToken(toks[1].token_id);
    let _ok2 = try inc.feedToken(toks[2].token_id);
    expect(try inc.finish()).toBe(true);

    // Step-by-step LR debug trace
    let dbg = try runLrWithDebugTrace(alloc, &comp.grammar, &comp.state_machine, toks);
    defer dbg.deinit(alloc);
    expect(dbg.accepted).toBe(true);
    expect(dbg.total_shifts).toBe(@as(usize, 3));
});

test("lalrpop: LALR(1) vs Canonical LR(1) Lane-Table, GLR ambiguity & SPPF tree counting", () => {
    const alloc = std.testing.allocator;

    // Classic G1 grammar: LALR(1) has Reduce/Reduce conflicts, Canonical LR(1) has 0 conflicts!
    let cfg_lalr = Configuration.init();
    let comp_g1 = try processGrammarSource(alloc, cfg_lalr, GRAMMAR_LR1_NOT_LALR1);
    defer comp_g1.deinit(alloc);
    expect(comp_g1.hasConflicts()).toBe(true);

    let cls = try classifyGrammar(alloc, &comp_g1.grammar, 256);
    expect(@intFromEnum(cls.class)).toBe(@intFromEnum(GrammarClass.CanonicalLR1));
    expect(cls.lr1_conflicts).toBe(@as(usize, 0));

    // Lane-Table builder detects LALR(1) artifact and escalates to conflict-free LR(1)!
    let lane_res = try buildWithLaneTable(alloc, &comp_g1.grammar, 256);
    defer lane_res.deinit(alloc);
    expect(lane_res.used_canonical_fallback).toBe(true);
    expect(lane_res.final_conflicts).toBe(@as(usize, 0));

    // Ambiguous expression grammar: "1 + 2 + 3" has 2 distinct parse trees (Catalan C_2 = 2)!
    let comp_amb = try processGrammarSource(alloc, cfg_lalr, GRAMMAR_AMBIGUOUS_EXPR);
    defer comp_amb.deinit(alloc);
    expect(comp_amb.hasConflicts()).toBe(true);
    let amb_toks = try comp_amb.lexer.tokenize(alloc, "1 + 2 + 3");
    defer alloc.free(amb_toks);
    let glr = try runGlrParser(alloc, &comp_amb.grammar, &comp_amb.state_machine, amb_toks);
    expect(glr.accepted).toBe(true);
    expect(glr.num_parses).toBe(@as(usize, 2));

    let cnf = try convertToCnf(alloc, &comp_amb.grammar);
    defer cnf.deinit(alloc);
    let sppf = try buildCykSppfForest(alloc, &cnf, amb_toks);
    defer sppf.deinit(alloc);
    expect(sppf.isAmbiguous()).toBe(true);
    expect(try sppf.countTrees(alloc)).toBe(@as(u64, 2));
});

test("lalrpop: Regex Algebra, EBNF/Macro expansion, Multi-Target Codegen, AST roundtrip & LSP", () => {
    const alloc = std.testing.allocator;

    // Regex equivalence & overlap detection
    expect(try checkRegexEquivalence(alloc, "[0-9]+", "[0-9][0-9]*")).toBe(true);
    expect(try checkRegexEquivalence(alloc, "[0-9]+", "[a-z]+")).toBe(false);

    let ov = try checkRegexPairOverlap(alloc, "[a-z]+", "if|else");
    defer ov.deinit(alloc);
    expect(ov.overlaps).toBe(true);
    expect(strEq(ov.witness, "if")).toBe(true);

    let expanded = try expandRegexShorthands(alloc, "[[:digit:]]{2}");
    defer alloc.free(expanded);
    expect(strEq(expanded, "[0-9][0-9]")).toBe(true);

    // EBNF (*, ?) & Macro Comma<T> & Bool Logic grammars
    let cfg = Configuration.init();
    let comp_bool = try processGrammarSource(alloc, cfg, GRAMMAR_BOOL_LOGIC);
    defer comp_bool.deinit(alloc);
    expect(comp_bool.hasConflicts()).toBe(false);
    let btree = try comp_bool.parseInput(alloc, "!false && (true || false)");
    defer btree.deinit(alloc);
    expect(try evalBoolLogicParseTree(&btree)).toBe(true);
    expect(try isDfaLanguageInfinite(alloc, &comp_bool.lexer)).toBe(false);

    let comp_json = try processGrammarSource(alloc, cfg, GRAMMAR_JSON);
    defer comp_json.deinit(alloc);
    expect(comp_json.hasConflicts()).toBe(false);
    let jtree = try comp_json.parseInput(alloc, "{ a: [1, true, null], b: false }");
    defer jtree.deinit(alloc);
    expect(jtree.numNodes() > 5).toBe(true);

    let comp_macro = try processGrammarSource(alloc, cfg, GRAMMAR_MACRO_COMMA);
    defer comp_macro.deinit(alloc);
    let mtree = try comp_macro.parseInput(alloc, "[1, 2, 3]");
    defer mtree.deinit(alloc);
    expect(mtree.numReductions() >= 4).toBe(true);

    // Compressed Rust & pure CP parser codegen
    let rust_comp = try generateCompressedRustParser(alloc, &comp_bool.grammar, &comp_bool.lexer, &comp_bool.state_machine, comp_bool.fingerprint);
    defer alloc.free(rust_comp);
    expect(rust_comp.len > 200).toBe(true);

    let cp_code = try generateCpParserCode(alloc, &comp_bool.grammar, &comp_bool.state_machine, comp_bool.fingerprint);
    defer alloc.free(cp_code);
    expect(cp_code.len > 150).toBe(true);

    // AST roundtrip & LSP outline/go-to-definition
    expect(try verifyAstRoundtrip(alloc, GRAMMAR_CALCULATOR)).toBe(true);
    let ast = try parseLalrpopGrammar(alloc, GRAMMAR_CALCULATOR);
    defer ast.deinit(alloc);
    let outline = try extractGrammarOutline(alloc, &ast);
    defer alloc.free(outline);
    expect(outline.len).toBe(@as(usize, 4));
    expect(findSymbolDefinition(&ast, "Factor") != null).toBe(true);

    // Batch compiler & CLI parser
    const batch_in: [2]BatchGrammarInput = [
        BatchGrammarInput { name: "calc", source: GRAMMAR_CALCULATOR },
        BatchGrammarInput { name: "sexpr", source: GRAMMAR_SEXPR },
    ];
    let batch_rep = try processGrammarBatch(alloc, cfg, batch_in[0..2]);
    defer batch_rep.deinit(alloc);
    expect(batch_rep.succeeded_count).toBe(@as(usize, 2));

    let argv: [4][]const u8 = ["--force", "--report", "--lr1", "calc.lalrpop"];
    let cli = try parseCliArgs(alloc, argv[0..4]);
    defer cli.deinit(alloc);
    expect(cli.config.force_build).toBe(true);
    expect(cli.config.report_file).toBe(true);
    expect(cli.input_files.len).toBe(@as(usize, 1));
});
