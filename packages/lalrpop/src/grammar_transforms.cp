// packages/lalrpop/src/grammar_transforms.cp
// Context-free grammar analysis & transformations for lalrpop@0.23.2:
// - Left-recursion detection (direct & indirect)
// - Epsilon-production & unit-production (chain rule) detection
// - Grammar pretty-printing back to canonical BNF / `.lalrpop` source
// - Symbol dependency matrix, production frequency statistics, and LL(1) / SLR(1) compatibility checks

import { LalrpopError, StringBuf, BitSet } from "./session.cp";
import { NormSymbol, Production, NormGrammar } from "./grammar_ast.cp";
import { FirstSets, FollowSets } from "./lr1_first_follow.cp";

// ============================================================================
// Left-Recursion & Right-Recursion Detection
// ============================================================================

pub struct RecursionReport {
    direct_left_recursive: []bool;
    indirect_left_recursive: []bool;
    right_recursive: []bool;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.direct_left_recursive); }
        unsafe { alloc.free(_.indirect_left_recursive); }
        unsafe { alloc.free(_.right_recursive); }
    }

    pub fn hasAnyLeftRecursion(): bool {
        let i: usize = 0;
        while (i < _.direct_left_recursive.len) {
            if (_.direct_left_recursive[i] || _.indirect_left_recursive[i]) return true;
            i += 1;
        }
        return false;
    }
}

/// Detect direct left recursion, indirect left recursion (via nullable prefixes), and right recursion
/// for every nonterminal in a `NormGrammar`.
pub fn analyzeRecursion(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    firsts: *const FirstSets,
): LalrpopError!RecursionReport {
    let n = grammar.numNonterminals();
    let direct_l = unsafe { alloc.alloc(bool, n) } catch return LalrpopError.OutOfMemory;
    let indirect_l = unsafe { alloc.alloc(bool, n) } catch {
        unsafe { alloc.free(direct_l); }
        return LalrpopError.OutOfMemory;
    };
    let right_r = unsafe { alloc.alloc(bool, n) } catch {
        unsafe { alloc.free(direct_l); }
        unsafe { alloc.free(indirect_l); }
        return LalrpopError.OutOfMemory;
    };

    // Left-corner reachability matrix: adj[A * n + B] == true iff A =>* B alpha
    let adj = unsafe { alloc.alloc(bool, n * n) } catch {
        unsafe { alloc.free(direct_l); }
        unsafe { alloc.free(indirect_l); }
        unsafe { alloc.free(right_r); }
        return LalrpopError.OutOfMemory;
    };
    defer { unsafe { alloc.free(adj); } }

    let i: usize = 0;
    while (i < n) {
        direct_l[i] = false;
        indirect_l[i] = false;
        right_r[i] = false;
        i += 1;
    }
    i = 0;
    while (i < n * n) {
        adj[i] = false;
        i += 1;
    }

    let p_idx: usize = 0;
    while (p_idx < grammar.productions.len) {
        let p = grammar.productions[p_idx];
        // Direct & nullable-prefix left edges
        let s: usize = 0;
        while (s < p.rhs.len) {
            let sym = p.rhs[s];
            if (sym.isTerminal()) break;
            if (s == 0 && sym.id == p.lhs) {
                direct_l[p.lhs] = true;
            }
            adj[p.lhs * n + sym.id] = true;
            if (!firsts.isNullable(sym.id)) break;
            s += 1;
        }
        // Direct right recursion
        if (p.rhs.len > 0) {
            let last = p.rhs[p.rhs.len - 1];
            if (!last.isTerminal() && last.id == p.lhs) {
                right_r[p.lhs] = true;
            }
        }
        p_idx += 1;
    }

    // Floyd-Warshall transitive closure for indirect left recursion
    let k: usize = 0;
    while (k < n) {
        let a: usize = 0;
        while (a < n) {
            if (adj[a * n + k]) {
                let b: usize = 0;
                while (b < n) {
                    if (adj[k * n + b]) adj[a * n + b] = true;
                    b += 1;
                }
            }
            a += 1;
        }
        k += 1;
    }

    i = 0;
    while (i < n) {
        if (adj[i * n + i] && !direct_l[i]) {
            indirect_l[i] = true;
        }
        i += 1;
    }

    return RecursionReport {
        direct_left_recursive: direct_l,
        indirect_left_recursive: indirect_l,
        right_recursive: right_r,
    };
}

// ============================================================================
// LL(1) Compatibility Checker (Useful diagnostic contrasting LL(1) vs LALR(1))
// ============================================================================

pub struct LL1CheckResult {
    is_ll1: bool;
    conflict_count: usize;
}

/// Check whether a `NormGrammar` satisfies the LL(1) condition (pairwise disjoint director sets
/// for all productions sharing the same LHS nonterminal).
pub fn checkLL1Compatibility(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    firsts: *const FirstSets,
    follows: *const FollowSets,
): LalrpopError!LL1CheckResult {
    let num_p = grammar.numProductions();
    let num_t = grammar.numTerminals();

    // Compute director set for each production: FIRST(rhs) U (FOLLOW(lhs) if rhs is nullable)
    let directors = unsafe { alloc.alloc(BitSet, num_p) } catch return LalrpopError.OutOfMemory;
    let i: usize = 0;
    while (i < num_p) {
        directors[i] = BitSet.init(alloc, num_t) catch {
            let k: usize = 0;
            while (k < i) {
                directors[k].deinit(alloc);
                k += 1;
            }
            unsafe { alloc.free(directors); }
            return LalrpopError.OutOfMemory;
        };
        let p = grammar.productions[i];
        let _nul = firsts.firstOfSequence(p.rhs, follows.follow_nt[p.lhs], &directors[i]);
        i += 1;
    }

    let conflicts: usize = 0;
    i = 0;
    while (i < num_p) {
        let j = i + 1;
        while (j < num_p) {
            if (grammar.productions[i].lhs == grammar.productions[j].lhs) {
                if (directors[i].intersects(directors[j])) {
                    conflicts += 1;
                }
            }
            j += 1;
        }
        i += 1;
    }

    i = 0;
    while (i < num_p) {
        directors[i].deinit(alloc);
        i += 1;
    }
    unsafe { alloc.free(directors); }
    return LL1CheckResult { is_ll1: conflicts == 0, conflict_count: conflicts };
}

// ============================================================================
// Production Classification & BNF / `.lalrpop` Pretty-Printer
// ============================================================================

pub struct GrammarMetrics {
    num_terminals: usize;
    num_nonterminals: usize;
    num_productions: usize;
    num_epsilon_productions: usize;
    num_unit_productions: usize;
    max_rhs_len: usize;
    total_rhs_symbols: usize;
}

pub fn computeGrammarMetrics(grammar: *const NormGrammar): GrammarMetrics {
    let eps: usize = 0;
    let unit: usize = 0;
    let max_rhs: usize = 0;
    let total_rhs: usize = 0;

    let i: usize = 0;
    while (i < grammar.productions.len) {
        let p = grammar.productions[i];
        let rlen = p.rhs.len;
        total_rhs += rlen;
        if (rlen > max_rhs) max_rhs = rlen;
        if (rlen == 0) {
            eps += 1;
        } else if (rlen == 1 && !p.rhs[0].isTerminal()) {
            unit += 1;
        }
        i += 1;
    }
    return GrammarMetrics {
        num_terminals: grammar.numTerminals(),
        num_nonterminals: grammar.numNonterminals(),
        num_productions: grammar.numProductions(),
        num_epsilon_productions: eps,
        num_unit_productions: unit,
        max_rhs_len: max_rhs,
        total_rhs_symbols: total_rhs,
    };
}

/// Pretty-print a `NormGrammar` in canonical BNF form.
pub fn formatNormGrammarBnf(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    let i: usize = 0;
    while (i < grammar.productions.len) {
        let p = grammar.productions[i];
        try sb.pushStr(alloc, "P");
        try sb.pushUsize(alloc, i);
        try sb.pushStr(alloc, ": ");
        try sb.pushStr(alloc, grammar.nonterminalName(p.lhs));
        try sb.pushStr(alloc, " ::= ");
        if (p.rhs.len == 0) {
            try sb.pushStr(alloc, "<epsilon>");
        } else {
            let s: usize = 0;
            while (s < p.rhs.len) {
                if (s > 0) try sb.pushByte(alloc, ' ');
                if (p.rhs[s].isTerminal()) {
                    try sb.pushByte(alloc, '"');
                    try sb.pushStr(alloc, grammar.terminalName(p.rhs[s].id));
                    try sb.pushByte(alloc, '"');
                } else {
                    try sb.pushStr(alloc, grammar.nonterminalName(p.rhs[s].id));
                }
                s += 1;
            }
        }
        try sb.pushByte(alloc, '\n');
        i += 1;
    }
    return try sb.toOwnedSlice(alloc);
}

/// Pretty-print FIRST and FOLLOW sets for every nonterminal in a grammar.
pub fn formatFirstFollowTable(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    firsts: *const FirstSets,
    follows: *const FollowSets,
): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    let nt: usize = 0;
    while (nt < grammar.numNonterminals()) {
        try sb.pushStr(alloc, grammar.nonterminalName(nt));
        try sb.pushStr(alloc, " (nullable=");
        try sb.pushStr(alloc, if (firsts.isNullable(nt)) "true" else "false");
        try sb.pushStr(alloc, ")\n  FIRST:  {");
        let first_sep = false;
        let tid: usize = 0;
        while (tid < grammar.numTerminals()) {
            if (firsts.first_nt[nt].contains(tid)) {
                if (first_sep) try sb.pushStr(alloc, ", ");
                try sb.pushStr(alloc, grammar.terminalName(tid));
                first_sep = true;
            }
            tid += 1;
        }
        try sb.pushStr(alloc, "}\n  FOLLOW: {");
        first_sep = false;
        tid = 0;
        while (tid < grammar.numTerminals()) {
            if (follows.follow_nt[nt].contains(tid)) {
                if (first_sep) try sb.pushStr(alloc, ", ");
                try sb.pushStr(alloc, grammar.terminalName(tid));
                first_sep = true;
            }
            tid += 1;
        }
        try sb.pushStr(alloc, "}\n");
        nt += 1;
    }
    return try sb.toOwnedSlice(alloc);
}
