// Origin: Losslessly ported from `lib/agent/governor.cp` & `lib/agent/budget.cp` into `@agent/rateShield`
// Zero-heap-allocation AI Agent tool execution governor (concurrency, sliding-window rate/cost,
// dedupe window, per-tool circuit breaker) + `LoopGuard` infinite tool-call loop detector.

// ============================================================================
// Constants
// ============================================================================

/// Maximum number of distinct tools governed simultaneously.
pub const TOOL_GOV_MAX_TOOLS: usize = 32;

/// Maximum sliding-window event history slots per tool.
pub const TOOL_GOV_MAX_WINDOW_EVENTS: usize = 64;

/// Fixed ring capacity for short-window duplicate argument suppression.
pub const TOOL_GOV_MAX_DEDUPE_ENTRIES: usize = 64;

/// Maximum concurrent in-flight tool call leases tracked globally.
pub const TOOL_GOV_MAX_ACTIVE_LEASES: usize = 64;

/// Sentinel lease ID representing an invalid / unissued lease handle.
pub const TOOL_GOV_INVALID_LEASE: u64 = 0;

const FNV1A_OFFSET_BASIS: u64 = 0xCBF29CE484222325;
const FNV1A_PRIME: u64 = 0x00000100000001B3;

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV1A_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h = (h ^ (data[i] as u64)) *% FNV1A_PRIME;
        i += 1;
    }
    return h;
}

// ============================================================================
// 1. Tool Governor Enums, Policies & Telemetry Structs
// ============================================================================

/// Per-tool failure circuit breaker state.
pub enum ToolBreakerState: u8 {
    closed = 0,
    open = 1,
    half_open = 2,
}

/// Admission verdict returned by `AgentToolGovernor.acquireToolCall(...)`.
pub enum ToolGovDecisionKind: u8 {
    allowed = 0,
    reject_unknown_tool = 1,
    reject_circuit_open = 2,
    reject_duplicate_call = 3,
    reject_concurrency_limit = 4,
    reject_rate_limit = 5,
    reject_cost_limit = 6,
    reject_lease_table_full = 7,
}

/// Outcome returned by `AgentToolGovernor.releaseToolCall(...)`.
pub enum ToolReleaseStatus: u8 {
    ok = 0,
    invalid_lease = 1,
    already_released = 2,
}

/// Multi-dimensional governance policy for a single tool.
pub struct ToolGovPolicy {
    pub tool_id: u32 = 0,
    pub max_concurrency: u32 = 4,
    pub max_calls_per_window: u32 = 32,
    pub window_ms: u64 = 60_000,
    pub dedupe_window_ms: u64 = 5_000,
    pub failure_trip_threshold: u32 = 3,
    pub cooldown_ms: u64 = 30_000,
    pub max_cost_micro_usd_per_window: u64 = 0,

    pub static fn defaults(tool_id: u32): ToolGovPolicy {
        return ToolGovPolicy{
            tool_id: tool_id,
        };
    }

    pub fn isValid(): bool {
        if (_.max_concurrency == 0) return false;
        if (_.max_calls_per_window == 0 || (_.max_calls_per_window as usize) > TOOL_GOV_MAX_WINDOW_EVENTS) {
            return false;
        }
        if (_.window_ms == 0) return false;
        if (_.failure_trip_threshold > 0 && _.cooldown_ms == 0) return false;
        return true;
    }
}

/// Opaque lease handle issued on an allowed `acquireToolCall` and returned to `releaseToolCall`.
pub struct ToolLeaseHandle {
    pub lease_id: u64 = TOOL_GOV_INVALID_LEASE,
    pub tool_id: u32 = 0,
    pub slot_idx: u16 = 0,
    pub is_probe: bool = false,

    pub fn isValid(): bool {
        return _.lease_id != TOOL_GOV_INVALID_LEASE;
    }
}

/// Full admission decision returned by `acquireToolCall(...)`.
pub struct ToolAcquireDecision {
    pub kind: ToolGovDecisionKind = ToolGovDecisionKind.reject_unknown_tool,
    pub lease: ToolLeaseHandle = ToolLeaseHandle{},
    pub breaker_state: ToolBreakerState = ToolBreakerState.closed,
    pub active_concurrency: u32 = 0,
    pub window_calls_used: u32 = 0,
    pub window_cost_used_micro_usd: u64 = 0,
}

/// Point-in-time state snapshot for a single governed tool.
pub struct ToolGovToolSnapshot {
    pub tool_id: u32 = 0,
    pub breaker_state: ToolBreakerState = ToolBreakerState.closed,
    pub active_concurrency: u32 = 0,
    pub consecutive_failures: u32 = 0,
    pub window_calls_used: u32 = 0,
    pub window_cost_used_micro_usd: u64 = 0,
    pub total_allowed: u64 = 0,
    pub total_rejected: u64 = 0,
    pub total_trips: u64 = 0,
}

/// Global telemetry statistics across all governed tools.
pub struct ToolGovernorStats {
    pub registered_tools: usize = 0,
    pub active_leases: usize = 0,
    pub total_acquires: u64 = 0,
    pub total_allowed: u64 = 0,
    pub total_releases: u64 = 0,
    pub rejected_unknown: u64 = 0,
    pub rejected_circuit_open: u64 = 0,
    pub rejected_duplicate: u64 = 0,
    pub rejected_concurrency: u64 = 0,
    pub rejected_rate_limit: u64 = 0,
    pub rejected_cost_limit: u64 = 0,
    pub duplicate_release_rejects: u64 = 0,
}

// ============================================================================
// 2. Internal Storage Slots
// ============================================================================

struct WindowCallEvent {
    active: bool = false,
    ts_ms: u64 = 0,
    cost_micro_usd: u64 = 0,
    lease_id: u64 = 0,
}

struct DedupeSlot {
    active: bool = false,
    tool_id: u32 = 0,
    args_hash: u64 = 0,
    expires_at_ms: u64 = 0,
}

struct ActiveLeaseSlot {
    active: bool = false,
    lease_id: u64 = 0,
    tool_slot: u16 = 0,
    win_event_idx: u16 = 0,
    is_probe: bool = false,
}

struct ToolGovSlot {
    active: bool = false,
    policy: ToolGovPolicy = ToolGovPolicy{},
    breaker_state: ToolBreakerState = ToolBreakerState.closed,
    open_until_ms: u64 = 0,
    half_open_probe_inflight: bool = false,
    consecutive_failures: u32 = 0,
    active_concurrency: u32 = 0,
    total_allowed: u64 = 0,
    total_rejected: u64 = 0,
    total_trips: u64 = 0,
    events: [TOOL_GOV_MAX_WINDOW_EVENTS]WindowCallEvent = [WindowCallEvent{}; TOOL_GOV_MAX_WINDOW_EVENTS],
}

// ============================================================================
// 3. AgentToolGovernor (Zero-Alloc Multi-Dimensional Tool Governance Engine)
// ============================================================================

/// Zero-heap-allocation AI Agent tool execution governor.
pub struct AgentToolGovernor {
    tools: [TOOL_GOV_MAX_TOOLS]ToolGovSlot = [ToolGovSlot{}; TOOL_GOV_MAX_TOOLS],
    tool_count: usize = 0,
    dedupe: [TOOL_GOV_MAX_DEDUPE_ENTRIES]DedupeSlot = [DedupeSlot{}; TOOL_GOV_MAX_DEDUPE_ENTRIES],
    dedupe_cursor: usize = 0,
    leases: [TOOL_GOV_MAX_ACTIVE_LEASES]ActiveLeaseSlot = [ActiveLeaseSlot{}; TOOL_GOV_MAX_ACTIVE_LEASES],
    active_leases: usize = 0,
    next_lease_id: u64 = 1,
    last_now_ms: u64 = 0,
    total_acquires: u64 = 0,
    total_allowed: u64 = 0,
    total_releases: u64 = 0,
    rejected_unknown: u64 = 0,
    rejected_circuit_open: u64 = 0,
    rejected_duplicate: u64 = 0,
    rejected_concurrency: u64 = 0,
    rejected_rate_limit: u64 = 0,
    rejected_cost_limit: u64 = 0,
    duplicate_release_rejects: u64 = 0,

    pub static fn init(): AgentToolGovernor {
        return AgentToolGovernor{};
    }

    fn monotonicNow(*_, now_ms: u64): u64 {
        if (now_ms > _.last_now_ms) {
            _.last_now_ms = now_ms;
        }
        return _.last_now_ms;
    }

    fn findToolSlot(tool_id: u32): usize? {
        let i: usize = 0;
        while (i < _.tool_count) : (i += 1) {
            if (_.tools[i].active && _.tools[i].policy.tool_id == tool_id) {
                return i;
            }
        }
        return null;
    }

    fn pruneAndSumWindow(*_, t_idx: usize, eff_now_ms: u64): [2]u64 {
        const win_ms: u64 = _.tools[t_idx].policy.window_ms;
        let calls: u64 = 0;
        let cost: u64 = 0;
        let i: usize = 0;
        while (i < TOOL_GOV_MAX_WINDOW_EVENTS) : (i += 1) {
            if (_.tools[t_idx].events[i].active) {
                const ev_ts: u64 = _.tools[t_idx].events[i].ts_ms;
                if (eff_now_ms >= ev_ts && (eff_now_ms - ev_ts) >= win_ms) {
                    _.tools[t_idx].events[i].active = false;
                } else {
                    calls += 1;
                    cost += _.tools[t_idx].events[i].cost_micro_usd;
                }
            }
        }
        let out: [2]u64 = [calls, cost];
        return out;
    }

    /// Returns `true` if `(tool_id, args_hash)` has an active non-expired dedupe record at `eff_now_ms`.
    pub fn isDuplicateInWindow(tool_id: u32, args_hash: u64, eff_now_ms: u64): bool {
        let i: usize = 0;
        while (i < TOOL_GOV_MAX_DEDUPE_ENTRIES) : (i += 1) {
            const d = _.dedupe[i];
            if (d.active && d.tool_id == tool_id && d.args_hash == args_hash && eff_now_ms < d.expires_at_ms) {
                return true;
            }
        }
        return false;
    }

    /// Records a dedupe entry for `(tool_id, args_hash)` expiring at `expires_at_ms`.
    pub fn recordDedupe(*_, tool_id: u32, args_hash: u64, expires_at_ms: u64) {
        let target: usize = TOOL_GOV_MAX_DEDUPE_ENTRIES;
        let i: usize = 0;
        while (i < TOOL_GOV_MAX_DEDUPE_ENTRIES) : (i += 1) {
            if (!_.dedupe[i].active) {
                target = i;
                break;
            }
        }
        if (target >= TOOL_GOV_MAX_DEDUPE_ENTRIES) {
            target = _.dedupe_cursor;
            _.dedupe_cursor = (_.dedupe_cursor + 1) % TOOL_GOV_MAX_DEDUPE_ENTRIES;
        }
        _.dedupe[target] = DedupeSlot{
            active: true,
            tool_id: tool_id,
            args_hash: args_hash,
            expires_at_ms: expires_at_ms,
        };
    }

    pub fn registerTool(*_, policy: ToolGovPolicy): bool {
        if (!policy.isValid()) return false;
        if (_.findToolSlot(policy.tool_id) != null) return false;
        if (_.tool_count >= TOOL_GOV_MAX_TOOLS) return false;

        const idx: usize = _.tool_count;
        _.tools[idx] = ToolGovSlot{
            active: true,
            policy: policy,
        };
        _.tool_count += 1;
        return true;
    }

    pub fn acquireToolCall(
        *_,
        tool_id: u32,
        args_hash: u64,
        est_cost_micro_usd: u64,
        now_ms: u64,
    ): ToolAcquireDecision {
        const eff_now: u64 = _.monotonicNow(now_ms);
        _.total_acquires += 1;

        const t_opt = _.findToolSlot(tool_id);
        if (t_opt == null) {
            _.rejected_unknown += 1;
            return ToolAcquireDecision{
                kind: ToolGovDecisionKind.reject_unknown_tool,
            };
        }
        const t_idx: usize = t_opt ?? 0;

        const win_pair = _.pruneAndSumWindow(t_idx, eff_now);
        const calls_used: u32 = win_pair[0] as u32;
        const cost_used: u64 = win_pair[1];

        if (_.tools[t_idx].breaker_state == ToolBreakerState.open) {
            if (eff_now >= _.tools[t_idx].open_until_ms) {
                _.tools[t_idx].breaker_state = ToolBreakerState.half_open;
                _.tools[t_idx].half_open_probe_inflight = false;
            } else {
                _.tools[t_idx].total_rejected += 1;
                _.rejected_circuit_open += 1;
                return ToolAcquireDecision{
                    kind: ToolGovDecisionKind.reject_circuit_open,
                    breaker_state: ToolBreakerState.open,
                    active_concurrency: _.tools[t_idx].active_concurrency,
                    window_calls_used: calls_used,
                    window_cost_used_micro_usd: cost_used,
                };
            }
        }
        let is_probe: bool = false;
        if (_.tools[t_idx].breaker_state == ToolBreakerState.half_open) {
            if (_.tools[t_idx].half_open_probe_inflight) {
                _.tools[t_idx].total_rejected += 1;
                _.rejected_circuit_open += 1;
                return ToolAcquireDecision{
                    kind: ToolGovDecisionKind.reject_circuit_open,
                    breaker_state: ToolBreakerState.half_open,
                    active_concurrency: _.tools[t_idx].active_concurrency,
                    window_calls_used: calls_used,
                    window_cost_used_micro_usd: cost_used,
                };
            }
            is_probe = true;
        }

        const pol = _.tools[t_idx].policy;

        if (pol.dedupe_window_ms > 0 && _.isDuplicateInWindow(tool_id, args_hash, eff_now)) {
            _.tools[t_idx].total_rejected += 1;
            _.rejected_duplicate += 1;
            return ToolAcquireDecision{
                kind: ToolGovDecisionKind.reject_duplicate_call,
                breaker_state: _.tools[t_idx].breaker_state,
                active_concurrency: _.tools[t_idx].active_concurrency,
                window_calls_used: calls_used,
                window_cost_used_micro_usd: cost_used,
            };
        }

        if (_.tools[t_idx].active_concurrency >= pol.max_concurrency) {
            _.tools[t_idx].total_rejected += 1;
            _.rejected_concurrency += 1;
            return ToolAcquireDecision{
                kind: ToolGovDecisionKind.reject_concurrency_limit,
                breaker_state: _.tools[t_idx].breaker_state,
                active_concurrency: _.tools[t_idx].active_concurrency,
                window_calls_used: calls_used,
                window_cost_used_micro_usd: cost_used,
            };
        }

        if (calls_used >= pol.max_calls_per_window) {
            _.tools[t_idx].total_rejected += 1;
            _.rejected_rate_limit += 1;
            return ToolAcquireDecision{
                kind: ToolGovDecisionKind.reject_rate_limit,
                breaker_state: _.tools[t_idx].breaker_state,
                active_concurrency: _.tools[t_idx].active_concurrency,
                window_calls_used: calls_used,
                window_cost_used_micro_usd: cost_used,
            };
        }
        if (pol.max_cost_micro_usd_per_window > 0 &&
            (est_cost_micro_usd > pol.max_cost_micro_usd_per_window ||
                cost_used > pol.max_cost_micro_usd_per_window - est_cost_micro_usd))
        {
            _.tools[t_idx].total_rejected += 1;
            _.rejected_cost_limit += 1;
            return ToolAcquireDecision{
                kind: ToolGovDecisionKind.reject_cost_limit,
                breaker_state: _.tools[t_idx].breaker_state,
                active_concurrency: _.tools[t_idx].active_concurrency,
                window_calls_used: calls_used,
                window_cost_used_micro_usd: cost_used,
            };
        }

        let lease_slot: usize = TOOL_GOV_MAX_ACTIVE_LEASES;
        let l: usize = 0;
        while (l < TOOL_GOV_MAX_ACTIVE_LEASES) : (l += 1) {
            if (!_.leases[l].active) {
                lease_slot = l;
                break;
            }
        }
        if (lease_slot >= TOOL_GOV_MAX_ACTIVE_LEASES) {
            _.tools[t_idx].total_rejected += 1;
            return ToolAcquireDecision{
                kind: ToolGovDecisionKind.reject_lease_table_full,
                breaker_state: _.tools[t_idx].breaker_state,
                active_concurrency: _.tools[t_idx].active_concurrency,
                window_calls_used: calls_used,
                window_cost_used_micro_usd: cost_used,
            };
        }

        let ev_slot: usize = TOOL_GOV_MAX_WINDOW_EVENTS;
        let e: usize = 0;
        while (e < TOOL_GOV_MAX_WINDOW_EVENTS) : (e += 1) {
            if (!_.tools[t_idx].events[e].active) {
                ev_slot = e;
                break;
            }
        }
        if (ev_slot >= TOOL_GOV_MAX_WINDOW_EVENTS) {
            _.tools[t_idx].total_rejected += 1;
            _.rejected_rate_limit += 1;
            return ToolAcquireDecision{
                kind: ToolGovDecisionKind.reject_rate_limit,
                breaker_state: _.tools[t_idx].breaker_state,
                active_concurrency: _.tools[t_idx].active_concurrency,
                window_calls_used: calls_used,
                window_cost_used_micro_usd: cost_used,
            };
        }

        const lid: u64 = _.next_lease_id;
        _.next_lease_id += 1;

        _.tools[t_idx].events[ev_slot] = WindowCallEvent{
            active: true,
            ts_ms: eff_now,
            cost_micro_usd: est_cost_micro_usd,
            lease_id: lid,
        };
        _.leases[lease_slot] = ActiveLeaseSlot{
            active: true,
            lease_id: lid,
            tool_slot: t_idx as u16,
            win_event_idx: ev_slot as u16,
            is_probe: is_probe,
        };
        _.active_leases += 1;
        _.tools[t_idx].active_concurrency += 1;
        if (is_probe) {
            _.tools[t_idx].half_open_probe_inflight = true;
        }
        if (pol.dedupe_window_ms > 0) {
            _.recordDedupe(tool_id, args_hash, eff_now + pol.dedupe_window_ms);
        }

        _.tools[t_idx].total_allowed += 1;
        _.total_allowed += 1;

        return ToolAcquireDecision{
            kind: ToolGovDecisionKind.allowed,
            lease: ToolLeaseHandle{
                lease_id: lid,
                tool_id: tool_id,
                slot_idx: lease_slot as u16,
                is_probe: is_probe,
            },
            breaker_state: _.tools[t_idx].breaker_state,
            active_concurrency: _.tools[t_idx].active_concurrency,
            window_calls_used: calls_used + 1,
            window_cost_used_micro_usd: cost_used + est_cost_micro_usd,
        };
    }

    pub fn releaseToolCall(
        *_,
        lease: ToolLeaseHandle,
        succeeded: bool,
        actual_cost_micro_usd: u64,
        now_ms: u64,
    ): ToolReleaseStatus {
        const eff_now: u64 = _.monotonicNow(now_ms);
        if (!lease.isValid() || (lease.slot_idx as usize) >= TOOL_GOV_MAX_ACTIVE_LEASES) {
            _.duplicate_release_rejects += 1;
            return ToolReleaseStatus.invalid_lease;
        }

        const l_idx: usize = lease.slot_idx as usize;
        if (!_.leases[l_idx].active || _.leases[l_idx].lease_id != lease.lease_id) {
            _.duplicate_release_rejects += 1;
            return ToolReleaseStatus.already_released;
        }

        const t_idx: usize = _.leases[l_idx].tool_slot as usize;
        const ev_idx: usize = _.leases[l_idx].win_event_idx as usize;
        const was_probe: bool = _.leases[l_idx].is_probe;

        _.leases[l_idx].active = false;
        _.leases[l_idx].lease_id = TOOL_GOV_INVALID_LEASE;
        if (_.active_leases > 0) {
            _.active_leases -= 1;
        }
        if (t_idx < _.tool_count) {
            if (_.tools[t_idx].active_concurrency > 0) {
                _.tools[t_idx].active_concurrency -= 1;
            }
            if (ev_idx < TOOL_GOV_MAX_WINDOW_EVENTS &&
                _.tools[t_idx].events[ev_idx].active &&
                _.tools[t_idx].events[ev_idx].lease_id == lease.lease_id)
            {
                _.tools[t_idx].events[ev_idx].cost_micro_usd = actual_cost_micro_usd;
            }

            const pol = _.tools[t_idx].policy;
            if (succeeded) {
                _.tools[t_idx].consecutive_failures = 0;
                if (was_probe || _.tools[t_idx].breaker_state == ToolBreakerState.half_open) {
                    _.tools[t_idx].breaker_state = ToolBreakerState.closed;
                    _.tools[t_idx].half_open_probe_inflight = false;
                }
            } else {
                _.tools[t_idx].consecutive_failures += 1;
                const should_trip: bool = was_probe ||
                    (pol.failure_trip_threshold > 0 && _.tools[t_idx].consecutive_failures >= pol.failure_trip_threshold);
                if (should_trip) {
                    _.tools[t_idx].breaker_state = ToolBreakerState.open;
                    _.tools[t_idx].open_until_ms = eff_now + pol.cooldown_ms;
                    _.tools[t_idx].half_open_probe_inflight = false;
                    _.tools[t_idx].total_trips += 1;
                }
            }
        }

        _.total_releases += 1;
        return ToolReleaseStatus.ok;
    }

    pub fn getToolSnapshot(*_, tool_id: u32, now_ms: u64): ToolGovToolSnapshot? {
        const eff_now: u64 = _.monotonicNow(now_ms);
        const t_opt = _.findToolSlot(tool_id);
        if (t_opt == null) return null;
        const t_idx: usize = t_opt ?? 0;
        const win_pair = _.pruneAndSumWindow(t_idx, eff_now);
        const slot = _.tools[t_idx];
        return ToolGovToolSnapshot{
            tool_id: slot.policy.tool_id,
            breaker_state: slot.breaker_state,
            active_concurrency: slot.active_concurrency,
            consecutive_failures: slot.consecutive_failures,
            window_calls_used: win_pair[0] as u32,
            window_cost_used_micro_usd: win_pair[1],
            total_allowed: slot.total_allowed,
            total_rejected: slot.total_rejected,
            total_trips: slot.total_trips,
        };
    }

    pub fn stats(): ToolGovernorStats {
        return ToolGovernorStats{
            registered_tools: _.tool_count,
            active_leases: _.active_leases,
            total_acquires: _.total_acquires,
            total_allowed: _.total_allowed,
            total_releases: _.total_releases,
            rejected_unknown: _.rejected_unknown,
            rejected_circuit_open: _.rejected_circuit_open,
            rejected_duplicate: _.rejected_duplicate,
            rejected_concurrency: _.rejected_concurrency,
            rejected_rate_limit: _.rejected_rate_limit,
            rejected_cost_limit: _.rejected_cost_limit,
            duplicate_release_rejects: _.duplicate_release_rejects,
        };
    }
}

// ============================================================================
// 4. LoopGuard (Consecutive Repeat & Ping-Pong Tool-Call Loop Detector)
// ============================================================================

/// Action returned by `LoopGuard.recordAndCheck`.
pub enum LoopAction {
    Allow,
    RepeatLoop,
    PingPongLoop,
}

/// Compact 128-bit signature of a tool invocation `(tool_hash, args_hash)`.
pub struct CallSignature {
    pub tool_hash: u64 = 0,
    pub args_hash: u64 = 0,

    /// Computes a deterministic FNV-1a signature from `tool_name` and serialized `args`.
    pub static fn fromBytes(tool_name: []const u8, args: []const u8): CallSignature {
        return CallSignature {
            tool_hash: fnv1a64(tool_name),
            args_hash: fnv1a64(args),
        };
    }

    pub fn eql(other: CallSignature): bool {
        return _.tool_hash == other.tool_hash && _.args_hash == other.args_hash;
    }
}

/// Zero-alloc fixed ring-buffer detector for consecutive repeat loops (`A-A-A`) and ping-pong deadlocks (`A-B-A-B`).
pub struct LoopGuard {
    pub ring: []CallSignature,
    pub write_pos: usize,
    pub count: usize,
    pub max_consecutive_repeats: usize,
    pub max_ping_pong_cycles: usize,

    pub static fn init(
        ring_buf: *[]CallSignature,
        max_consecutive_repeats: usize,
        max_ping_pong_cycles: usize,
    ): LoopGuard? {
        if (
            max_consecutive_repeats < 2 ||
            max_ping_pong_cycles < 2 ||
            ring_buf.len < max_consecutive_repeats ||
            ring_buf.len < max_ping_pong_cycles * 2
        ) {
            return null;
        }
        return LoopGuard {
            ring: ring_buf,
            write_pos: 0,
            count: 0,
            max_consecutive_repeats: max_consecutive_repeats,
            max_ping_pong_cycles: max_ping_pong_cycles,
        };
    }

    pub fn reset(*_) {
        _.write_pos = 0;
        _.count = 0;
    }

    fn recentAt(ago: usize): CallSignature {
        const cap = _.ring.len;
        const idx = (_.write_pos + cap - 1 - ago) % cap;
        return _.ring[idx];
    }

    pub fn recordAndCheck(*_, sig: CallSignature): LoopAction {
        _.ring[_.write_pos] = sig;
        _.write_pos = (_.write_pos + 1) % _.ring.len;
        if (_.count < _.ring.len) {
            _.count += 1;
        }

        if (_.count >= _.max_consecutive_repeats) {
            let all_same: bool = true;
            let k: usize = 1;
            while (k < _.max_consecutive_repeats) {
                if (!_.recentAt(k).eql(sig)) {
                    all_same = false;
                    break;
                }
                k += 1;
            }
            if (all_same) {
                return LoopAction.RepeatLoop;
            }
        }

        const pp_len = _.max_ping_pong_cycles * 2;
        if (_.count >= pp_len) {
            const sig_b = _.recentAt(0);
            const sig_a = _.recentAt(1);
            if (!sig_a.eql(sig_b)) {
                let is_pp: bool = true;
                let k: usize = 2;
                while (k < pp_len) {
                    const expected = if ((k & 1) == 0) sig_b else sig_a;
                    if (!_.recentAt(k).eql(expected)) {
                        is_pp = false;
                        break;
                    }
                    k += 1;
                }
                if (is_pp) {
                    return LoopAction.PingPongLoop;
                }
            }
        }

        return LoopAction.Allow;
    }
}
