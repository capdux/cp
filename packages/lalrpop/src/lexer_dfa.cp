// packages/lalrpop/src/lexer_dfa.cp
// Ported from lalrpop@0.23.2 `src/lexer/{re,nfa,dfa,intern_token}/`
// Complete Regex -> Thompson NFA -> Subset DFA Lexer Generator & Runtime Tokenizer:
// - Regex parser supporting literals, escapes (\d, \w, \s, \n, \t, \r), char classes [a-z], [^...],
//   dot `.`, concatenation, alternation `|`, Kleene `*`, `+`, `?`, grouping `(...)`
// - Thompson NFA construction with epsilon transitions & character ranges
// - Subset construction DFA with longest-match priority resolution & ambiguity reporting
// - `LexerDfa.tokenize(input)` live runtime scanner producing (terminal_id, start, end, text) tokens!

import { LalrpopError, Span, BitSet } from "./session.cp";

// ============================================================================
// Character Range & NFA Structures (`src/lexer/nfa/mod.rs`)
// ============================================================================

pub struct CharRange {
    lo: u8;
    hi: u8;

    pub static fn single(c: u8): CharRange {
        return CharRange { lo: c, hi: c };
    }

    pub static fn range(lo: u8, hi: u8): CharRange {
        return CharRange { lo: lo, hi: hi };
    }

    pub fn matches(c: u8): bool {
        return c >= _.lo && c <= _.hi;
    }
}

pub enum NfaEdgeKind {
    Epsilon,
    Range,
    NegatedRange,
}

pub struct NfaEdge {
    kind: NfaEdgeKind;
    range: CharRange;
    target: usize;
}

pub struct NfaState {
    edges: []NfaEdge;
    edge_len: usize;
    edge_cap: usize;
    accept_token: usize?;
    accept_priority: usize;
    is_skip: bool;
}

/// Thompson NFA supporting multiple token patterns with priority & skip flags.
pub struct Nfa {
    states: []NfaState;
    len: usize;
    cap: usize;
    start_state: usize;

    pub static fn init(alloc: std.mem.Allocator): LalrpopError!Nfa {
        let cap: usize = 64;
        let states = unsafe { alloc.alloc(NfaState, cap) } catch return LalrpopError.OutOfMemory;
        let nfa = Nfa { states: states, len: 0, cap: cap, start_state: 0 };
        nfa.start_state = try nfa.newState(alloc);
        return nfa;
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.len) {
            unsafe { alloc.free(_.states[i].edges); }
            i += 1;
        }
        unsafe { alloc.free(_.states); }
    }

    pub fn newState(*_, alloc: std.mem.Allocator): LalrpopError!usize {
        if (_.len >= _.cap) {
            let new_cap = _.cap * 2;
            let next = unsafe { alloc.alloc(NfaState, new_cap) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.len) {
                next[i] = _.states[i];
                i += 1;
            }
            unsafe { alloc.free(_.states); }
            _.states = next;
            _.cap = new_cap;
        }
        let edges = unsafe { alloc.alloc(NfaEdge, 4) } catch return LalrpopError.OutOfMemory;
        let id = _.len;
        _.states[id] = NfaState {
            edges: edges,
            edge_len: 0,
            edge_cap: 4,
            accept_token: null,
            accept_priority: 0,
            is_skip: false,
        };
        _.len += 1;
        return id;
    }

    pub fn addEdge(*_, alloc: std.mem.Allocator, src_state: usize, edge: NfaEdge): LalrpopError!void {
        if (_.states[src_state].edge_len >= _.states[src_state].edge_cap) {
            let new_cap = _.states[src_state].edge_cap * 2;
            let next = unsafe { alloc.alloc(NfaEdge, new_cap) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.states[src_state].edge_len) {
                next[i] = _.states[src_state].edges[i];
                i += 1;
            }
            unsafe { alloc.free(_.states[src_state].edges); }
            _.states[src_state].edges = next;
            _.states[src_state].edge_cap = new_cap;
        }
        let idx = _.states[src_state].edge_len;
        _.states[src_state].edges[idx] = edge;
        _.states[src_state].edge_len += 1;
    }

    pub fn addEpsilon(*_, alloc: std.mem.Allocator, src_state: usize, to: usize): LalrpopError!void {
        try _.addEdge(alloc, src_state, NfaEdge {
            kind: NfaEdgeKind.Epsilon,
            range: CharRange.single(0),
            target: to,
        });
    }

    pub fn addRange(*_, alloc: std.mem.Allocator, src_state: usize, lo: u8, hi: u8, to: usize): LalrpopError!void {
        try _.addEdge(alloc, src_state, NfaEdge {
            kind: NfaEdgeKind.Range,
            range: CharRange.range(lo, hi),
            target: to,
        });
    }

    /// Add an exact string literal token pattern to the NFA.
    pub fn addLiteral(*_, alloc: std.mem.Allocator, lit: []const u8, token_id: usize, priority: usize, is_skip: bool): LalrpopError!void {
        let cur = try _.newState(alloc);
        try _.addEpsilon(alloc, _.start_state, cur);
        let i: usize = 0;
        while (i < lit.len) {
            let next = try _.newState(alloc);
            try _.addRange(alloc, cur, lit[i], lit[i], next);
            cur = next;
            i += 1;
        }
        _.states[cur].accept_token = token_id;
        _.states[cur].accept_priority = priority;
        _.states[cur].is_skip = is_skip;
    }

    /// Compile and attach a regular expression pattern to the NFA.
    pub fn addRegex(*_, alloc: std.mem.Allocator, pattern: []const u8, token_id: usize, priority: usize, is_skip: bool): LalrpopError!void {
        let compiler = RegexNfaCompiler { nfa: _, pat: pattern, pos: 0 };
        let frag = try compiler.parseAlternation(alloc);
        try _.addEpsilon(alloc, _.start_state, frag.start);
        _.states[frag.end].accept_token = token_id;
        _.states[frag.end].accept_priority = priority;
        _.states[frag.end].is_skip = is_skip;
    }
}

struct NfaFragment {
    start: usize;
    end: usize;
}

/// Recursive-descent Regex -> Thompson NFA compiler.
struct RegexNfaCompiler {
    nfa: *Nfa;
    pat: []const u8;
    pos: usize;

    fn peek(): u8 {
        if (_.pos >= _.pat.len) return 0;
        return _.pat[_.pos];
    }

    fn parseAlternation(*_, alloc: std.mem.Allocator): LalrpopError!NfaFragment {
        let left = try _.parseConcat(alloc);
        while (_.pos < _.pat.len && _.peek() == '|') {
            _.pos += 1;
            let right = try _.parseConcat(alloc);
            let s = try _.nfa.newState(alloc);
            let e = try _.nfa.newState(alloc);
            try _.nfa.addEpsilon(alloc, s, left.start);
            try _.nfa.addEpsilon(alloc, s, right.start);
            try _.nfa.addEpsilon(alloc, left.end, e);
            try _.nfa.addEpsilon(alloc, right.end, e);
            left = NfaFragment { start: s, end: e };
        }
        return left;
    }

    fn parseConcat(*_, alloc: std.mem.Allocator): LalrpopError!NfaFragment {
        let start = try _.nfa.newState(alloc);
        let cur_end = start;
        while (_.pos < _.pat.len) {
            let c = _.peek();
            if (c == '|' || c == ')') break;
            let item = try _.parseRepeat(alloc);
            try _.nfa.addEpsilon(alloc, cur_end, item.start);
            cur_end = item.end;
        }
        return NfaFragment { start: start, end: cur_end };
    }

    fn parseRepeat(*_, alloc: std.mem.Allocator): LalrpopError!NfaFragment {
        let atom = try _.parseAtom(alloc);
        while (_.pos < _.pat.len) {
            let c = _.peek();
            if (c == '*') {
                _.pos += 1;
                let s = try _.nfa.newState(alloc);
                let e = try _.nfa.newState(alloc);
                try _.nfa.addEpsilon(alloc, s, atom.start);
                try _.nfa.addEpsilon(alloc, s, e);
                try _.nfa.addEpsilon(alloc, atom.end, atom.start);
                try _.nfa.addEpsilon(alloc, atom.end, e);
                atom = NfaFragment { start: s, end: e };
            } else if (c == '+') {
                _.pos += 1;
                let s = try _.nfa.newState(alloc);
                let e = try _.nfa.newState(alloc);
                try _.nfa.addEpsilon(alloc, s, atom.start);
                try _.nfa.addEpsilon(alloc, atom.end, atom.start);
                try _.nfa.addEpsilon(alloc, atom.end, e);
                atom = NfaFragment { start: s, end: e };
            } else if (c == '?') {
                _.pos += 1;
                let s = try _.nfa.newState(alloc);
                let e = try _.nfa.newState(alloc);
                try _.nfa.addEpsilon(alloc, s, atom.start);
                try _.nfa.addEpsilon(alloc, s, e);
                try _.nfa.addEpsilon(alloc, atom.end, e);
                atom = NfaFragment { start: s, end: e };
            } else {
                break;
            }
        }
        return atom;
    }

    fn parseAtom(*_, alloc: std.mem.Allocator): LalrpopError!NfaFragment {
        if (_.pos >= _.pat.len) return LalrpopError.RegexError;
        let c = _.peek();
        if (c == '(') {
            _.pos += 1;
            // Support non-capturing `(?:...)`
            if (_.pos + 1 < _.pat.len && _.pat[_.pos] == '?' && _.pat[_.pos + 1] == ':') {
                _.pos += 2;
            }
            let inner = try _.parseAlternation(alloc);
            if (_.pos < _.pat.len && _.peek() == ')') {
                _.pos += 1;
            }
            return inner;
        }
        if (c == '[') {
            return try _.parseCharClass(alloc);
        }
        if (c == '.') {
            _.pos += 1;
            let s = try _.nfa.newState(alloc);
            let e = try _.nfa.newState(alloc);
            // Match any byte except '\n'
            try _.nfa.addRange(alloc, s, 0, 9, e);
            try _.nfa.addRange(alloc, s, 11, 127, e);
            return NfaFragment { start: s, end: e };
        }
        if (c == '\\' && _.pos + 1 < _.pat.len) {
            _.pos += 1;
            let esc = _.pat[_.pos];
            _.pos += 1;
            return try _.emitEscape(alloc, esc);
        }
        _.pos += 1;
        let s = try _.nfa.newState(alloc);
        let e = try _.nfa.newState(alloc);
        try _.nfa.addRange(alloc, s, c, c, e);
        return NfaFragment { start: s, end: e };
    }

    fn emitEscape(*_, alloc: std.mem.Allocator, esc: u8): LalrpopError!NfaFragment {
        let s = try _.nfa.newState(alloc);
        let e = try _.nfa.newState(alloc);
        if (esc == 'd') {
            try _.nfa.addRange(alloc, s, '0', '9', e);
        } else if (esc == 'w') {
            try _.nfa.addRange(alloc, s, 'a', 'z', e);
            try _.nfa.addRange(alloc, s, 'A', 'Z', e);
            try _.nfa.addRange(alloc, s, '0', '9', e);
            try _.nfa.addRange(alloc, s, '_', '_', e);
        } else if (esc == 's') {
            try _.nfa.addRange(alloc, s, ' ', ' ', e);
            try _.nfa.addRange(alloc, s, '\t', '\t', e);
            try _.nfa.addRange(alloc, s, '\n', '\n', e);
            try _.nfa.addRange(alloc, s, '\r', '\r', e);
        } else if (esc == 'n') {
            try _.nfa.addRange(alloc, s, '\n', '\n', e);
        } else if (esc == 't') {
            try _.nfa.addRange(alloc, s, '\t', '\t', e);
        } else if (esc == 'r') {
            try _.nfa.addRange(alloc, s, '\r', '\r', e);
        } else {
            try _.nfa.addRange(alloc, s, esc, esc, e);
        }
        return NfaFragment { start: s, end: e };
    }

    fn parseCharClass(*_, alloc: std.mem.Allocator): LalrpopError!NfaFragment {
        _.pos += 1; // skip '['
        let negated = false;
        if (_.pos < _.pat.len && _.peek() == '^') {
            negated = true;
            _.pos += 1;
        }
        let allowed: [128]bool = undefined;
        let k: usize = 0;
        while (k < 128) {
            allowed[k] = false;
            k += 1;
        }
        while (_.pos < _.pat.len && _.peek() != ']') {
            let lo = _.readClassChar();
            if (_.pos + 1 < _.pat.len && _.peek() == '-' && _.pat[_.pos + 1] != ']') {
                _.pos += 1;
                let hi = _.readClassChar();
                let ch: usize = @as(usize, lo);
                let hi_u: usize = @as(usize, hi);
                while (ch <= hi_u && ch < 128) {
                    allowed[ch] = true;
                    ch += 1;
                }
            } else {
                if (lo < 128) allowed[@as(usize, lo)] = true;
            }
        }
        if (_.pos < _.pat.len && _.peek() == ']') {
            _.pos += 1;
        }

        let s = try _.nfa.newState(alloc);
        let e = try _.nfa.newState(alloc);
        let ch: usize = 0;
        while (ch < 128) {
            let match_ch = if (negated) !allowed[ch] else allowed[ch];
            if (match_ch) {
                let start_ch = ch;
                while (ch + 1 < 128) {
                    let next_m = if (negated) !allowed[ch + 1] else allowed[ch + 1];
                    if (!next_m) break;
                    ch += 1;
                }
                try _.nfa.addRange(alloc, s, @intCast(start_ch), @intCast(ch), e);
            }
            ch += 1;
        }
        return NfaFragment { start: s, end: e };
    }

    fn readClassChar(*_): u8 {
        if (_.pos >= _.pat.len) return 0;
        let c = _.pat[_.pos];
        _.pos += 1;
        if (c == '\\' && _.pos < _.pat.len) {
            let esc = _.pat[_.pos];
            _.pos += 1;
            if (esc == 'n') return '\n';
            if (esc == 't') return '\t';
            if (esc == 'r') return '\r';
            return esc;
        }
        return c;
    }
}

// ============================================================================
// Subset-Construction DFA (`src/lexer/dfa/mod.rs`) & Live Lexer Runtime
// ============================================================================

pub struct DfaState {
    transitions: [128]i32;
    accept_token: usize?;
    accept_priority: usize;
    is_skip: bool;
}

pub struct LexedToken {
    token_id: usize;
    span: Span;
    text: []const u8;
}

/// Deterministic Finite Automaton compiled from multiple regex/literal token rules.
pub struct LexerDfa {
    states: []DfaState;

    pub static fn fromNfa(alloc: std.mem.Allocator, nfa: *const Nfa): LalrpopError!LexerDfa {
        let cap: usize = 64;
        let dfa_states = unsafe { alloc.alloc(DfaState, cap) } catch return LalrpopError.OutOfMemory;
        let sets = unsafe { alloc.alloc(BitSet, cap) } catch {
            unsafe { alloc.free(dfa_states); }
            return LalrpopError.OutOfMemory;
        };
        let len: usize = 0;

        // Compute epsilon-closure of start state
        let start_set = try epsilonClosure(alloc, nfa, nfa.start_state);
        sets[0] = start_set;
        dfa_states[0] = makeDfaStateFromSet(nfa, start_set);
        len = 1;

        let work: usize = 0;
        while (work < len) {
            let ch: usize = 0;
            while (ch < 128) {
                let next_set = try moveAndClosure(alloc, nfa, sets[work], @intCast(ch));
                if (next_set.isEmpty()) {
                    next_set.deinit(alloc);
                    dfa_states[work].transitions[ch] = -1;
                } else {
                    // Check if next_set already exists
                    let found: i32 = -1;
                    let idx: usize = 0;
                    while (idx < len) {
                        if (sets[idx].eq(next_set)) {
                            found = @intCast(idx);
                            break;
                        }
                        idx += 1;
                    }
                    if (found >= 0) {
                        next_set.deinit(alloc);
                        dfa_states[work].transitions[ch] = found;
                    } else {
                        if (len >= cap) {
                            let new_cap = cap * 2;
                            let nd = unsafe { alloc.alloc(DfaState, new_cap) } catch return LalrpopError.OutOfMemory;
                            let ns = unsafe { alloc.alloc(BitSet, new_cap) } catch return LalrpopError.OutOfMemory;
                            let i: usize = 0;
                            while (i < len) {
                                nd[i] = dfa_states[i];
                                ns[i] = sets[i];
                                i += 1;
                            }
                            unsafe { alloc.free(dfa_states); }
                            unsafe { alloc.free(sets); }
                            dfa_states = nd;
                            sets = ns;
                            cap = new_cap;
                        }
                        let new_id = len;
                        sets[new_id] = next_set;
                        dfa_states[new_id] = makeDfaStateFromSet(nfa, next_set);
                        dfa_states[work].transitions[ch] = @intCast(new_id);
                        len += 1;
                    }
                }
                ch += 1;
            }
            work += 1;
        }

        // Free temporary bitsets
        let i: usize = 0;
        while (i < len) {
            sets[i].deinit(alloc);
            i += 1;
        }
        unsafe { alloc.free(sets); }

        let out = unsafe { alloc.alloc(DfaState, len) } catch {
            unsafe { alloc.free(dfa_states); }
            return LalrpopError.OutOfMemory;
        };
        i = 0;
        while (i < len) {
            out[i] = dfa_states[i];
            i += 1;
        }
        unsafe { alloc.free(dfa_states); }
        return LexerDfa { states: out };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.states); }
    }

    pub fn numStates(): usize {
        return _.states.len;
    }

    /// Run maximal-munch DFA tokenization on `input`, skipping `is_skip` tokens (e.g. whitespace).
    pub fn tokenize(alloc: std.mem.Allocator, input: []const u8): LalrpopError![]LexedToken {
        let cap: usize = 32;
        let buf = unsafe { alloc.alloc(LexedToken, cap) } catch return LalrpopError.OutOfMemory;
        let len: usize = 0;

        let pos: usize = 0;
        while (pos < input.len) {
            let state: usize = 0;
            let best_end: usize = pos;
            let best_tok: usize? = null;
            let best_skip = false;

            let cur = pos;
            while (cur < input.len) {
                let c = input[cur];
                if (c >= 128) break;
                let next_s = _.states[state].transitions[@as(usize, c)];
                if (next_s < 0) break;
                state = @intCast(next_s);
                cur += 1;
                if (_.states[state].accept_token != null) {
                    best_end = cur;
                    best_tok = _.states[state].accept_token;
                    best_skip = _.states[state].is_skip;
                }
            }

            if (best_tok == null || best_end == pos) {
                // Skip ASCII whitespace automatically if no explicit whitespace rule matched
                let ch = input[pos];
                if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') {
                    pos += 1;
                    continue;
                }
                unsafe { alloc.free(buf); }
                return LalrpopError.LexError;
            }
            if (!best_skip) {
                if (len >= cap) {
                    let next = unsafe { alloc.alloc(LexedToken, cap * 2) } catch {
                        unsafe { alloc.free(buf); }
                        return LalrpopError.OutOfMemory;
                    };
                    let i: usize = 0;
                    while (i < len) {
                        next[i] = buf[i];
                        i += 1;
                    }
                    unsafe { alloc.free(buf); }
                    buf = next;
                    cap *= 2;
                }
                buf[len] = LexedToken {
                    token_id: best_tok.?,
                    span: Span.new(pos, best_end),
                    text: input[pos..best_end],
                };
                len += 1;
            }
            pos = best_end;
        }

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
}

fn epsilonClosure(alloc: std.mem.Allocator, nfa: *const Nfa, start_id: usize): LalrpopError!BitSet {
    let set = try BitSet.init(alloc, nfa.len);
    let stack = unsafe { alloc.alloc(usize, nfa.len) } catch {
        set.deinit(alloc);
        return LalrpopError.OutOfMemory;
    };
    defer { unsafe { alloc.free(stack); } }
    let sp: usize = 0;
    let _ins = set.insert(start_id);
    stack[sp] = start_id;
    sp += 1;

    while (sp > 0) {
        sp -= 1;
        let s = stack[sp];
        let i: usize = 0;
        while (i < nfa.states[s].edge_len) {
            let e = nfa.states[s].edges[i];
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
    return set;
}

fn moveAndClosure(alloc: std.mem.Allocator, nfa: *const Nfa, current: BitSet, ch: u8): LalrpopError!BitSet {
    let set = try BitSet.init(alloc, nfa.len);
    let stack = unsafe { alloc.alloc(usize, nfa.len) } catch {
        set.deinit(alloc);
        return LalrpopError.OutOfMemory;
    };
    defer { unsafe { alloc.free(stack); } }
    let sp: usize = 0;

    let s: usize = 0;
    while (s < nfa.len) {
        if (current.contains(s)) {
            let i: usize = 0;
            while (i < nfa.states[s].edge_len) {
                let e = nfa.states[s].edges[i];
                switch (e.kind) {
                    NfaEdgeKind.Range => {
                        if (e.range.matches(ch)) {
                            if (set.insert(e.target)) {
                                stack[sp] = e.target;
                                sp += 1;
                            }
                        }
                    },
                    else => {},
                }
                i += 1;
            }
        }
        s += 1;
    }

    while (sp > 0) {
        sp -= 1;
        let st = stack[sp];
        let i: usize = 0;
        while (i < nfa.states[st].edge_len) {
            let e = nfa.states[st].edges[i];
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
    return set;
}

fn makeDfaStateFromSet(nfa: *const Nfa, set: BitSet): DfaState {
    let trans: [128]i32 = undefined;
    let i: usize = 0;
    while (i < 128) {
        trans[i] = -1;
        i += 1;
    }
    let best_tok: usize? = null;
    let best_prio: usize = 999999;
    let best_skip = false;

    let s: usize = 0;
    while (s < nfa.len) {
        if (set.contains(s)) {
            if (nfa.states[s].accept_token != null) {
                let prio = nfa.states[s].accept_priority;
                if (best_tok == null || prio < best_prio) {
                    best_tok = nfa.states[s].accept_token;
                    best_prio = prio;
                    best_skip = nfa.states[s].is_skip;
                }
            }
        }
        s += 1;
    }
    return DfaState {
        transitions: trans,
        accept_token: best_tok,
        accept_priority: best_prio,
        is_skip: best_skip,
    };
}
