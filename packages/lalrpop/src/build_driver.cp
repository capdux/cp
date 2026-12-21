// packages/lalrpop/src/build_driver.cp
// Ported from lalrpop@0.23.2 `src/build/mod.rs`, `src/build/action.rs`, and `src/api/mod.rs`
// End-to-end LALRPOP compilation driver:
// - SHA-256 grammar source fingerprinting (reusing `cap:crypto` `sha256`)
// - Complete pipeline: parse `.lalrpop` -> normalize -> build Lexer DFA -> build LR(1)/LALR(1) automaton
//   -> format conflict & state reports -> emit Table-Driven or Recursive-Ascent parser code
// - CompiledParser handle supporting live `parseInput(src)` execution!

import { sha256 } from "cap:crypto";
import { LalrpopError, Configuration, CodegenMode, Session, FileText } from "./session.cp";
import { AstGrammar, NormGrammar } from "./grammar_ast.cp";
import { parseLalrpopGrammar } from "./grammar_parser.cp";
import { LexerDfa } from "./lexer_dfa.cp";
import { normalizeGrammar, buildLexerDfaForGrammar } from "./normalize_pass1.cp";
import { LRStateMachine } from "./lr1_first_follow.cp";
import { buildStateMachine } from "./lr1_build.cp";
import { formatConflictReport, generateStateReport } from "./lr1_trace_error.cp";
import { generateTableDrivenCode } from "./lr1_codegen_table.cp";
import { generateRecursiveAscentCode, ParseTreeResult, lexAndParse } from "./lr1_codegen_ascent.cp";

/// Complete compiled LALRPOP artifact holding the normalized grammar, lexer DFA, LR(1)/LALR(1)
/// state machine, generated parser code, optional state report, and conflict report.
pub struct CompiledGrammar {
    grammar: NormGrammar;
    lexer: LexerDfa;
    state_machine: LRStateMachine;
    generated_code: []u8;
    report: []u8;
    conflict_report: []u8;
    fingerprint: []u8;

    pub fn deinit(alloc: std.mem.Allocator) {
        _.grammar.deinit(alloc);
        _.lexer.deinit(alloc);
        _.state_machine.deinit(alloc);
        unsafe { alloc.free(_.generated_code); }
        unsafe { alloc.free(_.report); }
        unsafe { alloc.free(_.conflict_report); }
        unsafe { alloc.free(_.fingerprint); }
    }

    pub fn numStates(): usize {
        return _.state_machine.numStates();
    }

    pub fn numConflicts(): usize {
        return _.state_machine.numConflicts();
    }

    pub fn hasConflicts(): bool {
        return _.state_machine.hasConflicts();
    }

    /// Execute the compiled parser directly on an input string!
    pub fn parseInput(alloc: std.mem.Allocator, input: []const u8): LalrpopError!ParseTreeResult {
        return try lexAndParse(alloc, &_.grammar, &_.lexer, &_.state_machine, input);
    }
}

/// Compile a `.lalrpop` grammar source string end-to-end according to `config`.
pub fn processGrammarSource(
    alloc: std.mem.Allocator,
    config: Configuration,
    source: []const u8,
): LalrpopError!CompiledGrammar {
    let session = try Session.init(alloc, config);
    defer session.deinit(alloc);

    let ast = try parseLalrpopGrammar(alloc, source);
    defer ast.deinit(alloc);

    let norm = try normalizeGrammar(alloc, &session, &ast);
    let dfa = buildLexerDfaForGrammar(alloc, &norm) catch {
        norm.deinit(alloc);
        return LalrpopError.RegexError;
    };
    let sm = buildStateMachine(alloc, &norm, config.algorithm, config.max_states) catch {
        dfa.deinit(alloc);
        norm.deinit(alloc);
        return LalrpopError.ConflictError;
    };

    // Compute SHA-256 hex fingerprint of source grammar
    let hash_str = sha256(source);
    let fp_copy = unsafe { alloc.alloc(u8, hash_str.len) } catch {
        sm.deinit(alloc);
        dfa.deinit(alloc);
        norm.deinit(alloc);
        return LalrpopError.OutOfMemory;
    };
    let i: usize = 0;
    while (i < hash_str.len) {
        fp_copy[i] = hash_str[i];
        i += 1;
    }

    let code = switch (config.codegen_mode) {
        CodegenMode.TableDriven => generateTableDrivenCode(alloc, &norm, &sm, fp_copy) catch {
            unsafe { alloc.free(fp_copy); }
            sm.deinit(alloc);
            dfa.deinit(alloc);
            norm.deinit(alloc);
            return LalrpopError.CodegenError;
        },
        CodegenMode.RecursiveAscent => generateRecursiveAscentCode(alloc, &norm, &sm, fp_copy) catch {
            unsafe { alloc.free(fp_copy); }
            sm.deinit(alloc);
            dfa.deinit(alloc);
            norm.deinit(alloc);
            return LalrpopError.CodegenError;
        },
    };

    let rep = if (config.report_file)
        generateStateReport(alloc, &norm, &sm) catch {
            unsafe { alloc.free(code); }
            unsafe { alloc.free(fp_copy); }
            sm.deinit(alloc);
            dfa.deinit(alloc);
            norm.deinit(alloc);
            return LalrpopError.OutOfMemory;
        }
    else
        unsafe { alloc.alloc(u8, 0) } catch {
            unsafe { alloc.free(code); }
            unsafe { alloc.free(fp_copy); }
            sm.deinit(alloc);
            dfa.deinit(alloc);
            norm.deinit(alloc);
            return LalrpopError.OutOfMemory;
        };

    let conf_rep = formatConflictReport(alloc, &norm, &sm) catch {
        unsafe { alloc.free(rep); }
        unsafe { alloc.free(code); }
        unsafe { alloc.free(fp_copy); }
        sm.deinit(alloc);
        dfa.deinit(alloc);
        norm.deinit(alloc);
        return LalrpopError.OutOfMemory;
    };

    return CompiledGrammar {
        grammar: norm,
        lexer: dfa,
        state_machine: sm,
        generated_code: code,
        report: rep,
        conflict_report: conf_rep,
        fingerprint: fp_copy,
    };
}
