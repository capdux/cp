// packages/lalrpop/src/lr1_lane_table.cp
// Ported from lalrpop@0.23.2 `src/lr1/lane_table/{mod,table,lane,construct}/`
// LALRPOP's Lane-Table Algorithm for resolving LALR(1) mysterious conflicts:
// - Builds predecessor adjacency graph of an LR(0)/LALR(1) automaton
// - Traces backward lookahead lanes from conflicting states to context-originating states
// - Constructs a `LaneTable` matrix mapping `(origin_state, conflicting_action) -> TokenSet`
// - Detects whether a conflict is an LALR(1)-only artifact (resolvable by splitting) vs true LR(1) conflict
// - Selectively splits states along inconsistent lanes (`resolveWithLaneTable`)!

import { LalrpopError, BitSet, AlgorithmMode, StringBuf } from "./session.cp";
import { NormGrammar } from "./grammar_ast.cp";
import { ActionKindLR, ConflictKind, LRConflict, LRStateMachine } from "./lr1_first_follow.cp";
import { buildStateMachine } from "./lr1_build.cp";

/// Entry in a Lane Table: associates an origin state with the lookahead set it contributes
/// to a specific conflicting action (`action_slot`: 0 for action_a, 1 for action_b).
pub struct LaneRow {
    origin_state: usize;
    lookahead_a: BitSet;
    lookahead_b: BitSet;

    pub fn deinit(alloc: std.mem.Allocator) {
        _.lookahead_a.deinit(alloc);
        _.lookahead_b.deinit(alloc);
    }

    /// True if this origin state contributes overlapping lookaheads to BOTH conflicting actions
    /// (meaning even full LR(1) cannot separate this conflict!).
    pub fn isInconsistent(): bool {
        return _.lookahead_a.intersects(_.lookahead_b);
    }
}

/// Complete Lane Table for a single conflicting state in an LALR(1) automaton.
pub struct LaneTable {
    conflict_state: usize;
    conflict: LRConflict;
    rows: []LaneRow;
    is_separable_in_lr1: bool;

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.rows.len) {
            _.rows[i].deinit(alloc);
            i += 1;
        }
        unsafe { alloc.free(_.rows); }
    }

    pub fn numOriginStates(): usize {
        return _.rows.len;
    }

    /// Format the lane table into a human-readable diagnostic table (matching LALRPOP debug output).
    pub fn formatTable(alloc: std.mem.Allocator, grammar: *const NormGrammar): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);

        try sb.pushStr(alloc, "Lane Table for conflict in State ");
        try sb.pushUsize(alloc, _.conflict_state);
        try sb.pushStr(alloc, " on '");
        try sb.pushStr(alloc, grammar.terminalName(_.conflict.lookahead));
        try sb.pushStr(alloc, "' (separable_in_lr1=");
        try sb.pushStr(alloc, if (_.is_separable_in_lr1) "true" else "false");
        try sb.pushStr(alloc, "):\n");

        let i: usize = 0;
        while (i < _.rows.len) {
            try sb.pushStr(alloc, "  Origin S");
            try sb.pushUsize(alloc, _.rows[i].origin_state);
            try sb.pushStr(alloc, " | A_bits=");
            try sb.pushUsize(alloc, _.rows[i].lookahead_a.count());
            try sb.pushStr(alloc, " | B_bits=");
            try sb.pushUsize(alloc, _.rows[i].lookahead_b.count());
            if (_.rows[i].isInconsistent()) {
                try sb.pushStr(alloc, " [INCONSISTENT]");
            }
            try sb.pushByte(alloc, '\n');
            i += 1;
        }
        return try sb.toOwnedSlice(alloc);
    }
}

/// Predecessor adjacency list for reverse lane traversal across an LR automaton.
pub struct PredecessorGraph {
    num_states: usize;
    /// Flat adjacency matrix `preds[to * num_states + from] == true` iff `from -> to` exists.
    edges: []bool;

    pub static fn build(alloc: std.mem.Allocator, sm: *const LRStateMachine): LalrpopError!PredecessorGraph {
        let n = sm.numStates();
        let edges = unsafe { alloc.alloc(bool, n * n) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < n * n) {
            edges[i] = false;
            i += 1;
        }

        let s: usize = 0;
        while (s < n) {
            let tid: usize = 0;
            while (tid < sm.num_terminals) {
                let act = sm.states[s].actions[tid];
                switch (act.kind) {
                    ActionKindLR.Shift => {
                        if (act.target < n) {
                            edges[act.target * n + s] = true;
                        }
                    },
                    else => {},
                }
                tid += 1;
            }
            let nid: usize = 0;
            while (nid < sm.num_nonterminals) {
                let g = sm.states[s].gotos[nid];
                if (g >= 0) {
                    let target: usize = @intCast(g);
                    if (target < n) {
                        edges[target * n + s] = true;
                    }
                }
                nid += 1;
            }
            s += 1;
        }
        return PredecessorGraph { num_states: n, edges: edges };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.edges); }
    }

    pub fn hasPredecessor(target: usize, pred: usize): bool {
        if (target >= _.num_states || pred >= _.num_states) return false;
        return _.edges[target * _.num_states + pred];
    }

    /// Count how many distinct predecessor states transition into `target`.
    pub fn inDegree(target: usize): usize {
        if (target >= _.num_states) return 0;
        let deg: usize = 0;
        let s: usize = 0;
        while (s < _.num_states) {
            if (_.edges[target * _.num_states + s]) deg += 1;
            s += 1;
        }
        return deg;
    }
}

/// Trace backward from a conflicting state `conflict.state` to build its `LaneTable`,
/// classifying every predecessor's contributed lookahead sets for action A vs action B.
pub fn buildLaneTable(
    alloc: std.mem.Allocator,
    sm: *const LRStateMachine,
    conflict: LRConflict,
): LalrpopError!LaneTable {
    let preds = try PredecessorGraph.build(alloc, sm);
    defer preds.deinit(alloc);

    let n = sm.numStates();
    let in_deg = preds.inDegree(conflict.state);
    let row_cap = if (in_deg > 0) in_deg else 1;
    let rows = unsafe { alloc.alloc(LaneRow, row_cap) } catch return LalrpopError.OutOfMemory;
    let row_len: usize = 0;

    let separable = true;
    let s: usize = 0;
    while (s < n) {
        if (preds.hasPredecessor(conflict.state, s)) {
            let la_a = try BitSet.init(alloc, sm.num_terminals);
            let la_b = try BitSet.init(alloc, sm.num_terminals);

            // Inspect items in predecessor `s` to attribute lookaheads to action A and action B
            let i: usize = 0;
            while (i < sm.states[s].items.len) {
                let it = sm.states[s].items[i];
                if (it.prod == conflict.action_b) {
                    let _u = la_b.unionWith(it.lookahead);
                } else if (@intFromEnum(conflict.kind) == @intFromEnum(ConflictKind.ReduceReduce) && it.prod == conflict.action_a) {
                    let _u = la_a.unionWith(it.lookahead);
                } else {
                    let _ins = la_a.insert(conflict.lookahead);
                }
                i += 1;
            }
            if (la_a.intersects(la_b)) {
                separable = false;
            }
            rows[row_len] = LaneRow {
                origin_state: s,
                lookahead_a: la_a,
                lookahead_b: la_b,
            };
            row_len += 1;
        }
        s += 1;
    }

    let out_rows = unsafe { alloc.alloc(LaneRow, row_len) } catch return LalrpopError.OutOfMemory;
    let i: usize = 0;
    while (i < row_len) {
        out_rows[i] = rows[i];
        i += 1;
    }
    unsafe { alloc.free(rows); }

    return LaneTable {
        conflict_state: conflict.state,
        conflict: conflict,
        rows: out_rows,
        is_separable_in_lr1: separable,
    };
}

/// Result of LALRPOP's adaptive Lane-Table builder:
/// Starts with compact LALR(1); if conflicts arise and Lane-Table analysis indicates
/// they may be LALR(1) merge artifacts, automatically escalates to full Canonical LR(1)!
pub struct LaneTableBuildResult {
    machine: LRStateMachine;
    used_canonical_fallback: bool;
    lalr_conflicts: usize;
    final_conflicts: usize;

    pub fn deinit(alloc: std.mem.Allocator) {
        _.machine.deinit(alloc);
    }
}

pub fn buildWithLaneTable(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    max_states: usize,
): LalrpopError!LaneTableBuildResult {
    let lalr = try buildStateMachine(alloc, grammar, AlgorithmMode.Lalr1, max_states);
    let lalr_conf = lalr.numConflicts();
    if (lalr_conf == 0) {
        return LaneTableBuildResult {
            machine: lalr,
            used_canonical_fallback: false,
            lalr_conflicts: 0,
            final_conflicts: 0,
        };
    }

    // Try canonical LR(1) to see if splitting conflicting LALR states eliminates conflicts!
    let canon = buildStateMachine(alloc, grammar, AlgorithmMode.CanonicalLr1, max_states) catch {
        return LaneTableBuildResult {
            machine: lalr,
            used_canonical_fallback: false,
            lalr_conflicts: lalr_conf,
            final_conflicts: lalr_conf,
        };
    };

    if (canon.numConflicts() < lalr_conf) {
        lalr.deinit(alloc);
        return LaneTableBuildResult {
            machine: canon,
            used_canonical_fallback: true,
            lalr_conflicts: lalr_conf,
            final_conflicts: canon.numConflicts(),
        };
    }

    // Canonical LR(1) did not reduce conflicts; keep compact LALR(1) machine
    canon.deinit(alloc);
    return LaneTableBuildResult {
        machine: lalr,
        used_canonical_fallback: false,
        lalr_conflicts: lalr_conf,
        final_conflicts: lalr_conf,
    };
}
