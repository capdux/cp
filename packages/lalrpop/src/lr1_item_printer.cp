// packages/lalrpop/src/lr1_item_printer.cp
// Human-readable LR(1) Item-Set, ACTION/GOTO Matrix, and Markdown Grammar Documentation Printer
// for lalrpop@0.23.2.

import { LalrpopError, StringBuf } from "./session.cp";
import { NormGrammar } from "./grammar_ast.cp";
import { ActionKindLR, LR1Item, LRState, LRStateMachine } from "./lr1_first_follow.cp";

/// Format a single `LR1Item` with dot marker `•` and lookahead set `{t1, t2, ...}`.
pub fn formatLr1Item(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    item: *const LR1Item,
): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);
    try writeLr1ItemInto(alloc, &sb, grammar, item);
    return try sb.toOwnedSlice(alloc);
}

pub fn writeLr1ItemInto(
    alloc: std.mem.Allocator,
    sb: *StringBuf,
    grammar: *const NormGrammar,
    item: *const LR1Item,
): LalrpopError!void {
    let p = grammar.productions[item.prod];
    try sb.pushStr(alloc, "[");
    try sb.pushStr(alloc, grammar.nonterminalName(p.lhs));
    try sb.pushStr(alloc, " ->");
    let k: usize = 0;
    while (k <= p.rhs.len) {
        if (k == item.dot) try sb.pushStr(alloc, " .");
        if (k < p.rhs.len) {
            try sb.pushByte(alloc, ' ');
            try sb.pushStr(alloc, grammar.symbolName(p.rhs[k]));
        }
        k += 1;
    }
    try sb.pushStr(alloc, ", {");
    let first = true;
    let tid: usize = 0;
    while (tid < grammar.numTerminals()) {
        if (item.lookahead.contains(tid)) {
            if (!first) try sb.pushStr(alloc, ", ");
            try sb.pushStr(alloc, grammar.terminalName(tid));
            first = false;
        }
        tid += 1;
    }
    try sb.pushStr(alloc, "}]");
}

/// Format all items and transitions of a single `LRState`.
pub fn formatLrStateDetailed(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    state: *const LRState,
): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    try sb.pushStr(alloc, "State ");
    try sb.pushUsize(alloc, state.id);
    try sb.pushStr(alloc, " (");
    try sb.pushUsize(alloc, state.items.len);
    try sb.pushStr(alloc, " items):\n");

    let i: usize = 0;
    while (i < state.items.len) {
        try sb.pushStr(alloc, "  ");
        try writeLr1ItemInto(alloc, &sb, grammar, &state.items[i]);
        try sb.pushByte(alloc, '\n');
        i += 1;
    }

    let tid: usize = 0;
    while (tid < state.actions.len) {
        let act = state.actions[tid];
        if (!act.isError()) {
            try sb.pushStr(alloc, "  ACTION['");
            try sb.pushStr(alloc, grammar.terminalName(tid));
            try sb.pushStr(alloc, "'] = ");
            switch (act.kind) {
                ActionKindLR.Shift => {
                    try sb.pushStr(alloc, "shift S");
                    try sb.pushUsize(alloc, act.target);
                },
                ActionKindLR.Reduce => {
                    try sb.pushStr(alloc, "reduce P");
                    try sb.pushUsize(alloc, act.target);
                },
                ActionKindLR.Accept => try sb.pushStr(alloc, "ACCEPT"),
                ActionKindLR.Error => {},
            }
            try sb.pushByte(alloc, '\n');
        }
        tid += 1;
    }

    let nid: usize = 0;
    while (nid < state.gotos.len) {
        if (state.gotos[nid] >= 0) {
            try sb.pushStr(alloc, "  GOTO[");
            try sb.pushStr(alloc, grammar.nonterminalName(nid));
            try sb.pushStr(alloc, "] = S");
            try sb.pushUsize(alloc, @intCast(state.gotos[nid]));
            try sb.pushByte(alloc, '\n');
        }
        nid += 1;
    }

    return try sb.toOwnedSlice(alloc);
}

/// Render a compact Markdown table of the ACTION and GOTO matrices for `sm`.
pub fn formatParseTableMarkdown(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    // Header row
    try sb.pushStr(alloc, "| State |");
    let tid: usize = 0;
    while (tid < sm.num_terminals) {
        try sb.pushByte(alloc, ' ');
        try sb.pushStr(alloc, grammar.terminalName(tid));
        try sb.pushStr(alloc, " |");
        tid += 1;
    }
    let nid: usize = 0;
    while (nid < sm.num_nonterminals) {
        try sb.pushByte(alloc, ' ');
        try sb.pushStr(alloc, grammar.nonterminalName(nid));
        try sb.pushStr(alloc, " |");
        nid += 1;
    }
    try sb.pushByte(alloc, '\n');

    // Separator row
    try sb.pushStr(alloc, "| :--- |");
    let total_cols = sm.num_terminals + sm.num_nonterminals;
    let c: usize = 0;
    while (c < total_cols) {
        try sb.pushStr(alloc, " :---: |");
        c += 1;
    }
    try sb.pushByte(alloc, '\n');

    // Data rows
    let s: usize = 0;
    while (s < sm.states.len) {
        try sb.pushStr(alloc, "| S");
        try sb.pushUsize(alloc, s);
        try sb.pushStr(alloc, " |");
        tid = 0;
        while (tid < sm.num_terminals) {
            let act = sm.states[s].actions[tid];
            try sb.pushByte(alloc, ' ');
            switch (act.kind) {
                ActionKindLR.Shift => {
                    try sb.pushByte(alloc, 's');
                    try sb.pushUsize(alloc, act.target);
                },
                ActionKindLR.Reduce => {
                    try sb.pushByte(alloc, 'r');
                    try sb.pushUsize(alloc, act.target);
                },
                ActionKindLR.Accept => try sb.pushStr(alloc, "acc"),
                ActionKindLR.Error => try sb.pushByte(alloc, '.'),
            }
            try sb.pushStr(alloc, " |");
            tid += 1;
        }
        nid = 0;
        while (nid < sm.num_nonterminals) {
            let g = sm.states[s].gotos[nid];
            try sb.pushByte(alloc, ' ');
            if (g >= 0) {
                try sb.pushUsize(alloc, @intCast(g));
            } else {
                try sb.pushByte(alloc, '.');
            }
            try sb.pushStr(alloc, " |");
            nid += 1;
        }
        try sb.pushByte(alloc, '\n');
        s += 1;
    }

    return try sb.toOwnedSlice(alloc);
}

/// Generate a complete Markdown reference page documenting a `NormGrammar`'s terminals,
/// nonterminals, productions, and state count.
pub fn generateGrammarMarkdownDoc(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
): LalrpopError![]u8 {
    let sb = try StringBuf.init(alloc);
    defer sb.deinit(alloc);

    try sb.pushStr(alloc, "# LALRPOP Grammar Reference\n\n");
    try sb.pushStr(alloc, "- **Terminals**: ");
    try sb.pushUsize(alloc, grammar.numTerminals());
    try sb.pushStr(alloc, "\n- **Nonterminals**: ");
    try sb.pushUsize(alloc, grammar.numNonterminals());
    try sb.pushStr(alloc, "\n- **Productions**: ");
    try sb.pushUsize(alloc, grammar.numProductions());
    try sb.pushStr(alloc, "\n- **LR States**: ");
    try sb.pushUsize(alloc, sm.numStates());
    try sb.pushStr(alloc, "\n- **Conflicts**: ");
    try sb.pushUsize(alloc, sm.numConflicts());
    try sb.pushStr(alloc, "\n\n## Productions\n\n");

    let p_idx: usize = 0;
    while (p_idx < grammar.productions.len) {
        let p = grammar.productions[p_idx];
        try sb.pushStr(alloc, "- `P");
        try sb.pushUsize(alloc, p_idx);
        try sb.pushStr(alloc, "`: `");
        try sb.pushStr(alloc, grammar.nonterminalName(p.lhs));
        try sb.pushStr(alloc, " ->");
        if (p.rhs.len == 0) {
            try sb.pushStr(alloc, " ε");
        } else {
            let k: usize = 0;
            while (k < p.rhs.len) {
                try sb.pushByte(alloc, ' ');
                try sb.pushStr(alloc, grammar.symbolName(p.rhs[k]));
                k += 1;
            }
        }
        try sb.pushStr(alloc, "`\n");
        p_idx += 1;
    }
    return try sb.toOwnedSlice(alloc);
}
