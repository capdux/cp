// packages/lalrpop/src/grammar_optimizer.cp
// Context-Free Grammar optimization & refactoring passes for lalrpop@0.23.2:
// - Duplicate production elimination (`findDuplicateProductions`)
// - Common-prefix detection for left-factoring (`findCommonPrefixes`)
// - Chain-rule / unit-production analysis (`UnitClosureTable`)
// - Symbol usage statistics & unused terminal / nonterminal detector
// - Grammar fingerprint & structural equivalence comparison

import { LalrpopError, StringBuf, strEq, BitSet } from "./session.cp";
import { NormSymbol, Production, NormGrammar } from "./grammar_ast.cp";

/// Pair of identical productions `(prod_a, prod_b)` sharing the same LHS and RHS symbols.
pub struct DuplicateProductionPair {
    prod_a: usize;
    prod_b: usize;
}

/// Detect all duplicate productions (same LHS and identical RHS symbol sequence).
pub fn findDuplicateProductions(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError![]DuplicateProductionPair {
    let cap: usize = 8;
    let buf = unsafe { alloc.alloc(DuplicateProductionPair, cap) } catch return LalrpopError.OutOfMemory;
    let len: usize = 0;

    let i: usize = 0;
    while (i < grammar.productions.len) {
        let j = i + 1;
        while (j < grammar.productions.len) {
            if (productionsStructurallyEqual(grammar.productions[i], grammar.productions[j])) {
                if (len >= cap) {
                    let next = unsafe { alloc.alloc(DuplicateProductionPair, cap * 2) } catch {
                        unsafe { alloc.free(buf); }
                        return LalrpopError.OutOfMemory;
                    };
                    let k: usize = 0;
                    while (k < len) {
                        next[k] = buf[k];
                        k += 1;
                    }
                    unsafe { alloc.free(buf); }
                    buf = next;
                    cap *= 2;
                }
                buf[len] = DuplicateProductionPair { prod_a: i, prod_b: j };
                len += 1;
            }
            j += 1;
        }
        i += 1;
    }

    let out = unsafe { alloc.alloc(DuplicateProductionPair, len) } catch {
        unsafe { alloc.free(buf); }
        return LalrpopError.OutOfMemory;
    };
    i = 0;
    while (i < len) {
        out[i] = buf[i];
        i += 1;
    }
    unsafe { alloc.free(buf); }
    return out;
}

pub fn productionsStructurallyEqual(a: Production, b: Production): bool {
    if (a.lhs != b.lhs || a.rhs.len != b.rhs.len) return false;
    let i: usize = 0;
    while (i < a.rhs.len) {
        if (!a.rhs[i].eq(b.rhs[i])) return false;
        i += 1;
    }
    return true;
}

/// Longest common prefix match between two productions of the same nonterminal (for left-factoring).
pub struct CommonPrefixOpportunity {
    lhs: usize;
    prod_a: usize;
    prod_b: usize;
    prefix_len: usize;
}

/// Find all pairs of productions of the same nonterminal sharing a non-empty common RHS prefix.
pub fn findCommonPrefixes(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError![]CommonPrefixOpportunity {
    let cap: usize = 16;
    let buf = unsafe { alloc.alloc(CommonPrefixOpportunity, cap) } catch return LalrpopError.OutOfMemory;
    let len: usize = 0;

    let i: usize = 0;
    while (i < grammar.productions.len) {
        let j = i + 1;
        while (j < grammar.productions.len) {
            let pa = grammar.productions[i];
            let pb = grammar.productions[j];
            if (pa.lhs == pb.lhs) {
                let min_l = if (pa.rhs.len < pb.rhs.len) pa.rhs.len else pb.rhs.len;
                let pref: usize = 0;
                while (pref < min_l && pa.rhs[pref].eq(pb.rhs[pref])) {
                    pref += 1;
                }
                if (pref > 0) {
                    if (len >= cap) {
                        let next = unsafe { alloc.alloc(CommonPrefixOpportunity, cap * 2) } catch {
                            unsafe { alloc.free(buf); }
                            return LalrpopError.OutOfMemory;
                        };
                        let k: usize = 0;
                        while (k < len) {
                            next[k] = buf[k];
                            k += 1;
                        }
                        unsafe { alloc.free(buf); }
                        buf = next;
                        cap *= 2;
                    }
                    buf[len] = CommonPrefixOpportunity {
                        lhs: pa.lhs,
                        prod_a: i,
                        prod_b: j,
                        prefix_len: pref,
                    };
                    len += 1;
                }
            }
            j += 1;
        }
        i += 1;
    }

    let out = unsafe { alloc.alloc(CommonPrefixOpportunity, len) } catch {
        unsafe { alloc.free(buf); }
        return LalrpopError.OutOfMemory;
    };
    i = 0;
    while (i < len) {
        out[i] = buf[i];
        i += 1;
    }
    unsafe { alloc.free(buf); }
    return out;
}

/// Reflexive-transitive closure of unit productions `A -> B` (`UnitClosureTable`).
pub struct UnitClosureTable {
    num_nonterminals: usize;
    /// `derives[a * num_nonterminals + b]` is true iff `A =>* B` via unit productions only.
    derives: []bool;
    has_unit_cycle: bool;

    pub static fn compute(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError!UnitClosureTable {
        let n = grammar.numNonterminals();
        let mat = unsafe { alloc.alloc(bool, n * n) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < n * n) {
            mat[i] = false;
            i += 1;
        }

        // Direct unit edges A -> B
        let p_idx: usize = 0;
        while (p_idx < grammar.productions.len) {
            let p = grammar.productions[p_idx];
            if (p.rhs.len == 1 && !p.rhs[0].isTerminal()) {
                mat[p.lhs * n + p.rhs[0].id] = true;
            }
            p_idx += 1;
        }

        // Floyd-Warshall transitive closure
        let k: usize = 0;
        while (k < n) {
            let a: usize = 0;
            while (a < n) {
                if (mat[a * n + k]) {
                    let b: usize = 0;
                    while (b < n) {
                        if (mat[k * n + b]) mat[a * n + b] = true;
                        b += 1;
                    }
                }
                a += 1;
            }
            k += 1;
        }

        // Check for unit-production cycles A =>+ A
        let has_cyc = false;
        i = 0;
        while (i < n) {
            if (mat[i * n + i]) has_cyc = true;
            mat[i * n + i] = true; // make reflexive after cycle check
            i += 1;
        }

        return UnitClosureTable {
            num_nonterminals: n,
            derives: mat,
            has_unit_cycle: has_cyc,
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.derives); }
    }

    pub fn canUnitDerive(a: usize, b: usize): bool {
        if (a >= _.num_nonterminals || b >= _.num_nonterminals) return false;
        return _.derives[a * _.num_nonterminals + b];
    }
}

/// Symbol occurrence counts across all production RHSs in a `NormGrammar`.
pub struct SymbolUsageStats {
    terminal_uses: []usize;
    nonterminal_uses: []usize;
    nonterminal_prods: []usize;

    pub static fn compute(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError!SymbolUsageStats {
        let t_u = unsafe { alloc.alloc(usize, grammar.numTerminals()) } catch return LalrpopError.OutOfMemory;
        let nt_u = unsafe { alloc.alloc(usize, grammar.numNonterminals()) } catch {
            unsafe { alloc.free(t_u); }
            return LalrpopError.OutOfMemory;
        };
        let nt_p = unsafe { alloc.alloc(usize, grammar.numNonterminals()) } catch {
            unsafe { alloc.free(t_u); }
            unsafe { alloc.free(nt_u); }
            return LalrpopError.OutOfMemory;
        };

        let i: usize = 0;
        while (i < t_u.len) {
            t_u[i] = 0;
            i += 1;
        }
        i = 0;
        while (i < nt_u.len) {
            nt_u[i] = 0;
            nt_p[i] = 0;
            i += 1;
        }

        let p_idx: usize = 0;
        while (p_idx < grammar.productions.len) {
            let p = grammar.productions[p_idx];
            nt_p[p.lhs] += 1;
            let s: usize = 0;
            while (s < p.rhs.len) {
                if (p.rhs[s].isTerminal()) {
                    t_u[p.rhs[s].id] += 1;
                } else {
                    nt_u[p.rhs[s].id] += 1;
                }
                s += 1;
            }
            p_idx += 1;
        }
        return SymbolUsageStats {
            terminal_uses: t_u,
            nonterminal_uses: nt_u,
            nonterminal_prods: nt_p,
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.terminal_uses); }
        unsafe { alloc.free(_.nonterminal_uses); }
        unsafe { alloc.free(_.nonterminal_prods); }
    }

    pub fn countUnusedTerminals(grammar: *const NormGrammar): usize {
        let unused: usize = 0;
        let i: usize = 0;
        while (i < _.terminal_uses.len) {
            if (!grammar.terminals[i].is_eof && _.terminal_uses[i] == 0) unused += 1;
            i += 1;
        }
        return unused;
    }
}
