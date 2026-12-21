// packages/lalrpop/src/lexer_advanced.cp
// Ported from lalrpop@0.23.2 `src/lexer/dfa/interpret.rs`, `src/lexer/re/mod.rs`,
// and `src/lexer/intern_token/mod.rs`.
// Implements:
// - Character equivalence-class alphabet compression (`CharClassMap`)
// - DFA state minimization via partition refinement (`minimizeDfa`)
// - Standalone Rust lexer code generator (`generateInternLexerCode`)

import { LalrpopError, StringBuf } from "./session.cp";
import { NormGrammar } from "./grammar_ast.cp";
import { DfaState, LexerDfa } from "./lexer_dfa.cp";
import { RustWrite } from "./lr1_codegen_table.cp";

// ============================================================================
// Character Equivalence-Class Compression (`CharClassMap`)
// Maps 128 ASCII bytes into compact equivalence classes that behave identically across all DFA states!
// ============================================================================

pub struct CharClassMap {
    /// Maps ASCII byte `b` (0..127) -> equivalence class ID (0..num_classes-1).
    byte_to_class: [128]u8;
    num_classes: usize;

    pub static fn build(dfa: *const LexerDfa): CharClassMap {
        let map: [128]u8 = undefined;
        let rep: [128]u8 = undefined;
        let num_c: usize = 0;

        let b: usize = 0;
        while (b < 128) {
            // Check if byte `b` has identical transition column to any existing representative
            let found: usize? = null;
            let c: usize = 0;
            while (c < num_c) {
                let r = @as(usize, rep[c]);
                let same = true;
                let s: usize = 0;
                while (s < dfa.states.len) {
                    if (dfa.states[s].transitions[b] != dfa.states[s].transitions[r]) {
                        same = false;
                        break;
                    }
                    s += 1;
                }
                if (same) {
                    found = c;
                    break;
                }
                c += 1;
            }
            if (found != null) {
                map[b] = @intCast(found.?);
            } else {
                rep[num_c] = @intCast(b);
                map[b] = @intCast(num_c);
                num_c += 1;
            }
            b += 1;
        }
        return CharClassMap { byte_to_class: map, num_classes: num_c };
    }

    pub fn classOf(byte: u8): usize {
        if (byte >= 128) return 0;
        return @as(usize, _.byte_to_class[@as(usize, byte)]);
    }
}

// ============================================================================
// DFA State Minimization (Partition Refinement)
// ============================================================================

/// Minimize a `LexerDfa` by merging indistinguishable states with identical accepting token/skip
/// attributes and equivalent transitions across all ASCII characters.
pub fn minimizeDfa(alloc: std.mem.Allocator, dfa: *const LexerDfa): LalrpopError!LexerDfa {
    let n = dfa.states.len;
    if (n <= 1) {
        let copy = unsafe { alloc.alloc(DfaState, n) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < n) {
            copy[i] = dfa.states[i];
            i += 1;
        }
        return LexerDfa { states: copy };
    }

    // Initial partition: group states by (accept_token, is_skip)
    let group = unsafe { alloc.alloc(usize, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(group); } }
    let next_group = unsafe { alloc.alloc(usize, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(next_group); } }

    let num_groups: usize = 0;
    let s: usize = 0;
    while (s < n) {
        let assigned: usize? = null;
        let prev: usize = 0;
        while (prev < s) {
            if (sameAccept(dfa.states[s], dfa.states[prev])) {
                assigned = group[prev];
                break;
            }
            prev += 1;
        }
        if (assigned != null) {
            group[s] = assigned.?;
        } else {
            group[s] = num_groups;
            num_groups += 1;
        }
        s += 1;
    }

    // Iteratively refine partitions until fixpoint
    let changed = true;
    while (changed) {
        changed = false;
        let new_num_groups: usize = 0;
        s = 0;
        while (s < n) {
            let assigned: usize? = null;
            let prev: usize = 0;
            while (prev < s) {
                if (group[s] == group[prev] && sameTransitions(dfa, group, s, prev)) {
                    assigned = next_group[prev];
                    break;
                }
                prev += 1;
            }
            if (assigned != null) {
                next_group[s] = assigned.?;
            } else {
                next_group[s] = new_num_groups;
                new_num_groups += 1;
            }
            s += 1;
        }
        if (new_num_groups != num_groups) {
            changed = true;
            num_groups = new_num_groups;
        }
        s = 0;
        while (s < n) {
            group[s] = next_group[s];
            s += 1;
        }
    }

    // Ensure start state 0 maps to minimized state 0
    let start_grp = group[0];
    if (start_grp != 0) {
        s = 0;
        while (s < n) {
            if (group[s] == start_grp) group[s] = 0;
            else if (group[s] == 0) group[s] = start_grp;
            s += 1;
        }
    }

    // Construct minimized DFA states
    let min_states = unsafe { alloc.alloc(DfaState, num_groups) } catch return LalrpopError.OutOfMemory;
    let built = unsafe { alloc.alloc(bool, num_groups) } catch {
        unsafe { alloc.free(min_states); }
        return LalrpopError.OutOfMemory;
    };
    defer { unsafe { alloc.free(built); } }
    let g: usize = 0;
    while (g < num_groups) {
        built[g] = false;
        g += 1;
    }

    s = 0;
    while (s < n) {
        let gid = group[s];
        if (!built[gid]) {
            let trans: [128]i32 = undefined;
            let c: usize = 0;
            while (c < 128) {
                let dst = dfa.states[s].transitions[c];
                if (dst >= 0) {
                    let dst_u: usize = @intCast(dst);
                    trans[c] = @intCast(group[dst_u]);
                } else {
                    trans[c] = -1;
                }
                c += 1;
            }
            min_states[gid] = DfaState {
                transitions: trans,
                accept_token: dfa.states[s].accept_token,
                accept_priority: dfa.states[s].accept_priority,
                is_skip: dfa.states[s].is_skip,
            };
            built[gid] = true;
        }
        s += 1;
    }
    return LexerDfa { states: min_states };
}

fn sameAccept(a: DfaState, b: DfaState): bool {
    if (a.is_skip != b.is_skip) return false;
    if (a.accept_token == null && b.accept_token == null) return true;
    if (a.accept_token == null || b.accept_token == null) return false;
    return a.accept_token.? == b.accept_token.?;
}

fn sameTransitions(dfa: *const LexerDfa, group: []const usize, s1: usize, s2: usize): bool {
    let c: usize = 0;
    while (c < 128) {
        let t1 = dfa.states[s1].transitions[c];
        let t2 = dfa.states[s2].transitions[c];
        if ((t1 < 0) != (t2 < 0)) return false;
        if (t1 >= 0) {
            let idx1: usize = @intCast(t1);
            let idx2: usize = @intCast(t2);
            if (group[idx1] != group[idx2]) return false;
        }
        c += 1;
    }
    return true;
}

// ============================================================================
// Standalone Internal Lexer Code Generator (`src/lexer/intern_token/mod.rs`)
// ============================================================================

/// Emit a compressed Rust `mod __intern_token` lexer using character equivalence classes and minimized DFA.
pub fn generateInternLexerCode(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    dfa: *const LexerDfa,
): LalrpopError![]u8 {
    let min_dfa = try minimizeDfa(alloc, dfa);
    defer min_dfa.deinit(alloc);

    let ccm = CharClassMap.build(&min_dfa);

    let w = try RustWrite.init(alloc);
    defer w.deinit(alloc);

    try w.writeln(alloc, "mod __intern_token {");
    w.indent();
    try w.writeIndent(alloc);
    try w.writeRaw(alloc, "pub const NUM_STATES: usize = ");
    try w.writeUsize(alloc, min_dfa.numStates());
    try w.writeRaw(alloc, ";\n");
    try w.writeIndent(alloc);
    try w.writeRaw(alloc, "pub const NUM_CLASSES: usize = ");
    try w.writeUsize(alloc, ccm.num_classes);
    try w.writeRaw(alloc, ";\n");

    // Emit CHAR_CLASS[128]
    try w.writeIndent(alloc);
    try w.writeRaw(alloc, "pub const CHAR_CLASS: [u8; 128] = [");
    let b: usize = 0;
    while (b < 128) {
        if ((b % 16) == 0) try w.writeRaw(alloc, "\n        ");
        try w.writeUsize(alloc, @as(usize, ccm.byte_to_class[b]));
        try w.writeRaw(alloc, ", ");
        b += 1;
    }
    try w.writeRaw(alloc, "\n    ];\n");

    // Emit ACCEPT_TOKEN table
    try w.writeIndent(alloc);
    try w.writeRaw(alloc, "pub const ACCEPT: &[i32] = &[");
    let s: usize = 0;
    while (s < min_dfa.states.len) {
        let tok = min_dfa.states[s].accept_token;
        if (tok != null) {
            try w.writeI64(alloc, @as(i64, @intCast(tok.?)));
        } else {
            try w.writeI64(alloc, -1);
        }
        try w.writeRaw(alloc, ", ");
        s += 1;
    }
    try w.writeRaw(alloc, "];\n");

    // Emit terminal pattern list comment
    try w.writeln(alloc, "// Terminal patterns:");
    let t: usize = 0;
    while (t < grammar.terminals.len) {
        if (!grammar.terminals[t].is_eof) {
            try w.writeIndent(alloc);
            try w.writeRaw(alloc, "//   [");
            try w.writeUsize(alloc, t);
            try w.writeRaw(alloc, "] ");
            try w.writeRaw(alloc, grammar.terminals[t].name);
            try w.writeRaw(alloc, "\n");
        }
        t += 1;
    }

    w.dedent();
    try w.writeln(alloc, "}");
    return try w.toOwnedSlice(alloc);
}
