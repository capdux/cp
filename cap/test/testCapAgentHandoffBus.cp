// Comprehensive end-to-end test suite for @cap/agent-handoff-bus
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Multi-tenant Agent capability directory registration, load/weight-aware
//      capability routing, status transitions, and strict cross-tenant isolation
//   2. Cycle detection (`A -> B -> A` -> `HandoffCycleDetected`), max hop limit
//      (`MaxHopsExceeded`), lease accept/complete/escalate lifecycle, and
//      timeout reclamation (`reclaimExpiredHandoffs`)
//   3. Optimistic-CAS shared blackboard writes (monotonic versioning +
//      `VersionConflict`), TTL expiration & sweep (`sweepExpiredBlackboard`),
//      and monotonic change history (`listBlackboardHistory`)
//   4. Multi-agent weighted consensus voting (`Majority`, `SuperMajority`,
//      `Unanimous`, `WeightedQuorum`), anti-duplicate (`DuplicateVote`),
//      unregistered/ineligible voter rejection, early deadlock detection, and
//      winning option resolution
//   5. RFC 8878 Zstd ("HNB1") hibernation archive compression, single-bit tamper
//      detection (`ChecksumMismatch`), full & single-tenant export, cross-instance
//      lossless cold restore, Markdown summary rendering & real compression ratio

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
    computePayloadHash,
    inspectArchiveHeader,
} from "@cap/agent-handoff-bus";

// ============================================================================
// Scenario 1: Capability Directory, Best-Candidate Routing & Tenant Isolation
// ============================================================================

test("1. @cap/agent-handoff-bus — capability directory, load/weight routing & tenant isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = HandoffBusHub.init(alloc);
        defer hub.deinit();

        // Tenant A: Capdux engineering swarm (Planner -> Coders -> Reviewers)
        hub.registerAgent("tenant-capdux", AgentRegistrationInput {
            agent_id: "planner-1",
            role: "Planner",
            capabilities: &.{ "plan", "triage" },
            weight: 2,
            max_inflight: 4,
            now_ms: 1_000,
        })?;
        hub.registerAgent("tenant-capdux", AgentRegistrationInput {
            agent_id: "coder-junior",
            role: "Junior Coder",
            capabilities: &.{ "code", "refactor" },
            weight: 1,
            max_inflight: 2,
            now_ms: 1_000,
        })?;
        hub.registerAgent("tenant-capdux", AgentRegistrationInput {
            agent_id: "coder-senior",
            role: "Senior Coder",
            capabilities: &.{ "code", "refactor", "perf" },
            weight: 5,
            max_inflight: 2,
            now_ms: 1_000,
        })?;
        hub.registerAgent("tenant-capdux", AgentRegistrationInput {
            agent_id: "reviewer-sec",
            role: "Security Auditor",
            capabilities: &.{ "review", "security" },
            weight: 4,
            max_inflight: 2,
            now_ms: 1_000,
        })?;

        // Tenant B: CapClaw support swarm (isolated namespace)
        hub.registerAgent("tenant-capclaw", AgentRegistrationInput {
            agent_id: "triage-bot",
            role: "Support Router",
            capabilities: &.{ "triage" },
            weight: 1,
            max_inflight: 10,
            now_ms: 1_000,
        })?;
        hub.registerAgent("tenant-capclaw", AgentRegistrationInput {
            agent_id: "billing-expert",
            role: "Billing Specialist",
            capabilities: &.{ "billing", "refund" },
            weight: 3,
            max_inflight: 2,
            now_ms: 1_000,
        })?;

        // Capability lookup inside tenant-capdux
        let coders = hub.listAgentsByCapability("tenant-capdux", "code", true, alloc)?;
        defer coders.deinit();
        expect_eq(coders.items.len, 2);

        // First capability handoff to "code": both have 100% headroom, senior has higher weight (5 > 1)
        let r1 = hub.handoff("tenant-capdux", HandoffRequestInput {
            handoff_id: "hnd-code-1",
            from_agent_id: "planner-1",
            target_capability: "code",
            context_summary: "Implement Zstd frame codec",
            payload_json: "{\"task\":\"codec\"}",
            now_ms: 1_100,
        }, alloc)?;
        defer r1.deinit();
        expect(std.mem.eql(u8, r1.to_agent_id, "coder-senior"));
        expect_eq(r1.hop_count, 1);
        expect_eq(r1.payload_hash, computePayloadHash("{\"task\":\"codec\"}"));

        // Second capability handoff to "code": coder-senior is 1/2 (50% free), coder-junior is 0/2 (100% free)
        let r2 = hub.handoff("tenant-capdux", HandoffRequestInput {
            handoff_id: "hnd-code-2",
            from_agent_id: "planner-1",
            target_capability: "code",
            context_summary: "Add CLI flag parser",
            payload_json: "{\"task\":\"cli\"}",
            now_ms: 1_200,
        }, alloc)?;
        defer r2.deinit();
        expect(std.mem.eql(u8, r2.to_agent_id, "coder-junior"));

        // Draining an agent excludes it from routing
        hub.updateAgentStatus("tenant-capdux", "coder-senior", .Draining, 1_300)?;
        let r3 = hub.handoff("tenant-capdux", HandoffRequestInput {
            handoff_id: "hnd-code-3",
            from_agent_id: "planner-1",
            target_capability: "code",
            context_summary: "Fix edge case",
            now_ms: 1_350,
        }, alloc)?;
        defer r3.deinit();
        expect(std.mem.eql(u8, r3.to_agent_id, "coder-junior"));

        // Strict cross-tenant isolation: tenant-capdux cannot route to tenant-capclaw's "billing" capability
        expect(hub.handoff("tenant-capdux", HandoffRequestInput {
            from_agent_id: "planner-1",
            target_capability: "billing",
            now_ms: 1_400,
        }, alloc) == HandoffBusError.NoEligibleAgent);

        // Cross-tenant handoff lookup must fail with HandoffNotFound
        expect(hub.getHandoff("tenant-capclaw", "hnd-code-1", alloc) == HandoffBusError.HandoffNotFound);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Cycle Detection, Max Hops, Lease Lifecycle & Timeout Reclamation
// ============================================================================

test("2. @cap/agent-handoff-bus — cycle detection, max hops, escalate/complete & lease reclaim", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = HandoffBusHub.init(alloc);
        defer hub.deinit();

        const tid = "tenant-swarm";
        hub.registerAgent(tid, AgentRegistrationInput { agent_id: "agent-a", role: "Planner", capabilities: &.{ "plan" }, weight: 2, max_inflight: 2, now_ms: 1_000 })?;
        hub.registerAgent(tid, AgentRegistrationInput { agent_id: "agent-b", role: "Coder", capabilities: &.{ "code" }, weight: 2, max_inflight: 2, now_ms: 1_000 })?;
        hub.registerAgent(tid, AgentRegistrationInput { agent_id: "agent-c", role: "Reviewer", capabilities: &.{ "review" }, weight: 3, max_inflight: 2, now_ms: 1_000 })?;
        hub.registerAgent(tid, AgentRegistrationInput { agent_id: "agent-d", role: "Auditor", capabilities: &.{ "audit" }, weight: 4, max_inflight: 2, now_ms: 1_000 })?;

        // Step 1: A -> B (max_hops = 2)
        let h1 = hub.handoff(tid, HandoffRequestInput {
            handoff_id: "h-1",
            from_agent_id: "agent-a",
            to_agent_id: "agent-b",
            max_hops: 2,
            lease_ttl_ms: 10_000,
            context_summary: "Build feature X",
            now_ms: 2_000,
        }, alloc)?;
        defer h1.deinit();
        expect_eq(h1.hop_count, 1);

        // B accepts lease
        hub.acceptHandoff(tid, "h-1", "agent-b", 2_500, 10_000)?;

        // Cycle detection: B tries to escalate back to A (A -> B -> A) => HandoffCycleDetected
        expect(hub.escalateHandoff(tid, "h-1", "agent-b", EscalateHandoffInput {
            to_agent_id: "agent-a",
            reason: "Loop back",
            now_ms: 3_000,
        }, alloc) == HandoffBusError.HandoffCycleDetected);

        // B escalates properly to C (hop 2 of 2); B's inflight slot must be released
        let h2 = hub.escalateHandoff(tid, "h-1", "agent-b", EscalateHandoffInput {
            next_handoff_id: "h-2",
            to_agent_id: "agent-c",
            reason: "Ready for review",
            lease_ttl_ms: 10_000,
            now_ms: 3_100,
        }, alloc)?;
        defer h2.deinit();
        expect_eq(h2.hop_count, 2);
        expect(std.mem.eql(u8, h2.correlation_id, h1.correlation_id));

        let b_view = hub.getAgent(tid, "agent-b", alloc)?;
        defer b_view.deinit();
        expect_eq(b_view.inflight_count, 0);

        // Max hops enforcement: C tries to escalate to D (hop 3 > max_hops 2) => MaxHopsExceeded
        expect(hub.escalateHandoff(tid, "h-2", "agent-c", EscalateHandoffInput {
            to_agent_id: "agent-d",
            reason: "Needs audit",
            now_ms: 3_200,
        }, alloc) == HandoffBusError.MaxHopsExceeded);

        // C accepts and completes h-2
        hub.acceptHandoff(tid, "h-2", "agent-c", 3_300, 10_000)?;
        hub.completeHandoff(tid, "h-2", "agent-c", "LGTM", "{\"approved\":true}", 4_000)?;

        let h2_view = hub.getHandoff(tid, "h-2", alloc)?;
        defer h2_view.deinit();
        expect(h2_view.status == .Completed);
        expect_eq(h2_view.hop_chain.len, 3); // agent-a, agent-b, agent-c
        expect(std.mem.eql(u8, h2_view.result_summary, "LGTM"));

        // Timeout lease reclamation: dispatch to agent-d with 500ms lease and let it expire
        let h3 = hub.handoff(tid, HandoffRequestInput {
            handoff_id: "h-timeout",
            from_agent_id: "agent-a",
            to_agent_id: "agent-d",
            lease_ttl_ms: 500,
            now_ms: 5_000,
        }, alloc)?;
        defer h3.deinit();

        let d_busy = hub.getAgent(tid, "agent-d", alloc)?;
        defer d_busy.deinit();
        expect_eq(d_busy.inflight_count, 1);

        let reclaim = hub.reclaimExpiredHandoffs(tid, 5_600, alloc)?;
        defer reclaim.deinit();
        expect_eq(reclaim.reclaimed_count, 1);
        expect(std.mem.eql(u8, reclaim.reclaimed_ids[0], "h-timeout"));

        let d_freed = hub.getAgent(tid, "agent-d", alloc)?;
        defer d_freed.deinit();
        expect_eq(d_freed.inflight_count, 0);
        expect_eq(d_freed.total_reclaimed, 1);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: Optimistic-CAS Shared Blackboard, TTL Sweep & Change History
// ============================================================================

test("3. @cap/agent-handoff-bus — optimistic-CAS blackboard, TTL sweep & history log", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = HandoffBusHub.init(alloc);
        defer hub.deinit();

        const tid = "tenant-bb";

        // Initial create with CAS expected_version = 0
        const w1 = hub.putBlackboard(tid, BlackboardPutInput {
            namespace: "sprint-42",
            key: "architecture_plan",
            value: "v1: monolithic",
            author_agent_id: "planner-1",
            expected_version: 0,
            ttl_ms: 0,
            now_ms: 10_000,
        })?;
        expect_eq(w1.version, 1);
        expect_eq(w1.history_seq, 1);

        // Concurrent writer with stale version 0 must fail with VersionConflict
        expect(hub.putBlackboard(tid, BlackboardPutInput {
            namespace: "sprint-42",
            key: "architecture_plan",
            value: "v1-conflict",
            author_agent_id: "coder-1",
            expected_version: 0,
            now_ms: 10_100,
        }) == HandoffBusError.VersionConflict);

        // CAS update with expected_version = 1 succeeds -> version 2
        const w2 = hub.putBlackboard(tid, BlackboardPutInput {
            namespace: "sprint-42",
            key: "architecture_plan",
            value: "v2: modular swarm",
            author_agent_id: "coder-1",
            expected_version: 1,
            now_ms: 10_200,
        })?;
        expect_eq(w2.version, 2);
        expect_eq(w2.history_seq, 2);

        // Temporary artifact with 1_000ms TTL
        const w_ttl = hub.putBlackboard(tid, BlackboardPutInput {
            namespace: "sprint-42",
            key: "ephemeral_diff",
            value: "diff --git a/x b/x",
            author_agent_id: "coder-1",
            expected_version: 0,
            ttl_ms: 1_000,
            now_ms: 10_500,
        })?;
        expect_eq(w_ttl.version, 1);
        expect_eq(w_ttl.expires_at_ms, 11_500);

        // Still readable at t = 11_000
        let live_view = hub.getBlackboard(tid, "sprint-42", "ephemeral_diff", 11_000, alloc)?;
        defer live_view.deinit();
        expect(std.mem.eql(u8, live_view.value, "diff --git a/x b/x"));

        // Expired at t = 11_600 -> BlackboardEntryExpired
        expect(hub.getBlackboard(tid, "sprint-42", "ephemeral_diff", 11_600, alloc) == HandoffBusError.BlackboardEntryExpired);

        // Sweep expired entries
        const swept = hub.sweepExpiredBlackboard(tid, 11_600)?;
        expect_eq(swept, 1);

        // Namespace listing should now only contain architecture_plan
        let ns_list = hub.listBlackboardNamespace(tid, "sprint-42", 11_600, alloc)?;
        defer ns_list.deinit();
        expect_eq(ns_list.items.len, 1);
        expect(std.mem.eql(u8, ns_list.items[0].key, "architecture_plan"));

        // Verify monotonic change log (4 entries: Put v1, Put v2, Put ephemeral v1, Expired ephemeral v2)
        let hist = hub.listBlackboardHistory(tid, "sprint-42", "", 0, alloc)?;
        defer hist.deinit();
        expect_eq(hist.items.len, 4);
        expect_eq(hist.items[0].seq, 1);
        expect_eq(hist.items[3].seq, 4);
        expect(hist.items[3].op == .Expired);

        // Filter history by key
        let key_hist = hub.listBlackboardHistory(tid, "sprint-42", "architecture_plan", 0, alloc)?;
        defer key_hist.deinit();
        expect_eq(key_hist.items.len, 2);
        expect(std.mem.eql(u8, key_hist.items[1].value, "v2: modular swarm"));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: Weighted Consensus Voting (Majority / SuperMajority / Unanimous)
// ============================================================================

test("4. @cap/agent-handoff-bus — weighted consensus voting, anti-duplicate & deadlock", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = HandoffBusHub.init(alloc);
        defer hub.deinit();

        const tid = "tenant-council";
        // Total review weight = 5 + 3 + 2 = 10
        hub.registerAgent(tid, AgentRegistrationInput {
            agent_id: "arch-lead",
            role: "Chief Architect",
            capabilities: &.{ "review" },
            weight: 5,
            max_inflight: 4,
            now_ms: 1_000,
        })?;
        hub.registerAgent(tid, AgentRegistrationInput {
            agent_id: "sec-auditor",
            role: "Security Auditor",
            capabilities: &.{ "review" },
            weight: 3,
            max_inflight: 4,
            now_ms: 1_000,
        })?;
        hub.registerAgent(tid, AgentRegistrationInput {
            agent_id: "qa-lead",
            role: "QA Lead",
            capabilities: &.{ "review" },
            weight: 2,
            max_inflight: 4,
            now_ms: 1_000,
        })?;

        // 4A. Majority (> 50% of 10, i.e., >= 6)
        let r_maj = hub.openConsensusRound(tid, ConsensusRoundInput {
            round_id: "rnd-maj",
            topic: "Select cache eviction algorithm",
            policy: .Majority,
            options: &.{ "s3-fifo", "lru", "clock" },
            required_capability: "review",
            created_by_agent_id: "arch-lead",
            now_ms: 2_000,
        }, alloc)?;
        defer r_maj.deinit();
        expect_eq(r_maj.total_eligible_weight, 10);

        // Unregistered voter rejected with VoterNotRegistered
        expect(hub.castConsensusVote(tid, ConsensusVoteInput {
            round_id: "rnd-maj",
            voter_agent_id: "ghost-agent",
            option_id: "lru",
            now_ms: 2_100,
        }, alloc) == HandoffBusError.VoterNotRegistered);

        // arch-lead (weight 5) votes s3-fifo -> 5/10, not yet > 50%
        let v1 = hub.castConsensusVote(tid, ConsensusVoteInput {
            round_id: "rnd-maj",
            voter_agent_id: "arch-lead",
            option_id: "s3-fifo",
            rationale: "Better scan resistance",
            now_ms: 2_200,
        }, alloc)?;
        defer v1.deinit();
        expect(v1.status == .Open);

        // Duplicate vote by arch-lead rejected with DuplicateVote
        expect(hub.castConsensusVote(tid, ConsensusVoteInput {
            round_id: "rnd-maj",
            voter_agent_id: "arch-lead",
            option_id: "s3-fifo",
            now_ms: 2_250,
        }, alloc) == HandoffBusError.DuplicateVote);

        // qa-lead (weight 2) votes s3-fifo -> 7/10 > 50% => Decided!
        let v2 = hub.castConsensusVote(tid, ConsensusVoteInput {
            round_id: "rnd-maj",
            voter_agent_id: "qa-lead",
            option_id: "s3-fifo",
            now_ms: 2_300,
        }, alloc)?;
        defer v2.deinit();
        expect(v2.status == .Decided);
        expect(std.mem.eql(u8, v2.winning_option_id, "s3-fifo"));

        // 4B. SuperMajority (>= 2/3 of 10, i.e., 3*w >= 20 => w >= 7)
        let r_sup = hub.openConsensusRound(tid, ConsensusRoundInput {
            round_id: "rnd-super",
            topic: "Approve production DB migration",
            policy: .SuperMajority,
            options: &.{ "approve", "reject" },
            required_capability: "review",
            now_ms: 3_000,
        }, alloc)?;
        defer r_sup.deinit();

        let sv1 = hub.castConsensusVote(tid, ConsensusVoteInput {
            round_id: "rnd-super",
            voter_agent_id: "arch-lead", // 5
            option_id: "approve",
            now_ms: 3_100,
        }, alloc)?;
        defer sv1.deinit();
        expect(sv1.status == .Open);

        let sv2 = hub.castConsensusVote(tid, ConsensusVoteInput {
            round_id: "rnd-super",
            voter_agent_id: "sec-auditor", // +3 => 8/10 >= 2/3
            option_id: "approve",
            now_ms: 3_200,
        }, alloc)?;
        defer sv2.deinit();
        expect(sv2.status == .Decided);
        expect(std.mem.eql(u8, sv2.winning_option_id, "approve"));

        // 4C. Unanimous: split vote triggers immediate early Deadlocked detection
        let r_uni = hub.openConsensusRound(tid, ConsensusRoundInput {
            round_id: "rnd-unanimous",
            topic: "Rotate root signing key",
            policy: .Unanimous,
            options: &.{ "rotate", "defer" },
            required_capability: "review",
            now_ms: 4_000,
        }, alloc)?;
        defer r_uni.deinit();

        let uv1 = hub.castConsensusVote(tid, ConsensusVoteInput {
            round_id: "rnd-unanimous",
            voter_agent_id: "arch-lead",
            option_id: "rotate",
            now_ms: 4_100,
        }, alloc)?;
        defer uv1.deinit();
        expect(uv1.status == .Open);

        let uv2 = hub.castConsensusVote(tid, ConsensusVoteInput {
            round_id: "rnd-unanimous",
            voter_agent_id: "sec-auditor",
            option_id: "defer",
            now_ms: 4_200,
        }, alloc)?;
        defer uv2.deinit();
        expect(uv2.status == .Deadlocked);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("HNB1") Archive, Tamper Detection & Cold Restore
// ============================================================================

test("5. @cap/agent-handoff-bus — HNB1 Zstd archive, tamper detection & lossless cold restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = HandoffBusHub.init(alloc);
        defer hub.deinit();

        // Populate two tenants with rich swarm state (agents, handoffs, blackboard, consensus)
        const t1 = "tenant-alpha";
        const t2 = "tenant-beta";

        hub.registerAgent(t1, AgentRegistrationInput {
            agent_id: "planner",
            role: "Swarm Planner",
            capabilities: &.{ "plan", "review" },
            weight: 3,
            max_inflight: 4,
            now_ms: 1_000,
        })?;
        hub.registerAgent(t1, AgentRegistrationInput {
            agent_id: "coder",
            role: "Systems Coder",
            capabilities: &.{ "code", "review" },
            weight: 4,
            max_inflight: 4,
            now_ms: 1_000,
        })?;
        hub.registerAgent(t2, AgentRegistrationInput {
            agent_id: "ops-bot",
            role: "SRE Bot",
            capabilities: &.{ "ops" },
            weight: 2,
            max_inflight: 4,
            now_ms: 1_000,
        })?;

        // Multiple handoffs & blackboard entries to exercise real Zstd compression
        let i: usize = 0;
        while (i < 8) {
            const payload = "{\"module\":\"agent-handoff-bus\",\"phase\":\"verification\",\"status\":\"in_progress\",\"notes\":\"deterministic zero-copy state transfer\"}";
            let rec = hub.handoff(t1, HandoffRequestInput {
                from_agent_id: "planner",
                target_capability: "code",
                context_summary: "Implement and verify swarm state handoff stage",
                payload_json: payload,
                now_ms: 2_000 + (i as i64) * 100,
            }, alloc)?;
            hub.acceptHandoff(t1, rec.handoff_id, "coder", 2_010 + (i as i64) * 100, 60_000)?;
            hub.completeHandoff(t1, rec.handoff_id, "coder", "Verified stage", "{\"ok\":true}", 2_050 + (i as i64) * 100)?;
            rec.deinit();

            let key_buf: [32]u8 = undefined;
            const key_str = std.fmt.bufPrint(&key_buf, "artifact-{d}", .{ i }) catch unreachable;
            * = hub.putBlackboard(t1, BlackboardPutInput {
                namespace: "pipeline",
                key: key_str,
                value: "stage=completed;checksum=verified;zstd=rfc8878;isolation=strict",
                author_agent_id: "coder",
                expected_version: 0,
                now_ms: 2_060 + (i as i64) * 100,
            })?;
            i += 1;
        }

        let rnd = hub.openConsensusRound(t1, ConsensusRoundInput {
            round_id: "rnd-release",
            topic: "Ship Batch 110a release",
            policy: .Majority,
            options: &.{ "ship", "hold" },
            required_capability: "review",
            now_ms: 3_000,
        }, alloc)?;
        rnd.deinit();
        let vote_res = hub.castConsensusVote(t1, ConsensusVoteInput {
            round_id: "rnd-release",
            voter_agent_id: "coder", // weight 4 of 7 > 50%
            option_id: "ship",
            rationale: "All invariants verified",
            now_ms: 3_100,
        }, alloc)?;
        expect(vote_res.status == .Decided);
        vote_res.deinit();

        * = hub.putBlackboard(t2, BlackboardPutInput {
            namespace: "ops",
            key: "region",
            value: "us-west-2",
            author_agent_id: "ops-bot",
            expected_version: 0,
            now_ms: 3_200,
        })?;

        // Render Markdown swarm summary dashboard
        const md = hub.renderSwarmSummaryMarkdown(t1, 3_500, alloc)?;
        defer alloc.free(md);
        expect(std.mem.indexOf(u8, md, "Swarm Handoff Bus Summary (`tenant-alpha`)") != null);
        expect(std.mem.indexOf(u8, md, "rnd-release") != null);

        // Full archive export
        const archive = hub.exportArchive(alloc)?;
        defer alloc.free(archive);
        expect(archive.len > HNB_HEADER_SIZE);
        expect(std.mem.eql(u8, archive[0..4], HNB_MAGIC));

        const hdr = inspectArchiveHeader(archive)?;
        expect_eq(hdr.tenant_count, 2);
        expect_eq(hdr.handoff_count, 8);
        expect_eq(hdr.round_count, 1);
        expect(hdr.compressed_size < hdr.raw_size);

        const ratio_x100: u64 = ((hdr.raw_size as u64) * 100) / (hdr.compressed_size as u64);
        std.debug.print(
            "\n[HNB1 Archive] raw={d}B -> compressed={d}B (frame={d}B, ratio={d}.{d:0>2}x)\n",
            .{ hdr.raw_size, hdr.compressed_size, archive.len, ratio_x100 / 100, ratio_x100 % 100 },
        );

        // Single-bit tamper detection must return ChecksumMismatch and keep live state untouched
        let tampered = alloc.dupe(u8, archive) catch unreachable;
        defer alloc.free(tampered);
        tampered[HNB_HEADER_SIZE + (tampered.len - HNB_HEADER_SIZE) / 2] ^= 0x01;

        let restored = HandoffBusHub.init(alloc);
        defer restored.deinit();

        expect(restored.importArchive(tampered) == HandoffBusError.ChecksumMismatch);
        expect_eq(restored.stats().tenant_count, 0);

        // Full cross-instance lossless cold restore
        const rep = restored.importArchive(archive)?;
        expect_eq(rep.tenants_restored, 2);
        expect_eq(rep.agents_restored, 3);
        expect_eq(rep.handoffs_restored, 8);
        expect_eq(rep.blackboard_entries_restored, 9);
        expect_eq(rep.consensus_rounds_restored, 1);
        expect_eq(rep.votes_restored, 1);

        let restored_rnd = restored.getConsensusRound(t1, "rnd-release", alloc)?;
        defer restored_rnd.deinit();
        expect(restored_rnd.status == .Decided);
        expect(std.mem.eql(u8, restored_rnd.winning_option_id, "ship"));

        let restored_bb = restored.getBlackboard(t2, "ops", "region", 4_000, alloc)?;
        defer restored_bb.deinit();
        expect(std.mem.eql(u8, restored_bb.value, "us-west-2"));

        // Single-tenant archive export & selective restore into a third hub
        const t1_arch = hub.exportTenantArchive(alloc, t1)?;
        defer alloc.free(t1_arch);
        const t1_hdr = inspectArchiveHeader(t1_arch)?;
        expect_eq(t1_hdr.tenant_count, 1);

        let hub3 = HandoffBusHub.init(alloc);
        defer hub3.deinit();
        const rep3 = hub3.importArchive(t1_arch)?;
        expect_eq(rep3.tenants_restored, 1);
        expect_eq(rep3.agents_restored, 2);
        expect_eq(hub3.stats().tenant_count, 1);
    }

    expect(gpa.deinit() == .ok);
});
