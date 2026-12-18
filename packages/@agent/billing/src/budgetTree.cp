// Origin: Losslessly ported from `lib/agent/budgetTree.cp` & `lib/agent/costLedger.cp` into `@agent/billing`
// Zero-heap-allocation hierarchical 64-node multi-agent budget tree with cascading stop-loss,
// plus prompt-cache savings calculator (`computeCacheSavingsMicroUsd`) & `TopSpender` / `topSpenders`.

// ============================================================================
// 1. Hierarchical Budget Tree Constants & Enums
// ============================================================================

/// Maximum number of nodes supported inline in a single `AgentBudgetTree`.
pub const BUDGET_TREE_MAX_NODES: usize = 64;

/// Sentinel parent / node identifier representing no parent or invalid node.
pub const BUDGET_TREE_NO_PARENT: u16 = 0xFFFF;

/// Lifecycle state of a budget node.
pub enum BudgetNodeState {
    active,
    closed,
    cancelled,
    exhausted,
}

/// Quota delegation policy for a child budget node relative to its parent.
pub enum BudgetAllocationMode {
    shared_pool,
    hard_reserved,
}

/// Specific resource dimension that breached a hard limit.
pub enum BudgetExceededDimension {
    none,
    tokens,
    cost_micro_usd,
    wall_ms,
}

/// Operation status returned by `AgentBudgetTree` methods.
pub enum BudgetTreeStatus {
    ok,
    node_not_found,
    node_inactive,
    tree_full,
    parent_insufficient_quota,
    exceeded_tokens,
    exceeded_cost,
    exceeded_wall_ms,
}

// ============================================================================
// 2. Hierarchical Budget Tree Data Models
// ============================================================================

/// Triple hard resource limits (`0` indicates unlimited on that dimension).
pub struct BudgetTreeLimits {
    pub max_tokens: u64 = 0,
    pub max_cost_micro_usd: u64 = 0,
    pub max_wall_ms: u64 = 0,
}

/// Single node inside `AgentBudgetTree`.
pub struct BudgetTreeNode {
    pub occupied: bool = false,
    pub node_id: u16 = 0,
    pub parent_id: u16 = BUDGET_TREE_NO_PARENT,
    pub depth: u16 = 0,
    pub state: BudgetNodeState = BudgetNodeState.active,
    pub alloc_mode: BudgetAllocationMode = BudgetAllocationMode.shared_pool,
    pub limits: BudgetTreeLimits = BudgetTreeLimits{},

    pub self_tokens: u64 = 0,
    pub self_cost_micro_usd: u64 = 0,
    pub self_wall_ms: u64 = 0,

    pub subtree_tokens: u64 = 0,
    pub subtree_cost_micro_usd: u64 = 0,
    pub subtree_wall_ms: u64 = 0,

    pub reserved_tokens: u64 = 0,
    pub reserved_cost_micro_usd: u64 = 0,
    pub reserved_wall_ms: u64 = 0,

    /// Remaining unallocated & unspent token capacity (`null` if unlimited).
    pub fn remainingTokens(): u64? {
        if (_.limits.max_tokens == 0) return null;
        const committed = satAddU64(_.subtree_tokens, _.reserved_tokens);
        return satSubU64(_.limits.max_tokens, committed);
    }

    /// Remaining unallocated & unspent micro-USD cost capacity (`null` if unlimited).
    pub fn remainingCostMicroUsd(): u64? {
        if (_.limits.max_cost_micro_usd == 0) return null;
        const committed = satAddU64(_.subtree_cost_micro_usd, _.reserved_cost_micro_usd);
        return satSubU64(_.limits.max_cost_micro_usd, committed);
    }

    /// Remaining unallocated & unspent wall-clock millisecond capacity (`null` if unlimited).
    pub fn remainingWallMs(): u64? {
        if (_.limits.max_wall_ms == 0) return null;
        const committed = satAddU64(_.subtree_wall_ms, _.reserved_wall_ms);
        return satSubU64(_.limits.max_wall_ms, committed);
    }
}

/// Convenience alias for `BudgetTreeNode`.
pub const BudgetNode = BudgetTreeNode;

/// Result returned by `AgentBudgetTree.spawnChildBudget`.
pub struct BudgetSpawnResult {
    pub status: BudgetTreeStatus = BudgetTreeStatus.ok,
    pub child_id: u16 = BUDGET_TREE_NO_PARENT,
}

/// Result returned by `AgentBudgetTree.recordSpend`.
pub struct BudgetSpendResult {
    pub status: BudgetTreeStatus = BudgetTreeStatus.ok,
    pub exceeded_dim: BudgetExceededDimension = BudgetExceededDimension.none,
    pub triggered_node_id: u16 = BUDGET_TREE_NO_PARENT,
    pub node_subtree_tokens: u64 = 0,
    pub node_subtree_cost_micro_usd: u64 = 0,
    pub node_subtree_wall_ms: u64 = 0,
}

/// Tree-wide telemetry snapshot returned by `AgentBudgetTree.stats`.
pub struct BudgetTreeStats {
    pub total_nodes: usize = 0,
    pub active_nodes: usize = 0,
    pub closed_nodes: usize = 0,
    pub cancelled_nodes: usize = 0,
    pub exhausted_nodes: usize = 0,
    pub root_subtree_tokens: u64 = 0,
    pub root_subtree_cost_micro_usd: u64 = 0,
    pub root_subtree_wall_ms: u64 = 0,
}

// ============================================================================
// 3. Internal Saturating Math Helpers
// ============================================================================

const U64_MAX: u64 = 0xFFFFFFFFFFFFFFFF;
const MTOK_DIVISOR: u128 = 1000000;
const MTOK_HALF: u128 = 500000;

fn satAddU64(a: u64, b: u64): u64 {
    if (a > U64_MAX - b) return U64_MAX;
    return a + b;
}

fn satSubU64(a: u64, b: u64): u64 {
    if (a <= b) return 0;
    return a - b;
}

fn minU64(a: u64, b: u64): u64 {
    return if (a < b) a else b;
}

// ============================================================================
// 4. Zero-Alloc Hierarchical Multi-Agent Budget Tree
// ============================================================================

/// Zero-heap-allocation hierarchical budget delegation tree with atomic ancestor spend
/// bubbling, hard-reservation reclamation, and iterative cascading stop-loss.
pub struct AgentBudgetTree {
    pub nodes: [BUDGET_TREE_MAX_NODES]BudgetTreeNode = [BudgetTreeNode{}; BUDGET_TREE_MAX_NODES],
    pub count: usize = 0,

    /// Initializes a new budget tree with root node `0` carrying `root_limits`.
    pub static fn init(root_limits: BudgetTreeLimits): AgentBudgetTree {
        let tree = AgentBudgetTree{};
        tree.nodes[0] = BudgetTreeNode{
            occupied: true,
            node_id: 0,
            parent_id: BUDGET_TREE_NO_PARENT,
            depth: 0,
            state: BudgetNodeState.active,
            alloc_mode: BudgetAllocationMode.shared_pool,
            limits: root_limits,
        };
        tree.count = 1;
        return tree;
    }

    /// Returns a value snapshot of `node_id`, or `null` if out of bounds / unoccupied.
    pub fn getNode(node_id: u16): BudgetTreeNode? {
        const idx: usize = node_id as usize;
        if (idx >= _.count || !_.nodes[idx].occupied) {
            return null;
        }
        return _.nodes[idx];
    }

    /// Returns `true` iff `node_id` and every ancestor up to root are currently `active`.
    pub fn isChainActive(node_id: u16): bool {
        let cur: u16 = node_id;
        let guard: usize = 0;
        while (cur != BUDGET_TREE_NO_PARENT && guard < BUDGET_TREE_MAX_NODES) : (guard += 1) {
            const idx: usize = cur as usize;
            if (idx >= _.count || !_.nodes[idx].occupied) {
                return false;
            }
            if (_.nodes[idx].state != BudgetNodeState.active) {
                return false;
            }
            cur = _.nodes[idx].parent_id;
        }
        return true;
    }

    /// Returns `true` iff `candidate_id` is `ancestor_id` or a descendant of `ancestor_id`.
    pub fn isInSubtree(candidate_id: u16, ancestor_id: u16): bool {
        let cur: u16 = candidate_id;
        let guard: usize = 0;
        while (cur != BUDGET_TREE_NO_PARENT && guard < BUDGET_TREE_MAX_NODES) : (guard += 1) {
            if (cur == ancestor_id) return true;
            const idx: usize = cur as usize;
            if (idx >= _.count || !_.nodes[idx].occupied) return false;
            cur = _.nodes[idx].parent_id;
        }
        return false;
    }

    /// Spawns a child budget node under `parent_id` with `child_limits` and `alloc_mode`.
    pub fn spawnChildBudget(
        *_,
        parent_id: u16,
        child_limits: BudgetTreeLimits,
        alloc_mode: BudgetAllocationMode,
    ): BudgetSpawnResult {
        const p_idx: usize = parent_id as usize;
        if (p_idx >= _.count || !_.nodes[p_idx].occupied) {
            return BudgetSpawnResult{ status: BudgetTreeStatus.node_not_found };
        }
        if (!_.isChainActive(parent_id)) {
            return BudgetSpawnResult{ status: BudgetTreeStatus.node_inactive };
        }
        if (_.count >= BUDGET_TREE_MAX_NODES) {
            return BudgetSpawnResult{ status: BudgetTreeStatus.tree_full };
        }

        const p = _.nodes[p_idx];
        if (rem_tok := p.remainingTokens()) {
            if (alloc_mode == BudgetAllocationMode.hard_reserved && child_limits.max_tokens == 0) {
                return BudgetSpawnResult{ status: BudgetTreeStatus.parent_insufficient_quota };
            }
            if (child_limits.max_tokens > rem_tok) {
                return BudgetSpawnResult{ status: BudgetTreeStatus.parent_insufficient_quota };
            }
        }
        if (rem_cost := p.remainingCostMicroUsd()) {
            if (alloc_mode == BudgetAllocationMode.hard_reserved && child_limits.max_cost_micro_usd == 0) {
                return BudgetSpawnResult{ status: BudgetTreeStatus.parent_insufficient_quota };
            }
            if (child_limits.max_cost_micro_usd > rem_cost) {
                return BudgetSpawnResult{ status: BudgetTreeStatus.parent_insufficient_quota };
            }
        }
        if (rem_wall := p.remainingWallMs()) {
            if (alloc_mode == BudgetAllocationMode.hard_reserved && child_limits.max_wall_ms == 0) {
                return BudgetSpawnResult{ status: BudgetTreeStatus.parent_insufficient_quota };
            }
            if (child_limits.max_wall_ms > rem_wall) {
                return BudgetSpawnResult{ status: BudgetTreeStatus.parent_insufficient_quota };
            }
        }

        if (alloc_mode == BudgetAllocationMode.hard_reserved) {
            _.nodes[p_idx].reserved_tokens = satAddU64(_.nodes[p_idx].reserved_tokens, child_limits.max_tokens);
            _.nodes[p_idx].reserved_cost_micro_usd = satAddU64(_.nodes[p_idx].reserved_cost_micro_usd, child_limits.max_cost_micro_usd);
            _.nodes[p_idx].reserved_wall_ms = satAddU64(_.nodes[p_idx].reserved_wall_ms, child_limits.max_wall_ms);
        }

        const child_id: u16 = _.count as u16;
        _.nodes[_.count] = BudgetTreeNode{
            occupied: true,
            node_id: child_id,
            parent_id: parent_id,
            depth: p.depth + 1,
            state: BudgetNodeState.active,
            alloc_mode: alloc_mode,
            limits: child_limits,
        };
        _.count += 1;

        return BudgetSpawnResult{
            status: BudgetTreeStatus.ok,
            child_id: child_id,
        };
    }

    /// Atomically validates and bubbles `(tokens, cost_micro_usd, wall_ms)` up the ancestor chain.
    pub fn recordSpend(
        *_,
        node_id: u16,
        tokens: u64,
        cost_micro_usd: u64,
        wall_ms: u64,
    ): BudgetSpendResult {
        const start_idx: usize = node_id as usize;
        if (start_idx >= _.count || !_.nodes[start_idx].occupied) {
            return BudgetSpendResult{ status: BudgetTreeStatus.node_not_found };
        }
        if (!_.isChainActive(node_id)) {
            return BudgetSpendResult{ status: BudgetTreeStatus.node_inactive };
        }

        // Phase 1: Dry-run validation across the entire ancestor chain
        let cur: u16 = node_id;
        let prev_was_reserved: bool = false;
        let guard: usize = 0;
        while (cur != BUDGET_TREE_NO_PARENT && guard < BUDGET_TREE_MAX_NODES) : (guard += 1) {
            const idx: usize = cur as usize;
            const nd = _.nodes[idx];

            const next_sub_tok = satAddU64(nd.subtree_tokens, tokens);
            const next_res_tok = if (prev_was_reserved) satSubU64(nd.reserved_tokens, minU64(nd.reserved_tokens, tokens)) else nd.reserved_tokens;
            if (nd.limits.max_tokens > 0 && satAddU64(next_sub_tok, next_res_tok) > nd.limits.max_tokens) {
                _.nodes[idx].state = BudgetNodeState.exhausted;
                return BudgetSpendResult{
                    status: BudgetTreeStatus.exceeded_tokens,
                    exceeded_dim: BudgetExceededDimension.tokens,
                    triggered_node_id: cur,
                    node_subtree_tokens: _.nodes[start_idx].subtree_tokens,
                    node_subtree_cost_micro_usd: _.nodes[start_idx].subtree_cost_micro_usd,
                    node_subtree_wall_ms: _.nodes[start_idx].subtree_wall_ms,
                };
            }

            const next_sub_cost = satAddU64(nd.subtree_cost_micro_usd, cost_micro_usd);
            const next_res_cost = if (prev_was_reserved) satSubU64(nd.reserved_cost_micro_usd, minU64(nd.reserved_cost_micro_usd, cost_micro_usd)) else nd.reserved_cost_micro_usd;
            if (nd.limits.max_cost_micro_usd > 0 && satAddU64(next_sub_cost, next_res_cost) > nd.limits.max_cost_micro_usd) {
                _.nodes[idx].state = BudgetNodeState.exhausted;
                return BudgetSpendResult{
                    status: BudgetTreeStatus.exceeded_cost,
                    exceeded_dim: BudgetExceededDimension.cost_micro_usd,
                    triggered_node_id: cur,
                    node_subtree_tokens: _.nodes[start_idx].subtree_tokens,
                    node_subtree_cost_micro_usd: _.nodes[start_idx].subtree_cost_micro_usd,
                    node_subtree_wall_ms: _.nodes[start_idx].subtree_wall_ms,
                };
            }

            const next_sub_wall = satAddU64(nd.subtree_wall_ms, wall_ms);
            const next_res_wall = if (prev_was_reserved) satSubU64(nd.reserved_wall_ms, minU64(nd.reserved_wall_ms, wall_ms)) else nd.reserved_wall_ms;
            if (nd.limits.max_wall_ms > 0 && satAddU64(next_sub_wall, next_res_wall) > nd.limits.max_wall_ms) {
                _.nodes[idx].state = BudgetNodeState.exhausted;
                return BudgetSpendResult{
                    status: BudgetTreeStatus.exceeded_wall_ms,
                    exceeded_dim: BudgetExceededDimension.wall_ms,
                    triggered_node_id: cur,
                    node_subtree_tokens: _.nodes[start_idx].subtree_tokens,
                    node_subtree_cost_micro_usd: _.nodes[start_idx].subtree_cost_micro_usd,
                    node_subtree_wall_ms: _.nodes[start_idx].subtree_wall_ms,
                };
            }

            prev_was_reserved = (nd.alloc_mode == BudgetAllocationMode.hard_reserved);
            cur = nd.parent_id;
        }

        // Phase 2: Commit spend to `node_id` and bubble up to root
        _.nodes[start_idx].self_tokens = satAddU64(_.nodes[start_idx].self_tokens, tokens);
        _.nodes[start_idx].self_cost_micro_usd = satAddU64(_.nodes[start_idx].self_cost_micro_usd, cost_micro_usd);
        _.nodes[start_idx].self_wall_ms = satAddU64(_.nodes[start_idx].self_wall_ms, wall_ms);

        cur = node_id;
        prev_was_reserved = false;
        guard = 0;
        while (cur != BUDGET_TREE_NO_PARENT && guard < BUDGET_TREE_MAX_NODES) : (guard += 1) {
            const idx: usize = cur as usize;
            _.nodes[idx].subtree_tokens = satAddU64(_.nodes[idx].subtree_tokens, tokens);
            _.nodes[idx].subtree_cost_micro_usd = satAddU64(_.nodes[idx].subtree_cost_micro_usd, cost_micro_usd);
            _.nodes[idx].subtree_wall_ms = satAddU64(_.nodes[idx].subtree_wall_ms, wall_ms);

            if (prev_was_reserved) {
                _.nodes[idx].reserved_tokens = satSubU64(_.nodes[idx].reserved_tokens, minU64(_.nodes[idx].reserved_tokens, tokens));
                _.nodes[idx].reserved_cost_micro_usd = satSubU64(_.nodes[idx].reserved_cost_micro_usd, minU64(_.nodes[idx].reserved_cost_micro_usd, cost_micro_usd));
                _.nodes[idx].reserved_wall_ms = satSubU64(_.nodes[idx].reserved_wall_ms, minU64(_.nodes[idx].reserved_wall_ms, wall_ms));
            }

            prev_was_reserved = (_.nodes[idx].alloc_mode == BudgetAllocationMode.hard_reserved);
            cur = _.nodes[idx].parent_id;
        }

        return BudgetSpendResult{
            status: BudgetTreeStatus.ok,
            exceeded_dim: BudgetExceededDimension.none,
            triggered_node_id: BUDGET_TREE_NO_PARENT,
            node_subtree_tokens: _.nodes[start_idx].subtree_tokens,
            node_subtree_cost_micro_usd: _.nodes[start_idx].subtree_cost_micro_usd,
            node_subtree_wall_ms: _.nodes[start_idx].subtree_wall_ms,
        };
    }

    fn releaseUnusedReservationToParent(*_, node_idx: usize) {
        const nd = _.nodes[node_idx];
        if (nd.alloc_mode != BudgetAllocationMode.hard_reserved || nd.parent_id == BUDGET_TREE_NO_PARENT) {
            return;
        }
        const p_idx: usize = nd.parent_id as usize;
        if (p_idx >= _.count || !_.nodes[p_idx].occupied) {
            return;
        }

        const unused_tok = satSubU64(nd.limits.max_tokens, nd.subtree_tokens);
        const unused_cost = satSubU64(nd.limits.max_cost_micro_usd, nd.subtree_cost_micro_usd);
        const unused_wall = satSubU64(nd.limits.max_wall_ms, nd.subtree_wall_ms);

        _.nodes[p_idx].reserved_tokens = satSubU64(_.nodes[p_idx].reserved_tokens, minU64(_.nodes[p_idx].reserved_tokens, unused_tok));
        _.nodes[p_idx].reserved_cost_micro_usd = satSubU64(_.nodes[p_idx].reserved_cost_micro_usd, minU64(_.nodes[p_idx].reserved_cost_micro_usd, unused_cost));
        _.nodes[p_idx].reserved_wall_ms = satSubU64(_.nodes[p_idx].reserved_wall_ms, minU64(_.nodes[p_idx].reserved_wall_ms, unused_wall));
    }

    /// Marks `node_id` as `closed` and returns any unused `hard_reserved` quota back to its parent.
    pub fn closeNodeAndReleaseUnused(*_, node_id: u16): BudgetTreeStatus {
        const idx: usize = node_id as usize;
        if (idx >= _.count || !_.nodes[idx].occupied) {
            return BudgetTreeStatus.node_not_found;
        }
        if (_.nodes[idx].state != BudgetNodeState.active && _.nodes[idx].state != BudgetNodeState.exhausted) {
            return BudgetTreeStatus.node_inactive;
        }
        _.releaseUnusedReservationToParent(idx);
        _.nodes[idx].state = BudgetNodeState.closed;
        return BudgetTreeStatus.ok;
    }

    /// Iteratively cancels `node_id` and all active/exhausted descendants (zero recursion),
    /// returning unused `hard_reserved` quotas to their parent and reporting total cancelled count.
    pub fn cancelSubtree(*_, node_id: u16): usize {
        const root_idx: usize = node_id as usize;
        if (root_idx >= _.count || !_.nodes[root_idx].occupied) {
            return 0;
        }

        let cancelled_count: usize = 0;
        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            if (!_.nodes[i].occupied) continue;
            if (!_.isInSubtree(i as u16, node_id)) continue;
            if (_.nodes[i].state == BudgetNodeState.active || _.nodes[i].state == BudgetNodeState.exhausted) {
                _.releaseUnusedReservationToParent(i);
                _.nodes[i].state = BudgetNodeState.cancelled;
                cancelled_count += 1;
            }
        }
        return cancelled_count;
    }

    /// Returns a tree-wide telemetry snapshot.
    pub fn stats(): BudgetTreeStats {
        let st = BudgetTreeStats{
            total_nodes: _.count,
        };
        if (_.count > 0 && _.nodes[0].occupied) {
            st.root_subtree_tokens = _.nodes[0].subtree_tokens;
            st.root_subtree_cost_micro_usd = _.nodes[0].subtree_cost_micro_usd;
            st.root_subtree_wall_ms = _.nodes[0].subtree_wall_ms;
        }
        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            if (!_.nodes[i].occupied) continue;
            const s = _.nodes[i].state;
            if (s == BudgetNodeState.active) {
                st.active_nodes += 1;
            } else if (s == BudgetNodeState.closed) {
                st.closed_nodes += 1;
            } else if (s == BudgetNodeState.cancelled) {
                st.cancelled_nodes += 1;
            } else if (s == BudgetNodeState.exhausted) {
                st.exhausted_nodes += 1;
            }
        }
        return st;
    }
}

// ============================================================================
// 5. Prompt-Cache Savings Calculator & Top-Spenders Attribution Ledger
// ============================================================================

/// Per-model fixed-point pricing card expressed in micro-USD per 1,000,000 tokens.
pub struct ModelRateCard {
    pub model_id: u16 = 0,
    pub input_per_mtok_micro: u64 = 0,
    pub output_per_mtok_micro: u64 = 0,
    pub cache_read_per_mtok_micro: u64 = 0,
    pub cache_write_per_mtok_micro: u64 = 0,
}

/// Single LLM invocation token accounting event attributed to `agent_id` under `parent_agent_id` (`0` = root).
pub struct UsageEvent {
    pub agent_id: u32 = 0,
    pub parent_agent_id: u32 = 0,
    pub model_id: u16 = 0,
    pub input_tokens: u64 = 0,
    pub output_tokens: u64 = 0,
    pub cache_read_tokens: u64 = 0,
    pub cache_write_tokens: u64 = 0,
}

/// Aggregated direct and hierarchical subtree cost/token metrics for an agent.
pub struct AgentCostSummary {
    pub direct_micro_usd: u64 = 0,
    pub subtree_micro_usd: u64 = 0,
    pub total_input_tokens: u64 = 0,
    pub total_output_tokens: u64 = 0,
    pub cache_read_tokens: u64 = 0,
    pub cache_savings_micro_usd: u64 = 0,
    pub call_count: u64 = 0,
}

/// Highest direct-spending agent record returned by `CostLedger.topSpendingAgent` / `topSpenders`.
pub struct TopSpender {
    pub agent_id: u32 = 0,
    pub direct_micro_usd: u64 = 0,
    pub subtree_micro_usd: u64 = 0,
}

/// Computes exact fixed-point micro-USD cost for `ev` using `u128` intermediate arithmetic.
pub fn computeUsageCostMicroUsd(rate: ModelRateCard, ev: UsageEvent): u64 {
    const in_num: u128 = (ev.input_tokens as u128) * (rate.input_per_mtok_micro as u128);
    const out_num: u128 = (ev.output_tokens as u128) * (rate.output_per_mtok_micro as u128);
    const cr_num: u128 = (ev.cache_read_tokens as u128) * (rate.cache_read_per_mtok_micro as u128);
    const cw_num: u128 = (ev.cache_write_tokens as u128) * (rate.cache_write_per_mtok_micro as u128);
    const total_num: u128 = in_num + out_num + cr_num + cw_num;
    return ((total_num + MTOK_HALF) / MTOK_DIVISOR) as u64;
}

/// Computes fixed-point micro-USD saved by prompt-cache read hits compared against standard input pricing.
pub fn computeCacheSavingsMicroUsd(rate: ModelRateCard, cache_read_tokens: u64): u64 {
    if (cache_read_tokens == 0 || rate.input_per_mtok_micro <= rate.cache_read_per_mtok_micro) {
        return 0;
    }
    const discount = rate.input_per_mtok_micro - rate.cache_read_per_mtok_micro;
    const num: u128 = (cache_read_tokens as u128) * (discount as u128);
    return ((num + MTOK_HALF) / MTOK_DIVISOR) as u64;
}

fn spenderBetterDesc(a: TopSpender, b: TopSpender): bool {
    if (a.direct_micro_usd != b.direct_micro_usd) {
        return a.direct_micro_usd > b.direct_micro_usd;
    }
    return a.agent_id < b.agent_id;
}

/// Extracts the top-K spenders from a slice of `TopSpender` candidates into `out`
/// sorted descending by `direct_micro_usd` (tie-broken by smaller `agent_id`).
pub fn topSpenders(candidates: []const TopSpender, out: *[]TopSpender, top_k: usize): usize {
    const limit: usize = if (top_k < out.len) top_k else out.len;
    if (limit == 0 || candidates.len == 0) return 0;

    let count: usize = 0;
    let i: usize = 0;
    while (i < candidates.len) : (i += 1) {
        const cand = candidates[i];
        let pos: usize = count;
        if (count < limit) {
            count += 1;
        } else {
            if (!spenderBetterDesc(cand, out[limit - 1])) {
                continue;
            }
            pos = limit - 1;
        }
        while (pos > 0 && spenderBetterDesc(cand, out[pos - 1])) {
            out[pos] = out[pos - 1];
            pos -= 1;
        }
        out[pos] = cand;
    }
    return count;
}

/// Zero-heap-allocation multi-agent token and micro-USD cost attribution ledger.
pub struct CostLedger {
    pub rates: []ModelRateCard,
    pub rate_count: usize = 0,
    pub events: []UsageEvent,
    pub event_count: usize = 0,

    pub static fn init(rates: *[]ModelRateCard, events: *[]UsageEvent): CostLedger {
        return CostLedger{
            rates: rates,
            rate_count: 0,
            events: events,
            event_count: 0,
        };
    }

    pub fn rateCount(): usize {
        return _.rate_count;
    }

    pub fn eventCount(): usize {
        return _.event_count;
    }

    pub fn findRate(model_id: u16): ModelRateCard? {
        if (model_id == 0) return null;
        let i: usize = 0;
        while (i < _.rate_count) : (i += 1) {
            if (_.rates[i].model_id == model_id) {
                return _.rates[i];
            }
        }
        return null;
    }

    pub fn registerRate(*_, rate: ModelRateCard): bool {
        if (rate.model_id == 0) return false;
        let i: usize = 0;
        while (i < _.rate_count) : (i += 1) {
            if (_.rates[i].model_id == rate.model_id) {
                _.rates[i] = rate;
                return true;
            }
        }
        if (_.rate_count >= _.rates.len) return false;
        _.rates[_.rate_count] = rate;
        _.rate_count += 1;
        return true;
    }

    pub fn recordUsage(*_, ev: UsageEvent): bool {
        if (ev.agent_id == 0) return false;
        if (_.findRate(ev.model_id) == null) return false;
        if (_.event_count >= _.events.len) return false;
        _.events[_.event_count] = ev;
        _.event_count += 1;
        return true;
    }

    fn parentOf(agent_id: u32): u32 {
        let i: usize = 0;
        while (i < _.event_count) : (i += 1) {
            if (_.events[i].agent_id == agent_id) {
                return _.events[i].parent_agent_id;
            }
        }
        return 0;
    }

    pub fn isDescendantOf(candidate_id: u32, root_id: u32): bool {
        if (candidate_id == 0 || root_id == 0 || candidate_id == root_id) {
            return false;
        }
        let cur = candidate_id;
        let steps: usize = 0;
        const max_steps = _.event_count + 1;
        while (steps < max_steps) : (steps += 1) {
            const p = _.parentOf(cur);
            if (p == 0 || p == cur) return false;
            if (p == root_id) return true;
            if (p == candidate_id) return false;
            cur = p;
        }
        return false;
    }

    pub fn agentSummary(agent_id: u32): AgentCostSummary {
        let sum = AgentCostSummary{};
        if (agent_id == 0) return sum;

        let i: usize = 0;
        while (i < _.event_count) : (i += 1) {
            const ev = _.events[i];
            if (rate := _.findRate(ev.model_id)) {
                const cost = computeUsageCostMicroUsd(rate, ev);
                if (ev.agent_id == agent_id) {
                    sum.direct_micro_usd += cost;
                    sum.subtree_micro_usd += cost;
                    sum.total_input_tokens += ev.input_tokens;
                    sum.total_output_tokens += ev.output_tokens;
                    sum.cache_read_tokens += ev.cache_read_tokens;
                    sum.cache_savings_micro_usd += computeCacheSavingsMicroUsd(rate, ev.cache_read_tokens);
                    sum.call_count += 1;
                } else if (_.isDescendantOf(ev.agent_id, agent_id)) {
                    sum.subtree_micro_usd += cost;
                }
            }
        }
        return sum;
    }

    pub fn totalMicroUsd(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.event_count) : (i += 1) {
            const ev = _.events[i];
            if (rate := _.findRate(ev.model_id)) {
                total += computeUsageCostMicroUsd(rate, ev);
            }
        }
        return total;
    }

    /// Identifies the agent with the highest `direct_micro_usd` spend (tie-broken by smaller `agent_id`).
    pub fn topSpendingAgent(): TopSpender? {
        if (_.event_count == 0) return null;

        let best: TopSpender? = null;
        let i: usize = 0;
        while (i < _.event_count) : (i += 1) {
            const aid = _.events[i].agent_id;
            let seen = false;
            let prev: usize = 0;
            while (prev < i) : (prev += 1) {
                if (_.events[prev].agent_id == aid) {
                    seen = true;
                    break;
                }
            }
            if (seen) continue;

            const s = _.agentSummary(aid);
            if (b := best) {
                if (s.direct_micro_usd > b.direct_micro_usd ||
                    (s.direct_micro_usd == b.direct_micro_usd && aid < b.agent_id))
                {
                    best = TopSpender{
                        agent_id: aid,
                        direct_micro_usd: s.direct_micro_usd,
                        subtree_micro_usd: s.subtree_micro_usd,
                    };
                }
            } else {
                best = TopSpender{
                    agent_id: aid,
                    direct_micro_usd: s.direct_micro_usd,
                    subtree_micro_usd: s.subtree_micro_usd,
                };
            }
        }
        return best;
    }

    /// Collects the top-K highest-spending unique agents into `out` sorted descending by `direct_micro_usd`.
    pub fn topSpenders(out: *[]TopSpender, top_k: usize): usize {
        const limit: usize = if (top_k < out.len) top_k else out.len;
        if (limit == 0 || _.event_count == 0) return 0;

        let count: usize = 0;
        let i: usize = 0;
        while (i < _.event_count) : (i += 1) {
            const aid = _.events[i].agent_id;
            let seen = false;
            let prev: usize = 0;
            while (prev < i) : (prev += 1) {
                if (_.events[prev].agent_id == aid) {
                    seen = true;
                    break;
                }
            }
            if (seen) continue;

            const s = _.agentSummary(aid);
            const cand = TopSpender{
                agent_id: aid,
                direct_micro_usd: s.direct_micro_usd,
                subtree_micro_usd: s.subtree_micro_usd,
            };

            let pos: usize = count;
            if (count < limit) {
                count += 1;
            } else {
                if (!spenderBetterDesc(cand, out[limit - 1])) {
                    continue;
                }
                pos = limit - 1;
            }
            while (pos > 0 && spenderBetterDesc(cand, out[pos - 1])) {
                out[pos] = out[pos - 1];
                pos -= 1;
            }
            out[pos] = cand;
        }
        return count;
    }
}
