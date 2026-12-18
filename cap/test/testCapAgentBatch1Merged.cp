// Comprehensive verification suite for Phase 2B — Batch 1 merged features across:
//   1. @agent/guardrail    (jsonGuard: inspectJsonPayloadDepth, ControlCharAnomaly, GuardRule, evaluateGuardrails)
//   2. @agent/handoff      (fanOut: FanOutAggregator; borda: resolveConsensus, resolveBordaRanking)
//   3. @agent/billing      (budgetTree: AgentBudgetTree, computeCacheSavingsMicroUsd, CostLedger, TopSpender, topSpenders)
//   4. @agent/rateShield   (toolGovernor: AgentToolGovernor, dedupe, circuit breaker, LoopGuard)
//   5. @agent/toolCache    (sideEffect: ToolSideEffectMode, isSideEffectCacheable)
//   6. @agent/skillSandbox (envFilter: isSensitiveEnvKey, filterEnvIndices; toolPolicy: ToolSandboxPolicy, matchScopePattern; skillMatcher: SkillRegistry, matchTopK, skillTagHash, tryAcquire/release)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    GuardAction,
    GuardReason,
    GuardRule,
    GuardVerdict,
    GuardConfig,
    JsonDepthReport,
    findControlCharAnomaly,
    inspectJsonPayloadDepth,
    evaluateGuardrails,
} from "@agent/guardrail";

import {
    FanOutTaskState,
    FanOutStatus,
    FanOutSlot,
    FanOutSummary,
    FanOutAggregator,
    AgentVote,
    VoteConsensusStatus,
    ConsensusResult,
    BordaResult,
    resolveConsensus,
    resolveBordaRanking,
} from "@agent/handoff";

import {
    BUDGET_TREE_MAX_NODES,
    BUDGET_TREE_NO_PARENT,
    BudgetNodeState,
    BudgetAllocationMode,
    BudgetExceededDimension,
    BudgetTreeStatus,
    BudgetTreeLimits,
    BudgetNode,
    AgentBudgetTree,
    ModelRateCard,
    UsageEvent,
    TopSpender,
    computeUsageCostMicroUsd,
    computeCacheSavingsMicroUsd,
    topSpenders,
    CostLedger,
} from "@agent/billing";

import {
    ToolBreakerState,
    ToolGovDecisionKind,
    ToolReleaseStatus,
    ToolGovPolicy,
    ToolLeaseHandle,
    AgentToolGovernor,
    LoopAction,
    CallSignature,
    LoopGuard,
} from "@agent/rateShield";

import {
    ToolSideEffectMode,
    isSideEffectCacheable,
} from "@agent/toolCache";

import {
    isSensitiveEnvKey,
    filterEnvIndices,
    CapabilityKind,
    RiskTier,
    PolicyAction,
    SandboxRequest,
    SandboxAuditStats,
    matchScopePattern,
    ToolSandboxPolicy,
    SKILL_NO_DEP,
    SkillStatus,
    SkillDescriptor,
    SkillQuery,
    SkillMatch,
    skillTagHash,
    SkillRegistry,
} from "@agent/skillSandbox";

// ============================================================================
// 1. @agent/guardrail — JSON Depth, ControlCharAnomaly & GuardRule Engine
// ============================================================================

test("1. @agent/guardrail — inspectJsonPayloadDepth, ControlCharAnomaly & evaluateGuardrails", () => {
    // Valid nested JSON with escaped quotes & braces inside strings
    const ok_json = "{\"a\": [1, {\"b\": \"hello {{{ \\\"world\\\"\"}]}";
    const rep = inspectJsonPayloadDepth(ok_json, 8);
    expect(rep.valid_balance);
    expect_eq(rep.max_depth, 3);
    expect_eq(rep.string_count, 3);

    // Exceeds max_allowed_depth -> short-circuit invalid
    const deep_json = "[[[[[1]]]]]";
    const deep_rep = inspectJsonPayloadDepth(deep_json, 3);
    expect(!deep_rep.valid_balance);
    expect_eq(deep_rep.max_depth, 4);

    // Control char anomaly check
    expect(findControlCharAnomaly("clean\ttext\r\n") == null);
    const bad_ctrl: [5]u8 = [ 'a', 'b', 0x07, 'c', 'd' ];
    const ctrl_off = findControlCharAnomaly(bad_ctrl[0..]);
    expect(ctrl_off != null);
    expect_eq(ctrl_off ?? 99, 2);

    // evaluateGuardrails: ControlCharAnomaly -> Block
    const rules: [2]GuardRule = .{
        GuardRule {
            id: 10,
            pattern: "drop table",
            case_insensitive: true,
            action: GuardAction.Block,
            weight: 90,
        },
        GuardRule {
            id: 20,
            pattern: "sudo",
            case_insensitive: true,
            action: GuardAction.Warn,
            weight: 35,
        },
    };
    const cfg = GuardConfig.default();

    const v_ctrl = evaluateGuardrails(bad_ctrl[0..], rules[0..], cfg);
    expect_eq(v_ctrl.action, GuardAction.Block);
    expect_eq(v_ctrl.reason, GuardReason.ControlCharAnomaly);
    expect_eq(v_ctrl.match_offset, 2);

    // NestingTooDeep
    let tight_cfg = GuardConfig.default();
    tight_cfg.max_json_depth = 2;
    const v_deep = evaluateGuardrails("{\"a\":{\"b\":{\"c\":1}}}", rules[0..], tight_cfg);
    expect_eq(v_deep.action, GuardAction.Block);
    expect_eq(v_deep.reason, GuardReason.NestingTooDeep);

    // Custom rule Block & Warn & Allow
    const v_block = evaluateGuardrails("Please DROP TABLE users", rules[0..], cfg);
    expect_eq(v_block.action, GuardAction.Block);
    expect_eq(v_block.reason, GuardReason.RuleBlocked);
    expect_eq(v_block.matched_rule_id, 10);

    const v_warn = evaluateGuardrails("run sudo ls", rules[0..], cfg);
    expect_eq(v_warn.action, GuardAction.Warn);
    expect_eq(v_warn.matched_rule_id, 20);
    expect_eq(v_warn.risk_score, 35);

    const v_ok = evaluateGuardrails("normal benign query", rules[0..], cfg);
    expect_eq(v_ok.action, GuardAction.Allow);
    expect_eq(v_ok.reason, GuardReason.None);
});

// ============================================================================
// 2. @agent/handoff — FanOutAggregator, resolveConsensus & resolveBordaRanking
// ============================================================================

test("2. @agent/handoff — FanOutAggregator quorum & score-ranked collection", () => {
    let slots: [4]FanOutSlot = [FanOutSlot{}; 4];
    let slots_s: []FanOutSlot = slots[0..];
    let agg = FanOutAggregator.init(slots_s, 2) ?? unreachable;

    expect(agg.submit(101, 1));
    expect(agg.submit(102, 2));
    expect(agg.submit(103, 3));
    expect(!agg.submit(101, 4)); // duplicate rejected

    expect_eq(agg.status(), FanOutStatus.InProgress);
    expect(!agg.isQuorumReady());

    expect(agg.recordFailure(102, "timeout", 1000));
    expect_eq(agg.status(), FanOutStatus.InProgress);

    expect(agg.recordSuccess(101, 0.75, "res-a", 1100));
    expect(!agg.isQuorumReady());
    expect(agg.recordSuccess(103, 0.92, "res-b", 1200));
    expect(agg.isQuorumReady());
    expect_eq(agg.status(), FanOutStatus.QuorumReached);

    const sum = agg.summary();
    expect_eq(sum.submitted, 3);
    expect_eq(sum.succeeded, 2);
    expect_eq(sum.failed, 1);
    expect_eq(sum.pending, 0);

    let out: [4]FanOutSlot = [FanOutSlot{}; 4];
    let out_s: []FanOutSlot = out[0..];
    const n = agg.collectSucceeded(out_s);
    expect_eq(n, 2);
    expect_eq(out[0].task_id, 103); // higher score first
    expect_eq(out[1].task_id, 101);
});

test("3. @agent/handoff — resolveConsensus & resolveBordaRanking", () => {
    const votes: [3]AgentVote = .{
        AgentVote { answer_hash: 0xAAA, answer_index: 0, confidence: 0.9, agent_weight: 1.0 },
        AgentVote { answer_hash: 0xBBB, answer_index: 1, confidence: 0.4, agent_weight: 1.0 },
        AgentVote { answer_hash: 0xAAA, answer_index: 2, confidence: 0.8, agent_weight: 1.0 },
    };
    let h_buf: [4]u64 = [0; 4];
    let w_buf: [4]f64 = [0.0; 4];
    let idx_buf: [4]usize = [0; 4];
    let h_s: []u64 = h_buf[0..];
    let w_s: []f64 = w_buf[0..];
    let idx_s: []usize = idx_buf[0..];

    const res = resolveConsensus(votes[0..], 0.6, true, h_s, w_s, idx_s) ?? unreachable;
    expect_eq(res.status, VoteConsensusStatus.Reached);
    expect_eq(res.winner_hash, 0xAAA);
    expect_eq(res.unique_answers, 2);
    expect(res.agreement_ratio > 0.8);
    expect(res.disagreement_entropy > 0.0);

    // Weighted Borda ranking (3 voters, 3 candidates)
    const rankings: [9]usize = [
        1, 0, 2, // voter 0: cand 1 > 0 > 2
        1, 2, 0, // voter 1: cand 1 > 2 > 0
        0, 1, 2, // voter 2: cand 0 > 1 > 2
    ];
    const weights: [3]f64 = [ 1.0, 2.0, 1.0 ];
    let pts: [3]f64 = [0.0; 3];
    let pts_s: []f64 = pts[0..];

    const borda = resolveBordaRanking(rankings[0..], 3, 3, weights[0..], pts_s) ?? unreachable;
    expect_eq(borda.winner_candidate, 1);
    expect(!borda.is_tie);
    expect(borda.winner_points > 6.9 && borda.winner_points < 7.1); // 2*1 + 2*2 + 1*1 = 7.0
});

// ============================================================================
// 3. @agent/billing — AgentBudgetTree, computeCacheSavingsMicroUsd & TopSpender
// ============================================================================

test("4. @agent/billing — AgentBudgetTree delegation, bubbling, stop-loss & reclamation", () => {
    let tree = AgentBudgetTree.init(BudgetTreeLimits {
        max_tokens: 10_000,
        max_cost_micro_usd: 50_000,
        max_wall_ms: 60_000,
    });

    // Spawn hard-reserved child (4000 tokens)
    const c1 = tree.spawnChildBudget(
        0,
        BudgetTreeLimits { max_tokens: 4_000, max_cost_micro_usd: 20_000, max_wall_ms: 20_000 },
        BudgetAllocationMode.hard_reserved,
    );
    expect_eq(c1.status, BudgetTreeStatus.ok);
    expect_eq(c1.child_id, 1);

    // Parent remaining tokens should now be 6000
    const root0: BudgetNode = tree.getNode(0) ?? unreachable;
    expect_eq(root0.remainingTokens() ?? 0, 6_000);

    // Record spend on child 1 (1500 tokens)
    const sp1 = tree.recordSpend(1, 1_500, 5_000, 1_000);
    expect_eq(sp1.status, BudgetTreeStatus.ok);
    expect_eq(sp1.node_subtree_tokens, 1_500);

    // Exceeding child 1's remaining 2500 tokens triggers stop-loss on node 1
    const sp_fail = tree.recordSpend(1, 3_000, 1_000, 100);
    expect_eq(sp_fail.status, BudgetTreeStatus.exceeded_tokens);
    expect_eq(sp_fail.exceeded_dim, BudgetExceededDimension.tokens);
    expect_eq(sp_fail.triggered_node_id, 1);

    // Close child 1 and reclaim unused 2500 reserved tokens back to root
    expect_eq(tree.closeNodeAndReleaseUnused(1), BudgetTreeStatus.ok);
    const root1 = tree.getNode(0) ?? unreachable;
    expect_eq(root1.remainingTokens() ?? 0, 8_500);

    // Spawn shared_pool subtree and test iterative cancelSubtree
    const c2 = tree.spawnChildBudget(
        0,
        BudgetTreeLimits { max_tokens: 5_000, max_cost_micro_usd: 25_000, max_wall_ms: 20_000 },
        BudgetAllocationMode.shared_pool,
    );
    expect_eq(c2.status, BudgetTreeStatus.ok);
    const gc = tree.spawnChildBudget(
        c2.child_id,
        BudgetTreeLimits { max_tokens: 2_000, max_cost_micro_usd: 10_000, max_wall_ms: 10_000 },
        BudgetAllocationMode.shared_pool,
    );
    expect_eq(gc.status, BudgetTreeStatus.ok);

    const cancelled = tree.cancelSubtree(c2.child_id);
    expect_eq(cancelled, 2);
    const st = tree.stats();
    expect_eq(st.cancelled_nodes, 2);
    expect_eq(st.closed_nodes, 1);
    expect_eq(st.active_nodes, 1);
});

test("5. @agent/billing — computeCacheSavingsMicroUsd & CostLedger topSpenders", () => {
    const rate = ModelRateCard {
        model_id: 1,
        input_per_mtok_micro: 3_000_000,     // $3.00 / 1M
        output_per_mtok_micro: 15_000_000,   // $15.00 / 1M
        cache_read_per_mtok_micro: 300_000,  // $0.30 / 1M (90% discount)
        cache_write_per_mtok_micro: 3_750_000,
    };

    // 100k cached read tokens saves 100k * (3.00 - 0.30) / 1M = 270,000 micro-USD ($0.27)
    const savings = computeCacheSavingsMicroUsd(rate, 100_000);
    expect_eq(savings, 270_000);

    let rates: [4]ModelRateCard = [ModelRateCard{}; 4];
    let events: [8]UsageEvent = [UsageEvent{}; 8];
    let rates_s: []ModelRateCard = rates[0..];
    let events_s: []UsageEvent = events[0..];
    let ledger = CostLedger.init(rates_s, events_s);
    expect(ledger.registerRate(rate));

    expect(ledger.recordUsage(UsageEvent { agent_id: 1, parent_agent_id: 0, model_id: 1, input_tokens: 10_000, output_tokens: 1_000, cache_read_tokens: 50_000 }));
    expect(ledger.recordUsage(UsageEvent { agent_id: 2, parent_agent_id: 1, model_id: 1, input_tokens: 200_000, output_tokens: 20_000 }));
    expect(ledger.recordUsage(UsageEvent { agent_id: 3, parent_agent_id: 1, model_id: 1, input_tokens: 50_000, output_tokens: 5_000 }));

    const top1 = ledger.topSpendingAgent() ?? unreachable;
    expect_eq(top1.agent_id, 2);

    let out: [3]TopSpender = [TopSpender{}; 3];
    let out_s: []TopSpender = out[0..];
    const k = ledger.topSpenders(out_s, 2);
    expect_eq(k, 2);
    expect_eq(out[0].agent_id, 2);
    expect_eq(out[1].agent_id, 3);

    // Standalone topSpenders helper
    let out2: [2]TopSpender = [TopSpender{}; 2];
    let out2_s: []TopSpender = out2[0..];
    const k2 = topSpenders(out[0..2], out2_s, 1);
    expect_eq(k2, 1);
    expect_eq(out2[0].agent_id, 2);
});

// ============================================================================
// 4. @agent/rateShield — AgentToolGovernor & LoopGuard
// ============================================================================

test("6. @agent/rateShield — AgentToolGovernor dedupe, concurrency, breaker & LoopGuard", () => {
    let gov = AgentToolGovernor.init();
    let pol = ToolGovPolicy.defaults(7);
    pol.max_concurrency = 1;
    pol.dedupe_window_ms = 2_000;
    pol.failure_trip_threshold = 2;
    pol.cooldown_ms = 5_000;
    expect(gov.registerTool(pol));

    // Acquire call 1
    const d1 = gov.acquireToolCall(7, 0x1111, 100, 1_000);
    expect_eq(d1.kind, ToolGovDecisionKind.allowed);
    expect(d1.lease.isValid());
    expect(gov.isDuplicateInWindow(7, 0x1111, 1_500));

    // Duplicate call within dedupe window rejected
    const d_dup = gov.acquireToolCall(7, 0x1111, 100, 1_500);
    expect_eq(d_dup.kind, ToolGovDecisionKind.reject_duplicate_call);

    // Concurrency limit reached for distinct args while d1 active
    const d_conc = gov.acquireToolCall(7, 0x2222, 100, 1_600);
    expect_eq(d_conc.kind, ToolGovDecisionKind.reject_concurrency_limit);

    // Fail twice to trip circuit breaker -> open
    expect_eq(gov.releaseToolCall(d1.lease, false, 120, 1_700), ToolReleaseStatus.ok);
    const d2 = gov.acquireToolCall(7, 0x2222, 100, 1_800);
    expect_eq(d2.kind, ToolGovDecisionKind.allowed);
    expect_eq(gov.releaseToolCall(d2.lease, false, 120, 1_900), ToolReleaseStatus.ok);

    // Breaker is now open
    const d_open = gov.acquireToolCall(7, 0x3333, 100, 2_000);
    expect_eq(d_open.kind, ToolGovDecisionKind.reject_circuit_open);
    expect_eq(d_open.breaker_state, ToolBreakerState.open);

    // After cooldown -> half_open probe succeeds -> closed
    const d_probe = gov.acquireToolCall(7, 0x3333, 100, 7_000);
    expect_eq(d_probe.kind, ToolGovDecisionKind.allowed);
    expect(d_probe.lease.is_probe);
    expect_eq(gov.releaseToolCall(d_probe.lease, true, 90, 7_100), ToolReleaseStatus.ok);
    const snap = gov.getToolSnapshot(7, 7_200) ?? unreachable;
    expect_eq(snap.breaker_state, ToolBreakerState.closed);

    // LoopGuard repeat & ping-pong detection
    let ring: [6]CallSignature = [CallSignature{}; 6];
    let ring_s: []CallSignature = ring[0..];
    let lg = LoopGuard.init(ring_s, 3, 2) ?? unreachable;
    const sig_a = CallSignature.fromBytes("search", "{\"q\":\"x\"}");
    const sig_b = CallSignature.fromBytes("fetch", "{\"u\":\"y\"}");

    expect_eq(lg.recordAndCheck(sig_a), LoopAction.Allow);
    expect_eq(lg.recordAndCheck(sig_a), LoopAction.Allow);
    expect_eq(lg.recordAndCheck(sig_a), LoopAction.RepeatLoop);

    lg.reset();
    expect_eq(lg.recordAndCheck(sig_a), LoopAction.Allow);
    expect_eq(lg.recordAndCheck(sig_b), LoopAction.Allow);
    expect_eq(lg.recordAndCheck(sig_a), LoopAction.Allow);
    expect_eq(lg.recordAndCheck(sig_b), LoopAction.PingPongLoop);
});

// ============================================================================
// 5. @agent/toolCache — ToolSideEffectMode & isSideEffectCacheable
// ============================================================================

test("7. @agent/toolCache — ToolSideEffectMode & isSideEffectCacheable", () => {
    expect(isSideEffectCacheable(ToolSideEffectMode.PureReadOnly));
    expect(isSideEffectCacheable(ToolSideEffectMode.IdempotentWrite));
    expect(!isSideEffectCacheable(ToolSideEffectMode.NonIdempotentBypass));
    expect(std.mem.eql(u8, ToolSideEffectMode.PureReadOnly.toStr(), "PureReadOnly"));
    expect(std.mem.eql(u8, ToolSideEffectMode.NonIdempotentBypass.toStr(), "NonIdempotentBypass"));
});

// ============================================================================
// 6. @agent/skillSandbox — envFilter, ToolSandboxPolicy & SkillRegistry
// ============================================================================

test("8. @agent/skillSandbox — envFilter, ToolSandboxPolicy & SkillRegistry matchTopK", () => {
    // envFilter
    expect(isSensitiveEnvKey("OPENAI_API_KEY"));
    expect(isSensitiveEnvKey("aws_secret_access_key"));
    expect(isSensitiveEnvKey("GITHUB_TOKEN"));
    expect(!isSensitiveEnvKey("PATH"));
    expect(!isSensitiveEnvKey("LANG"));

    const env_keys: [4]string = [ "PATH", "OPENAI_API_KEY", "HOME", "DB_PASSWORD" ];
    const allow_list: [3]string = [ "PATH", "OPENAI_API_KEY", "HOME" ];
    let out_idx: [4]usize = [0; 4];
    let out_idx_s: []usize = out_idx[0..];
    const kept = filterEnvIndices(env_keys[0..], allow_list[0..], true, out_idx_s);
    expect_eq(kept, 2);
    expect_eq(out_idx[0], 0); // PATH
    expect_eq(out_idx[1], 2); // HOME

    // ToolSandboxPolicy + matchScopePattern
    expect(matchScopePattern("*.example.com", "API.EXAMPLE.COM", CapabilityKind.net_egress));
    expect(matchScopePattern("/workspace/*", "/workspace/src/app.cp", CapabilityKind.fs_read));
    expect(!matchScopePattern("/workspace/*", "/etc/passwd", CapabilityKind.fs_read));

    let pol = ToolSandboxPolicy.init();
    expect(pol.set_allowed_root("/workspace"));
    expect(pol.add_rule("allow_ws", CapabilityKind.fs_read, "/workspace/*", RiskTier.low, PolicyAction.allow, 2, 10) != null);
    expect(pol.add_rule("deny_env", CapabilityKind.fs_read, "/workspace/.env", RiskTier.critical, PolicyAction.deny, 0, 5) != null);

    // Allowed read within quota
    const r1 = pol.evaluate(SandboxRequest { tool_name: "read", capability: CapabilityKind.fs_read, target: "/workspace/main.cp" });
    expect_eq(r1.action, PolicyAction.allow);
    expect_eq(r1.remaining_quota, 1);

    // Explicit deny overrides allow even with lower priority
    const r_deny = pol.evaluate(SandboxRequest { tool_name: "read", capability: CapabilityKind.fs_read, target: "/workspace/.env" });
    expect_eq(r_deny.action, PolicyAction.deny);
    expect(r_deny.matched);

    // Path traversal blocked
    const r_trav = pol.evaluate(SandboxRequest { tool_name: "read", capability: CapabilityKind.fs_read, target: "/workspace/../etc/passwd" });
    expect_eq(r_trav.action, PolicyAction.deny);
    expect(r_trav.path_violation);

    // Exhaust quota -> quota_exceeded -> reset_session_quotas restores it
    const r2 = pol.evaluate(SandboxRequest { tool_name: "read", capability: CapabilityKind.fs_read, target: "/workspace/a.cp" });
    expect_eq(r2.action, PolicyAction.allow);
    const r3 = pol.evaluate(SandboxRequest { tool_name: "read", capability: CapabilityKind.fs_read, target: "/workspace/b.cp" });
    expect_eq(r3.action, PolicyAction.deny);
    expect(r3.quota_exceeded);

    pol.reset_session_quotas();
    const r4 = pol.evaluate(SandboxRequest { tool_name: "read", capability: CapabilityKind.fs_read, target: "/workspace/b.cp" });
    expect_eq(r4.action, PolicyAction.allow);

    const ast: SandboxAuditStats = pol.stats();
    expect_eq(ast.total_checks, 6);
    expect_eq(ast.path_violations, 1);
    expect_eq(ast.quota_exceeded, 1);

    // SkillRegistry + matchTopK + skillTagHash + tryAcquire/release
    expect_eq(skillTagHash("Search"), skillTagHash("search"));
    expect(skillTagHash("search") != 0);

    let s_slots: [4]SkillDescriptor = [SkillDescriptor{}; 4];
    let s_slots_s: []SkillDescriptor = s_slots[0..];
    let reg = SkillRegistry.init(s_slots_s);

    const tag_search = skillTagHash("search");
    expect(reg.register(SkillDescriptor {
        id: 1,
        name: "fast-search",
        capability_mask: 0b011,
        priority: 10,
        cost_units: 5,
        max_concurrency: 1,
        tag_hash_0: tag_search,
    }) != null);
    expect(reg.register(SkillDescriptor {
        id: 2,
        name: "deep-search",
        capability_mask: 0b111,
        priority: 5,
        cost_units: 10,
        max_concurrency: 2,
        tag_hash_0: tag_search,
    }) != null);

    let matches: [4]SkillMatch = [SkillMatch{}; 4];
    let matches_s: []SkillMatch = matches[0..];
    const m_cnt = reg.matchTopK(
        SkillQuery {
            required_caps: 0b011,
            preferred_caps: 0b100,
            required_tag_hash: tag_search,
        },
        matches_s,
        2,
    );
    expect_eq(m_cnt, 2);
    expect_eq(matches[0].skill_id, 2); // preferred cap hit (+1000) beats priority
    expect_eq(matches[1].skill_id, 1);

    // Concurrency tryAcquire / release
    expect(reg.tryAcquire(1));
    expect(!reg.tryAcquire(1)); // max_concurrency == 1
    expect(reg.release(1));
    expect(!reg.release(1)); // in_flight == 0
});
