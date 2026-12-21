// packages/lalrpop/src/lr1_cyk_cnf.cp
// Chomsky Normal Form (CNF) converter and Cocke-Younger-Kasami (CYK) dynamic-programming
// CFG recognizer for independent cross-validation of LALR(1)/LR(1) parsers in lalrpop@0.23.2.

import { LalrpopError, StringBuf } from "./session.cp";
import { NormSymbol, Production, NormGrammar } from "./grammar_ast.cp";
import { FirstSets } from "./lr1_first_follow.cp";
import { LexedToken } from "./lexer_dfa.cp";

/// A binary CNF rule `lhs -> left right` (both nonterminals).
pub struct CnfBinaryRule {
    lhs: usize;
    left: usize;
    right: usize;
}

/// A terminal CNF rule `lhs -> terminal_id`.
pub struct CnfTerminalRule {
    lhs: usize;
    terminal: usize;
}

/// Chomsky Normal Form representation of a context-free grammar (for CYK recognition).
pub struct CnfGrammar {
    num_nonterminals: usize;
    start_nt: usize;
    accepts_empty: bool;
    binary_rules: []CnfBinaryRule;
    terminal_rules: []CnfTerminalRule;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.binary_rules); }
        unsafe { alloc.free(_.terminal_rules); }
    }

    pub fn numRules(): usize {
        return _.binary_rules.len + _.terminal_rules.len;
    }

    pub fn formatSummary(alloc: std.mem.Allocator): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);
        try sb.pushStr(alloc, "CNF Grammar: nonterminals=");
        try sb.pushUsize(alloc, _.num_nonterminals);
        try sb.pushStr(alloc, ", binary_rules=");
        try sb.pushUsize(alloc, _.binary_rules.len);
        try sb.pushStr(alloc, ", terminal_rules=");
        try sb.pushUsize(alloc, _.terminal_rules.len);
        try sb.pushStr(alloc, ", accepts_empty=");
        try sb.pushStr(alloc, if (_.accepts_empty) "true" else "false");
        try sb.pushByte(alloc, '\n');
        return try sb.toOwnedSlice(alloc);
    }
}

/// Convert a `NormGrammar` into Chomsky Normal Form (CNF):
/// 1. Replace terminals inside RHS of length >= 2 with dedicated pre-terminal nonterminals
/// 2. Binarize RHS of length >= 3 using fresh intermediate nonterminals
/// 3. Eliminate unit productions `A -> B` via reflexive-transitive unit closure
/// 4. Record whether the start symbol derives `<epsilon>`
pub fn convertToCnf(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError!CnfGrammar {
    let firsts = try FirstSets.compute(alloc, grammar);
    defer firsts.deinit(alloc);

    let orig_nt = grammar.numNonterminals();
    let num_t = grammar.numTerminals();
    // Reserve pre-terminal nonterminal IDs: orig_nt + tid for each terminal
    let next_nt = orig_nt + num_t;

    let bin_cap: usize = 64;
    let bin_buf = unsafe { alloc.alloc(CnfBinaryRule, bin_cap) } catch return LalrpopError.OutOfMemory;
    let bin_len: usize = 0;

    let term_cap: usize = 64;
    let term_buf = unsafe { alloc.alloc(CnfTerminalRule, term_cap) } catch {
        unsafe { alloc.free(bin_buf); }
        return LalrpopError.OutOfMemory;
    };
    let term_len: usize = 0;

    // Emit pre-terminal rules: (orig_nt + tid) -> tid
    let tid: usize = 0;
    while (tid < num_t) {
        if (!grammar.terminals[tid].is_eof) {
            { let __tb = TermRuleBuf { buf: term_buf, len: term_len, cap: term_cap }; try pushTermRule(alloc, &__tb, CnfTerminalRule {
                lhs: orig_nt + tid,
                terminal: tid,
            }); term_buf = __tb.buf; term_len = __tb.len; term_cap = __tb.cap; }
        }
        tid += 1;
    }

    // Track unit edges A -> B for closure elimination
    let unit_cap: usize = 64;
    let unit_from = unsafe { alloc.alloc(usize, unit_cap) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(unit_from); } }
    let unit_to = unsafe { alloc.alloc(usize, unit_cap) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(unit_to); } }
    let unit_len: usize = 0;

    let p_idx: usize = 0;
    while (p_idx < grammar.productions.len) {
        let p = grammar.productions[p_idx];
        if (p.rhs.len == 0) {
            p_idx += 1;
            continue;
        }
        if (p.rhs.len == 1) {
            if (p.rhs[0].isTerminal()) {
                { let __tb = TermRuleBuf { buf: term_buf, len: term_len, cap: term_cap }; try pushTermRule(alloc, &__tb, CnfTerminalRule {
                    lhs: p.lhs,
                    terminal: p.rhs[0].id,
                }); term_buf = __tb.buf; term_len = __tb.len; term_cap = __tb.cap; }
            } else {
                if (unit_len < unit_cap) {
                    unit_from[unit_len] = p.lhs;
                    unit_to[unit_len] = p.rhs[0].id;
                    unit_len += 1;
                }
            }
            p_idx += 1;
            continue;
        }

        // Convert all symbols in RHS of length >= 2 to nonterminal IDs
        let sym_nts = unsafe { alloc.alloc(usize, p.rhs.len) } catch return LalrpopError.OutOfMemory;
        let s: usize = 0;
        while (s < p.rhs.len) {
            sym_nts[s] = if (p.rhs[s].isTerminal()) (orig_nt + p.rhs[s].id) else p.rhs[s].id;
            s += 1;
        }

        // Binarize right-associatively: A -> X0 Y1, Y1 -> X1 Y2, ..., Y_{k-2} -> X_{k-2} X_{k-1}
        let cur_lhs = p.lhs;
        let idx: usize = 0;
        while (idx + 2 < sym_nts.len) {
            let fresh = next_nt;
            next_nt += 1;
            { let __bb = BinRuleBuf { buf: bin_buf, len: bin_len, cap: bin_cap }; try pushBinRule(alloc, &__bb, CnfBinaryRule {
                lhs: cur_lhs,
                left: sym_nts[idx],
                right: fresh,
            }); bin_buf = __bb.buf; bin_len = __bb.len; bin_cap = __bb.cap; }
            cur_lhs = fresh;
            idx += 1;
        }
        { let __bb = BinRuleBuf { buf: bin_buf, len: bin_len, cap: bin_cap }; try pushBinRule(alloc, &__bb, CnfBinaryRule {
            lhs: cur_lhs,
            left: sym_nts[sym_nts.len - 2],
            right: sym_nts[sym_nts.len - 1],
        }); bin_buf = __bb.buf; bin_len = __bb.len; bin_cap = __bb.cap; }
        unsafe { alloc.free(sym_nts); }
        p_idx += 1;
    }

    // Eliminate unit productions by propagating binary and terminal rules upward along unit edges
    let changed = true;
    let iters: usize = 0;
    while (changed && iters < next_nt + 4) {
        changed = false;
        iters += 1;
        let u: usize = 0;
        while (u < unit_len) {
            let a = unit_from[u];
            let b = unit_to[u];
            // Copy terminal rules of B to A
            let ti: usize = 0;
            let cur_tlen = term_len;
            while (ti < cur_tlen) {
                if (term_buf[ti].lhs == b) {
                    let cand = CnfTerminalRule { lhs: a, terminal: term_buf[ti].terminal };
                    if (!hasTermRule(term_buf[0..term_len], cand)) {
                        { let __tb = TermRuleBuf { buf: term_buf, len: term_len, cap: term_cap }; try pushTermRule(alloc, &__tb, cand); term_buf = __tb.buf; term_len = __tb.len; term_cap = __tb.cap; }
                        changed = true;
                    }
                }
                ti += 1;
            }
            // Copy binary rules of B to A
            let bi: usize = 0;
            let cur_blen = bin_len;
            while (bi < cur_blen) {
                if (bin_buf[bi].lhs == b) {
                    let cand = CnfBinaryRule { lhs: a, left: bin_buf[bi].left, right: bin_buf[bi].right };
                    if (!hasBinRule(bin_buf[0..bin_len], cand)) {
                        { let __bb = BinRuleBuf { buf: bin_buf, len: bin_len, cap: bin_cap }; try pushBinRule(alloc, &__bb, cand); bin_buf = __bb.buf; bin_len = __bb.len; bin_cap = __bb.cap; }
                        changed = true;
                    }
                }
                bi += 1;
            }
            u += 1;
        }
    }

    let bins_out = unsafe { alloc.alloc(CnfBinaryRule, bin_len) } catch return LalrpopError.OutOfMemory;
    let i: usize = 0;
    while (i < bin_len) {
        bins_out[i] = bin_buf[i];
        i += 1;
    }
    unsafe { alloc.free(bin_buf); }

    let terms_out = unsafe { alloc.alloc(CnfTerminalRule, term_len) } catch {
        unsafe { alloc.free(bins_out); }
        return LalrpopError.OutOfMemory;
    };
    i = 0;
    while (i < term_len) {
        terms_out[i] = term_buf[i];
        i += 1;
    }
    unsafe { alloc.free(term_buf); }

    return CnfGrammar {
        num_nonterminals: next_nt,
        start_nt: grammar.public_start_nt,
        accepts_empty: firsts.isNullable(grammar.public_start_nt),
        binary_rules: bins_out,
        terminal_rules: terms_out,
    };
}

struct BinRuleBuf { buf: []CnfBinaryRule, len: usize, cap: usize }
struct TermRuleBuf { buf: []CnfTerminalRule, len: usize, cap: usize }

fn pushBinRule(alloc: std.mem.Allocator, bb: *BinRuleBuf, r: CnfBinaryRule): LalrpopError!void {
    if (bb.len >= bb.cap) {
        let next = unsafe { alloc.alloc(CnfBinaryRule, bb.cap * 2) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < bb.len) {
            next[i] = bb.buf[i];
            i += 1;
        }
        unsafe { alloc.free(bb.buf); }
        bb.buf = next;
        bb.cap *= 2;
    }
    bb.buf[bb.len] = r;
    bb.len += 1;
}

fn pushTermRule(alloc: std.mem.Allocator, tb: *TermRuleBuf, r: CnfTerminalRule): LalrpopError!void {
    if (tb.len >= tb.cap) {
        let next = unsafe { alloc.alloc(CnfTerminalRule, tb.cap * 2) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < tb.len) {
            next[i] = tb.buf[i];
            i += 1;
        }
        unsafe { alloc.free(tb.buf); }
        tb.buf = next;
        tb.cap *= 2;
    }
    tb.buf[tb.len] = r;
    tb.len += 1;
}

fn hasTermRule(slice: []const CnfTerminalRule, r: CnfTerminalRule): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (slice[i].lhs == r.lhs && slice[i].terminal == r.terminal) return true;
        i += 1;
    }
    return false;
}

fn hasBinRule(slice: []const CnfBinaryRule, r: CnfBinaryRule): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (slice[i].lhs == r.lhs && slice[i].left == r.left && slice[i].right == r.right) return true;
        i += 1;
    }
    return false;
}

/// Run the Cocke-Younger-Kasami (CYK) O(n^3 * |G|) recognition algorithm on `tokens`.
pub fn cykRecognize(
    alloc: std.mem.Allocator,
    cnf: *const CnfGrammar,
    tokens: []const LexedToken,
): LalrpopError!bool {
    let n = tokens.len;
    if (n == 0) return cnf.accepts_empty;
    let nt_n = cnf.num_nonterminals;
    // 3D DP table: dp[(span_len - 1) * n * nt_n + start * nt_n + nt]
    let total = n * n * nt_n;
    let dp = unsafe { alloc.alloc(bool, total) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(dp); } }

    let i: usize = 0;
    while (i < total) {
        dp[i] = false;
        i += 1;
    }

    // Length 1 substrings
    let pos: usize = 0;
    while (pos < n) {
        let tid = tokens[pos].token_id;
        let r: usize = 0;
        while (r < cnf.terminal_rules.len) {
            if (cnf.terminal_rules[r].terminal == tid) {
                dp[pos * nt_n + cnf.terminal_rules[r].lhs] = true;
            }
            r += 1;
        }
        pos += 1;
    }

    // Length 2..n substrings
    let length: usize = 2;
    while (length <= n) {
        let start: usize = 0;
        while (start + length <= n) {
            let split: usize = 1;
            while (split < length) {
                let left_off = (split - 1) * n * nt_n + start * nt_n;
                let right_off = (length - split - 1) * n * nt_n + (start + split) * nt_n;
                let dst_off = (length - 1) * n * nt_n + start * nt_n;

                let r: usize = 0;
                while (r < cnf.binary_rules.len) {
                    let br = cnf.binary_rules[r];
                    if (dp[left_off + br.left] && dp[right_off + br.right]) {
                        dp[dst_off + br.lhs] = true;
                    }
                    r += 1;
                }
                split += 1;
            }
            start += 1;
        }
        length += 1;
    }

    return dp[(n - 1) * n * nt_n + cnf.start_nt];
}
