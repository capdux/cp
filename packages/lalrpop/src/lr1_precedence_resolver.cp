// packages/lalrpop/src/lr1_precedence_resolver.cp
// Operator Precedence & Associativity Shift/Reduce Conflict Resolver for lalrpop@0.23.2.
// Implements Yacc/Bison/LALRPOP-style precedence table resolution directly on LR(1)/LALR(1)
// state machines, recording every resolved conflict decision for auditability.

import { LalrpopError, StringBuf, strEq } from "./session.cp";
import { Associativity, NormGrammar } from "./grammar_ast.cp";
import { ActionKindLR, LRAction, ConflictKind, LRConflict, LRStateMachine } from "./lr1_first_follow.cp";

pub struct OperatorPrecEntry {
    terminal_name: []const u8;
    precedence: i32;
    assoc: Associativity;
}

/// Table mapping operator terminals to precedence levels (higher = tighter binding) and associativity.
pub struct OperatorPrecedenceTable {
    entries: []OperatorPrecEntry;
    len: usize;
    cap: usize;

    pub static fn init(alloc: std.mem.Allocator): LalrpopError!OperatorPrecedenceTable {
        let cap: usize = 16;
        let buf = unsafe { alloc.alloc(OperatorPrecEntry, cap) } catch return LalrpopError.OutOfMemory;
        return OperatorPrecedenceTable { entries: buf, len: 0, cap: cap };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.entries); }
    }

    pub fn add(*_, alloc: std.mem.Allocator, term_name: []const u8, prec: i32, assoc: Associativity): LalrpopError!void {
        if (_.len >= _.cap) {
            let next = unsafe { alloc.alloc(OperatorPrecEntry, _.cap * 2) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.len) {
                next[i] = _.entries[i];
                i += 1;
            }
            unsafe { alloc.free(_.entries); }
            _.entries = next;
            _.cap *= 2;
        }
        _.entries[_.len] = OperatorPrecEntry {
            terminal_name: term_name,
            precedence: prec,
            assoc: assoc,
        };
        _.len += 1;
    }

    pub fn lookup(term_name: []const u8): OperatorPrecEntry? {
        let i: usize = 0;
        while (i < _.len) {
            if (strEq(_.entries[i].terminal_name, term_name)) return _.entries[i];
            i += 1;
        }
        return null;
    }

    /// Determine the precedence of a production from its rightmost terminal symbol (standard Yacc rule).
    pub fn productionPrecedence(grammar: *const NormGrammar, prod_id: usize): OperatorPrecEntry? {
        if (prod_id >= grammar.productions.len) return null;
        let rhs = grammar.productions[prod_id].rhs;
        let i: usize = rhs.len;
        while (i > 0) {
            i -= 1;
            if (rhs[i].isTerminal()) {
                let name = grammar.terminalName(rhs[i].id);
                let found = _.lookup(name);
                if (found != null) return found;
            }
        }
        return null;
    }
}

pub enum ResolutionDecision {
    KeepShift,
    PreferReduce,
    MakeErrorNonAssoc,
    Unresolved,
}

pub struct ConflictResolutionEntry {
    conflict: LRConflict;
    decision: ResolutionDecision;
}

pub struct PrecedenceResolutionReport {
    resolved_entries: []ConflictResolutionEntry;
    resolved_count: usize;
    unresolved_count: usize;

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.resolved_entries); }
    }

    pub fn formatReport(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);
        try sb.pushStr(alloc, "Precedence Resolution: resolved=");
        try sb.pushUsize(alloc, _.resolved_count);
        try sb.pushStr(alloc, ", unresolved=");
        try sb.pushUsize(alloc, _.unresolved_count);
        try sb.pushByte(alloc, '\n');

        let i: usize = 0;
        while (i < _.resolved_entries.len) {
            let e = _.resolved_entries[i];
            try sb.pushStr(alloc, "  State S");
            try sb.pushUsize(alloc, e.conflict.state);
            try sb.pushStr(alloc, " on '");
            try sb.pushStr(alloc, grammar.terminalName(e.conflict.lookahead));
            try sb.pushStr(alloc, "': ");
            switch (e.decision) {
                ResolutionDecision.KeepShift => try sb.pushStr(alloc, "SHIFT\n"),
                ResolutionDecision.PreferReduce => try sb.pushStr(alloc, "REDUCE\n"),
                ResolutionDecision.MakeErrorNonAssoc => try sb.pushStr(alloc, "ERROR (non-assoc)\n"),
                ResolutionDecision.Unresolved => try sb.pushStr(alloc, "UNRESOLVED\n"),
            }
            i += 1;
        }
        return try sb.toOwnedSlice(alloc);
    }
}

/// Apply an `OperatorPrecedenceTable` in-place to resolve Shift/Reduce conflicts in `sm`.
/// Updates `sm.states[s].actions[la]` and returns a full `PrecedenceResolutionReport`.
pub fn resolveShiftReduceByPrecedence(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *LRStateMachine,
    table: *const OperatorPrecedenceTable,
): LalrpopError!PrecedenceResolutionReport {
    let entries = unsafe { alloc.alloc(ConflictResolutionEntry, sm.conflicts.len) } catch return LalrpopError.OutOfMemory;
    let resolved: usize = 0;
    let unresolved: usize = 0;

    let i: usize = 0;
    while (i < sm.conflicts.len) {
        let c = sm.conflicts[i];
        let dec_kind = ResolutionDecision.Unresolved;

        switch (c.kind) {
            ConflictKind.ShiftReduce => {
                let la_name = grammar.terminalName(c.lookahead);
                let la_entry = table.lookup(la_name);
                let prod_entry = table.productionPrecedence(grammar, c.action_b);

                if (la_entry != null && prod_entry != null) {
                    let lp = la_entry.?.precedence;
                    let pp = prod_entry.?.precedence;
                    if (lp > pp) {
                        sm.states[c.state].actions[c.lookahead] = LRAction.shift(c.action_a);
                        dec_kind = ResolutionDecision.KeepShift;
                        resolved += 1;
                    } else if (pp > lp) {
                        sm.states[c.state].actions[c.lookahead] = LRAction.reduce(c.action_b);
                        dec_kind = ResolutionDecision.PreferReduce;
                        resolved += 1;
                    } else {
                        // Equal precedence: break tie by associativity
                        switch (la_entry.?.assoc) {
                            Associativity.Left => {
                                sm.states[c.state].actions[c.lookahead] = LRAction.reduce(c.action_b);
                                dec_kind = ResolutionDecision.PreferReduce;
                                resolved += 1;
                            },
                            Associativity.Right => {
                                sm.states[c.state].actions[c.lookahead] = LRAction.shift(c.action_a);
                                dec_kind = ResolutionDecision.KeepShift;
                                resolved += 1;
                            },
                            Associativity.None => {
                                sm.states[c.state].actions[c.lookahead] = LRAction.err();
                                dec_kind = ResolutionDecision.MakeErrorNonAssoc;
                                resolved += 1;
                            },
                            Associativity.All => {
                                sm.states[c.state].actions[c.lookahead] = LRAction.shift(c.action_a);
                                dec_kind = ResolutionDecision.KeepShift;
                                resolved += 1;
                            },
                        }
                    }
                } else {
                    unresolved += 1;
                }
            },
            ConflictKind.ReduceReduce => {
                unresolved += 1;
            },
        }
        entries[i] = ConflictResolutionEntry { conflict: c, decision: dec_kind };
        i += 1;
    }

    return PrecedenceResolutionReport {
        resolved_entries: entries,
        resolved_count: resolved,
        unresolved_count: unresolved,
    };
}
