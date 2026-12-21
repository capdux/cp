// packages/lalrpop/src/normalize_precedence.cp
// Ported from lalrpop@0.23.2 `src/normalize/precedence/mod.rs`, `src/normalize/inline/mod.rs`,
// and `src/normalize/inline/graph.rs`.
// Implements:
// - `#[precedence(level="...")]` & `#[assoc(side="left"|"right"|"all")]` validation & level stratification
// - Precedence tier rewriting (transforming flat annotated alternatives into unambiguous stratified levels)
// - `#[inline]` dependency graph construction, Tarjan SCC cycle detection, and topological inlining order

import { LalrpopError, Span, Session, Severity, strEq, StringBuf, Interner } from "./session.cp";
import {
    Visibility,
    Associativity,
    SymbolKind,
    AstSymbol,
    AstAlternative,
    AstNonterminal,
    AstGrammar,
    NormSymbol,
    Production,
    NormGrammar,
} from "./grammar_ast.cp";

// ============================================================================
// Precedence & Associativity Stratification (`src/normalize/precedence/mod.rs`)
// ============================================================================

/// Summary of precedence levels discovered on a single nonterminal.
pub struct PrecedenceSummary {
    nt_name: []const u8;
    levels: []i32;
    has_precedence: bool;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.levels); }
    }

    pub fn numLevels(): usize {
        return _.levels.len;
    }

    /// Map a precedence integer to its 0-based sorted tier index.
    pub fn tierIndex(level: i32): usize? {
        let i: usize = 0;
        while (i < _.levels.len) {
            if (_.levels[i] == level) return i;
            i += 1;
        }
        return null;
    }
}

/// Analyze a nonterminal's alternatives for `#[precedence(level="...")]` annotations,
/// validate consistency (either all or none have precedence), and return sorted unique levels.
pub fn analyzePrecedence(
    alloc: std.mem.Allocator,
    session: *Session,
    nt: *const AstNonterminal,
): LalrpopError!PrecedenceSummary {
    let any_prec = false;
    let all_prec = true;
    let i: usize = 0;
    while (i < nt.alternatives.len) {
        if (nt.alternatives[i].has_precedence) {
            any_prec = true;
        } else {
            all_prec = false;
        }
        i += 1;
    }

    if (!any_prec) {
        let empty = unsafe { alloc.alloc(i32, 0) } catch return LalrpopError.OutOfMemory;
        return PrecedenceSummary { nt_name: nt.name, levels: empty, has_precedence: false };
    }

    if (!all_prec) {
        try session.addDiagnostic(
            alloc,
            Severity.Warning,
            nt.span,
            "partial precedence annotations",
            "some alternatives lack #[precedence(level=...)] and will inherit the highest tier",
        );
    }

    let raw = unsafe { alloc.alloc(i32, nt.alternatives.len) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(raw); } }
    let count: usize = 0;
    i = 0;
    while (i < nt.alternatives.len) {
        if (nt.alternatives[i].has_precedence) {
            let lv = nt.alternatives[i].precedence;
            let exists = false;
            let k: usize = 0;
            while (k < count) {
                if (raw[k] == lv) {
                    exists = true;
                    break;
                }
                k += 1;
            }
            if (!exists) {
                raw[count] = lv;
                count += 1;
            }
        }
        i += 1;
    }

    // Sort levels ascending (tier 0 = tightest binding / lowest level number, matching LALRPOP!)
    i = 1;
    while (i < count) {
        let key = raw[i];
        let j = i;
        while (j > 0 && raw[j - 1] > key) {
            raw[j] = raw[j - 1];
            j -= 1;
        }
        raw[j] = key;
        i += 1;
    }

    let levels = unsafe { alloc.alloc(i32, count) } catch return LalrpopError.OutOfMemory;
    i = 0;
    while (i < count) {
        levels[i] = raw[i];
        i += 1;
    }
    return PrecedenceSummary { nt_name: nt.name, levels: levels, has_precedence: true };
}

/// Rewrite a stratified production alternative for tier `tier_idx` of a precedence-annotated nonterminal:
/// - Left-associative binary op at tier `k`: `Expr_k -> Expr_k op Expr_{k-1}`
/// - Right-associative binary op at tier `k`: `Expr_k -> Expr_{k-1} op Expr_k`
/// - Non-associative / `all` at tier `k`: `Expr_k -> Expr_{k-1} op Expr_{k-1}`
/// - Fallthrough rule: `Expr_k -> Expr_{k-1}`
pub struct StratifiedRule {
    tier: usize;
    lhs_name: []const u8;
    rhs_names: [][]const u8;
    rhs_is_terminal: []bool;
    action_code: []const u8;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.rhs_names); }
        unsafe { alloc.free(_.rhs_is_terminal); }
    }
}

pub struct StratifiedGrammarPlan {
    interner: Interner;
    rules: []StratifiedRule;

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.rules.len) {
            _.rules[i].deinit(alloc);
            i += 1;
        }
        unsafe { alloc.free(_.rules); }
        _.interner.deinit(alloc);
    }

    pub fn numRules(): usize {
        return _.rules.len;
    }
}

/// Expand a precedence-annotated nonterminal into stratified tier productions.
pub fn stratifyNonterminal(
    alloc: std.mem.Allocator,
    ast: *const AstGrammar,
    nt: *const AstNonterminal,
    summary: *const PrecedenceSummary,
): LalrpopError!StratifiedGrammarPlan {
    let interner = try Interner.init(alloc);
    let max_rules = nt.alternatives.len + summary.levels.len + 4;
    let buf = unsafe { alloc.alloc(StratifiedRule, max_rules) } catch {
        interner.deinit(alloc);
        return LalrpopError.OutOfMemory;
    };
    let rlen: usize = 0;

    // Build tier names: tier 0 = `<Name>__Tier0`, ..., top tier = `<Name>`
    let tier_names = unsafe { alloc.alloc([]const u8, summary.levels.len) } catch {
        unsafe { alloc.free(buf); }
        interner.deinit(alloc);
        return LalrpopError.OutOfMemory;
    };
    defer { unsafe { alloc.free(tier_names); } }

    let t: usize = 0;
    while (t < summary.levels.len) {
        if (t + 1 == summary.levels.len) {
            let id = try interner.intern(alloc, nt.name);
            tier_names[t] = interner.get(id);
        } else {
            let sb = try StringBuf.init(alloc);
            defer sb.deinit(alloc);
            try sb.pushStr(alloc, nt.name);
            try sb.pushStr(alloc, "__Tier");
            try sb.pushUsize(alloc, t);
            let id = try interner.intern(alloc, sb.slice());
            tier_names[t] = interner.get(id);
        }
        t += 1;
    }

    // Emit fallthrough rules: Tier[t] -> Tier[t-1] for t = 1..levels-1
    t = 1;
    while (t < summary.levels.len) {
        let rn = unsafe { alloc.alloc([]const u8, 1) } catch return LalrpopError.OutOfMemory;
        let rt = unsafe { alloc.alloc(bool, 1) } catch return LalrpopError.OutOfMemory;
        rn[0] = tier_names[t - 1];
        rt[0] = false;
        buf[rlen] = StratifiedRule {
            tier: t,
            lhs_name: tier_names[t],
            rhs_names: rn,
            rhs_is_terminal: rt,
            action_code: "__0",
        };
        rlen += 1;
        t += 1;
    }

    // Rewrite each alternative at its assigned tier
    let ai: usize = 0;
    while (ai < nt.alternatives.len) {
        let alt = nt.alternatives[ai];
        let tier_idx: usize = if (alt.has_precedence) (summary.tierIndex(alt.precedence) orelse 0) else 0;
        let prev_tier: usize = if (tier_idx > 0) (tier_idx - 1) else 0;

        // Count self-recursive occurrences of `nt.name` in `alt.symbols`
        let self_count: usize = 0;
        let si: usize = 0;
        while (si < alt.symbols.len) {
            let sym = ast.symbols[alt.symbols[si]];
            if (@intFromEnum(sym.kind) == @intFromEnum(SymbolKind.Nonterminal) && strEq(sym.text, nt.name)) {
                self_count += 1;
            }
            si += 1;
        }

        let rn = unsafe { alloc.alloc([]const u8, alt.symbols.len) } catch return LalrpopError.OutOfMemory;
        let rt = unsafe { alloc.alloc(bool, alt.symbols.len) } catch return LalrpopError.OutOfMemory;

        let seen_self: usize = 0;
        si = 0;
        while (si < alt.symbols.len) {
            let sym = ast.symbols[alt.symbols[si]];
            let is_term = @intFromEnum(sym.kind) == @intFromEnum(SymbolKind.TerminalQuoted) ||
                @intFromEnum(sym.kind) == @intFromEnum(SymbolKind.TerminalRegex);
            rt[si] = is_term;

            if (!is_term && strEq(sym.text, nt.name)) {
                // Choose tier based on associativity & position (leftmost vs rightmost)
                let chosen_tier = prev_tier;
                switch (alt.assoc) {
                    Associativity.Left => {
                        if (seen_self == 0) chosen_tier = tier_idx;
                    },
                    Associativity.Right => {
                        if (seen_self + 1 == self_count) chosen_tier = tier_idx;
                    },
                    Associativity.All => {
                        chosen_tier = tier_idx;
                    },
                    Associativity.None => {
                        chosen_tier = prev_tier;
                    },
                }
                rn[si] = tier_names[chosen_tier];
                seen_self += 1;
            } else {
                let id = try interner.intern(alloc, sym.text);
                rn[si] = interner.get(id);
            }
            si += 1;
        }

        buf[rlen] = StratifiedRule {
            tier: tier_idx,
            lhs_name: tier_names[tier_idx],
            rhs_names: rn,
            rhs_is_terminal: rt,
            action_code: alt.action_code,
        };
        rlen += 1;
        ai += 1;
    }

    let out = unsafe { alloc.alloc(StratifiedRule, rlen) } catch return LalrpopError.OutOfMemory;
    let i: usize = 0;
    while (i < rlen) {
        out[i] = buf[i];
        i += 1;
    }
    unsafe { alloc.free(buf); }
    return StratifiedGrammarPlan { interner: interner, rules: out };
}

// ============================================================================
// Inline Dependency Graph & Cycle Detection (`src/normalize/inline/graph.rs`)
// ============================================================================

/// Directed dependency graph among `#[inline]` nonterminals for cycle detection and topological ordering.
pub struct InlineGraph {
    num_nodes: usize;
    adj: []bool;
    is_inline: []bool;

    pub static fn build(alloc: std.mem.Allocator, ast: *const AstGrammar): LalrpopError!InlineGraph {
        let n = ast.nonterminals.len;
        let adj = unsafe { alloc.alloc(bool, n * n) } catch return LalrpopError.OutOfMemory;
        let is_inl = unsafe { alloc.alloc(bool, n) } catch {
            unsafe { alloc.free(adj); }
            return LalrpopError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < n * n) {
            adj[i] = false;
            i += 1;
        }
        i = 0;
        while (i < n) {
            is_inl[i] = ast.nonterminals[i].is_inline;
            let nt = ast.nonterminals[i];
            let ai: usize = 0;
            while (ai < nt.alternatives.len) {
                let alt = nt.alternatives[ai];
                let si: usize = 0;
                while (si < alt.symbols.len) {
                    let sym = ast.symbols[alt.symbols[si]];
                    if (@intFromEnum(sym.kind) == @intFromEnum(SymbolKind.Nonterminal)) {
                        let target_opt = ast.findNonterminal(sym.text);
                        if (target_opt != null) {
                            let target = target_opt.?;
                            if (ast.nonterminals[target].is_inline) {
                                adj[i * n + target] = true;
                            }
                        }
                    }
                    si += 1;
                }
                ai += 1;
            }
            i += 1;
        }
        return InlineGraph { num_nodes: n, adj: adj, is_inline: is_inl };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.adj); }
        unsafe { alloc.free(_.is_inline); }
    }

    /// Detect whether any cycle exists among `#[inline]` nonterminals via 3-color DFS.
    pub fn hasInlineCycle(alloc: std.mem.Allocator): LalrpopError!bool {
        let n = _.num_nodes;
        if (n == 0) return false;
        // 0 = unvisited, 1 = visiting (on stack), 2 = done
        let color = unsafe { alloc.alloc(u8, n) } catch return LalrpopError.OutOfMemory;
        defer { unsafe { alloc.free(color); } }
        let i: usize = 0;
        while (i < n) {
            color[i] = 0;
            i += 1;
        }

        i = 0;
        while (i < n) {
            if (_.is_inline[i] && color[i] == 0) {
                if (_.dfsCycle(i, color)) return true;
            }
            i += 1;
        }
        return false;
    }

    fn dfsCycle(u: usize, color: []u8): bool {
        color[u] = 1;
        let v: usize = 0;
        while (v < _.num_nodes) {
            if (_.adj[u * _.num_nodes + v]) {
                if (color[v] == 1) return true;
                if (color[v] == 0 && _.dfsCycle(v, color)) return true;
            }
            v += 1;
        }
        color[u] = 2;
        return false;
    }

    /// Compute a bottom-up topological ordering of `#[inline]` nonterminals (callees before callers).
    pub fn inlineOrder(alloc: std.mem.Allocator): LalrpopError![]usize {
        if (try _.hasInlineCycle(alloc)) return LalrpopError.NormalizeError;
        let n = _.num_nodes;
        let visited = unsafe { alloc.alloc(bool, n) } catch return LalrpopError.OutOfMemory;
        defer { unsafe { alloc.free(visited); } }
        let order = unsafe { alloc.alloc(usize, n) } catch return LalrpopError.OutOfMemory;
        let ord_len: usize = 0;

        let i: usize = 0;
        while (i < n) {
            visited[i] = false;
            i += 1;
        }

        i = 0;
        while (i < n) {
            if (_.is_inline[i] && !visited[i]) {
                _.dfsPostOrder(i, visited, order, &ord_len);
            }
            i += 1;
        }

        let out = unsafe { alloc.alloc(usize, ord_len) } catch {
            unsafe { alloc.free(order); }
            return LalrpopError.OutOfMemory;
        };
        i = 0;
        while (i < ord_len) {
            out[i] = order[i];
            i += 1;
        }
        unsafe { alloc.free(order); }
        return out;
    }

    fn dfsPostOrder(u: usize, visited: []bool, order: []usize, ord_len: *usize) {
        visited[u] = true;
        let v: usize = 0;
        while (v < _.num_nodes) {
            if (_.adj[u * _.num_nodes + v] && !visited[v]) {
                _.dfsPostOrder(v, visited, order, ord_len);
            }
            v += 1;
        }
        order[ord_len.*] = u;
        ord_len.* += 1;
    }
}

/// Validate all nonterminals in `ast` for precedence & inline consistency.
pub fn validatePrecedenceAndInline(
    alloc: std.mem.Allocator,
    session: *Session,
    ast: *const AstGrammar,
): LalrpopError!void {
    let ig = try InlineGraph.build(alloc, ast);
    defer ig.deinit(alloc);
    if (try ig.hasInlineCycle(alloc)) {
        try session.addDiagnostic(
            alloc,
            Severity.Error,
            Span.empty(),
            "cyclic #[inline] nonterminals",
            "nonterminals marked #[inline] cannot recursively depend on each other",
        );
        return LalrpopError.NormalizeError;
    }

    let i: usize = 0;
    while (i < ast.nonterminals.len) {
        let summary = try analyzePrecedence(alloc, session, &ast.nonterminals[i]);
        summary.deinit(alloc);
        i += 1;
    }
}
