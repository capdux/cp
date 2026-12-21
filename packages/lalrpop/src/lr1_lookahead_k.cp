// packages/lalrpop/src/lr1_lookahead_k.cp
// Pager (1977) LR(1) State Compatibility Predicates (Weak & Strong Compatibility) and
// State-Machine Minimization / Merging Analyzer for lalrpop@0.23.2.

import { LalrpopError, BitSet, StringBuf } from "./session.cp";
import { NormGrammar } from "./grammar_ast.cp";
import { LR1Item, LRState, LRStateMachine } from "./lr1_first_follow.cp";

// ============================================================================
// Pager (1977) Weak & Strong Compatibility Predicates
// Used to merge canonical LR(1) states without introducing Reduce/Reduce conflicts!
// ============================================================================

/// Check whether two LR(1) states share identical LR(0) cores.
pub fn statesHaveSameCore(a: *const LRState, b: *const LRState): bool {
    if (a.items.len != b.items.len) return false;
    let i: usize = 0;
    while (i < a.items.len) {
        if (a.items[i].prod != b.items[i].prod || a.items[i].dot != b.items[i].dot) return false;
        i += 1;
    }
    return true;
}

/// Pager's Weak Compatibility Criterion (1977):
/// Two LR(1) states with the same LR(0) core are weakly compatible iff for every pair of
/// distinct items (i, j), if `(la_a[i] ∩ la_b[j]) != ∅` OR `(la_b[i] ∩ la_a[j]) != ∅`,
/// then `(la_a[i] ∩ la_a[j]) != ∅` OR `(la_b[i] ∩ la_b[j]) != ∅` (meaning merging does NOT
/// create any brand-new lookahead overlap between items i and j!).
pub fn areStatesWeaklyCompatible(a: *const LRState, b: *const LRState): bool {
    if (!statesHaveSameCore(a, b)) return false;
    let n = a.items.len;
    let i: usize = 0;
    while (i < n) {
        let j = i + 1;
        while (j < n) {
            let cross1 = a.items[i].lookahead.intersects(b.items[j].lookahead);
            let cross2 = b.items[i].lookahead.intersects(a.items[j].lookahead);
            if (cross1 || cross2) {
                let already_a = a.items[i].lookahead.intersects(a.items[j].lookahead);
                let already_b = b.items[i].lookahead.intersects(b.items[j].lookahead);
                if (!already_a && !already_b) {
                    return false;
                }
            }
            j += 1;
        }
        i += 1;
    }
    return true;
}

/// Pager's Strong Compatibility Criterion:
/// States `a` and `b` have identical cores and for every pair (i, j) of completed (reduce) items,
/// merging their lookaheads produces zero new Reduce/Reduce overlaps.
pub fn areStatesReduceCompatible(grammar: *const NormGrammar, a: *const LRState, b: *const LRState): bool {
    if (!statesHaveSameCore(a, b)) return false;
    let n = a.items.len;
    let i: usize = 0;
    while (i < n) {
        if (!a.items[i].canShift(grammar)) {
            let j = i + 1;
            while (j < n) {
                if (!a.items[j].canShift(grammar)) {
                    let cross1 = a.items[i].lookahead.intersects(b.items[j].lookahead);
                    let cross2 = b.items[i].lookahead.intersects(a.items[j].lookahead);
                    if (cross1 || cross2) return false;
                }
                j += 1;
            }
        }
        i += 1;
    }
    return true;
}

/// Summary of Pager mergeability analysis over a canonical LR(1) state machine.
pub struct PagerMergeReport {
    original_states: usize;
    same_core_pairs: usize;
    weakly_compatible_pairs: usize;
    incompatible_pairs: usize;
    estimated_merged_states: usize;

    pub fn formatSummary(alloc: std.mem.Allocator): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);
        try sb.pushStr(alloc, "Pager Compatibility Analysis:\n  original_states=");
        try sb.pushUsize(alloc, _.original_states);
        try sb.pushStr(alloc, "\n  same_core_pairs=");
        try sb.pushUsize(alloc, _.same_core_pairs);
        try sb.pushStr(alloc, "\n  weakly_compatible_pairs=");
        try sb.pushUsize(alloc, _.weakly_compatible_pairs);
        try sb.pushStr(alloc, "\n  incompatible_pairs=");
        try sb.pushUsize(alloc, _.incompatible_pairs);
        try sb.pushStr(alloc, "\n  estimated_merged_states=");
        try sb.pushUsize(alloc, _.estimated_merged_states);
        try sb.pushByte(alloc, '\n');
        return try sb.toOwnedSlice(alloc);
    }
}

/// Analyze a canonical LR(1) state machine to count Pager-compatible mergeable state pairs.
pub fn analyzePagerCompatibility(alloc: std.mem.Allocator, sm: *const LRStateMachine): LalrpopError!PagerMergeReport {
    let n = sm.numStates();
    let same_core: usize = 0;
    let weak_ok: usize = 0;
    let incompat: usize = 0;

    let merged_into = unsafe { alloc.alloc(bool, n) } catch return LalrpopError.OutOfMemory;
    defer { unsafe { alloc.free(merged_into); } }
    let i: usize = 0;
    while (i < n) {
        merged_into[i] = false;
        i += 1;
    }

    i = 0;
    while (i < n) {
        let j = i + 1;
        while (j < n) {
            if (statesHaveSameCore(&sm.states[i], &sm.states[j])) {
                same_core += 1;
                if (areStatesWeaklyCompatible(&sm.states[i], &sm.states[j])) {
                    weak_ok += 1;
                    if (!merged_into[i]) {
                        merged_into[j] = true;
                    }
                } else {
                    incompat += 1;
                }
            }
            j += 1;
        }
        i += 1;
    }

    let remaining: usize = 0;
    i = 0;
    while (i < n) {
        if (!merged_into[i]) remaining += 1;
        i += 1;
    }

    return PagerMergeReport {
        original_states: n,
        same_core_pairs: same_core,
        weakly_compatible_pairs: weak_ok,
        incompatible_pairs: incompat,
        estimated_merged_states: remaining,
    };
}
