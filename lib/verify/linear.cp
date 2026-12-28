// Origin: Absorbed from _ref/blood/pkg/verify (MIT, anomalyco/blood)
// ============================================================================
// lib/verify/linear.cp — Wing-Gong Linearizability Checker with Memoization
// & Indeterminate (:info) Call Support (Pure Safe CP Strict-RAII)
// ============================================================================

const std = @import("std");
import { ManagedVec, ManagedAutoMap } from "cap:col";
import { ProofKind, FailureKind } from "./model";

/// One concurrent history call invoked at `invoke_t` and returning at `return_t`
/// (or crashed/timed-out when `is_indeterminate == true`).
pub struct HistoryCall {
    pub id: u32 = 0,
    pub client_id: u32 = 0,
    pub op_kind: u32 = 0,
    pub arg: i64 = 0,
    pub result: i64 = 0,
    pub invoke_t: u64 = 0,
    pub return_t: u64 = 0,
    pub is_indeterminate: bool = false,
}

/// Output of sequential specification step function `step_fn(state, op_kind, arg)`.
pub struct LinearStepOut {
    pub valid: bool = true,
    pub next_state: i64 = 0,
    pub result: i64 = 0,
}

/// Result of `checkLinearizable`, holding a valid linearization order on `Proved`.
pub struct LinearResult {
    pub verdict: ProofKind = ProofKind.Unknown,
    pub failure: FailureKind = FailureKind.None,
    pub calls_checked: usize = 0,
    pub configs_explored: usize = 0,
    pub witness_order: ManagedVec<u32>,

    pub fn isLinearizable(): bool {
        return _.verdict == ProofKind.Proved;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.witness_order.deinit();
    }
}

struct LinearMemoKey {
    done_mask: u64 = 0,
    state_bits: u64 = 0,
}

struct DfsFrame {
    state: i64 = 0,
    done_mask: u64 = 0,
    next_cand_pos: usize = 0,
    picked_call_idx: usize = 0,
}

/// Checks linearizability of a concurrent history (`calls.len <= 64`) against a sequential model
/// `step_fn: fn(state: i64, op_kind: u32, arg: i64): LinearStepOut` using Wing-Gong search with
/// `(completed_bitmask, state)` memoization.
///
/// Enforces:
/// - History well-formedness (`!is_indeterminate && return_t < invoke_t` -> `HistoryMalformed`)
/// - Strict real-time precedence (`a.return_t < b.invoke_t` => `a` linearizes before `b`)
/// - Per-client program order (including preventing skipped indeterminate calls from linearizing
///   after a later call of the same client)
/// - Porcupine/Jepsen `:info` indeterminate calls (may either linearize or be omitted)
pub fn checkLinearizable(
    alloc: std.mem.Allocator,
    calls: []const HistoryCall,
    init_state: i64,
    step_fn: auto,
    max_configs: usize,
): LinearResult {
    const n = calls.len;
    if (n == 0) {
        return LinearResult{
            verdict: ProofKind.Proved,
            failure: FailureKind.None,
            calls_checked: 0,
            configs_explored: 0,
            witness_order: ManagedVec<u32>.init(alloc),
        };
    }

    if (n > 64) {
        return LinearResult{
            verdict: ProofKind.Unknown,
            failure: FailureKind.Custom,
            calls_checked: n,
            configs_explored: 0,
            witness_order: ManagedVec<u32>.init(alloc),
        };
    }

    // 1. Validate history well-formedness and compute required bitmask.
    let required_mask: u64 = 0;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const c = calls[i];
        if (!c.is_indeterminate && c.return_t < c.invoke_t) {
            return LinearResult{
                verdict: ProofKind.Violated,
                failure: FailureKind.HistoryMalformed,
                calls_checked: n,
                configs_explored: 0,
                witness_order: ManagedVec<u32>.init(alloc),
            };
        }
        if (!c.is_indeterminate) {
            required_mask |= (1 as u64) << (i as u6);
        }
    }

    // 2. Precompute real-time precedence and per-client program order masks.
    let rt_prereq: [64]u64 = [0; 64];
    let client_prev_req: [64]u64 = [0; 64];
    let client_later_mask: [64]u64 = [0; 64];

    i = 0;
    while (i < n) : (i += 1) {
        const ci = calls[i];
        let j: usize = 0;
        while (j < n) : (j += 1) {
            if (i == j) continue;
            const cj = calls[j];
            const bit_j: u64 = (1 as u64) << (j as u6);

            // Real-time precedence: completed call j returned strictly before call i invoked.
            if (!cj.is_indeterminate && cj.return_t < ci.invoke_t) {
                rt_prereq[i] |= bit_j;
            }

            // Per-client program order ordered by (invoke_t, original_index).
            if (cj.client_id == ci.client_id) {
                const j_before_i = (cj.invoke_t < ci.invoke_t) || (cj.invoke_t == ci.invoke_t && j < i);
                if (j_before_i) {
                    if (!cj.is_indeterminate) {
                        client_prev_req[i] |= bit_j;
                    }
                } else {
                    client_later_mask[i] |= bit_j;
                }
            }
        }
    }

    // 3. Heuristic candidate ordering: completed calls by earliest return_t, then indeterminate calls by invoke_t.
    let cand_order: [64]usize = [0; 64];
    i = 0;
    while (i < n) : (i += 1) {
        cand_order[i] = i;
    }
    i = 1;
    while (i < n) : (i += 1) {
        const key_idx = cand_order[i];
        const key_call = calls[key_idx];
        let pos = i;
        while (pos > 0) {
            const prev_idx = cand_order[pos - 1];
            const prev_call = calls[prev_idx];
            let swap_needed = false;
            if (prev_call.is_indeterminate != key_call.is_indeterminate) {
                swap_needed = prev_call.is_indeterminate && !key_call.is_indeterminate;
            } else if (!key_call.is_indeterminate) {
                swap_needed = (key_call.return_t < prev_call.return_t) ||
                    (key_call.return_t == prev_call.return_t && key_call.invoke_t < prev_call.invoke_t);
            } else {
                swap_needed = key_call.invoke_t < prev_call.invoke_t;
            }
            if (!swap_needed) break;
            cand_order[pos] = prev_idx;
            pos -= 1;
        }
        cand_order[pos] = key_idx;
    }

    // 4. Iterative Wing-Gong DFS with `(done_mask, state)` memoization.
    let memo = ManagedAutoMap<LinearMemoKey, u8>.init(alloc);
    let stack = ManagedVec<DfsFrame>.init(alloc);
    let picked_ids = ManagedVec<u32>.init(alloc);

    if (required_mask == 0) {
        // Only indeterminate calls exist: empty linearization is valid.
        return LinearResult{
            verdict: ProofKind.Proved,
            failure: FailureKind.None,
            calls_checked: n,
            configs_explored: 1,
            witness_order: ManagedVec<u32>.init(alloc),
        };
    }

    let configs_explored: usize = 0;
    let budget_exceeded = false;
    let found_solution = false;

    const root_key = LinearMemoKey{
        done_mask: 0,
        state_bits: @bitCast(init_state),
    };
    memo.put(root_key, 1) catch {
        return LinearResult{
            verdict: ProofKind.Unknown,
            failure: FailureKind.Custom,
            calls_checked: n,
            configs_explored: 0,
            witness_order: ManagedVec<u32>.init(alloc),
        };
    };
    configs_explored += 1;

    stack.push(DfsFrame{
        state: init_state,
        done_mask: 0,
        next_cand_pos: 0,
        picked_call_idx: 0,
    }) catch {
        return LinearResult{
            verdict: ProofKind.Unknown,
            failure: FailureKind.Custom,
            calls_checked: n,
            configs_explored: configs_explored,
            witness_order: ManagedVec<u32>.init(alloc),
        };
    };

    while (stack.length() > 0 && !found_solution) {
        const top_idx = stack.length() - 1;
        const cur_state = stack.asSlice()[top_idx].state;
        const cur_mask = stack.asSlice()[top_idx].done_mask;
        let cand_pos = stack.asSlice()[top_idx].next_cand_pos;

        let pushed_child = false;
        while (cand_pos < n) {
            const call_idx = cand_order[cand_pos];
            cand_pos += 1;
            const call_bit: u64 = (1 as u64) << (call_idx as u6);

            // Skip already linearized calls.
            if ((cur_mask & call_bit) != 0) continue;

            // Enforce real-time precedence and per-client program order.
            if ((cur_mask & rt_prereq[call_idx]) != rt_prereq[call_idx]) continue;
            if ((cur_mask & client_prev_req[call_idx]) != client_prev_req[call_idx]) continue;
            if ((cur_mask & client_later_mask[call_idx]) != 0) continue;

            const c = calls[call_idx];
            const out: LinearStepOut = step_fn(cur_state, c.op_kind, c.arg);
            if (!out.valid) continue;
            if (!c.is_indeterminate && out.result != c.result) continue;

            // Dominated pruning: an indeterminate call that leaves state unchanged never helps.
            if (c.is_indeterminate && out.next_state == cur_state) continue;

            const next_mask = cur_mask | call_bit;
            if ((next_mask & required_mask) == required_mask) {
                picked_ids.push(c.id) catch {};
                found_solution = true;
                break;
            }

            const mkey = LinearMemoKey{
                done_mask: next_mask,
                state_bits: @bitCast(out.next_state),
            };
            if (memo.contains(mkey)) continue;

            if (configs_explored >= max_configs) {
                budget_exceeded = true;
                break;
            }
            memo.put(mkey, 1) catch {
                budget_exceeded = true;
                break;
            };
            configs_explored += 1;

            stack.asMutSlice()[top_idx].next_cand_pos = cand_pos;
            picked_ids.push(c.id) catch {
                budget_exceeded = true;
                break;
            };
            stack.push(DfsFrame{
                state: out.next_state,
                done_mask: next_mask,
                next_cand_pos: 0,
                picked_call_idx: call_idx,
            }) catch {
                * = picked_ids.pop();
                budget_exceeded = true;
                break;
            };
            pushed_child = true;
            break;
        }

        if (found_solution || budget_exceeded) break;

        if (!pushed_child) {
            * = stack.pop();
            if (picked_ids.length() > 0) {
                * = picked_ids.pop();
            }
        }
    }

    if (found_solution) {
        return LinearResult{
            verdict: ProofKind.Proved,
            failure: FailureKind.None,
            calls_checked: n,
            configs_explored: configs_explored,
            witness_order: move picked_ids,
        };
    }

    if (budget_exceeded) {
        return LinearResult{
            verdict: ProofKind.Unknown,
            failure: FailureKind.None,
            calls_checked: n,
            configs_explored: configs_explored,
            witness_order: ManagedVec<u32>.init(alloc),
        };
    }

    return LinearResult{
        verdict: ProofKind.Violated,
        failure: FailureKind.Linearizability,
        calls_checked: n,
        configs_explored: configs_explored,
        witness_order: ManagedVec<u32>.init(alloc),
    };
}
