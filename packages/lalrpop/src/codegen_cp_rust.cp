// packages/lalrpop/src/codegen_cp_rust.cp
// Multi-target LALRPOP code generators:
// 1. Compressed Rust parser generator (`generateCompressedRustParser`) emitting CombTable + DefaultReduce
//    + InternLexer + Action functions + public Parser struct
// 2. Native CP parser code generator (`generateCpParserCode`) emitting pure `.cp` parser modules!
// 3. Up-to-date SHA-256 header fingerprint checker (`isGeneratedOutputUpToDate`)

import { sha256 } from "cap:crypto";
import { LalrpopError, StringBuf, strEq, strStartsWith } from "./session.cp";
import { NormGrammar } from "./grammar_ast.cp";
import { LRStateMachine } from "./lr1_first_follow.cp";
import { RustWrite, CompiledParseTables } from "./lr1_codegen_table.cp";
import { DeduplicatedTable, DefaultReduceTable, CombTable } from "./lr1_table_compress.cp";
import { LexerDfa } from "./lexer_dfa.cp";
import { generateInternLexerCode } from "./lexer_advanced.cp";
import { TypeTable } from "./normalize_tyinfer.cp";
import { generateActionFunctions } from "./action_codegen.cp";

// ============================================================================
// SHA-256 Header Fingerprint Staleness Check (`src/build/mod.rs`)
// ============================================================================

/// Check whether an existing generated parser file already contains the matching SHA-256 fingerprint
/// for `grammar_source` (enabling zero-work incremental rebuilds!).
pub fn isGeneratedOutputUpToDate(grammar_source: []const u8, existing_output: []const u8): bool {
    let expected_hash = sha256(grammar_source);
    let prefix = "// sha256: ";
    let i: usize = 0;
    while (i < existing_output.len) {
        let line_start = i;
        while (i < existing_output.len && existing_output[i] != '\n') {
            i += 1;
        }
        let line = existing_output[line_start..i];
        if (strStartsWith(line, prefix)) {
            let found = line[prefix.len..line.len];
            return strEq(found, expected_hash);
        }
        if (i < existing_output.len) i += 1;
    }
    return false;
}

// ============================================================================
// Full Compressed Rust Parser Generator (Comb + DefaultReduce + Lexer + Actions)
// ============================================================================

pub fn generateCompressedRustParser(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    dfa: *const LexerDfa,
    sm: *const LRStateMachine,
    fingerprint: []const u8,
): LalrpopError![]u8 {
    let tables = try CompiledParseTables.build(alloc, sm);
    defer tables.deinit(alloc);

    let def_red = try DefaultReduceTable.build(alloc, &tables);
    defer def_red.deinit(alloc);

    let comb = try CombTable.build(alloc, def_red.overrides, def_red.num_states, def_red.num_terminals);
    defer comb.deinit(alloc);

    let goto_dedup = try DeduplicatedTable.compress(alloc, tables.goto_table, tables.num_states, tables.num_nonterminals);
    defer goto_dedup.deinit(alloc);

    let types = try TypeTable.infer(alloc, grammar);
    defer types.deinit(alloc);

    let lexer_code = try generateInternLexerCode(alloc, grammar, dfa);
    defer { unsafe { alloc.free(lexer_code); } }

    let action_code = try generateActionFunctions(alloc, grammar, &types);
    defer { unsafe { alloc.free(action_code); } }

    let w = try RustWrite.init(alloc);
    defer w.deinit(alloc);

    try w.writeln(alloc, "// auto-generated (compressed): \"lalrpop 0.23.2\" (CP port)");
    if (fingerprint.len > 0) {
        try w.writeRaw(alloc, "// sha256: ");
        try w.writeRaw(alloc, fingerprint);
        try w.writeRaw(alloc, "\n");
    }
    try w.writeln(alloc, "#![allow(unused_imports, dead_code, non_snake_case, non_camel_case_types)]");
    try w.writeRaw(alloc, "\n");
    try w.writeRaw(alloc, lexer_code);
    try w.writeRaw(alloc, "\n");
    try w.writeRaw(alloc, action_code);
    try w.writeRaw(alloc, "\n");

    try w.writeln(alloc, "mod __compressed_tables {");
    w.indent();

    // DEFAULT_REDUCE
    try w.writeIndent(alloc);
    try w.writeRaw(alloc, "pub const DEFAULT_REDUCE: &[i32] = &[");
    let i: usize = 0;
    while (i < def_red.default_action.len) {
        try w.writeI64(alloc, def_red.default_action[i]);
        try w.writeRaw(alloc, ", ");
        i += 1;
    }
    try w.writeRaw(alloc, "];\n");

    // COMB_BASE
    try w.writeIndent(alloc);
    try w.writeRaw(alloc, "pub const COMB_BASE: &[i32] = &[");
    i = 0;
    while (i < comb.base.len) {
        try w.writeI64(alloc, @as(i64, comb.base[i]));
        try w.writeRaw(alloc, ", ");
        i += 1;
    }
    try w.writeRaw(alloc, "];\n");

    // COMB_CHECK
    try w.writeIndent(alloc);
    try w.writeRaw(alloc, "pub const COMB_CHECK: &[i32] = &[");
    i = 0;
    while (i < comb.check.len) {
        try w.writeI64(alloc, @as(i64, comb.check[i]));
        try w.writeRaw(alloc, ", ");
        i += 1;
    }
    try w.writeRaw(alloc, "];\n");

    // COMB_VALUE
    try w.writeIndent(alloc);
    try w.writeRaw(alloc, "pub const COMB_VALUE: &[i32] = &[");
    i = 0;
    while (i < comb.value.len) {
        try w.writeI64(alloc, comb.value[i]);
        try w.writeRaw(alloc, ", ");
        i += 1;
    }
    try w.writeRaw(alloc, "];\n");

    // GOTO_ROW_INDEX
    try w.writeIndent(alloc);
    try w.writeRaw(alloc, "pub const GOTO_ROW_INDEX: &[usize] = &[");
    i = 0;
    while (i < goto_dedup.row_index.len) {
        try w.writeUsize(alloc, goto_dedup.row_index[i]);
        try w.writeRaw(alloc, ", ");
        i += 1;
    }
    try w.writeRaw(alloc, "];\n");

    try w.writeln(alloc, "pub fn lookup_action(state: usize, terminal: usize) -> i32 {");
    w.indent();
    try w.writeln(alloc, "let base = COMB_BASE[state];");
    try w.writeln(alloc, "if base >= 0 {");
    w.indent();
    try w.writeln(alloc, "let idx = (base as usize) + terminal;");
    try w.writeln(alloc, "if idx < COMB_CHECK.len() && COMB_CHECK[idx] == (state as i32) {");
    w.indent();
    try w.writeln(alloc, "return COMB_VALUE[idx];");
    w.dedent();
    try w.writeln(alloc, "}");
    w.dedent();
    try w.writeln(alloc, "}");
    try w.writeln(alloc, "DEFAULT_REDUCE[state]");
    w.dedent();
    try w.writeln(alloc, "}");

    w.dedent();
    try w.writeln(alloc, "}");
    return try w.toOwnedSlice(alloc);
}

// ============================================================================
// Pure CP Target Parser Code Generator (`generateCpParserCode`)
// ============================================================================

/// Emit a standalone pure CP (`.cp`) table-driven parser module for `grammar` and `sm`!
pub fn generateCpParserCode(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
    fingerprint: []const u8,
): LalrpopError![]u8 {
    let tables = try CompiledParseTables.build(alloc, sm);
    defer tables.deinit(alloc);

    let w = try RustWrite.init(alloc);
    defer w.deinit(alloc);

    try w.writeln(alloc, "// auto-generated CP parser by lalrpop@0.23.2");
    if (fingerprint.len > 0) {
        try w.writeRaw(alloc, "// sha256: ");
        try w.writeRaw(alloc, fingerprint);
        try w.writeRaw(alloc, "\n");
    }

    try w.writeRaw(alloc, "pub const NUM_STATES: usize = ");
    try w.writeUsize(alloc, tables.num_states);
    try w.writeRaw(alloc, ";\n");
    try w.writeRaw(alloc, "pub const NUM_TERMINALS: usize = ");
    try w.writeUsize(alloc, tables.num_terminals);
    try w.writeRaw(alloc, ";\n");
    try w.writeRaw(alloc, "pub const NUM_NONTERMINALS: usize = ");
    try w.writeUsize(alloc, tables.num_nonterminals);
    try w.writeRaw(alloc, ";\n");
    try w.writeRaw(alloc, "pub const EOF_TERMINAL: usize = ");
    try w.writeUsize(alloc, sm.eof_terminal);
    try w.writeRaw(alloc, ";\n\n");

    // Emit ACTION table as CP const array
    try w.writeRaw(alloc, "pub const ACTION_TABLE: [");
    try w.writeUsize(alloc, tables.action_table.len);
    try w.writeRaw(alloc, "]i32 = [");
    let i: usize = 0;
    while (i < tables.action_table.len) {
        if (i > 0) try w.writeRaw(alloc, ", ");
        try w.writeI64(alloc, tables.action_table[i]);
        i += 1;
    }
    try w.writeRaw(alloc, "];\n\n");

    // Emit GOTO table as CP const array
    try w.writeRaw(alloc, "pub const GOTO_TABLE: [");
    try w.writeUsize(alloc, tables.goto_table.len);
    try w.writeRaw(alloc, "]i32 = [");
    i = 0;
    while (i < tables.goto_table.len) {
        if (i > 0) try w.writeRaw(alloc, ", ");
        try w.writeI64(alloc, tables.goto_table[i]);
        i += 1;
    }
    try w.writeRaw(alloc, "];\n\n");

    // Emit PROD_LHS and PROD_LEN arrays
    try w.writeRaw(alloc, "pub const PROD_LHS: [");
    try w.writeUsize(alloc, grammar.productions.len);
    try w.writeRaw(alloc, "]usize = [");
    i = 0;
    while (i < grammar.productions.len) {
        if (i > 0) try w.writeRaw(alloc, ", ");
        try w.writeUsize(alloc, grammar.productions[i].lhs);
        i += 1;
    }
    try w.writeRaw(alloc, "];\n");

    try w.writeRaw(alloc, "pub const PROD_LEN: [");
    try w.writeUsize(alloc, grammar.productions.len);
    try w.writeRaw(alloc, "]usize = [");
    i = 0;
    while (i < grammar.productions.len) {
        if (i > 0) try w.writeRaw(alloc, ", ");
        try w.writeUsize(alloc, grammar.productions[i].rhs.len);
        i += 1;
    }
    try w.writeRaw(alloc, "];\n\n");

    try w.writeln(alloc, "pub fn lookupAction(state: usize, terminal: usize): i32 {");
    w.indent();
    try w.writeln(alloc, "if (state >= NUM_STATES || terminal >= NUM_TERMINALS) return 0;");
    try w.writeln(alloc, "return ACTION_TABLE[state * NUM_TERMINALS + terminal];");
    w.dedent();
    try w.writeln(alloc, "}");

    try w.writeln(alloc, "pub fn lookupGoto(state: usize, nt: usize): i32 {");
    w.indent();
    try w.writeln(alloc, "if (state >= NUM_STATES || nt >= NUM_NONTERMINALS) return 0;");
    try w.writeln(alloc, "return GOTO_TABLE[state * NUM_NONTERMINALS + nt];");
    w.dedent();
    try w.writeln(alloc, "}");

    return try w.toOwnedSlice(alloc);
}
