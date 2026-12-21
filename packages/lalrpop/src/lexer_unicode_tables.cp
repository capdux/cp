// packages/lalrpop/src/lexer_unicode_tables.cp
// Formal Regular Language & DFA Algebra for lalrpop@0.23.2 lexer verification:
// - POSIX character-class & bounded-repetition regex preprocessor (`expandRegexShorthands`)
// - Complete DFA Boolean Algebra: `complementDfa`, `intersectDfa`, `symmetricDiffDfa`
// - `findShortestAcceptedString` (BFS witness generator on any DFA)
// - `checkRegexEquivalence` (L(r1) == L(r2)), `checkRegexSubset` (L(r1) <= L(r2))
// - `isDfaLanguageInfinite` (co-accessibility + cycle detection)

import { LalrpopError, StringBuf, strEq } from "./session.cp";
import { Nfa, DfaState, LexerDfa } from "./lexer_dfa.cp";

// ============================================================================
// POSIX Character Class & Bounded Repetition Preprocessor
// ============================================================================

/// Expand POSIX classes (`[:digit:]`, `[:alpha:]`, `[:alnum:]`, `[:xdigit:]`, `[:space:]`,
/// `[:lower:]`, `[:upper:]`, `[:punct:]`) into standard character-class ranges.
pub fn expandPosixClasses(alloc: std.mem.Allocator, pattern: []const u8): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    let i: usize = 0;
    while (i < pattern.len) {
        if (i + 2 < pattern.len && pattern[i] == '[' && pattern[i + 1] == ':') {
            let end = i + 2;
            while (end + 1 < pattern.len && !(pattern[end] == ':' && pattern[end + 1] == ']')) {
                end += 1;
            }
            if (end + 1 < pattern.len) {
                let cname = pattern[i + 2 .. end];
                if (strEq(cname, "digit")) try sb.pushStr(alloc, "0-9");
                else if (strEq(cname, "lower")) try sb.pushStr(alloc, "a-z");
                else if (strEq(cname, "upper")) try sb.pushStr(alloc, "A-Z");
                else if (strEq(cname, "alpha")) try sb.pushStr(alloc, "a-zA-Z");
                else if (strEq(cname, "alnum")) try sb.pushStr(alloc, "a-zA-Z0-9");
                else if (strEq(cname, "xdigit")) try sb.pushStr(alloc, "0-9a-fA-F");
                else if (strEq(cname, "space")) try sb.pushStr(alloc, " \\t\\n\\r");
                else if (strEq(cname, "word")) try sb.pushStr(alloc, "a-zA-Z0-9_");
                else if (strEq(cname, "punct")) try sb.pushStr(alloc, "!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~");
                else {
                    try sb.pushStr(alloc, pattern[i .. end + 2]);
                }
                i = end + 2;
                continue;
            }
        }
        try sb.pushByte(alloc, pattern[i]);
        i += 1;
    }
    return try sb.toOwnedSlice(alloc);
}

/// Expand bounded repetitions like `a{3}`, `[0-9]{2,4}`, `(ab){1,3}` into pure regex concatenations & `?`.
pub fn expandBoundedRepeats(alloc: std.mem.Allocator, pattern: []const u8): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    let i: usize = 0;
    while (i < pattern.len) {
        let atom_start = i;
        let atom_end = i;
        if (pattern[i] == '\\' && i + 1 < pattern.len) {
            atom_end = i + 2;
        } else if (pattern[i] == '[') {
            let k = i + 1;
            while (k < pattern.len && pattern[k] != ']') {
                if (pattern[k] == '\\' && k + 1 < pattern.len) k += 2;
                else k += 1;
            }
            atom_end = if (k < pattern.len) (k + 1) else pattern.len;
        } else if (pattern[i] == '(') {
            let depth: usize = 1;
            let k = i + 1;
            while (k < pattern.len && depth > 0) {
                if (pattern[k] == '\\' && k + 1 < pattern.len) {
                    k += 2;
                    continue;
                }
                if (pattern[k] == '(') depth += 1;
                else if (pattern[k] == ')') depth -= 1;
                k += 1;
            }
            atom_end = k;
        } else {
            atom_end = i + 1;
        }

        let atom = pattern[atom_start..atom_end];
        if (atom_end < pattern.len && pattern[atom_end] == '{') {
            let b_end = atom_end + 1;
            while (b_end < pattern.len && pattern[b_end] != '}') {
                b_end += 1;
            }
            if (b_end < pattern.len) {
                let spec = pattern[atom_end + 1 .. b_end];
                let parsed = parseRepeatSpec(spec);
                if (parsed.valid) {
                    let r: usize = 0;
                    while (r < parsed.min_rep) {
                        try sb.pushStr(alloc, atom);
                        r += 1;
                    }
                    if (parsed.unbounded) {
                        try sb.pushStr(alloc, atom);
                        try sb.pushByte(alloc, '*');
                    } else if (parsed.max_rep > parsed.min_rep) {
                        let extra = parsed.max_rep - parsed.min_rep;
                        let e: usize = 0;
                        while (e < extra) {
                            try sb.pushByte(alloc, '(');
                            try sb.pushStr(alloc, atom);
                            try sb.pushStr(alloc, ")?");
                            e += 1;
                        }
                    }
                    i = b_end + 1;
                    continue;
                }
            }
        }
        try sb.pushStr(alloc, atom);
        i = atom_end;
    }
    return try sb.toOwnedSlice(alloc);
}

struct RepeatSpec {
    valid: bool;
    min_rep: usize;
    max_rep: usize;
    unbounded: bool;
}

fn parseRepeatSpec(spec: []const u8): RepeatSpec {
    if (spec.len == 0) return RepeatSpec { valid: false, min_rep: 0, max_rep: 0, unbounded: false };
    let i: usize = 0;
    let min_v: usize = 0;
    let has_min = false;
    while (i < spec.len && spec[i] >= '0' && spec[i] <= '9') {
        min_v = min_v * 10 + @as(usize, spec[i] - '0');
        has_min = true;
        i += 1;
    }
    if (!has_min || min_v > 64) return RepeatSpec { valid: false, min_rep: 0, max_rep: 0, unbounded: false };
    if (i == spec.len) {
        return RepeatSpec { valid: true, min_rep: min_v, max_rep: min_v, unbounded: false };
    }
    if (spec[i] != ',') return RepeatSpec { valid: false, min_rep: 0, max_rep: 0, unbounded: false };
    i += 1;
    if (i == spec.len) {
        return RepeatSpec { valid: true, min_rep: min_v, max_rep: min_v, unbounded: true };
    }
    let max_v: usize = 0;
    let has_max = false;
    while (i < spec.len && spec[i] >= '0' && spec[i] <= '9') {
        max_v = max_v * 10 + @as(usize, spec[i] - '0');
        has_max = true;
        i += 1;
    }
    if (!has_max || i != spec.len || max_v < min_v || max_v > 64) {
        return RepeatSpec { valid: false, min_rep: 0, max_rep: 0, unbounded: false };
    }
    return RepeatSpec { valid: true, min_rep: min_v, max_rep: max_v, unbounded: false };
}

/// Full regex preprocessor: expands POSIX classes and bounded repetitions.
pub fn expandRegexShorthands(alloc: std.mem.Allocator, pattern: []const u8): LalrpopError![]u8 {
    let step1 = try expandPosixClasses(alloc, pattern);
    defer { unsafe { alloc.free(step1); } }
    return try expandBoundedRepeats(alloc, step1);
}

// ============================================================================
// DFA Boolean Algebra: Complete, Complement, Product, Equivalence & Subset
// ============================================================================

/// Complete a partial DFA by adding an explicit dead/sink state so every ASCII transition is defined.
pub fn completeDfa(alloc: std.mem.Allocator, dfa: *const LexerDfa): LalrpopError!LexerDfa {
    let n = dfa.numStates();
    let sink_id = n;
    let out = unsafe { alloc.alloc(DfaState, n + 1) } catch return LalrpopError.OutOfMemory;
    let s: usize = 0;
    while (s < n) {
        let trans: [128]i32 = undefined;
        let c: usize = 0;
        while (c < 128) {
            let t = dfa.states[s].transitions[c];
            trans[c] = if (t >= 0) t else @intCast(sink_id);
            c += 1;
        }
        out[s] = DfaState {
            transitions: trans,
            accept_token: dfa.states[s].accept_token,
            accept_priority: dfa.states[s].accept_priority,
            is_skip: dfa.states[s].is_skip,
        };
        s += 1;
    }
    let sink_trans: [128]i32 = undefined;
    let c: usize = 0;
    while (c < 128) {
        sink_trans[c] = @intCast(sink_id);
        c += 1;
    }
    out[sink_id] = DfaState {
        transitions: sink_trans,
        accept_token: null,
        accept_priority: 0,
        is_skip: false,
    };
    return LexerDfa { states: out };
}

/// Complement a DFA: flips accepting and non-accepting states on the completed DFA.
pub fn complementDfa(alloc: std.mem.Allocator, dfa: *const LexerDfa): LalrpopError!LexerDfa {
    let comp = try completeDfa(alloc, dfa);
    let s: usize = 0;
    while (s < comp.states.len) {
        if (comp.states[s].accept_token != null) {
            comp.states[s].accept_token = null;
        } else {
            comp.states[s].accept_token = 1;
        }
        s += 1;
    }
    return comp;
}

pub enum ProductAcceptMode {
    Intersection,
    Union,
    Difference,
    SymmetricDiff,
}

/// Construct the product automaton of two DFAs under `mode` (Intersection, Union, Difference, SymmetricDiff).
pub fn productDfa(
    alloc: std.mem.Allocator,
    dfa1: *const LexerDfa,
    dfa2: *const LexerDfa,
    mode: ProductAcceptMode,
): LalrpopError!LexerDfa {
    let c1 = try completeDfa(alloc, dfa1);
    defer c1.deinit(alloc);
    let c2 = try completeDfa(alloc, dfa2);
    defer c2.deinit(alloc);

    let n1 = c1.numStates();
    let n2 = c2.numStates();
    let total = n1 * n2;
    let out = unsafe { alloc.alloc(DfaState, total) } catch return LalrpopError.OutOfMemory;

    let s1: usize = 0;
    while (s1 < n1) {
        let s2: usize = 0;
        while (s2 < n2) {
            let idx = s1 * n2 + s2;
            let trans: [128]i32 = undefined;
            let ch: usize = 0;
            while (ch < 128) {
                let t1: usize = @intCast(c1.states[s1].transitions[ch]);
                let t2: usize = @intCast(c2.states[s2].transitions[ch]);
                trans[ch] = @intCast(t1 * n2 + t2);
                ch += 1;
            }
            let a1 = c1.states[s1].accept_token != null;
            let a2 = c2.states[s2].accept_token != null;
            let acc = false;
            switch (mode) {
                ProductAcceptMode.Intersection => acc = a1 && a2,
                ProductAcceptMode.Union => acc = a1 || a2,
                ProductAcceptMode.Difference => acc = a1 && !a2,
                ProductAcceptMode.SymmetricDiff => acc = a1 != a2,
            }
            out[idx] = DfaState {
                transitions: trans,
                accept_token: if (acc) @as(usize, 1) else null,
                accept_priority: 0,
                is_skip: false,
            };
            s2 += 1;
        }
        s1 += 1;
    }
    return LexerDfa { states: out };
}

pub struct ShortestStringResult {
    found: bool;
    text: []u8;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.text); }
    }
}

/// Find the shortest string accepted by `dfa` via BFS (returns `found = false` iff L(dfa) is empty).
pub fn findShortestAcceptedString(alloc: std.mem.Allocator, dfa: *const LexerDfa): LalrpopError!ShortestStringResult {
    let n = dfa.numStates();
    if (n == 0) {
        let empty = unsafe { alloc.alloc(u8, 0) } catch return LalrpopError.OutOfMemory;
        return ShortestStringResult { found: false, text: empty };
    }
    if (dfa.states[0].accept_token != null) {
        let empty = unsafe { alloc.alloc(u8, 0) } catch return LalrpopError.OutOfMemory;
        return ShortestStringResult { found: true, text: empty };
    }

    let visited = unsafe { alloc.alloc(bool, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(visited); } }
    let parent = unsafe { alloc.alloc(usize, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(parent); } }
    let edge_c = unsafe { alloc.alloc(u8, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(edge_c); } }
    let queue = unsafe { alloc.alloc(usize, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(queue); } }

    let i: usize = 0;
    while (i < n) {
        visited[i] = false;
        parent[i] = 0;
        edge_c[i] = 0;
        i += 1;
    }

    visited[0] = true;
    queue[0] = 0;
    let qh: usize = 0;
    let qt: usize = 1;
    let target: usize? = null;

    while (qh < qt) {
        let cur = queue[qh];
        qh += 1;
        let ch: usize = 1;
        while (ch < 128) {
            let nxt_i = dfa.states[cur].transitions[ch];
            if (nxt_i >= 0) {
                let nxt: usize = @intCast(nxt_i);
                if (nxt < n && !visited[nxt]) {
                    visited[nxt] = true;
                    parent[nxt] = cur;
                    edge_c[nxt] = @intCast(ch);
                    if (dfa.states[nxt].accept_token != null) {
                        target = nxt;
                        break;
                    }
                    queue[qt] = nxt;
                    qt += 1;
                }
            }
            ch += 1;
        }
        if (target != null) break;
    }

    if (target == null) {
        let empty = unsafe { alloc.alloc(u8, 0) } catch return LalrpopError.OutOfMemory;
        return ShortestStringResult { found: false, text: empty };
    }

    let len: usize = 0;
    let cur = target.?;
    while (cur != 0) {
        len += 1;
        cur = parent[cur];
    }
    let out = unsafe { alloc.alloc(u8, len) } catch return LalrpopError.OutOfMemory;
    let pos = len;
    cur = target.?;
    while (cur != 0) {
        pos -= 1;
        out[pos] = edge_c[cur];
        cur = parent[cur];
    }
    return ShortestStringResult { found: true, text: out };
}

/// Decide exact regular-expression language equivalence: `L(pat1) == L(pat2)`
/// by checking whether the symmetric-difference DFA accepts any string!
pub fn checkRegexEquivalence(alloc: std.mem.Allocator, pat1: []const u8, pat2: []const u8): LalrpopError!bool {
    let nfa1 = try Nfa.init(alloc);
    defer nfa1.deinit(alloc);
    try nfa1.addRegex(alloc, pat1, 1, 0, false);
    let dfa1 = try LexerDfa.fromNfa(alloc, &nfa1);
    defer dfa1.deinit(alloc);

    let nfa2 = try Nfa.init(alloc);
    defer nfa2.deinit(alloc);
    try nfa2.addRegex(alloc, pat2, 1, 0, false);
    let dfa2 = try LexerDfa.fromNfa(alloc, &nfa2);
    defer dfa2.deinit(alloc);

    let diff = try productDfa(alloc, &dfa1, &dfa2, ProductAcceptMode.SymmetricDiff);
    defer diff.deinit(alloc);

    let witness = try findShortestAcceptedString(alloc, &diff);
    defer witness.deinit(alloc);
    return !witness.found;
}

/// Decide regular-expression language inclusion: `L(pat1) <= L(pat2)`
/// by checking whether `L(pat1) \ L(pat2) == empty`.
pub fn checkRegexSubset(alloc: std.mem.Allocator, pat1: []const u8, pat2: []const u8): LalrpopError!bool {
    let nfa1 = try Nfa.init(alloc);
    defer nfa1.deinit(alloc);
    try nfa1.addRegex(alloc, pat1, 1, 0, false);
    let dfa1 = try LexerDfa.fromNfa(alloc, &nfa1);
    defer dfa1.deinit(alloc);

    let nfa2 = try Nfa.init(alloc);
    defer nfa2.deinit(alloc);
    try nfa2.addRegex(alloc, pat2, 1, 0, false);
    let dfa2 = try LexerDfa.fromNfa(alloc, &nfa2);
    defer dfa2.deinit(alloc);

    let diff = try productDfa(alloc, &dfa1, &dfa2, ProductAcceptMode.Difference);
    defer diff.deinit(alloc);

    let witness = try findShortestAcceptedString(alloc, &diff);
    defer witness.deinit(alloc);
    return !witness.found;
}

/// Decide whether `L(dfa)` is infinite (true iff there is a reachable cycle on a co-accessible state).
pub fn isDfaLanguageInfinite(alloc: std.mem.Allocator, dfa: *const LexerDfa): LalrpopError!bool {
    let n = dfa.numStates();
    if (n == 0) return false;

    // Step 1: Forward reachability from state 0
    let reach = unsafe { alloc.alloc(bool, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(reach); } }
    let co_acc = unsafe { alloc.alloc(bool, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(co_acc); } }

    let i: usize = 0;
    while (i < n) {
        reach[i] = false;
        co_acc[i] = (dfa.states[i].accept_token != null);
        i += 1;
    }
    reach[0] = true;
    let changed = true;
    while (changed) {
        changed = false;
        let s: usize = 0;
        while (s < n) {
            if (reach[s]) {
                let ch: usize = 0;
                while (ch < 128) {
                    let t = dfa.states[s].transitions[ch];
                    if (t >= 0) {
                        let tu: usize = @intCast(t);
                        if (tu < n && !reach[tu]) {
                            reach[tu] = true;
                            changed = true;
                        }
                    }
                    ch += 1;
                }
            }
            s += 1;
        }
    }

    // Step 2: Backward co-accessibility from accepting states
    changed = true;
    while (changed) {
        changed = false;
        let s: usize = 0;
        while (s < n) {
            if (!co_acc[s]) {
                let ch: usize = 0;
                while (ch < 128) {
                    let t = dfa.states[s].transitions[ch];
                    if (t >= 0) {
                        let tu: usize = @intCast(t);
                        if (tu < n && co_acc[tu]) {
                            co_acc[s] = true;
                            changed = true;
                            break;
                        }
                    }
                    ch += 1;
                }
            }
            s += 1;
        }
    }

    // Step 3: DFS cycle detection restricted to live (reach && co_acc) states
    let color = unsafe { alloc.alloc(u8, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(color); } }
    i = 0;
    while (i < n) {
        color[i] = 0;
        i += 1;
    }
    let s: usize = 0;
    while (s < n) {
        if (reach[s] && co_acc[s] && color[s] == 0) {
            if (dfsLiveCycle(dfa, reach, co_acc, color, s)) return true;
        }
        s += 1;
    }
    return false;
}

fn dfsLiveCycle(dfa: *const LexerDfa, reach: []const bool, co_acc: []const bool, color: []u8, u: usize): bool {
    color[u] = 1;
    let ch: usize = 0;
    while (ch < 128) {
        let t = dfa.states[u].transitions[ch];
        if (t >= 0) {
            let v: usize = @intCast(t);
            if (v < dfa.states.len && reach[v] && co_acc[v]) {
                if (color[v] == 1) return true;
                if (color[v] == 0 && dfsLiveCycle(dfa, reach, co_acc, color, v)) return true;
            }
        }
        ch += 1;
    }
    color[u] = 2;
    return false;
}
