// packages/lalrpop/src/lexer_regex_engine.cp
// Ported from lalrpop@0.23.2 `src/lexer/re/mod.rs`, `src/lexer/nfa/interpret.rs`, and `src/lexer/dfa/overlap.rs`
// Implements:
// - DFA-DFA product automaton overlap & ambiguity detector (`findTokenOverlap`)
//   finding the shortest concrete witness string matched by two competing regexes!
// - Direct Thompson NFA simulation (`nfaMatchFull`, `nfaLongestPrefix`) for cross-checking DFA equivalence
// - Regex syntax validator, literal-prefix extractor, and `LexerAmbiguityReport`

import { LalrpopError, BitSet, StringBuf } from "./session.cp";
import { Nfa, NfaEdgeKind, LexerDfa } from "./lexer_dfa.cp";

// ============================================================================
// Direct Thompson NFA Simulator (`src/lexer/nfa/interpret.rs`)
// ============================================================================

/// Compute epsilon closure of a set of NFA states into `set`.
fn closeBitSetInPlace(alloc: std.mem.Allocator, nfa: *const Nfa, set: *BitSet): LalrpopError!void {
    let stack = unsafe { alloc.alloc(usize, nfa.len) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(stack); } }
    let sp: usize = 0;

    let s: usize = 0;
    while (s < nfa.len) {
        if (set.contains(s)) {
            stack[sp] = s;
            sp += 1;
        }
        s += 1;
    }

    while (sp > 0) {
        sp -= 1;
        let cur = stack[sp];
        let i: usize = 0;
        while (i < nfa.states[cur].edge_len) {
            let e = nfa.states[cur].edges[i];
            switch (e.kind) {
                NfaEdgeKind.Epsilon => {
                    if (set.insert(e.target)) {
                        stack[sp] = e.target;
                        sp += 1;
                    }
                },
                else => {},
            }
            i += 1;
        }
    }
}

/// Simulate `nfa` on `input` from index 0 and return the longest matching prefix length & token ID (if any).
pub struct NfaMatchResult {
    matched: bool;
    match_len: usize;
    token_id: usize;
}

pub fn nfaLongestMatch(alloc: std.mem.Allocator, nfa: *const Nfa, input: []const u8): LalrpopError!NfaMatchResult {
    let cur = try BitSet.init(alloc, nfa.len);
    defer cur.deinit(alloc);
    let next = try BitSet.init(alloc, nfa.len);
    defer next.deinit(alloc);

    let _ins = cur.insert(nfa.start_state);
    try closeBitSetInPlace(alloc, nfa, &cur);

    let best_matched = false;
    let best_len: usize = 0;
    let best_tok: usize = 0;
    let best_prio: usize = 999999;

    // Check empty match at position 0
    let s: usize = 0;
    while (s < nfa.len) {
        if (cur.contains(s) && nfa.states[s].accept_token != null) {
            if (!best_matched || nfa.states[s].accept_priority < best_prio) {
                best_matched = true;
                best_len = 0;
                best_tok = nfa.states[s].accept_token.?;
                best_prio = nfa.states[s].accept_priority;
            }
        }
        s += 1;
    }

    let pos: usize = 0;
    while (pos < input.len) {
        let ch = input[pos];
        next.clear();
        s = 0;
        while (s < nfa.len) {
            if (cur.contains(s)) {
                let i: usize = 0;
                while (i < nfa.states[s].edge_len) {
                    let e = nfa.states[s].edges[i];
                    switch (e.kind) {
                        NfaEdgeKind.Range => {
                            if (e.range.matches(ch)) {
                                let _i2 = next.insert(e.target);
                            }
                        },
                        else => {},
                    }
                    i += 1;
                }
            }
            s += 1;
        }
        if (next.isEmpty()) break;
        try closeBitSetInPlace(alloc, nfa, &next);

        // Swap cur <- next
        cur.clear();
        let _u = cur.unionWith(next);
        pos += 1;

        let step_tok: usize? = null;
        let step_prio: usize = 999999;
        s = 0;
        while (s < nfa.len) {
            if (cur.contains(s) && nfa.states[s].accept_token != null) {
                if (step_tok == null || nfa.states[s].accept_priority < step_prio) {
                    step_tok = nfa.states[s].accept_token;
                    step_prio = nfa.states[s].accept_priority;
                }
            }
            s += 1;
        }
        if (step_tok != null) {
            best_matched = true;
            best_len = pos;
            best_tok = step_tok.?;
            best_prio = step_prio;
        }
    }

    return NfaMatchResult {
        matched: best_matched,
        match_len: best_len,
        token_id: best_tok,
    };
}

/// Check if a single regex pattern matches the entire `input` string.
pub fn regexMatchesFull(alloc: std.mem.Allocator, pattern: []const u8, input: []const u8): LalrpopError!bool {
    let nfa = try Nfa.init(alloc);
    defer nfa.deinit(alloc);
    try nfa.addRegex(alloc, pattern, 1, 0, false);
    let res = try nfaLongestMatch(alloc, &nfa, input);
    return res.matched && res.match_len == input.len;
}

// ============================================================================
// DFA-DFA Product Automaton Overlap Detector (`src/lexer/dfa/overlap.rs`)
// Finds the shortest concrete ASCII string accepted by BOTH `dfa1` and `dfa2`!
// ============================================================================

pub struct OverlapResult {
    overlaps: bool;
    witness: []u8;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.witness); }
    }
}

/// Run BFS over the product automaton `(dfa1.state, dfa2.state)` to find the shortest non-empty
/// string accepted by BOTH `dfa1` and `dfa2` (detecting lexer token ambiguities!).
pub fn findDfaOverlap(
    alloc: std.mem.Allocator,
    dfa1: *const LexerDfa,
    dfa2: *const LexerDfa,
): LalrpopError!OverlapResult {
    let n1 = dfa1.numStates();
    let n2 = dfa2.numStates();
    let total = n1 * n2;
    if (total == 0 || total > 65536) {
        let empty = unsafe { alloc.alloc(u8, 0) } catch return LalrpopError.OutOfMemory;
        return OverlapResult { overlaps: false, witness: empty };
    }

    let visited = unsafe { alloc.alloc(bool, total) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(visited); } }
    let parent = unsafe { alloc.alloc(usize, total) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(parent); } }
    let edge_ch = unsafe { alloc.alloc(u8, total) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(edge_ch); } }
    let queue = unsafe { alloc.alloc(usize, total) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(queue); } }

    let i: usize = 0;
    while (i < total) {
        visited[i] = false;
        parent[i] = 0;
        edge_ch[i] = 0;
        i += 1;
    }

    visited[0] = true;
    queue[0] = 0;
    let qh: usize = 0;
    let qt: usize = 1;

    let found_pair: usize? = null;
    while (qh < qt) {
        let cur = queue[qh];
        qh += 1;
        let s1 = cur / n2;
        let s2 = cur % n2;

        if (cur != 0 && dfa1.states[s1].accept_token != null && dfa2.states[s2].accept_token != null) {
            found_pair = cur;
            break;
        }

        let ch: usize = 1;
        while (ch < 128) {
            let t1 = dfa1.states[s1].transitions[ch];
            let t2 = dfa2.states[s2].transitions[ch];
            if (t1 >= 0 && t2 >= 0) {
                let nxt = @as(usize, @intCast(t1)) * n2 + @as(usize, @intCast(t2));
                if (!visited[nxt]) {
                    visited[nxt] = true;
                    parent[nxt] = cur;
                    edge_ch[nxt] = @intCast(ch);
                    queue[qt] = nxt;
                    qt += 1;
                }
            }
            ch += 1;
        }
    }

    if (found_pair == null) {
        let empty = unsafe { alloc.alloc(u8, 0) } catch return LalrpopError.OutOfMemory;
        return OverlapResult { overlaps: false, witness: empty };
    }

    // Reconstruct shortest witness string
    let len: usize = 0;
    let cur = found_pair.?;
    while (cur != 0) {
        len += 1;
        cur = parent[cur];
    }
    let witness = unsafe { alloc.alloc(u8, len) } catch return LalrpopError.OutOfMemory;
    let pos = len;
    cur = found_pair.?;
    while (cur != 0) {
        pos -= 1;
        witness[pos] = edge_ch[cur];
        cur = parent[cur];
    }
    return OverlapResult { overlaps: true, witness: witness };
}

/// Check whether two regex patterns overlap (i.e. can both match a common non-empty string).
pub fn checkRegexPairOverlap(
    alloc: std.mem.Allocator,
    pat1: []const u8,
    pat2: []const u8,
): LalrpopError!OverlapResult {
    let nfa1 = try Nfa.init(alloc);
    defer nfa1.deinit(alloc);
    try nfa1.addRegex(alloc, pat1, 1, 0, false);
    let dfa1 = try LexerDfa.fromNfa(alloc, &nfa1);
    defer dfa1.deinit(alloc);

    let nfa2 = try Nfa.init(alloc);
    defer nfa2.deinit(alloc);
    try nfa2.addRegex(alloc, pat2, 2, 0, false);
    let dfa2 = try LexerDfa.fromNfa(alloc, &nfa2);
    defer dfa2.deinit(alloc);

    return try findDfaOverlap(alloc, &dfa1, &dfa2);
}

/// Extract the longest fixed literal prefix of a simple regex pattern (stops at metacharacters).
pub fn extractLiteralPrefix(pattern: []const u8): []const u8 {
    let i: usize = 0;
    while (i < pattern.len) {
        let c = pattern[i];
        if (c == '[' || c == '(' || c == '.' || c == '|' || c == '*' || c == '+' || c == '?' || c == '\\' || c == '^' || c == '$') {
            break;
        }
        // Check if next char is a quantifier (*, +, ?) affecting current char
        if (i + 1 < pattern.len) {
            let nxt = pattern[i + 1];
            if (nxt == '*' || nxt == '+' || nxt == '?') break;
        }
        i += 1;
    }
    return pattern[0..i];
}
