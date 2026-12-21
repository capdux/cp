// packages/lalrpop/src/lr1_simulator_debug.cp
// Step-by-step LR(1)/LALR(1) Parser Execution Tracer & Tabular Debugger for lalrpop@0.23.2.
// Records every Shift, Reduce, Goto, Accept, and Error event with stack snapshots and formats
// detailed execution logs for grammar debugging and conflict diagnosis.

import { LalrpopError, StringBuf } from "./session.cp";
import { NormGrammar } from "./grammar_ast.cp";
import { ActionKindLR, LRStateMachine } from "./lr1_first_follow.cp";
import { LexedToken } from "./lexer_dfa.cp";

pub enum TraceEventKind {
    Shift,
    Reduce,
    Goto,
    Accept,
    Error,
}

pub struct LrTraceEvent {
    step: usize;
    kind: TraceEventKind;
    state: usize;
    lookahead_tid: usize;
    target: usize;
    stack_depth: usize;
}

pub struct LrDebugTrace {
    events: []LrTraceEvent;
    accepted: bool;
    max_stack_depth: usize;
    total_shifts: usize;
    total_reduces: usize;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.events); }
    }

    pub fn numEvents(): usize {
        return _.events.len;
    }

    /// Format the execution trace as a clean aligned table showing every step of the LR parser.
    pub fn formatTable(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);

        try sb.pushStr(alloc, "=== LR Execution Trace (accepted=");
        try sb.pushStr(alloc, if (_.accepted) "true" else "false");
        try sb.pushStr(alloc, ", shifts=");
        try sb.pushUsize(alloc, _.total_shifts);
        try sb.pushStr(alloc, ", reduces=");
        try sb.pushUsize(alloc, _.total_reduces);
        try sb.pushStr(alloc, ", max_stack=");
        try sb.pushUsize(alloc, _.max_stack_depth);
        try sb.pushStr(alloc, ") ===\n");

        let i: usize = 0;
        while (i < _.events.len) {
            let ev = _.events[i];
            try sb.pushStr(alloc, "  #");
            try sb.pushUsize(alloc, ev.step);
            try sb.pushStr(alloc, " [S");
            try sb.pushUsize(alloc, ev.state);
            try sb.pushStr(alloc, ", depth=");
            try sb.pushUsize(alloc, ev.stack_depth);
            try sb.pushStr(alloc, ", la='");
            try sb.pushStr(alloc, grammar.terminalName(ev.lookahead_tid));
            try sb.pushStr(alloc, "'] ");

            switch (ev.kind) {
                TraceEventKind.Shift => {
                    try sb.pushStr(alloc, "SHIFT -> S");
                    try sb.pushUsize(alloc, ev.target);
                },
                TraceEventKind.Reduce => {
                    try sb.pushStr(alloc, "REDUCE P");
                    try sb.pushUsize(alloc, ev.target);
                    try sb.pushStr(alloc, " (");
                    try sb.pushStr(alloc, grammar.nonterminalName(grammar.productions[ev.target].lhs));
                    try sb.pushByte(alloc, ')');
                },
                TraceEventKind.Goto => {
                    try sb.pushStr(alloc, "GOTO -> S");
                    try sb.pushUsize(alloc, ev.target);
                },
                TraceEventKind.Accept => {
                    try sb.pushStr(alloc, "ACCEPT");
                },
                TraceEventKind.Error => {
                    try sb.pushStr(alloc, "SYNTAX ERROR");
                },
            }
            try sb.pushByte(alloc, '\n');
            i += 1;
        }
        return try sb.toOwnedSlice(alloc);
    }
}

/// Execute `sm` on `tokens` while recording every single LR transition into an `LrDebugTrace`.
pub fn runLrWithDebugTrace(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
    tokens: []const LexedToken,
): LalrpopError!LrDebugTrace {
    let stack = unsafe { alloc.alloc(usize, 2048) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(stack); } }
    stack[0] = 0;
    let sp: usize = 1;
    let max_sp: usize = 1;

    let ev_cap: usize = 64;
    let evs = unsafe { alloc.alloc(LrTraceEvent, ev_cap) } catch return LalrpopError.OutOfMemory;
    let ev_len: usize = 0;

    let tok_pos: usize = 0;
    let step: usize = 0;
    let shifts: usize = 0;
    let reduces: usize = 0;
    let accepted = false;

    while (step < 50000) {
        step += 1;
        let cur = stack[sp - 1];
        let la_tid = if (tok_pos < tokens.len) tokens[tok_pos].token_id else sm.eof_terminal;
        let act = if (la_tid < sm.num_terminals) sm.states[cur].actions[la_tid] else sm.states[cur].actions[sm.eof_terminal];

        switch (act.kind) {
            ActionKindLR.Shift => {
                { let __tb = TraceEventBuf { buf: evs, len: ev_len, cap: ev_cap }; try pushTraceEvent(alloc, &__tb, LrTraceEvent {
                    step: step,
                    kind: TraceEventKind.Shift,
                    state: cur,
                    lookahead_tid: la_tid,
                    target: act.target,
                    stack_depth: sp,
                }); evs = __tb.buf; ev_len = __tb.len; ev_cap = __tb.cap; }
                shifts += 1;
                if (sp >= 2048) break;
                stack[sp] = act.target;
                sp += 1;
                if (sp > max_sp) max_sp = sp;
                if (tok_pos < tokens.len) tok_pos += 1;
            },
            ActionKindLR.Reduce => {
                let prod = grammar.productions[act.target];
                { let __tb = TraceEventBuf { buf: evs, len: ev_len, cap: ev_cap }; try pushTraceEvent(alloc, &__tb, LrTraceEvent {
                    step: step,
                    kind: TraceEventKind.Reduce,
                    state: cur,
                    lookahead_tid: la_tid,
                    target: act.target,
                    stack_depth: sp,
                }); evs = __tb.buf; ev_len = __tb.len; ev_cap = __tb.cap; }
                reduces += 1;
                if (prod.rhs.len + 1 > sp) break;
                sp -= prod.rhs.len;
                let top = stack[sp - 1];
                let g = sm.states[top].gotos[prod.lhs];
                if (g < 0) break;
                let next_s: usize = @intCast(g);
                { let __tb = TraceEventBuf { buf: evs, len: ev_len, cap: ev_cap }; try pushTraceEvent(alloc, &__tb, LrTraceEvent {
                    step: step,
                    kind: TraceEventKind.Goto,
                    state: top,
                    lookahead_tid: la_tid,
                    target: next_s,
                    stack_depth: sp,
                }); evs = __tb.buf; ev_len = __tb.len; ev_cap = __tb.cap; }
                stack[sp] = next_s;
                sp += 1;
                if (sp > max_sp) max_sp = sp;
            },
            ActionKindLR.Accept => {
                { let __tb = TraceEventBuf { buf: evs, len: ev_len, cap: ev_cap }; try pushTraceEvent(alloc, &__tb, LrTraceEvent {
                    step: step,
                    kind: TraceEventKind.Accept,
                    state: cur,
                    lookahead_tid: la_tid,
                    target: 0,
                    stack_depth: sp,
                }); evs = __tb.buf; ev_len = __tb.len; ev_cap = __tb.cap; }
                accepted = true;
                break;
            },
            ActionKindLR.Error => {
                { let __tb = TraceEventBuf { buf: evs, len: ev_len, cap: ev_cap }; try pushTraceEvent(alloc, &__tb, LrTraceEvent {
                    step: step,
                    kind: TraceEventKind.Error,
                    state: cur,
                    lookahead_tid: la_tid,
                    target: 0,
                    stack_depth: sp,
                }); evs = __tb.buf; ev_len = __tb.len; ev_cap = __tb.cap; }
                break;
            },
        }
    }

    let out = unsafe { alloc.alloc(LrTraceEvent, ev_len) } catch {
        unsafe { alloc.free(evs); }
        return LalrpopError.OutOfMemory;
    };
    let i: usize = 0;
    while (i < ev_len) {
        out[i] = evs[i];
        i += 1;
    }
    unsafe { alloc.free(evs); }
    return LrDebugTrace {
        events: out,
        accepted: accepted,
        max_stack_depth: max_sp,
        total_shifts: shifts,
        total_reduces: reduces,
    };
}

struct TraceEventBuf {
    buf: []LrTraceEvent,
    len: usize,
    cap: usize,
}

fn pushTraceEvent(
    alloc: std.mem.Allocator,
    tb: *TraceEventBuf,
    ev: LrTraceEvent,
): LalrpopError!void {
    if (tb.len >= tb.cap) {
        let next = unsafe { alloc.alloc(LrTraceEvent, tb.cap * 2) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < tb.len) {
            next[i] = tb.buf[i];
            i += 1;
        }
        unsafe { alloc.free(tb.buf); }
        tb.buf = next;
        tb.cap *= 2;
    }
    tb.buf[tb.len] = ev;
    tb.len += 1;
}
