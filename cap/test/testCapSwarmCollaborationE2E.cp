// Multi-Agent Swarm Collaboration Full-Stack Zero-Leak E2E Test (Batch 111a)
//
// Exercises 7 pure-CP, zero-FFI packages in a unified multi-agent coding swarm
// collaboration pipeline under a single `std.heap.DebugAllocator(.{})` per scenario
// with strict 0-bytes-leaked verification:
//   1. @cap/agent-handoff-bus    — Multi-tenant capability directory & load-aware router,
//                                  cycle-safe handoff bus (`HandoffCycleDetected` /
//                                  `MaxHopsExceeded`), lease timeout reclamation,
//                                  optimistic-CAS shared blackboard (`VersionConflict`),
//                                  weighted `SuperMajority`/`Unanimous` consensus voting,
//                                  deadlock early-stop & RFC 8878 Zstd ("HNB1") archive
//   2. @cap/harness-orchestrator — Multi-tenant DAG orchestration (`plan -> code_patch ->
//                                  security_review`), Critique/Verify & "HRN1" Zstd archive
//   3. @cap/agent-approval-gate  — Wildcard policy routing, M-of-N approval & one-time
//                                  execution grant verification (`apg_grant_*`) & "APG1" archive
//   4. @cap/code-workspace       — Tenant PathJail traversal defense & atomic SEARCH/REPLACE
//                                  patch application
//   5. @cap/agent-session-replay — Deterministic FlightRecorder trajectory & hash-chain verify
//   6. @cap/agent-audit-trail    — Tamper-evident SHA-256 audit hash chain, secret redaction
//                                  & "AUD1" Zstd archive
//   7. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Multi-Agent Coding Swarm (`Planner -> Coder -> Reviewer -> SecurityAuditor`):
//      HandoffBusHub capability-based routing + HarnessOrchestrator DAG + Blackboard CAS
//      shared design & patch (`VersionConflict` conflict guard + retry) + Weighted
//      `SuperMajority` consensus (`SecurityAuditor` weight=2 casts decisive vote) ->
//      ApprovalGateHub execution grant -> CodeWorkspace PathJail patch + FlightRecorder
//   2. Swarm Safety Guardrails:
//      Cycle detection (`A -> B -> A` -> `HandoffCycleDetected`) + `MaxHopsExceeded`
//      enforcement + lease timeout reclamation (`reclaimExpiredHandoffs` frees inflight slot)
//      + consensus deadlock early-stop (`Deadlocked`) + AuditTrailHub SHA-256 tamper-evident
//      audit trail & secret auto-redaction
//   3. Multi-Tenant Hibernation & Lossless Cold Restore:
//      Export "HNB1" + "HRN1" + "APG1" + "AUD1" Zstd archives -> TieredMemoryPool ("AMS1")
//      cold frames -> Cross-tenant isolation (`TenantMismatch`) & single-bit tamper detection
//      (`ChecksumMismatch`) -> Brand-new instance cold restore verifying capability directory,
//      inflight handoffs, blackboard version, consensus votes, DAG progress, approval ticket,
//      and SHA-256 audit chain 100% lossless consistency (0 bytes leaked)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    HNB_MAGIC,
    HNB_HEADER_SIZE,
    HandoffBusError,
    AgentStatus,
    HandoffStatus,
    HandoffPriority,
    BlackboardOp,
    ConsensusPolicy,
    ConsensusStatus,
    AgentRegistrationInput,
    HandoffRequestInput,
    EscalateHandoffInput,
    BlackboardPutInput,
    ConsensusRoundInput,
    ConsensusVoteInput,
    HandoffBusHub,
    computePayloadHash as computeHnbPayloadHash,
    inspectArchiveHeader as inspectHnbArchiveHeader,
} from "@cap/agent-handoff-bus";

import {
    HRN_MAGIC,
    HRN_HEADER_SIZE,
    HarnessError,
    RunStatus,
    NodeStatus,
    CritiqueDecision,
    RunBudget,
    UsageDelta,
    TaskNodeSpec,
    HarnessOrchestrator,
    inspectCheckpointHeader as inspectHrnCheckpointHeader,
} from "@cap/harness-orchestrator";

import {
    APG_MAGIC,
    APG_HEADER_SIZE,
    ApprovalGateError,
    PolicyDecision,
    RiskTier,
    TicketStatus,
    PolicyRuleInput,
    ActionEvaluationInput,
    ApprovalRequestInput,
    ConsumeGrantInput,
    ApprovalGateHub,
    computePayloadHash as computeApgPayloadHash,
    inspectArchiveHeader as inspectApgArchiveHeader,
} from "@cap/agent-approval-gate";

import {
    WorkspaceError,
    TenantQuota,
    CodeWorkspaceHub,
} from "@cap/code-workspace";

import {
    FlightRecorder,
} from "@cap/agent-session-replay";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditCategory,
    AuditEventInput,
    AuditArchive,
    AuditTrailHub,
    hashEql,
    inspectArchiveHeader as inspectAudArchiveHeader,
} from "@cap/agent-audit-trail";

import {
    AMS_MAGIC,
    MemorySyncError,
    MemoryTier,
    EntryPriority,
    PoolConfig,
    ColdFrameBatch,
    TieredMemoryPool,
    inspectColdFrameHeader,
} from "@cap/agent-memory-sync";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

// ============================================================================
// Scenario 1:
// Multi-Agent Coding Swarm (`Planner -> Coder -> Reviewer -> SecurityAuditor`)
// HandoffBusHub capability routing + HarnessOrchestrator DAG + Blackboard CAS
// (VersionConflict + retry) + SuperMajority weighted voting (SecurityAuditor
// weight=2 decisive vote) -> ApprovalGateHub grant -> CodeWorkspace PathJail
// patch + FlightRecorder trajectory verification
// ============================================================================
test("Scenario 1: Coding Swarm Capability Handoff -> Blackboard CAS -> SuperMajority Consensus -> Approval Grant -> Workspace Patch & FlightRecorder", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-capcode-swarm";
        const run_id = "run-swarm-auth-hardening";
        const session_id = "sess-swarm-111a-01";
        const t0_i64: i64 = 1_790_000_000_000;
        const t0_u64: u64 = 1_790_000_000_000;

        let bus = HandoffBusHub.init(alloc);
        defer bus.deinit();

        let orch = HarnessOrchestrator.init(alloc);
        defer orch.deinit();

        let gate = ApprovalGateHub.init(alloc);
        defer gate.deinit();

        let workspace = CodeWorkspaceHub.initWithQuota(alloc, TenantQuota {
            max_files: 64,
            max_total_bytes: 256 * 1024,
            max_file_bytes: 64 * 1024,
            zstd_level: 3,
        });
        defer workspace.deinit();

        let recorder = FlightRecorder.init(alloc);
        defer recorder.deinit();

        // 1. Seed isolated workspace target file
        const initial_auth_src =
            "pub const SESSION_TTL_SEC: u64 = 86400;\n" ++
            "pub const ENFORCE_CONSTANT_TIME_MAC: bool = false;\n";
        * = workspace.writeFile(tenant, "src/auth/token_guard.cp", initial_auth_src, t0_i64)?;
        workspace.markTenantClean(tenant)?;

        // 2. Start FlightRecorder session
        recorder.startSession(tenant, session_id, t0_u64)?;
        const user_seq = recorder.recordUserInput(
            tenant,
            session_id,
            t0_u64 + 10,
            "Swarm task: harden token_guard.cp with constant-time MAC & shorter TTL",
        )?;

        // 3. Register 4-role coding swarm in HandoffBusHub
        // Total review weight = Planner(1) + Coder(1) + Reviewer(1) + SecurityAuditor(2) = 5
        // SuperMajority (>= 2/3 of 5) => 3 * w >= 10 => w >= 4
        bus.registerAgent(tenant, AgentRegistrationInput {
            agent_id: "agent-planner",
            role: "Planner",
            capabilities: &.{ "plan", "consensus_review" },
            weight: 1,
            max_inflight: 4,
            now_ms: t0_i64 + 20,
        })?;
        bus.registerAgent(tenant, AgentRegistrationInput {
            agent_id: "agent-coder",
            role: "Coder",
            capabilities: &.{ "code", "consensus_review" },
            weight: 1,
            max_inflight: 4,
            now_ms: t0_i64 + 20,
        })?;
        bus.registerAgent(tenant, AgentRegistrationInput {
            agent_id: "agent-reviewer",
            role: "Reviewer",
            capabilities: &.{ "review", "consensus_review" },
            weight: 1,
            max_inflight: 4,
            now_ms: t0_i64 + 20,
        })?;
        bus.registerAgent(tenant, AgentRegistrationInput {
            agent_id: "agent-security-auditor",
            role: "SecurityAuditor",
            capabilities: &.{ "security", "consensus_review" },
            weight: 2,
            max_inflight: 4,
            now_ms: t0_i64 + 20,
        })?;

        // 4. Create HarnessOrchestrator DAG: plan -> code_patch -> security_review
        orch.createRun(
            tenant,
            run_id,
            "Harden src/auth/token_guard.cp via 4-agent coding swarm",
            RunBudget {
                max_steps: 16,
                max_tokens: 120_000,
                max_cost_micros: 2_000_000,
            },
            t0_i64 + 30,
        )?;
        const dep_plan: [1][]const u8 = ["plan"];
        const dep_code: [1][]const u8 = ["code_patch"];
        orch.addNode(tenant, run_id, TaskNodeSpec {
            node_id: "plan",
            role: "Planner",
            prompt: "Draft security hardening plan on shared blackboard",
        }, t0_i64 + 31)?;
        orch.addNode(tenant, run_id, TaskNodeSpec {
            node_id: "code_patch",
            role: "Coder",
            prompt: "Author SEARCH/REPLACE patch for src/auth/token_guard.cp",
            deps: &dep_plan,
        }, t0_i64 + 32)?;
        orch.addNode(tenant, run_id, TaskNodeSpec {
            node_id: "security_review",
            role: "SecurityAuditor",
            prompt: "Run weighted SuperMajority consensus and verify patch safety",
            deps: &dep_code,
        }, t0_i64 + 33)?;

        // 5. Planner executes DAG `plan` node, writes v1 design to Blackboard CAS, hands off by capability "code"
        {
            let ready = orch.claimReadyTasks(alloc, tenant, run_id, 4, t0_i64 + 40)?;
            defer ready.deinit(alloc);
            expect_eq(ready.len(), 1 as usize);
            expect(std.mem.eql(u8, ready.tasks.items[0].node_id, "plan"));

            const bb_v1 = bus.putBlackboard(tenant, BlackboardPutInput {
                namespace: "swarm-sprint-111a",
                key: "design_and_patch",
                value: "v1-plan: reduce SESSION_TTL_SEC to 3600 and enable constant-time MAC",
                author_agent_id: "agent-planner",
                expected_version: 0,
                now_ms: t0_i64 + 50,
            })?;
            expect_eq(bb_v1.version, 1 as u64);
            expect_eq(bb_v1.value_hash, computeHnbPayloadHash("v1-plan: reduce SESSION_TTL_SEC to 3600 and enable constant-time MAC"));

            orch.submitOutput(
                tenant,
                run_id,
                "plan",
                "Published v1 design to blackboard",
                UsageDelta { steps: 1, tokens: 1_200, cost_micros: 15_000 },
                t0_i64 + 60,
            )?;
            const plan_st = orch.submitCritique(
                tenant,
                run_id,
                "plan",
                .Approve,
                "Design clear and minimal",
                9_600,
                UsageDelta { steps: 1, tokens: 400, cost_micros: 5_000 },
                t0_i64 + 65,
            )?;
            expect(plan_st == NodeStatus.Verified);
        }

        // Handoff 1: Planner -> capability "code" (routes to agent-coder)
        let h_plan_code = bus.handoff(tenant, HandoffRequestInput {
            handoff_id: "hnd-plan-to-code",
            correlation_id: "corr-swarm-111a",
            from_agent_id: "agent-planner",
            target_capability: "code",
            priority: .High,
            max_hops: 6,
            lease_ttl_ms: 60_000,
            context_summary: "Implement token_guard.cp hardening per blackboard v1",
            payload_json: "{\"blackboard_key\":\"design_and_patch\",\"version\":1}",
            now_ms: t0_i64 + 70,
        }, alloc)?;
        defer h_plan_code.deinit();
        expect(std.mem.eql(u8, h_plan_code.to_agent_id, "agent-coder"));
        expect_eq(h_plan_code.hop_count, 1 as u16);

        bus.acceptHandoff(tenant, "hnd-plan-to-code", "agent-coder", t0_i64 + 75, 60_000)?;

        // 6. Coder tests Blackboard CAS concurrency guard: stale expected_version=0 MUST fail with VersionConflict
        const candidate_patch_payload =
            "SEARCH:pub const SESSION_TTL_SEC: u64 = 86400;\n" ++
            "pub const ENFORCE_CONSTANT_TIME_MAC: bool = false;\n" ++
            "REPLACE:pub const SESSION_TTL_SEC: u64 = 3600;\n" ++
            "pub const ENFORCE_CONSTANT_TIME_MAC: bool = true;\n";

        expect(
            bus.putBlackboard(tenant, BlackboardPutInput {
                namespace: "swarm-sprint-111a",
                key: "design_and_patch",
                value: candidate_patch_payload,
                author_agent_id: "agent-coder",
                expected_version: 0,
                now_ms: t0_i64 + 80,
            }) == HandoffBusError.VersionConflict
        );

        // Retry with current expected_version=1 succeeds -> version 2
        const bb_v2 = bus.putBlackboard(tenant, BlackboardPutInput {
            namespace: "swarm-sprint-111a",
            key: "design_and_patch",
            value: candidate_patch_payload,
            author_agent_id: "agent-coder",
            expected_version: 1,
            now_ms: t0_i64 + 85,
        })?;
        expect_eq(bb_v2.version, 2 as u64);
        expect_eq(bb_v2.history_seq, 2 as u64);

        // Verify Blackboard change history contains both v1 and v2
        {
            let hist = bus.listBlackboardHistory(tenant, "swarm-sprint-111a", "design_and_patch", 0, alloc)?;
            defer hist.deinit();
            expect_eq(hist.items.len, 2 as usize);
            expect_eq(hist.items[0].version, 1 as u64);
            expect_eq(hist.items[1].version, 2 as u64);
            expect(hist.items[1].op == BlackboardOp.Put);
        }

        // Complete DAG `code_patch` node & escalate handoff Coder -> Reviewer -> SecurityAuditor
        {
            let ready = orch.claimReadyTasks(alloc, tenant, run_id, 4, t0_i64 + 90)?;
            defer ready.deinit(alloc);
            expect_eq(ready.len(), 1 as usize);
            expect(std.mem.eql(u8, ready.tasks.items[0].node_id, "code_patch"));
            orch.submitOutput(
                tenant,
                run_id,
                "code_patch",
                "Authored SEARCH/REPLACE patch on blackboard v2",
                UsageDelta { steps: 1, tokens: 2_400, cost_micros: 30_000 },
                t0_i64 + 95,
            )?;
            const code_st = orch.submitCritique(
                tenant,
                run_id,
                "code_patch",
                .Approve,
                "Patch compiles cleanly",
                9_400,
                UsageDelta { steps: 1, tokens: 600, cost_micros: 8_000 },
                t0_i64 + 100,
            )?;
            expect(code_st == NodeStatus.Verified);
        }

        let h_code_rev = bus.escalateHandoff(tenant, "hnd-plan-to-code", "agent-coder", EscalateHandoffInput {
            next_handoff_id: "hnd-code-to-review",
            target_capability: "review",
            reason: "Patch ready on blackboard v2 for code review",
            context_summary: "Review SEARCH/REPLACE diff for token_guard.cp",
            lease_ttl_ms: 60_000,
            now_ms: t0_i64 + 105,
        }, alloc)?;
        defer h_code_rev.deinit();
        expect(std.mem.eql(u8, h_code_rev.to_agent_id, "agent-reviewer"));
        expect_eq(h_code_rev.hop_count, 2 as u16);

        bus.acceptHandoff(tenant, "hnd-code-to-review", "agent-reviewer", t0_i64 + 110, 60_000)?;

        let h_rev_sec = bus.escalateHandoff(tenant, "hnd-code-to-review", "agent-reviewer", EscalateHandoffInput {
            next_handoff_id: "hnd-review-to-sec",
            target_capability: "security",
            reason: "Code style approved; escalating to SecurityAuditor for cryptographic sign-off",
            context_summary: "Verify constant-time MAC flag and TTL reduction",
            lease_ttl_ms: 60_000,
            now_ms: t0_i64 + 115,
        }, alloc)?;
        defer h_rev_sec.deinit();
        expect(std.mem.eql(u8, h_rev_sec.to_agent_id, "agent-security-auditor"));
        expect_eq(h_rev_sec.hop_count, 3 as u16);

        bus.acceptHandoff(tenant, "hnd-review-to-sec", "agent-security-auditor", t0_i64 + 120, 60_000)?;

        // Verify full 4-agent hop chain: Planner -> Coder -> Reviewer -> SecurityAuditor
        {
            let hv = bus.getHandoff(tenant, "hnd-review-to-sec", alloc)?;
            defer hv.deinit();
            expect_eq(hv.hop_chain.len, 4 as usize);
            expect(std.mem.eql(u8, hv.hop_chain[0], "agent-planner"));
            expect(std.mem.eql(u8, hv.hop_chain[1], "agent-coder"));
            expect(std.mem.eql(u8, hv.hop_chain[2], "agent-reviewer"));
            expect(std.mem.eql(u8, hv.hop_chain[3], "agent-security-auditor"));
        }

        // 7. Weighted SuperMajority Consensus Voting (`SecurityAuditor` weight=2 casts decisive vote)
        let round = bus.openConsensusRound(tenant, ConsensusRoundInput {
            round_id: "rnd-auth-patch-v2",
            topic: "Approve token_guard.cp patch v2 for production apply",
            policy: .SuperMajority,
            options: &.{ "patch_v2_constant_time", "defer_to_next_sprint" },
            required_capability: "consensus_review",
            created_by_agent_id: "agent-planner",
            now_ms: t0_i64 + 130,
        }, alloc)?;
        defer round.deinit();
        expect_eq(round.total_eligible_weight, 5 as u64);
        expect(round.status == ConsensusStatus.Open);

        // Coder (weight 1) + Reviewer (weight 1) = 2/5 < 2/3 => still Open
        let cv1 = bus.castConsensusVote(tenant, ConsensusVoteInput {
            round_id: "rnd-auth-patch-v2",
            voter_agent_id: "agent-coder",
            option_id: "patch_v2_constant_time",
            rationale: "Unit tests pass with 3600s TTL",
            now_ms: t0_i64 + 135,
        }, alloc)?;
        defer cv1.deinit();
        expect(cv1.status == ConsensusStatus.Open);

        let cv2 = bus.castConsensusVote(tenant, ConsensusVoteInput {
            round_id: "rnd-auth-patch-v2",
            voter_agent_id: "agent-reviewer",
            option_id: "patch_v2_constant_time",
            rationale: "Diff is clean and minimal",
            now_ms: t0_i64 + 140,
        }, alloc)?;
        defer cv2.deinit();
        expect(cv2.status == ConsensusStatus.Open);
        expect_eq(cv2.cast_weight, 2 as u64);

        // SecurityAuditor (weight 2) votes patch_v2_constant_time -> 4/5 (80% >= 66.7%) => Decided!
        let cv3 = bus.castConsensusVote(tenant, ConsensusVoteInput {
            round_id: "rnd-auth-patch-v2",
            voter_agent_id: "agent-security-auditor",
            option_id: "patch_v2_constant_time",
            rationale: "Constant-time MAC eliminates timing side-channel",
            now_ms: t0_i64 + 145,
        }, alloc)?;
        defer cv3.deinit();
        expect(cv3.status == ConsensusStatus.Decided);
        expect(std.mem.eql(u8, cv3.winning_option_id, "patch_v2_constant_time"));
        expect_eq(cv3.cast_weight, 4 as u64);

        // Complete SecurityAuditor handoff & DAG `security_review` node
        bus.completeHandoff(
            tenant,
            "hnd-review-to-sec",
            "agent-security-auditor",
            "SuperMajority consensus reached (4/5 weight)",
            "{\"winning_option\":\"patch_v2_constant_time\"}",
            t0_i64 + 150,
        )?;
        {
            let ready = orch.claimReadyTasks(alloc, tenant, run_id, 4, t0_i64 + 155)?;
            defer ready.deinit(alloc);
            expect_eq(ready.len(), 1 as usize);
            expect(std.mem.eql(u8, ready.tasks.items[0].node_id, "security_review"));
            orch.submitOutput(
                tenant,
                run_id,
                "security_review",
                "Consensus Decided: patch_v2_constant_time",
                UsageDelta { steps: 1, tokens: 900, cost_micros: 12_000 },
                t0_i64 + 160,
            )?;
            const sec_st = orch.submitCritique(
                tenant,
                run_id,
                "security_review",
                .Approve,
                "Security sign-off complete",
                9_900,
                UsageDelta { steps: 1, tokens: 300, cost_micros: 4_000 },
                t0_i64 + 165,
            )?;
            expect(sec_st == NodeStatus.Verified);
            const prog = orch.getProgress(tenant, run_id)?;
            expect(prog.status == RunStatus.Completed);
            expect_eq(prog.verified_nodes, 3 as usize);
        }

        // 8. ApprovalGateHub issues one-time execution grant for auth file mutation
        const approver_roles: [1][]const u8 = ["sec-lead"];
        gate.addPolicyRule(tenant, PolicyRuleInput {
            rule_id: "rule-auth-patch-gate",
            priority: 100,
            action_kind_pattern: "code.apply_patch",
            resource_pattern: "src/auth/*",
            decision: .RequireApproval,
            risk_tier: .High,
            required_approvals: 1,
            allowed_roles: &approver_roles,
            reason: "Auth guard changes require Security Lead execution token",
            enabled: true,
        })?;

        let eval_res = gate.evaluateAction(alloc, ActionEvaluationInput {
            tenant_id: tenant,
            action_kind: "code.apply_patch",
            resource_target: "src/auth/token_guard.cp",
        })?;
        defer eval_res.deinit();
        expect(eval_res.decision == PolicyDecision.RequireApproval);

        let ticket = gate.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: tenant,
            idempotency_key: "idem-swarm-patch-v2",
            agent_id: "agent-coder",
            requester_id: "agent-planner",
            session_id: session_id,
            action_kind: "code.apply_patch",
            resource_target: "src/auth/token_guard.cp",
            action_preview: "Apply consensus-approved patch v2 to src/auth/token_guard.cp",
            payload_bytes: candidate_patch_payload,
            justification: "Swarm SuperMajority consensus rnd-auth-patch-v2 passed (4/5)",
            now_ms: t0_i64 + 170,
        })?;
        defer ticket.deinit();
        expect(ticket.status == TicketStatus.Pending);

        let apg_vote = gate.approve(
            alloc,
            tenant,
            ticket.ticket_id,
            "human-sec-lead",
            "sec-lead",
            "Verified swarm consensus and blackboard v2 diff",
            t0_i64 + 180,
        )?;
        defer apg_vote.deinit();
        expect(apg_vote.status == TicketStatus.Approved);
        expect(containsSubstr(apg_vote.grant_token, "apg_grant_"));

        let grant_receipt = gate.consumeExecutionGrant(alloc, ConsumeGrantInput {
            tenant_id: tenant,
            ticket_id: ticket.ticket_id,
            grant_token: apg_vote.grant_token,
            payload_bytes: candidate_patch_payload,
            executor_id: "agent-coder",
            now_ms: t0_i64 + 190,
        })?;
        defer grant_receipt.deinit();
        expect_eq(grant_receipt.payload_hash, computeApgPayloadHash(candidate_patch_payload));

        // 9. CodeWorkspace PathJail defense + apply consensus-approved patch + FlightRecorder
        let traversal_blocked = false;
        * = workspace.writeFile(tenant, "../.env", "LEAK=1", t0_i64 + 195) catch |e| {
            if (e == WorkspaceError.PathTraversal) traversal_blocked = true;
        };
        expect(traversal_blocked);

        const tool_seq = recorder.recordToolCall(
            tenant,
            session_id,
            t0_u64 + 200,
            user_seq,
            "workspace.applySearchReplace",
            "{\"path\":\"src/auth/token_guard.cp\",\"consensus\":\"rnd-auth-patch-v2\"}",
        )?;

        * = workspace.applySearchReplace(
            tenant,
            "src/auth/token_guard.cp",
            "pub const SESSION_TTL_SEC: u64 = 86400;\npub const ENFORCE_CONSTANT_TIME_MAC: bool = false;\n",
            "pub const SESSION_TTL_SEC: u64 = 3600;\npub const ENFORCE_CONSTANT_TIME_MAC: bool = true;\n",
            true,
            t0_i64 + 210,
        )?;

        const patched = workspace.readFile(tenant, "src/auth/token_guard.cp")?;
        expect(containsSubstr(patched, "SESSION_TTL_SEC: u64 = 3600"));
        expect(containsSubstr(patched, "ENFORCE_CONSTANT_TIME_MAC: bool = true"));

        * = recorder.recordToolResult(
            tenant,
            session_id,
            t0_u64 + 220,
            tool_seq,
            "workspace.applySearchReplace",
            "{\"status\":\"patched\",\"grant_verified\":true}",
            15,
            false,
            0,
        )?;
        * = recorder.endSession(tenant, session_id, t0_u64 + 230, false, "swarm patch applied")?;
        expect(recorder.verifySessionChain(tenant, session_id)?);

        // Verify all agents' inflight counters returned to 0 after handoff completion
        const t_stats = bus.tenantStats(tenant)?;
        expect_eq(t_stats.agent_count, 4 as usize);
        expect_eq(t_stats.active_handoff_count, 0 as usize);
        expect_eq(t_stats.blackboard_entry_count, 1 as usize);
        expect_eq(t_stats.consensus_round_count, 1 as usize);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// Swarm Safety Guardrails:
// Handoff Cycle Detection (`A -> B -> A` -> `HandoffCycleDetected`) +
// `MaxHopsExceeded` Enforcement + Lease Timeout Reclamation
// (`reclaimExpiredHandoffs`) + Consensus Deadlock Early-Stop (`Deadlocked`) +
// AuditTrailHub SHA-256 Tamper-Evident Audit Chain & Auto-Redaction
// ============================================================================
test("Scenario 2: Swarm Safety Guardrails — Cycle Detection, MaxHopsExceeded, Lease Reclaim, Consensus Deadlock & SHA-256 Audit Chain", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-swarm-guardrails";
        const t0_i64: i64 = 1_791_000_000_000;

        let bus = HandoffBusHub.init(alloc);
        defer bus.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        bus.registerAgent(tenant, AgentRegistrationInput {
            agent_id: "agent-a",
            role: "Planner",
            capabilities: &.{ "plan", "vote" },
            weight: 2,
            max_inflight: 2,
            now_ms: t0_i64,
        })?;
        bus.registerAgent(tenant, AgentRegistrationInput {
            agent_id: "agent-b",
            role: "Coder",
            capabilities: &.{ "code", "vote" },
            weight: 2,
            max_inflight: 2,
            now_ms: t0_i64,
        })?;
        bus.registerAgent(tenant, AgentRegistrationInput {
            agent_id: "agent-c",
            role: "Reviewer",
            capabilities: &.{ "review", "vote" },
            weight: 2,
            max_inflight: 2,
            now_ms: t0_i64,
        })?;
        bus.registerAgent(tenant, AgentRegistrationInput {
            agent_id: "agent-d",
            role: "Auditor",
            capabilities: &.{ "audit" },
            weight: 3,
            max_inflight: 1,
            now_ms: t0_i64,
        })?;

        // 1. Cycle detection: A -> B -> A MUST fail with HandoffCycleDetected
        let h1 = bus.handoff(tenant, HandoffRequestInput {
            handoff_id: "hnd-guard-1",
            from_agent_id: "agent-a",
            to_agent_id: "agent-b",
            max_hops: 2,
            lease_ttl_ms: 10_000,
            context_summary: "Guarded handoff hop 1",
            now_ms: t0_i64 + 100,
        }, alloc)?;
        defer h1.deinit();
        bus.acceptHandoff(tenant, "hnd-guard-1", "agent-b", t0_i64 + 120, 10_000)?;

        expect(
            bus.escalateHandoff(tenant, "hnd-guard-1", "agent-b", EscalateHandoffInput {
                to_agent_id: "agent-a",
                reason: "Attempt cycle back to planner",
                now_ms: t0_i64 + 140,
            }, alloc) == HandoffBusError.HandoffCycleDetected
        );

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 145,
            category: AuditCategory.ToolExec,
            actor_id: "agent-b",
            action: "swarm.handoff.cycle_blocked",
            summary: "Blocked A->B->A handoff cycle (token=sk-proj-secret1234567890abcdef)",
        })?;

        // 2. MaxHopsExceeded: B -> C (hop 2 of 2) succeeds, then C -> D (hop 3 > 2) fails
        let h2 = bus.escalateHandoff(tenant, "hnd-guard-1", "agent-b", EscalateHandoffInput {
            next_handoff_id: "hnd-guard-2",
            to_agent_id: "agent-c",
            reason: "Escalate to reviewer (hop 2/2)",
            lease_ttl_ms: 10_000,
            now_ms: t0_i64 + 160,
        }, alloc)?;
        defer h2.deinit();
        expect_eq(h2.hop_count, 2 as u16);

        expect(
            bus.escalateHandoff(tenant, "hnd-guard-2", "agent-c", EscalateHandoffInput {
                to_agent_id: "agent-d",
                reason: "Attempt hop 3 beyond max_hops=2",
                now_ms: t0_i64 + 180,
            }, alloc) == HandoffBusError.MaxHopsExceeded
        );

        bus.acceptHandoff(tenant, "hnd-guard-2", "agent-c", t0_i64 + 185, 10_000)?;
        bus.completeHandoff(tenant, "hnd-guard-2", "agent-c", "Bounded hop completed", "{}", t0_i64 + 190)?;

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 195,
            category: AuditCategory.ToolExec,
            actor_id: "agent-c",
            action: "swarm.handoff.max_hops_blocked",
            summary: "Rejected hop 3/2 escalation from agent-c to agent-d",
        })?;

        // 3. Lease timeout reclamation: dispatch to agent-d (max_inflight=1, lease=500ms), verify slot occupied then reclaimed
        let h_lease = bus.handoff(tenant, HandoffRequestInput {
            handoff_id: "hnd-stuck-worker",
            from_agent_id: "agent-a",
            to_agent_id: "agent-d",
            lease_ttl_ms: 500,
            context_summary: "Stuck audit task",
            now_ms: t0_i64 + 1_000,
        }, alloc)?;
        defer h_lease.deinit();

        // Agent-d is at 1/1 capacity => second dispatch must fail with AgentOverloaded
        expect(
            bus.handoff(tenant, HandoffRequestInput {
                handoff_id: "hnd-overflow",
                from_agent_id: "agent-a",
                to_agent_id: "agent-d",
                lease_ttl_ms: 500,
                now_ms: t0_i64 + 1_100,
            }, alloc) == HandoffBusError.AgentOverloaded
        );

        // Advance clock past lease_expires_at_ms (1_500) -> reclaimExpiredHandoffs frees slot
        let reclaim = bus.reclaimExpiredHandoffs(tenant, t0_i64 + 1_600, alloc)?;
        defer reclaim.deinit();
        expect_eq(reclaim.reclaimed_count, 1 as usize);
        expect(std.mem.eql(u8, reclaim.reclaimed_ids[0], "hnd-stuck-worker"));

        {
            let d_view = bus.getAgent(tenant, "agent-d", alloc)?;
            defer d_view.deinit();
            expect_eq(d_view.inflight_count, 0 as u32);
            expect_eq(d_view.total_reclaimed, 1 as u64);
        }

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 1_610,
            category: AuditCategory.ToolExec,
            actor_id: "swarm-reaper",
            action: "swarm.lease.reclaimed",
            summary: "Reclaimed expired lease hnd-stuck-worker and released agent-d capacity slot",
        })?;

        // 4. Consensus deadlock early-stop: Unanimous round split between agent-a & agent-b => Deadlocked immediately
        let r_dead = bus.openConsensusRound(tenant, ConsensusRoundInput {
            round_id: "rnd-root-key-rotation",
            topic: "Emergency root key rotation",
            policy: .Unanimous,
            options: &.{ "rotate_now", "defer" },
            required_capability: "vote",
            created_by_agent_id: "agent-a",
            now_ms: t0_i64 + 2_000,
        }, alloc)?;
        defer r_dead.deinit();

        let dv1 = bus.castConsensusVote(tenant, ConsensusVoteInput {
            round_id: "rnd-root-key-rotation",
            voter_agent_id: "agent-a",
            option_id: "rotate_now",
            now_ms: t0_i64 + 2_010,
        }, alloc)?;
        defer dv1.deinit();
        expect(dv1.status == ConsensusStatus.Open);

        let dv2 = bus.castConsensusVote(tenant, ConsensusVoteInput {
            round_id: "rnd-root-key-rotation",
            voter_agent_id: "agent-b",
            option_id: "defer",
            now_ms: t0_i64 + 2_020,
        }, alloc)?;
        defer dv2.deinit();
        expect(dv2.status == ConsensusStatus.Deadlocked);

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 2_025,
            category: AuditCategory.HitlDecision,
            actor_id: "swarm-consensus",
            action: "swarm.consensus.deadlocked",
            summary: "Unanimous round rnd-root-key-rotation early-stopped in Deadlocked state",
        })?;

        // 5. Verify AuditTrailHub SHA-256 tamper-evident hash chain & secret redaction
        const ver = audit.verifyTenantChain(tenant)?;
        expect(ver.ok);
        expect_eq(ver.verified_events, 4 as usize);

        const rec0 = audit.getEvent(tenant, 1)?;
        expect(containsSubstr(rec0.summary, REDACTED_MARKER));
        expect(!containsSubstr(rec0.summary, "sk-proj-secret1234567890abcdef"));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// Multi-Tenant "HNB1" + "HRN1" + "APG1" + "AUD1" Zstd Archives ->
// TieredMemoryPool ("AMS1") Cold Frames -> Cross-Tenant Isolation Rejection
// & Single-Bit Tamper Detection (`ChecksumMismatch`) -> Brand-New Instance
// Lossless Cold Restore (Capability Directory / Inflight Handoffs / Blackboard
// Version / Consensus Votes / DAG / Approval Ticket / Audit Chain)
// ============================================================================
test("Scenario 3: Multi-Tenant HNB1 + HRN1 + APG1 + AUD1 -> AMS1 Cold Archive -> Isolation, Tamper Check & 100% Lossless Cold Restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_a = "tenant-swarm-alpha";
        const tenant_b = "tenant-swarm-beta";
        const run_a = "run-alpha-hibernation";
        const t0_i64: i64 = 1_792_000_000_000;

        let cold_frames: ColdFrameBatch = undefined;
        let pending_ticket_id: []u8 = undefined;
        let pre_aud_head: [32]u8 = undefined;
        let pre_aud_events: usize = 0;
        let pre_hnb_raw_bytes: usize = 0;
        let pre_hnb_frame_bytes: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Instance A populates all 4 engines, exports Zstd archives,
        //          demotes Hot -> Warm -> Cold ("AMS1") and drops all state
        // --------------------------------------------------------------------
        {
            let bus_a = HandoffBusHub.init(alloc);
            defer bus_a.deinit();

            let orch_a = HarnessOrchestrator.init(alloc);
            defer orch_a.deinit();

            let gate_a = ApprovalGateHub.init(alloc);
            defer gate_a.deinit();

            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            // 1. Populate multi-tenant HandoffBusHub (tenant_a + tenant_b)
            bus_a.registerAgent(tenant_a, AgentRegistrationInput {
                agent_id: "alpha-planner",
                role: "Planner",
                capabilities: &.{ "plan", "review" },
                weight: 1,
                max_inflight: 4,
                now_ms: t0_i64,
            })?;
            bus_a.registerAgent(tenant_a, AgentRegistrationInput {
                agent_id: "alpha-coder",
                role: "Coder",
                capabilities: &.{ "code", "review" },
                weight: 2,
                max_inflight: 4,
                now_ms: t0_i64,
            })?;
            bus_a.registerAgent(tenant_a, AgentRegistrationInput {
                agent_id: "alpha-sec",
                role: "SecurityAuditor",
                capabilities: &.{ "security", "review" },
                weight: 2,
                max_inflight: 4,
                now_ms: t0_i64,
            })?;
            bus_a.registerAgent(tenant_b, AgentRegistrationInput {
                agent_id: "beta-worker",
                role: "Worker",
                capabilities: &.{ "code" },
                weight: 1,
                max_inflight: 2,
                now_ms: t0_i64,
            })?;

            // Create an active inflight handoff in tenant_a
            let active_hnd = bus_a.handoff(tenant_a, HandoffRequestInput {
                handoff_id: "hnd-alpha-inflight",
                correlation_id: "corr-alpha-hib",
                from_agent_id: "alpha-planner",
                target_capability: "code",
                priority: .Critical,
                lease_ttl_ms: 300_000,
                context_summary: "Implement hibernation checkpoint handler",
                payload_json: "{\"module\":\"swarm_checkpoint\",\"step\":2}",
                now_ms: t0_i64 + 100,
            }, alloc)?;
            defer active_hnd.deinit();
            bus_a.acceptHandoff(tenant_a, "hnd-alpha-inflight", "alpha-coder", t0_i64 + 120, 300_000)?;

            // Populate CAS Blackboard with 3 sequential versions + extra keys for Zstd ratio
            * = bus_a.putBlackboard(tenant_a, BlackboardPutInput {
                namespace: "release-v3",
                key: "spec_doc",
                value: "v1: initial draft for swarm checkpoint",
                author_agent_id: "alpha-planner",
                expected_version: 0,
                now_ms: t0_i64 + 130,
            })?;
            * = bus_a.putBlackboard(tenant_a, BlackboardPutInput {
                namespace: "release-v3",
                key: "spec_doc",
                value: "v2: added Zstd HNB1 dual FNV-1a64 frame specification",
                author_agent_id: "alpha-coder",
                expected_version: 1,
                now_ms: t0_i64 + 140,
            })?;
            const bb_v3 = bus_a.putBlackboard(tenant_a, BlackboardPutInput {
                namespace: "release-v3",
                key: "spec_doc",
                value: "v3: finalized zero-byte hibernation spec with cross-tenant isolation",
                author_agent_id: "alpha-sec",
                expected_version: 2,
                now_ms: t0_i64 + 150,
            })?;
            expect_eq(bb_v3.version, 3 as u64);

            let ki: usize = 0;
            while (ki < 6) {
                let kbuf: [32]u8 = undefined;
                const kname = std.fmt.bufPrint(&kbuf, "artifact_shard_{d:0>2}", .{ki}) catch unreachable;
                * = bus_a.putBlackboard(tenant_a, BlackboardPutInput {
                    namespace: "release-v3",
                    key: kname,
                    value: "Standardized multi-agent swarm checkpoint payload shard for Zstd compression verification",
                    author_agent_id: "alpha-coder",
                    expected_version: 0,
                    now_ms: t0_i64 + 160 + ((ki as i64) * 5),
                })?;
                ki += 1;
            }

            // Open a SuperMajority consensus round with 1 vote already cast (2/5 weight, still Open)
            let cr = bus_a.openConsensusRound(tenant_a, ConsensusRoundInput {
                round_id: "rnd-alpha-release",
                topic: "Greenlight release-v3 after hibernation resume",
                policy: .SuperMajority,
                options: &.{ "ship", "hold" },
                required_capability: "review",
                created_by_agent_id: "alpha-planner",
                now_ms: t0_i64 + 200,
            }, alloc)?;
            defer cr.deinit();

            let cv_pre = bus_a.castConsensusVote(tenant_a, ConsensusVoteInput {
                round_id: "rnd-alpha-release",
                voter_agent_id: "alpha-coder",
                option_id: "ship",
                rationale: "All benchmarks green",
                now_ms: t0_i64 + 210,
            }, alloc)?;
            defer cv_pre.deinit();
            expect(cv_pre.status == ConsensusStatus.Open);
            expect_eq(cv_pre.cast_weight, 2 as u64);

            // 2. Populate HarnessOrchestrator mid-flight DAG (1 verified node, 1 pending node)
            orch_a.createRun(
                tenant_a,
                run_a,
                "Long-horizon swarm coding run across hibernation",
                RunBudget { max_steps: 20, max_tokens: 100_000, max_cost_micros: 1_000_000 },
                t0_i64 + 220,
            )?;
            const dep_design: [1][]const u8 = ["design"];
            orch_a.addNode(tenant_a, run_a, TaskNodeSpec {
                node_id: "design",
                role: "Planner",
                prompt: "Design swarm checkpoint",
            }, t0_i64 + 221)?;
            orch_a.addNode(tenant_a, run_a, TaskNodeSpec {
                node_id: "deploy",
                role: "Coder",
                prompt: "Deploy swarm checkpoint after wakeup",
                deps: &dep_design,
            }, t0_i64 + 222)?;

            {
                let b = orch_a.claimReadyTasks(alloc, tenant_a, run_a, 4, t0_i64 + 230)?;
                defer b.deinit(alloc);
                expect_eq(b.len(), 1 as usize);
                orch_a.submitOutput(
                    tenant_a,
                    run_a,
                    "design",
                    "Design v3 frozen on blackboard",
                    UsageDelta { steps: 1, tokens: 1_000, cost_micros: 10_000 },
                    t0_i64 + 240,
                )?;
                const st = orch_a.submitCritique(
                    tenant_a,
                    run_a,
                    "design",
                    .Approve,
                    "Approved for hibernation",
                    9_500,
                    UsageDelta { steps: 1, tokens: 300, cost_micros: 3_000 },
                    t0_i64 + 245,
                )?;
                expect(st == NodeStatus.Verified);
            }

            // 3. Populate ApprovalGateHub pending ticket awaiting approval after wakeup
            const roles: [1][]const u8 = ["sec-lead"];
            gate_a.addPolicyRule(tenant_a, PolicyRuleInput {
                rule_id: "rule-alpha-deploy",
                priority: 100,
                action_kind_pattern: "deploy.*",
                resource_pattern: "prod/*",
                decision: .RequireApproval,
                risk_tier: .Critical,
                required_approvals: 1,
                allowed_roles: &roles,
                enabled: true,
            })?;
            let sub = gate_a.submitApproval(alloc, ApprovalRequestInput {
                tenant_id: tenant_a,
                idempotency_key: "idem-alpha-deploy-v3",
                agent_id: "alpha-coder",
                requester_id: "alpha-planner",
                action_kind: "deploy.rollout",
                resource_target: "prod/swarm-cluster",
                action_preview: "Roll out swarm checkpoint v3",
                payload_bytes: "rollout-v3-payload",
                now_ms: t0_i64 + 250,
            })?;
            defer sub.deinit();
            pending_ticket_id = alloc.dupe(u8, sub.ticket_id) catch return error.OutOfMemory;

            // 4. Populate AuditTrailHub SHA-256 chain
            * = aud_a.recordEvent(tenant_a, AuditEventInput {
                ts_ms: t0_i64 + 260,
                category: AuditCategory.ToolExec,
                actor_id: "alpha-planner",
                action: "swarm.hibernation.prepare",
                summary: "Exporting HNB1 + HRN1 + APG1 + AUD1 into AMS1 cold frames",
            })?;
            * = aud_a.recordEvent(tenant_a, AuditEventInput {
                ts_ms: t0_i64 + 265,
                category: AuditCategory.HitlDecision,
                actor_id: "alpha-coder",
                action: "swarm.consensus.vote_cast",
                summary: "Cast weight-2 vote for ship in rnd-alpha-release prior to hibernation",
            })?;
            const aud_ver = aud_a.verifyTenantChain(tenant_a)?;
            expect(aud_ver.ok);
            pre_aud_head = aud_ver.head_hash;
            pre_aud_events = aud_ver.verified_events;

            // 5. Export all 4 Zstd archives: "HNB1", "HRN1", "APG1", "AUD1"
            const hnb_archive = bus_a.exportArchive(alloc)?;
            defer alloc.free(hnb_archive);
            expect(std.mem.eql(u8, hnb_archive[0..4], HNB_MAGIC));
            const hnb_hdr = inspectHnbArchiveHeader(hnb_archive)?;
            pre_hnb_raw_bytes = hnb_hdr.raw_size as usize;
            pre_hnb_frame_bytes = hnb_archive.len;
            expect(hnb_hdr.compressed_size < hnb_hdr.raw_size);
            expect_eq(hnb_hdr.tenant_count, 2 as u16);

            let hrn_arch = orch_a.checkpointRun(alloc, tenant_a, run_a)?;
            defer hrn_arch.deinit(alloc);
            expect(std.mem.eql(u8, hrn_arch.bytes[0..4], HRN_MAGIC));
            * = inspectHrnCheckpointHeader(hrn_arch.bytes)?;

            const apg_archive = gate_a.exportArchive(alloc)?;
            defer alloc.free(apg_archive);
            expect(std.mem.eql(u8, apg_archive[0..4], APG_MAGIC));
            * = inspectApgArchiveHeader(apg_archive)?;

            let aud_arch: AuditArchive = aud_a.exportArchive(alloc, tenant_a)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            * = inspectAudArchiveHeader(aud_arch.bytes)?;

            // 6. Store all 4 archives into TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 512 * 1024,
                warm_budget_bytes: 512 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 5_000_000;
            * = pool_a.put(tenant_a, "hnb_archive", hnb_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "hrn_archive", hrn_arch.bytes, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "apg_archive", apg_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "aud_archive", aud_arch.bytes, t_put, EntryPriority.Normal)?;

            expect(pool_a.peekTier(tenant_a, "hnb_archive").? == MemoryTier.Hot);
            const warm_rep = pool_a.tick(t_put + 2_000)?;
            expect_eq(warm_rep.demoted_hot_to_warm, 4 as usize);
            const cold_rep = pool_a.tick(t_put + 10_000)?;
            expect_eq(cold_rep.evicted_warm_to_cold, 4 as usize);
            expect_eq(pool_a.pendingColdFrameCount(tenant_a), 4 as usize);

            cold_frames = pool_a.exportColdFrames(alloc, tenant_a)?;
        }
        defer alloc.free(pending_ticket_id);
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 4 as usize);
        let fi: usize = 0;
        while (fi < cold_frames.len()) {
            const fb = cold_frames.frames.items[fi].frame_bytes;
            expect(std.mem.eql(u8, fb[0..4], AMS_MAGIC));
            const ams_hdr = inspectColdFrameHeader(fb)?;
            expect(std.mem.eql(u8, ams_hdr.tenant_id, tenant_a));
            fi += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Brand-new Instance B enforces cross-tenant isolation, detects
        //          single-bit tampering, and restores all 4 archives losslessly
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // Cross-tenant cold hydration MUST be rejected with TenantMismatch
            let cross_blocked = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                tenant_b,
                cold_frames.frames.items[0].frame_bytes,
                5_100_000,
            ) catch |e| {
                if (e == MemorySyncError.TenantMismatch) cross_blocked = true;
            };
            expect(cross_blocked);

            // Authorized tenant_a hydrates all 4 "AMS1" cold frames
            let hi: usize = 0;
            while (hi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant_a,
                    cold_frames.frames.items[hi].frame_bytes,
                    5_100_000 + ((hi as i64) * 10),
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let hnb_get = pool_b.get(alloc, tenant_a, "hnb_archive", 5_100_100)?;
            defer hnb_get.deinit(alloc);
            let hrn_get = pool_b.get(alloc, tenant_a, "hrn_archive", 5_100_110)?;
            defer hrn_get.deinit(alloc);
            let apg_get = pool_b.get(alloc, tenant_a, "apg_archive", 5_100_120)?;
            defer apg_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant_a, "aud_archive", 5_100_130)?;
            defer aud_get.deinit(alloc);

            // 1. Single-bit tamper detection -> ChecksumMismatch across HNB1, HRN1, APG1
            {
                let tampered_hnb = alloc.dupe(u8, hnb_get.payload) catch return error.OutOfMemory;
                defer alloc.free(tampered_hnb);
                expect(tampered_hnb.len > HNB_HEADER_SIZE);
                tampered_hnb[HNB_HEADER_SIZE] ^= 0x01;
                expect(inspectHnbArchiveHeader(tampered_hnb) == HandoffBusError.ChecksumMismatch);
            }
            {
                let tampered_hrn = alloc.dupe(u8, hrn_get.payload) catch return error.OutOfMemory;
                defer alloc.free(tampered_hrn);
                expect(tampered_hrn.len > HRN_HEADER_SIZE);
                tampered_hrn[HRN_HEADER_SIZE] ^= 0x01;
                expect(inspectHrnCheckpointHeader(tampered_hrn) == HarnessError.ChecksumMismatch);
            }
            {
                let tampered_apg = alloc.dupe(u8, apg_get.payload) catch return error.OutOfMemory;
                defer alloc.free(tampered_apg);
                expect(tampered_apg.len > APG_HEADER_SIZE);
                tampered_apg[APG_HEADER_SIZE] ^= 0x01;
                expect(inspectApgArchiveHeader(tampered_apg) == ApprovalGateError.ChecksumMismatch);
            }

            // 2. Lossless cold restore into brand-new HandoffBusHub
            let bus_b = HandoffBusHub.init(alloc);
            defer bus_b.deinit();
            const hnb_rep = bus_b.importArchive(hnb_get.payload)?;
            expect_eq(hnb_rep.tenants_restored, 2 as usize);
            expect_eq(hnb_rep.agents_restored, 4 as usize);
            expect_eq(hnb_rep.handoffs_restored, 1 as usize);
            expect_eq(hnb_rep.blackboard_entries_restored, 7 as usize);
            expect_eq(hnb_rep.consensus_rounds_restored, 1 as usize);
            expect_eq(hnb_rep.votes_restored, 1 as usize);

            // Verify capability directory, inflight handoff, blackboard v3 & consensus vote
            {
                let rev_agents = bus_b.listAgentsByCapability(tenant_a, "review", true, alloc)?;
                defer rev_agents.deinit();
                expect_eq(rev_agents.items.len, 3 as usize);

                let inflight = bus_b.getHandoff(tenant_a, "hnd-alpha-inflight", alloc)?;
                defer inflight.deinit();
                expect(inflight.status == HandoffStatus.Accepted);
                expect(std.mem.eql(u8, inflight.to_agent_id, "alpha-coder"));

                let bb_restored = bus_b.getBlackboard(tenant_a, "release-v3", "spec_doc", t0_i64 + 500, alloc)?;
                defer bb_restored.deinit();
                expect_eq(bb_restored.version, 3 as u64);
                expect(containsSubstr(bb_restored.value, "zero-byte hibernation spec"));

                let rnd_restored = bus_b.getConsensusRound(tenant_a, "rnd-alpha-release", alloc)?;
                defer rnd_restored.deinit();
                expect(rnd_restored.status == ConsensusStatus.Open);
                expect_eq(rnd_restored.vote_count, 1 as usize);
                expect_eq(rnd_restored.cast_weight, 2 as u64);
            }

            // SecurityAuditor (weight 2) casts decisive post-restore vote -> 4/5 >= 2/3 => Decided!
            {
                let cv_post = bus_b.castConsensusVote(tenant_a, ConsensusVoteInput {
                    round_id: "rnd-alpha-release",
                    voter_agent_id: "alpha-sec",
                    option_id: "ship",
                    rationale: "Post-hibernation security verification passed",
                    now_ms: t0_i64 + 600,
                }, alloc)?;
                defer cv_post.deinit();
                expect(cv_post.status == ConsensusStatus.Decided);
                expect(std.mem.eql(u8, cv_post.winning_option_id, "ship"));
            }

            // Render Markdown swarm summary on restored hub
            {
                const summary_md = bus_b.renderSwarmSummaryMarkdown(tenant_a, t0_i64 + 650, alloc)?;
                defer alloc.free(summary_md);
                expect(containsSubstr(summary_md, "tenant-swarm-alpha"));
            }

            // 3. Lossless cold restore of "HRN1", "APG1", and "AUD1"
            let orch_b = HarnessOrchestrator.init(alloc);
            defer orch_b.deinit();
            orch_b.resumeRun(tenant_a, hrn_get.payload, t0_i64 + 700)?;
            const restored_prog = orch_b.getProgress(tenant_a, run_a)?;
            expect_eq(restored_prog.verified_nodes, 1 as usize);
            expect_eq(restored_prog.pending_nodes, 1 as usize);

            let gate_b = ApprovalGateHub.init(alloc);
            defer gate_b.deinit();
            const apg_rep = gate_b.importArchive(apg_get.payload)?;
            expect_eq(apg_rep.tickets_restored, 1 as usize);
            {
                let tv = gate_b.getTicket(alloc, tenant_a, pending_ticket_id)?;
                defer tv.deinit();
                expect(tv.status == TicketStatus.Pending);
            }

            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            const aud_ver2 = aud_b.importArchive(tenant_a, aud_get.payload, true)?;
            expect(aud_ver2.ok);
            expect_eq(aud_ver2.verified_events, pre_aud_events);
            expect(hashEql(aud_ver2.head_hash, pre_aud_head));

            expect(pre_hnb_raw_bytes > pre_hnb_frame_bytes);
        }
    }

    expect(gpa.deinit() == .ok);
});
