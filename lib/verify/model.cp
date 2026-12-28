// Origin: Absorbed from _ref/blood/pkg/verify (MIT, anomalyco/blood)
// ============================================================================
// lib/verify/model.cp — Finite-State BFS Model Explorer (Pure Safe CP Strict-RAII)
// ============================================================================

const std = @import("std");
import { ManagedVec, ManagedAutoMap } from "cap:col";

/// Unified verification proof classification shared across all `cap:verify` drivers.
pub enum ProofKind: u8 {
    Proved = 0,
    Bounded = 1,
    Sampled = 2,
    Violated = 3,
    Unknown = 4,
}

/// Typed failure classification shared across model checking, linearizability, and diff testing.
pub enum FailureKind: u8 {
    None = 0,
    InvariantViolated = 1,
    Deadlock = 2,
    DiffDiverge = 3,
    Linearizability = 4,
    HistoryMalformed = 5,
    Custom = 6,
}

/// Why bounded exploration stopped before exhausting the reachable state space.
pub enum StopReason: u8 {
    None = 0,
    MaxStates = 1,
    MaxDepth = 2,
}

/// Configuration for finite-state BFS exploration.
pub struct ExploreConfig {
    pub max_states: usize = 4096,
    pub max_depth: usize = 64,
    pub check_deadlock: bool = true,
}

/// Result of `exploreStateSpace`, carrying the shortest counterexample action witness on failure.
pub struct ExploreResult {
    pub verdict: ProofKind = ProofKind.Unknown,
    pub failure: FailureKind = FailureKind.None,
    pub stop_reason: StopReason = StopReason.None,
    pub states_visited: usize = 0,
    pub edges_explored: usize = 0,
    pub max_depth_reached: usize = 0,
    pub witness_state: i64 = 0,
    pub witness_actions: ManagedVec<u32>,

    pub fn isProved(): bool {
        return _.verdict == ProofKind.Proved;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.witness_actions.deinit();
    }
}

const NO_PARENT: usize = std.math.maxInt(usize);

struct BfsNode {
    state: i64 = 0,
    parent_idx: usize = NO_PARENT,
    via_action: u32 = 0,
    depth: usize = 0,
}

fn reconstructWitness(alloc: std.mem.Allocator, nodes: []const BfsNode, target_idx: usize): ManagedVec<u32> {
    let rev = ManagedVec<u32>.init(alloc);
    let cur = target_idx;
    while (cur < nodes.len && nodes[cur].parent_idx != NO_PARENT) {
        rev.push(nodes[cur].via_action) catch break;
        cur = nodes[cur].parent_idx;
    }

    let out = ManagedVec<u32>.init(alloc);
    if (rev.length() > 0) {
        out.reserve(rev.length()) catch return out;
        let i: usize = rev.length();
        while (i > 0) {
            i -= 1;
            out.push(rev.asSlice()[i]) catch break;
        }
    }
    return out;
}

/// Exhaustive or bounded BFS finite-state model checker over `i64`-encoded states and `u32` actions.
/// - `actions_fn(state: i64, out: *ManagedVec<u32>)`: appends candidate actions into reused `out`.
/// - `step_fn(state: i64, action: u32): i64?`: returns successor state or `null` if disabled.
/// - `invariant_fn(state: i64): bool`: returns `true` iff safety invariants hold on `state`.
/// Reconstructs the shortest action sequence (`witness_actions`) on invariant violation or deadlock.
pub fn exploreStateSpace(
    alloc: std.mem.Allocator,
    cfg: ExploreConfig,
    init_state: i64,
    actions_fn: auto,
    step_fn: auto,
    invariant_fn: auto,
): ExploreResult {
    if (cfg.max_states == 0) {
        return ExploreResult{
            verdict: ProofKind.Bounded,
            failure: FailureKind.None,
            stop_reason: StopReason.MaxStates,
            states_visited: 0,
            edges_explored: 0,
            max_depth_reached: 0,
            witness_state: init_state,
            witness_actions: ManagedVec<u32>.init(alloc),
        };
    }

    let nodes = ManagedVec<BfsNode>.init(alloc);
    let visited = ManagedAutoMap<i64, usize>.init(alloc);
    let action_buf = ManagedVec<u32>.init(alloc);

    nodes.push(BfsNode{
        state: init_state,
        parent_idx: NO_PARENT,
        via_action: 0,
        depth: 0,
    }) catch {
        return ExploreResult{
            verdict: ProofKind.Unknown,
            failure: FailureKind.Custom,
            stop_reason: StopReason.None,
            states_visited: 0,
            edges_explored: 0,
            max_depth_reached: 0,
            witness_state: init_state,
            witness_actions: ManagedVec<u32>.init(alloc),
        };
    };
    visited.put(init_state, 0) catch {
        return ExploreResult{
            verdict: ProofKind.Unknown,
            failure: FailureKind.Custom,
            stop_reason: StopReason.None,
            states_visited: 0,
            edges_explored: 0,
            max_depth_reached: 0,
            witness_state: init_state,
            witness_actions: ManagedVec<u32>.init(alloc),
        };
    };

    if (!invariant_fn(init_state)) {
        return ExploreResult{
            verdict: ProofKind.Violated,
            failure: FailureKind.InvariantViolated,
            stop_reason: StopReason.None,
            states_visited: 1,
            edges_explored: 0,
            max_depth_reached: 0,
            witness_state: init_state,
            witness_actions: ManagedVec<u32>.init(alloc),
        };
    }

    let edges_explored: usize = 0;
    let max_depth_reached: usize = 0;
    let bounded_reason = StopReason.None;
    let q_head: usize = 0;

    while (q_head < nodes.length()) {
        const cur_idx = q_head;
        const cur = nodes.asSlice()[cur_idx];
        q_head += 1;

        if (cur.depth > max_depth_reached) {
            max_depth_reached = cur.depth;
        }

        action_buf.clearRetainingCapacity();
        actions_fn(cur.state, *action_buf);

        let legal_transitions: usize = 0;
        let act_i: usize = 0;
        while (act_i < action_buf.length()) : (act_i += 1) {
            const act = action_buf.asSlice()[act_i];
            if (next_state := step_fn(cur.state, act)) {
                legal_transitions += 1;
                edges_explored += 1;

                if (!visited.contains(next_state)) {
                    const next_depth = cur.depth + 1;
                    if (next_depth > cfg.max_depth) {
                        if (bounded_reason == StopReason.None) {
                            bounded_reason = StopReason.MaxDepth;
                        }
                        continue;
                    }
                    if (nodes.length() >= cfg.max_states) {
                        bounded_reason = StopReason.MaxStates;
                        return ExploreResult{
                            verdict: ProofKind.Bounded,
                            failure: FailureKind.None,
                            stop_reason: StopReason.MaxStates,
                            states_visited: nodes.length(),
                            edges_explored: edges_explored,
                            max_depth_reached: max_depth_reached,
                            witness_state: next_state,
                            witness_actions: ManagedVec<u32>.init(alloc),
                        };
                    }

                    const child_idx = nodes.length();
                    nodes.push(BfsNode{
                        state: next_state,
                        parent_idx: cur_idx,
                        via_action: act,
                        depth: next_depth,
                    }) catch {
                        return ExploreResult{
                            verdict: ProofKind.Unknown,
                            failure: FailureKind.Custom,
                            stop_reason: StopReason.None,
                            states_visited: nodes.length(),
                            edges_explored: edges_explored,
                            max_depth_reached: max_depth_reached,
                            witness_state: next_state,
                            witness_actions: ManagedVec<u32>.init(alloc),
                        };
                    };
                    visited.put(next_state, child_idx) catch {
                        return ExploreResult{
                            verdict: ProofKind.Unknown,
                            failure: FailureKind.Custom,
                            stop_reason: StopReason.None,
                            states_visited: nodes.length(),
                            edges_explored: edges_explored,
                            max_depth_reached: max_depth_reached,
                            witness_state: next_state,
                            witness_actions: ManagedVec<u32>.init(alloc),
                        };
                    };

                    if (next_depth > max_depth_reached) {
                        max_depth_reached = next_depth;
                    }

                    if (!invariant_fn(next_state)) {
                        let witness = reconstructWitness(alloc, nodes.asSlice(), child_idx);
                        return ExploreResult{
                            verdict: ProofKind.Violated,
                            failure: FailureKind.InvariantViolated,
                            stop_reason: StopReason.None,
                            states_visited: nodes.length(),
                            edges_explored: edges_explored,
                            max_depth_reached: max_depth_reached,
                            witness_state: next_state,
                            witness_actions: move witness,
                        };
                    }
                }
            }
        }

        if (cfg.check_deadlock && legal_transitions == 0) {
            let witness = reconstructWitness(alloc, nodes.asSlice(), cur_idx);
            return ExploreResult{
                verdict: ProofKind.Violated,
                failure: FailureKind.Deadlock,
                stop_reason: StopReason.None,
                states_visited: nodes.length(),
                edges_explored: edges_explored,
                max_depth_reached: max_depth_reached,
                witness_state: cur.state,
                witness_actions: move witness,
            };
        }
    }

    if (bounded_reason != StopReason.None) {
        return ExploreResult{
            verdict: ProofKind.Bounded,
            failure: FailureKind.None,
            stop_reason: bounded_reason,
            states_visited: nodes.length(),
            edges_explored: edges_explored,
            max_depth_reached: max_depth_reached,
            witness_state: init_state,
            witness_actions: ManagedVec<u32>.init(alloc),
        };
    }

    return ExploreResult{
        verdict: ProofKind.Proved,
        failure: FailureKind.None,
        stop_reason: StopReason.None,
        states_visited: nodes.length(),
        edges_explored: edges_explored,
        max_depth_reached: max_depth_reached,
        witness_state: init_state,
        witness_actions: ManagedVec<u32>.init(alloc),
    };
}
