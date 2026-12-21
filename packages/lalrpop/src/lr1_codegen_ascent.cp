// packages/lalrpop/src/lr1_codegen_ascent.cp
// Ported from lalrpop@0.23.2 `src/lr1/codegen/ascent.rs`
// Recursive-ascent LR(1) parser code generator AND Live In-Memory LR(1) Runtime Parser (`LRRuntime`)
// that executes any compiled `NormGrammar` + `LRStateMachine` + `LexerDfa` on real input strings!

import { LalrpopError, Span } from "./session.cp";
import { NormGrammar } from "./grammar_ast.cp";
import { ActionKindLR, LRStateMachine } from "./lr1_first_follow.cp";
import { RustWrite } from "./lr1_codegen_table.cp";
import { LexedToken, LexerDfa } from "./lexer_dfa.cp";

// ============================================================================
// Recursive-Ascent Code Generator (`src/lr1/codegen/ascent.rs`)
// ============================================================================

/// Generate recursive-ascent `__stateN` functions for every state in `sm`.
pub fn generateRecursiveAscentCode(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
    fingerprint: []const u8,
): LalrpopError![]u8 {
    let w = try RustWrite.init(alloc);
    defer w.deinit(alloc);

    try w.writeln(alloc, "// auto-generated (recursive ascent): \"lalrpop 0.23.2\" (CP port)");
    if (fingerprint.len > 0) {
        try w.writeIndent(alloc);
        try w.writeRaw(alloc, "// sha256: ");
        try w.writeRaw(alloc, fingerprint);
        try w.writeRaw(alloc, "\n");
    }
    try w.writeln(alloc, "mod __parse_ascent {");
    w.indent();

    let s: usize = 0;
    while (s < sm.states.len) {
        try w.writeIndent(alloc);
        try w.writeRaw(alloc, "pub fn __state");
        try w.writeUsize(alloc, s);
        try w.writeRaw(alloc, "(lookahead: usize) -> i32 {\n");
        w.indent();
        try w.writeln(alloc, "match lookahead {");
        w.indent();

        let tid: usize = 0;
        while (tid < sm.num_terminals) {
            let act = sm.states[s].actions[tid];
            switch (act.kind) {
                ActionKindLR.Shift => {
                    try w.writeIndent(alloc);
                    try w.writeUsize(alloc, tid);
                    try w.writeRaw(alloc, " => ");
                    try w.writeI64(alloc, @as(i64, @intCast(act.target)) + 1);
                    try w.writeRaw(alloc, ", // shift S");
                    try w.writeUsize(alloc, act.target);
                    try w.writeRaw(alloc, "\n");
                },
                ActionKindLR.Reduce => {
                    try w.writeIndent(alloc);
                    try w.writeUsize(alloc, tid);
                    try w.writeRaw(alloc, " => ");
                    try w.writeI64(alloc, -(@as(i64, @intCast(act.target)) + 1));
                    try w.writeRaw(alloc, ", // reduce P");
                    try w.writeUsize(alloc, act.target);
                    try w.writeRaw(alloc, "\n");
                },
                ActionKindLR.Accept => {
                    try w.writeIndent(alloc);
                    try w.writeUsize(alloc, tid);
                    try w.writeRaw(alloc, " => 0, // accept\n");
                },
                ActionKindLR.Error => {},
            }
            tid += 1;
        }
        try w.writeln(alloc, "_ => i32::MIN, // syntax error");
        w.dedent();
        try w.writeln(alloc, "}");
        w.dedent();
        try w.writeln(alloc, "}");
        s += 1;
    }

    w.dedent();
    try w.writeln(alloc, "}");
    return try w.toOwnedSlice(alloc);
}

// ============================================================================
// Live In-Memory LR(1) Runtime Parser & Concrete Parse Tree Builder
// ============================================================================

/// A concrete parse tree node produced by `LRRuntime.parseTokens`.
pub struct ParseNode {
    is_terminal: bool;
    symbol_id: usize;
    production_id: usize;
    text: []const u8;
    span: Span;
    children: []usize;
}

/// Complete parse result holding the flat node arena, root node index, and reduction sequence.
pub struct ParseTreeResult {
    nodes: []ParseNode;
    root: usize;
    reductions: []usize;

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.nodes.len) {
            unsafe { alloc.free(_.nodes[i].children); }
            i += 1;
        }
        unsafe { alloc.free(_.nodes); }
        unsafe { alloc.free(_.reductions); }
    }

    pub fn numNodes(): usize {
        return _.nodes.len;
    }

    pub fn numReductions(): usize {
        return _.reductions.len;
    }
}

/// Execute an LR(1)/LALR(1) `LRStateMachine` on a tokenized input slice, constructing a concrete `ParseTreeResult`.
pub fn runLrParser(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
    tokens: []const LexedToken,
): LalrpopError!ParseTreeResult {
    let max_stack: usize = 4096;
    let state_stack = unsafe { alloc.alloc(usize, max_stack) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(state_stack); } }
    let node_stack = unsafe { alloc.alloc(usize, max_stack) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(node_stack); } }

    let sp: usize = 0;
    state_stack[0] = 0;
    sp = 1;
    let nsp: usize = 0;

    let node_cap: usize = 64;
    let nodes = unsafe { alloc.alloc(ParseNode, node_cap) } catch return LalrpopError.OutOfMemory;
    let node_len: usize = 0;

    let red_cap: usize = 64;
    let reductions = unsafe { alloc.alloc(usize, red_cap) } catch {
        unsafe { alloc.free(nodes); }
        return LalrpopError.OutOfMemory;
    };
    let red_len: usize = 0;

    let tok_pos: usize = 0;
    let steps: usize = 0;
    while (steps < 100000) {
        steps += 1;
        let cur_state = state_stack[sp - 1];
        let la_tid = if (tok_pos < tokens.len) tokens[tok_pos].token_id else sm.eof_terminal;
        if (la_tid >= sm.num_terminals) {
            freeNodesPartial(alloc, nodes, node_len);
            unsafe { alloc.free(reductions); }
            return LalrpopError.RuntimeParseError;
        }
        let act = sm.states[cur_state].actions[la_tid];

        switch (act.kind) {
            ActionKindLR.Shift => {
                if (sp >= max_stack || tok_pos >= tokens.len) {
                    freeNodesPartial(alloc, nodes, node_len);
                    unsafe { alloc.free(reductions); }
                    return LalrpopError.RuntimeParseError;
                }
                let tok = tokens[tok_pos];
                tok_pos += 1;

                // Allocate leaf node
                if (node_len >= node_cap) {
                    let next = unsafe { alloc.alloc(ParseNode, node_cap * 2) } catch {
                        freeNodesPartial(alloc, nodes, node_len);
                        unsafe { alloc.free(reductions); }
                        return LalrpopError.OutOfMemory;
                    };
                    let i: usize = 0;
                    while (i < node_len) {
                        next[i] = nodes[i];
                        i += 1;
                    }
                    unsafe { alloc.free(nodes); }
                    nodes = next;
                    node_cap *= 2;
                }
                let empty_kids = unsafe { alloc.alloc(usize, 0) } catch {
                    freeNodesPartial(alloc, nodes, node_len);
                    unsafe { alloc.free(reductions); }
                    return LalrpopError.OutOfMemory;
                };
                let nid = node_len;
                nodes[nid] = ParseNode {
                    is_terminal: true,
                    symbol_id: tok.token_id,
                    production_id: 0,
                    text: tok.text,
                    span: tok.span,
                    children: empty_kids,
                };
                node_len += 1;

                node_stack[nsp] = nid;
                nsp += 1;
                state_stack[sp] = act.target;
                sp += 1;
            },
            ActionKindLR.Reduce => {
                let prod_id = act.target;
                let prod = grammar.productions[prod_id];
                let pop_n = prod.rhs.len;
                if (pop_n > nsp || pop_n + 1 > sp) {
                    freeNodesPartial(alloc, nodes, node_len);
                    unsafe { alloc.free(reductions); }
                    return LalrpopError.RuntimeParseError;
                }

                // Pop `pop_n` children from node_stack and states from state_stack
                let kids = unsafe { alloc.alloc(usize, pop_n) } catch {
                    freeNodesPartial(alloc, nodes, node_len);
                    unsafe { alloc.free(reductions); }
                    return LalrpopError.OutOfMemory;
                };
                let span_acc = Span.empty();
                let k: usize = 0;
                while (k < pop_n) {
                    let child_id = node_stack[nsp - pop_n + k];
                    kids[k] = child_id;
                    if (k == 0) {
                        span_acc = nodes[child_id].span;
                    } else {
                        span_acc = span_acc.merge(nodes[child_id].span);
                    }
                    k += 1;
                }
                nsp -= pop_n;
                sp -= pop_n;

                // Record reduction
                if (red_len >= red_cap) {
                    let nr = unsafe { alloc.alloc(usize, red_cap * 2) } catch {
                        unsafe { alloc.free(kids); }
                        freeNodesPartial(alloc, nodes, node_len);
                        unsafe { alloc.free(reductions); }
                        return LalrpopError.OutOfMemory;
                    };
                    let i: usize = 0;
                    while (i < red_len) {
                        nr[i] = reductions[i];
                        i += 1;
                    }
                    unsafe { alloc.free(reductions); }
                    reductions = nr;
                    red_cap *= 2;
                }
                reductions[red_len] = prod_id;
                red_len += 1;

                // Create nonterminal node
                if (node_len >= node_cap) {
                    let next = unsafe { alloc.alloc(ParseNode, node_cap * 2) } catch {
                        unsafe { alloc.free(kids); }
                        freeNodesPartial(alloc, nodes, node_len);
                        unsafe { alloc.free(reductions); }
                        return LalrpopError.OutOfMemory;
                    };
                    let i: usize = 0;
                    while (i < node_len) {
                        next[i] = nodes[i];
                        i += 1;
                    }
                    unsafe { alloc.free(nodes); }
                    nodes = next;
                    node_cap *= 2;
                }
                let nid = node_len;
                nodes[nid] = ParseNode {
                    is_terminal: false,
                    symbol_id: prod.lhs,
                    production_id: prod_id,
                    text: grammar.nonterminalName(prod.lhs),
                    span: span_acc,
                    children: kids,
                };
                node_len += 1;

                let top_state = state_stack[sp - 1];
                let goto_s = sm.states[top_state].gotos[prod.lhs];
                if (goto_s < 0) {
                    freeNodesPartial(alloc, nodes, node_len);
                    unsafe { alloc.free(reductions); }
                    return LalrpopError.RuntimeParseError;
                }
                node_stack[nsp] = nid;
                nsp += 1;
                state_stack[sp] = @intCast(goto_s);
                sp += 1;
            },
            ActionKindLR.Accept => {
                let root = if (nsp > 0) node_stack[nsp - 1] else 0;
                let nodes_out = unsafe { alloc.alloc(ParseNode, node_len) } catch {
                    freeNodesPartial(alloc, nodes, node_len);
                    unsafe { alloc.free(reductions); }
                    return LalrpopError.OutOfMemory;
                };
                let i: usize = 0;
                while (i < node_len) {
                    nodes_out[i] = nodes[i];
                    i += 1;
                }
                unsafe { alloc.free(nodes); }

                let reds_out = unsafe { alloc.alloc(usize, red_len) } catch {
                    freeNodesPartial(alloc, nodes_out, node_len);
                    unsafe { alloc.free(reductions); }
                    return LalrpopError.OutOfMemory;
                };
                i = 0;
                while (i < red_len) {
                    reds_out[i] = reductions[i];
                    i += 1;
                }
                unsafe { alloc.free(reductions); }
                return ParseTreeResult { nodes: nodes_out, root: root, reductions: reds_out };
            },
            ActionKindLR.Error => {
                freeNodesPartial(alloc, nodes, node_len);
                unsafe { alloc.free(reductions); }
                return LalrpopError.RuntimeParseError;
            },
        }
    }

    freeNodesPartial(alloc, nodes, node_len);
    unsafe { alloc.free(reductions); }
    return LalrpopError.RuntimeParseError;
}

fn freeNodesPartial(alloc: std.mem.Allocator, nodes: []ParseNode, len: usize) {
    let i: usize = 0;
    while (i < len) {
        unsafe { alloc.free(nodes[i].children); }
        i += 1;
    }
    unsafe { alloc.free(nodes); }
}

/// Convenience function: lex `input` with `dfa` and parse with `sm` in one step!
pub fn lexAndParse(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    dfa: *const LexerDfa,
    sm: *const LRStateMachine,
    input: []const u8,
): LalrpopError!ParseTreeResult {
    let tokens = try dfa.tokenize(alloc, input);
    defer { unsafe { alloc.free(tokens); } }
    return try runLrParser(alloc, grammar, sm, tokens);
}
