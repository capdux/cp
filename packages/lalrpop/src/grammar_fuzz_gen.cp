// packages/lalrpop/src/grammar_fuzz_gen.cp
// Deterministic Grammar Sentence Generator & Automated Parser Roundtrip Fuzzer for lalrpop@0.23.2.
// Generates valid random token streams from any `NormGrammar` using SplitMix64 PRNG and verifies
// that the generated LR(1)/LALR(1) parser accepts 100% of generated sentences!

import { LalrpopError, Span } from "./session.cp";
import { NormSymbol, NormGrammar } from "./grammar_ast.cp";
import { LRStateMachine } from "./lr1_first_follow.cp";
import { LexedToken } from "./lexer_dfa.cp";
import { runLrParser } from "./lr1_codegen_ascent.cp";
import { MinDerivationTable } from "./lr1_error_recovery.cp";

/// Deterministic SplitMix64 PRNG for reproducible grammar fuzzing.
pub struct SplitMix64 {
    state: u64;

    pub static fn init(seed: u64): SplitMix64 {
        return SplitMix64 { state: seed };
    }

    pub fn nextU64(*_): u64 {
        _.state = _.state +% 0x9E3779B97F4A7C15;
        let z = _.state;
        z = (z ^ (z >> 30)) *% 0xBF58476D1CE4E5B9;
        z = (z ^ (z >> 27)) *% 0x94D049BB133111EB;
        return z ^ (z >> 31);
    }

    pub fn nextBound(*_, bound: usize): usize {
        if (bound <= 1) return 0;
        return @intCast(_.nextU64() % @as(u64, @intCast(bound)));
    }
}

/// Sentence generator producing random valid `LexedToken` sequences from a `NormGrammar`.
pub struct GrammarSentenceGenerator {
    grammar: *const NormGrammar;
    min_derivs: MinDerivationTable;
    rng: SplitMix64;

    pub static fn init(alloc: std.mem.Allocator, grammar: *const NormGrammar, seed: u64): LalrpopError!GrammarSentenceGenerator {
        let md = try MinDerivationTable.compute(alloc, grammar);
        return GrammarSentenceGenerator {
            grammar: grammar,
            min_derivs: md,
            rng: SplitMix64.init(seed),
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        _.min_derivs.deinit(alloc);
    }

    /// Generate a random valid token sequence deriving from `grammar.public_start_nt` with bounded depth.
    pub fn generateSentence(*_, alloc: std.mem.Allocator, max_depth: usize): LalrpopError![]LexedToken {
        let cap: usize = 32;
        let buf = unsafe { alloc.alloc(LexedToken, cap) } catch return LalrpopError.OutOfMemory;
        let len: usize = 0;

        _.expandNonterminal(alloc, _.grammar.public_start_nt, max_depth, &buf, &len, &cap) catch {
            unsafe { alloc.free(buf); }
            return LalrpopError.OutOfMemory;
        };

        let out = unsafe { alloc.alloc(LexedToken, len) } catch {
            unsafe { alloc.free(buf); }
            return LalrpopError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < len) {
            out[i] = buf[i];
            i += 1;
        }
        unsafe { alloc.free(buf); }
        return out;
    }

    fn expandNonterminal(
        *_,
        alloc: std.mem.Allocator,
        nt_id: usize,
        depth: usize,
        buf: *[]LexedToken,
        len: *usize,
        cap: *usize,
    ): LalrpopError!void {
        if (depth == 0) {
            // Use guaranteed shortest terminating derivation from MinDerivationTable
            if (nt_id < _.min_derivs.num_nonterminals && _.min_derivs.has_derivation[nt_id]) {
                let toks = _.min_derivs.derivations[nt_id];
                let i: usize = 0;
                while (i < toks.len) {
                    try _.pushTok(alloc, buf, len, cap, toks[i]);
                    i += 1;
                }
            }
            return;
        }

        // Collect all productions with lhs == nt_id
        let prod_ids: [64]usize = undefined;
        let p_cnt: usize = 0;
        let i: usize = 0;
        while (i < _.grammar.productions.len && p_cnt < 64) {
            if (_.grammar.productions[i].lhs == nt_id) {
                prod_ids[p_cnt] = i;
                p_cnt += 1;
            }
            i += 1;
        }
        if (p_cnt == 0) return;

        let chosen = prod_ids[_.rng.nextBound(p_cnt)];
        let rhs = _.grammar.productions[chosen].rhs;
        let s: usize = 0;
        while (s < rhs.len) {
            if (rhs[s].isTerminal()) {
                try _.pushTok(alloc, buf, len, cap, rhs[s].id);
            } else {
                try _.expandNonterminal(alloc, rhs[s].id, depth - 1, buf, len, cap);
            }
            s += 1;
        }
    }

    fn pushTok(
        *_,
        alloc: std.mem.Allocator,
        buf: *[]LexedToken,
        len: *usize,
        cap: *usize,
        tid: usize,
    ): LalrpopError!void {
        if (len.* >= cap.*) {
            let next = unsafe { alloc.alloc(LexedToken, cap.* * 2) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < len.*) {
                next[i] = buf.*[i];
                i += 1;
            }
            unsafe { alloc.free(buf.*); }
            buf.* = next;
            cap.* *= 2;
        }
        let pos = len.*;
        buf.*[pos] = LexedToken {
            token_id: tid,
            span: Span.new(pos, pos + 1),
            text: _.grammar.terminalName(tid),
        };
        len.* += 1;
    }
}

pub struct FuzzVerifyReport {
    total_sentences: usize;
    accepted_sentences: usize;
    failed_sentences: usize;
    total_tokens_parsed: usize;
}

/// Generate `num_sentences` random valid sentences from `grammar` and verify that `sm` parses them!
pub fn fuzzVerifyStateMachine(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
    num_sentences: usize,
    max_depth: usize,
    seed: u64,
): LalrpopError!FuzzVerifyReport {
    let gen = try GrammarSentenceGenerator.init(alloc, grammar, seed);
    defer gen.deinit(alloc);

    let accepted: usize = 0;
    let failed: usize = 0;
    let total_toks: usize = 0;

    let i: usize = 0;
    while (i < num_sentences) {
        let toks = try gen.generateSentence(alloc, max_depth);
        total_toks += toks.len;
        let ok = true;
        let res = runLrParser(alloc, grammar, sm, toks) catch {
            ok = false;
            unsafe { alloc.free(toks); }
            failed += 1;
            i += 1;
            continue;
        };
        res.deinit(alloc);
        unsafe { alloc.free(toks); }
        if (ok) accepted += 1 else failed += 1;
        i += 1;
    }

    return FuzzVerifyReport {
        total_sentences: num_sentences,
        accepted_sentences: accepted,
        failed_sentences: failed,
        total_tokens_parsed: total_toks,
    };
}
