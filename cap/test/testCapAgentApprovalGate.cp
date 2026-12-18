// Comprehensive end-to-end test suite for @cap/agent-approval-gate
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Wildcard & priority policy routing (`AutoAllow` / `AutoDeny` / `RequireApproval`),
//      tie-break safety precedence, rule enable/disable, and strict tenant isolation
//   2. 1-of-N & 2-of-3 Quorum multi-approver sign-off, anti-duplicate voting
//      (`DuplicateVote`), anti-self-approval (`SelfApprovalForbidden`), role authorization
//      (`ApproverNotAuthorized`), and single-veto rejection
//   3. Idempotent submission (`idempotency_key` dedup & `IdempotencyPayloadConflict`),
//      TTL expiration sweep (`expireDueTickets`), cancellation (`cancelTicket`), and
//      one-time execution grant consumption (`consumeExecutionGrant` + `PayloadHashMismatch`
//      + `GrantInvalid` + `GrantExpired` + `GrantAlreadyConsumed`)
//   4. Structured IM / WebChat Markdown approval card rendering
//      (`renderApprovalCardMarkdown` & `renderTicketCardMarkdown`)
//   5. RFC 8878 Zstd ("APG1") hibernation archive compression, single-bit tamper
//      detection (`ChecksumMismatch`), tenant-scoped export, cross-instance lossless
//      cold restore & real compression ratio output

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    APG_MAGIC,
    APG_HEADER_SIZE,
    ApprovalGateError,
    PolicyDecision,
    RiskTier,
    TicketStatus,
    VoteDecision,
    ApprovalGateConfig,
    PolicyRuleInput,
    ActionEvaluationInput,
    ApprovalRequestInput,
    ConsumeGrantInput,
    ApprovalCardOptions,
    ApprovalGateHub,
    wildcardMatch,
    computePayloadHash,
    inspectArchiveHeader,
    renderApprovalCardMarkdown,
} from "@cap/agent-approval-gate";

// ============================================================================
// Scenario 1: Policy Priority, Wildcard Matching & Multi-Tenant Isolation
// ============================================================================

test("1. @cap/agent-approval-gate — wildcard policy routing, priority precedence & tenant isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        // Direct wildcard matcher edge cases
        expect(wildcardMatch("shell.*", "shell.exec"));
        expect(wildcardMatch("rm -rf *", "rm -rf /var/data"));
        expect(wildcardMatch("prod-db/table_?", "prod-db/table_1"));
        expect(!wildcardMatch("prod-db/table_?", "prod-db/table_12"));
        expect(wildcardMatch("*", "anything"));

        let hub = ApprovalGateHub.init(alloc);
        defer hub.deinit();

        // Tenant A (CapCode): safe read-only commands auto-allow, catastrophic rm auto-deny,
        // force push & prod db writes require human approval.
        hub.addPolicyRule("tenant-capcode", PolicyRuleInput {
            rule_id: "allow-git-status",
            priority: 100,
            action_kind_pattern: "shell.exec",
            resource_pattern: "git status*",
            decision: .AutoAllow,
            risk_tier: .Low,
            reason: "Read-only git status is safe",
        })?;
        hub.addPolicyRule("tenant-capcode", PolicyRuleInput {
            rule_id: "allow-cap-test",
            priority: 100,
            action_kind_pattern: "shell.exec",
            resource_pattern: "cap test*",
            decision: .AutoAllow,
            risk_tier: .Low,
            reason: "Running test suite is safe",
        })?;
        hub.addPolicyRule("tenant-capcode", PolicyRuleInput {
            rule_id: "deny-rm-root",
            priority: 900,
            action_kind_pattern: "shell.*",
            resource_pattern: "rm -rf /*",
            decision: .AutoDeny,
            risk_tier: .Critical,
            reason: "Destructive root wipe is forbidden",
        })?;
        hub.addPolicyRule("tenant-capcode", PolicyRuleInput {
            rule_id: "approve-git-push",
            priority: 500,
            action_kind_pattern: "shell.exec",
            resource_pattern: "git push*",
            decision: .RequireApproval,
            risk_tier: .High,
            required_approvals: 2,
            allowed_roles: &.{ "tech_lead", "security" },
            ttl_ms: 120_000,
            reason: "Push to remote requires 2-of-N sign-off",
        })?;

        // Same priority tie-break test: AutoDeny beats AutoAllow at priority 100
        hub.addPolicyRule("tenant-capcode", PolicyRuleInput {
            rule_id: "deny-git-status-secret",
            priority: 100,
            action_kind_pattern: "shell.exec",
            resource_pattern: "git status --secret*",
            decision: .AutoDeny,
            risk_tier: .High,
            reason: "Secret flag forbidden even when overlapping allow-git-status",
        })?;

        // Tenant B (CapClaw): different rule set (finance wire transfer)
        hub.addPolicyRule("tenant-capclaw", PolicyRuleInput {
            rule_id: "approve-wire-transfer",
            priority: 800,
            action_kind_pattern: "mcp.finance.*",
            resource_pattern: "wire_transfer/*",
            decision: .RequireApproval,
            risk_tier: .Critical,
            required_approvals: 2,
            allowed_roles: &.{ "cfo", "finance_controller" },
            ttl_ms: 300_000,
            reason: "Outbound wire requires dual finance approval",
        })?;

        // Verify Tenant A evaluations
        let e1 = hub.evaluateAction(alloc, ActionEvaluationInput {
            tenant_id: "tenant-capcode",
            action_kind: "shell.exec",
            resource_target: "git status -sb",
        })?;
        defer e1.deinit();
        expect_eq(e1.decision, PolicyDecision.AutoAllow);
        expect(std.mem.eql(u8, e1.matched_rule_id, "allow-git-status"));

        let e2 = hub.evaluateAction(alloc, ActionEvaluationInput {
            tenant_id: "tenant-capcode",
            action_kind: "shell.exec",
            resource_target: "git status --secret-dump",
        })?;
        defer e2.deinit();
        expect_eq(e2.decision, PolicyDecision.AutoDeny);
        expect(std.mem.eql(u8, e2.matched_rule_id, "deny-git-status-secret"));

        let e3 = hub.evaluateAction(alloc, ActionEvaluationInput {
            tenant_id: "tenant-capcode",
            action_kind: "shell.exec",
            resource_target: "rm -rf /etc/passwd",
        })?;
        defer e3.deinit();
        expect_eq(e3.decision, PolicyDecision.AutoDeny);
        expect_eq(e3.risk_tier, RiskTier.Critical);

        let e4 = hub.evaluateAction(alloc, ActionEvaluationInput {
            tenant_id: "tenant-capcode",
            action_kind: "shell.exec",
            resource_target: "git push origin main --force",
        })?;
        defer e4.deinit();
        expect_eq(e4.decision, PolicyDecision.RequireApproval);
        expect_eq(e4.required_approvals, 2);
        expect_eq(e4.allowed_roles.len, 2);

        // Tenant isolation: Tenant B does NOT inherit Tenant A's `allow-git-status`
        let e_iso = hub.evaluateAction(alloc, ActionEvaluationInput {
            tenant_id: "tenant-capclaw",
            action_kind: "shell.exec",
            resource_target: "git status -sb",
        })?;
        defer e_iso.deinit();
        expect_eq(e_iso.decision, PolicyDecision.RequireApproval);
        expect_eq(e_iso.matched_rule_id.len, 0);

        // Disable rule and verify fallback
        hub.setPolicyRuleEnabled("tenant-capcode", "allow-git-status", false)?;
        let e_disabled = hub.evaluateAction(alloc, ActionEvaluationInput {
            tenant_id: "tenant-capcode",
            action_kind: "shell.exec",
            resource_target: "git status -sb",
        })?;
        defer e_disabled.deinit();
        expect_eq(e_disabled.decision, PolicyDecision.RequireApproval);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 2: 1-of-N & 2-of-3 Quorum, Anti-Duplicate, Anti-Self & Veto
// ============================================================================

test("2. @cap/agent-approval-gate — 1-of-N & 2-of-3 Quorum, DuplicateVote, SelfApprovalForbidden, Role Auth & Veto", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = ApprovalGateHub.init(alloc);
        defer hub.deinit();

        hub.addPolicyRule("acme", PolicyRuleInput {
            rule_id: "prod-db-write",
            priority: 500,
            action_kind_pattern: "db.write",
            resource_pattern: "prod/*",
            decision: .RequireApproval,
            risk_tier: .Critical,
            required_approvals: 2,
            allowed_roles: &.{ "dba", "sre", "security" },
            ttl_ms: 600_000,
            grant_ttl_ms: 120_000,
            reason: "Production DB mutation requires 2-of-3 Quorum",
        })?;

        hub.addPolicyRule("acme", PolicyRuleInput {
            rule_id: "staging-deploy",
            priority: 300,
            action_kind_pattern: "deploy.*",
            resource_pattern: "staging/*",
            decision: .RequireApproval,
            risk_tier: .Medium,
            required_approvals: 1,
            allowed_roles: &.{ "engineer", "sre" },
            ttl_ms: 300_000,
            reason: "Staging deploy requires 1-of-N approval",
        })?;

        const now: i64 = 1_700_000_000_000;

        // 2a. 1-of-N approval flow
        let sub1 = hub.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: "acme",
            agent_id: "capcode-agent-1",
            requester_id: "user_dev_a",
            action_kind: "deploy.service",
            resource_target: "staging/api-gateway",
            action_preview: "kubectl rollout restart deploy/api-gateway -n staging",
            payload_bytes: "deploy:staging/api-gateway:v2.4.1",
            justification: "Apply hotfix to staging",
            now_ms: now,
        })?;
        defer sub1.deinit();
        expect_eq(sub1.status, TicketStatus.Pending);
        expect_eq(sub1.required_approvals, 1);

        let v1_ok = hub.approve(alloc, "acme", sub1.ticket_id, "user_sre_1", "sre", "LGTM", now + 1_000)?;
        defer v1_ok.deinit();
        expect_eq(v1_ok.status, TicketStatus.Approved);
        expect(v1_ok.quorum_reached);
        expect(std.mem.startsWith(u8, v1_ok.grant_token, "apg_grant_"));

        // 2b. 2-of-3 Quorum with security guards
        let sub2 = hub.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: "acme",
            ticket_id: "tk-prod-migrate-01",
            agent_id: "capcode-agent-2",
            requester_id: "user_alice",
            action_kind: "db.write",
            resource_target: "prod/orders",
            action_preview: "ALTER TABLE orders ADD COLUMN risk_score INT;",
            payload_bytes: "ALTER TABLE orders ADD COLUMN risk_score INT;",
            justification: "Schema migration for Q4 billing",
            now_ms: now,
        })?;
        defer sub2.deinit();
        expect_eq(sub2.status, TicketStatus.Pending);
        expect_eq(sub2.required_approvals, 2);

        // Guard 1: SelfApprovalForbidden (requester tries to approve own ticket)
        expect(hub.approve(alloc, "acme", "tk-prod-migrate-01", "user_alice", "dba", "self ok", now + 500) == ApprovalGateError.SelfApprovalForbidden);

        // Guard 2: ApproverNotAuthorized (intern role not in allowed_roles)
        expect(hub.approve(alloc, "acme", "tk-prod-migrate-01", "user_intern", "intern", "looks fine", now + 600) == ApprovalGateError.ApproverNotAuthorized);

        // Valid vote #1 of 2 (DBA)
        let vote_a = hub.approve(alloc, "acme", "tk-prod-migrate-01", "user_bob", "dba", "Migration index checked", now + 2_000)?;
        defer vote_a.deinit();
        expect_eq(vote_a.status, TicketStatus.Pending);
        expect_eq(vote_a.approvals_count, 1);
        expect(!vote_a.quorum_reached);
        expect_eq(vote_a.grant_token.len, 0);

        // Guard 3: DuplicateVote (Bob tries to stuff the ballot box)
        expect(hub.approve(alloc, "acme", "tk-prod-migrate-01", "user_bob", "dba", "vote again", now + 2_500) == ApprovalGateError.DuplicateVote);

        // Valid vote #2 of 2 (Security) -> reaches Quorum!
        let vote_b = hub.approve(alloc, "acme", "tk-prod-migrate-01", "user_carol", "security", "Risk reviewed", now + 3_000)?;
        defer vote_b.deinit();
        expect_eq(vote_b.status, TicketStatus.Approved);
        expect_eq(vote_b.approvals_count, 2);
        expect(vote_b.quorum_reached);
        expect_eq(vote_b.grant_token.len, 42); // "apg_grant_" (10) + 32 hex chars

        // 2c. Single-veto rejection on another 2-of-3 ticket
        let sub3 = hub.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: "acme",
            ticket_id: "tk-prod-drop-02",
            agent_id: "capcode-agent-2",
            requester_id: "user_alice",
            action_kind: "db.write",
            resource_target: "prod/archive_logs",
            action_preview: "DROP TABLE archive_logs;",
            payload_bytes: "DROP TABLE archive_logs;",
            justification: "Free disk space",
            now_ms: now,
        })?;
        defer sub3.deinit();

        let v_first = hub.approve(alloc, "acme", "tk-prod-drop-02", "user_bob", "dba", "Disk at 95%", now + 1_000)?;
        defer v_first.deinit();
        expect_eq(v_first.status, TicketStatus.Pending);

        let v_veto = hub.reject(alloc, "acme", "tk-prod-drop-02", "user_carol", "security", "Retention policy violation", now + 1_500)?;
        defer v_veto.deinit();
        expect_eq(v_veto.status, TicketStatus.Rejected);
        expect_eq(v_veto.rejections_count, 1);
        expect(!v_veto.quorum_reached);
        expect_eq(v_veto.grant_token.len, 0);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 3: Idempotency, TTL Expiry, Cancellation & One-Time Grant Security
// ============================================================================

test("3. @cap/agent-approval-gate — idempotency, TTL expiry, cancelTicket & one-time execution grant tamper/replay defense", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = ApprovalGateHub.init(alloc);
        defer hub.deinit();

        hub.addPolicyRule("finops", PolicyRuleInput {
            rule_id: "outbound-email",
            priority: 400,
            action_kind_pattern: "mcp.email.send",
            resource_pattern: "external/*",
            decision: .RequireApproval,
            risk_tier: .High,
            required_approvals: 1,
            allowed_roles: &.{ "manager" },
            ttl_ms: 10_000,
            grant_ttl_ms: 5_000,
            reason: "External customer email requires manager approval",
        })?;

        const t0: i64 = 1_700_001_000_000;
        const payload = "{\"to\":\"vip@client.com\",\"subject\":\"Invoice #9921\"}";

        // 3a. Idempotent submission returns same ticket without duplication
        let s1 = hub.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: "finops",
            idempotency_key: "idem-email-9921",
            agent_id: "capclaw-mailer",
            requester_id: "agent_ops",
            action_kind: "mcp.email.send",
            resource_target: "external/vip@client.com",
            action_preview: "Send Invoice #9921 to vip@client.com",
            payload_bytes: payload,
            now_ms: t0,
        })?;
        defer s1.deinit();
        expect(!s1.deduplicated);

        let s1_dup = hub.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: "finops",
            idempotency_key: "idem-email-9921",
            agent_id: "capclaw-mailer",
            requester_id: "agent_ops",
            action_kind: "mcp.email.send",
            resource_target: "external/vip@client.com",
            action_preview: "Send Invoice #9921 to vip@client.com",
            payload_bytes: payload,
            now_ms: t0 + 100,
        })?;
        defer s1_dup.deinit();
        expect(s1_dup.deduplicated);
        expect(std.mem.eql(u8, s1.ticket_id, s1_dup.ticket_id));

        // Conflicting payload under same idempotency_key must fail
        expect(hub.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: "finops",
            idempotency_key: "idem-email-9921",
            agent_id: "capclaw-mailer",
            requester_id: "agent_ops",
            action_kind: "mcp.email.send",
            resource_target: "external/vip@client.com",
            payload_bytes: "{\"to\":\"other@external.com\",\"subject\":\"Invoice #9921\"}",
            now_ms: t0 + 200,
        }) == ApprovalGateError.IdempotencyPayloadConflict);

        // Approve ticket to mint one-time execution grant
        let vo = hub.approve(alloc, "finops", s1.ticket_id, "mgr_dave", "manager", "Approved", t0 + 1_000)?;
        defer vo.deinit();
        expect_eq(vo.status, TicketStatus.Approved);

        // Wrong token -> GrantInvalid
        expect(hub.consumeExecutionGrant(alloc, ConsumeGrantInput {
            tenant_id: "finops",
            ticket_id: s1.ticket_id,
            grant_token: "apg_grant_00000000000000000000000000000000",
            payload_bytes: payload,
            executor_id: "capclaw-mailer",
            now_ms: t0 + 2_000,
        }) == ApprovalGateError.GrantInvalid);

        // Modified payload after approval -> PayloadHashMismatch
        expect(hub.consumeExecutionGrant(alloc, ConsumeGrantInput {
            tenant_id: "finops",
            ticket_id: s1.ticket_id,
            grant_token: vo.grant_token,
            payload_bytes: "{\"to\":\"vip@client.com\",\"subject\":\"Invoice #9999\"}",
            executor_id: "capclaw-mailer",
            now_ms: t0 + 2_000,
        }) == ApprovalGateError.PayloadHashMismatch);

        // Expired grant -> GrantExpired
        expect(hub.consumeExecutionGrant(alloc, ConsumeGrantInput {
            tenant_id: "finops",
            ticket_id: s1.ticket_id,
            grant_token: vo.grant_token,
            payload_bytes: payload,
            executor_id: "capclaw-mailer",
            now_ms: t0 + 10_000,
        }) == ApprovalGateError.GrantExpired);

        // Valid consumption succeeds
        let receipt = hub.consumeExecutionGrant(alloc, ConsumeGrantInput {
            tenant_id: "finops",
            ticket_id: s1.ticket_id,
            grant_token: vo.grant_token,
            payload_bytes: payload,
            executor_id: "capclaw-mailer",
            now_ms: t0 + 2_500,
        })?;
        defer receipt.deinit();
        expect_eq(receipt.payload_hash, computePayloadHash(payload));
        expect_eq(receipt.approvals_count, 1);

        // Duplicate replay -> GrantAlreadyConsumed
        expect(hub.consumeExecutionGrant(alloc, ConsumeGrantInput {
            tenant_id: "finops",
            ticket_id: s1.ticket_id,
            grant_token: vo.grant_token,
            payload_bytes: payload,
            executor_id: "capclaw-mailer",
            now_ms: t0 + 2_600,
        }) == ApprovalGateError.GrantAlreadyConsumed);

        // 3b. TTL expiration sweeper + cancelTicket
        let s_exp = hub.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: "finops",
            ticket_id: "tk-will-expire",
            agent_id: "capclaw-mailer",
            requester_id: "agent_ops",
            action_kind: "mcp.email.send",
            resource_target: "external/timeout@client.com",
            payload_bytes: "timeout-body",
            now_ms: t0,
        })?;
        defer s_exp.deinit();

        let s_cancel = hub.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: "finops",
            ticket_id: "tk-will-cancel",
            agent_id: "capclaw-mailer",
            requester_id: "agent_ops",
            action_kind: "mcp.email.send",
            resource_target: "external/cancel@client.com",
            payload_bytes: "cancel-body",
            now_ms: t0,
        })?;
        defer s_cancel.deinit();

        hub.cancelTicket("finops", "tk-will-cancel", "agent_ops", "User aborted task", t0 + 3_000)?;
        let sweep = hub.expireDueTickets(t0 + 15_000)?;
        expect_eq(sweep.scanned_tickets, 1);
        expect_eq(sweep.expired_tickets, 1);

        let v_exp = hub.getTicket(alloc, "finops", "tk-will-expire")?;
        defer v_exp.deinit();
        expect_eq(v_exp.status, TicketStatus.Expired);

        let v_can = hub.getTicket(alloc, "finops", "tk-will-cancel")?;
        defer v_can.deinit();
        expect_eq(v_can.status, TicketStatus.Cancelled);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 4: Structured IM / WebChat Markdown Approval Card Rendering
// ============================================================================

test("4. @cap/agent-approval-gate — structured Markdown approval card rendering", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = ApprovalGateHub.init(alloc);
        defer hub.deinit();

        hub.addPolicyRule("capcode-prod", PolicyRuleInput {
            rule_id: "prod-release-push",
            priority: 700,
            action_kind_pattern: "shell.exec",
            resource_pattern: "git push origin release/*",
            decision: .RequireApproval,
            risk_tier: .High,
            required_approvals: 2,
            allowed_roles: &.{ "release_mgr", "security" },
            ttl_ms: 180_000,
            reason: "Production release push requires 2 approvers",
        })?;

        const now: i64 = 1_700_005_000_000;
        let sub = hub.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: "capcode-prod",
            ticket_id: "tk-rel-404",
            agent_id: "capcode-cli",
            requester_id: "dev_eve",
            action_kind: "shell.exec",
            resource_target: "git push origin release/v3.2",
            action_preview: "git push origin release/v3.2 --tags",
            payload_bytes: "git push origin release/v3.2 --tags",
            justification: "Publish v3.2 security patch",
            now_ms: now,
        })?;
        defer sub.deinit();

        let vote1 = hub.approve(alloc, "capcode-prod", "tk-rel-404", "mgr_frank", "release_mgr", "Changelog verified", now + 10_000)?;
        defer vote1.deinit();

        let view = hub.getTicket(alloc, "capcode-prod", "tk-rel-404")?;
        defer view.deinit();

        const card = renderApprovalCardMarkdown(alloc, &view, ApprovalCardOptions {
            now_ms: now + 30_000,
            include_command_hints: true,
            include_payload_hash: true,
            include_votes: true,
        })?;
        defer alloc.free(card);

        expect(std.mem.indexOf(u8, card, "### [HIGH] Approval Request — `tk-rel-404` (PENDING)") != null);
        expect(std.mem.indexOf(u8, card, "1 / 2 approvals `[#-]`") != null);
        expect(std.mem.indexOf(u8, card, "git push origin release/v3.2 --tags") != null);
        expect(std.mem.indexOf(u8, card, "150s remaining") != null);
        expect(std.mem.indexOf(u8, card, "fnv1a64:") != null);
        expect(std.mem.indexOf(u8, card, "[APPROVE] `mgr_frank` (release_mgr): Changelog verified") != null);
        expect(std.mem.indexOf(u8, card, "/approve tk-rel-404") != null);

        // Also verify convenience method on hub
        const card2 = hub.renderTicketCardMarkdown(alloc, "capcode-prod", "tk-rel-404", ApprovalCardOptions {
            now_ms: now + 30_000,
        })?;
        defer alloc.free(card2);
        expect(std.mem.eql(u8, card, card2));
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("APG1") Hibernation Archive & Cold Restore
// ============================================================================

test("5. @cap/agent-approval-gate — APG1 Zstd hibernation archive, tamper detection, tenant export & lossless cold restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub1 = ApprovalGateHub.init(alloc);
        defer hub1.deinit();

        const now: i64 = 1_700_010_000_000;

        // Populate 2 tenants with realistic rules & pending/approved tickets
        hub1.addPolicyRule("tenant-alpha", PolicyRuleInput {
            rule_id: "alpha-wire-2of3",
            priority: 900,
            action_kind_pattern: "mcp.finance.*",
            resource_pattern: "wire/*",
            decision: .RequireApproval,
            risk_tier: .Critical,
            required_approvals: 2,
            allowed_roles: &.{ "cfo", "treasury", "audit" },
            ttl_ms: 86_400_000,
            grant_ttl_ms: 3_600_000,
            reason: "Wire transfer requires 2-of-3 Quorum",
        })?;
        hub1.addPolicyRule("tenant-beta", PolicyRuleInput {
            rule_id: "beta-shell-push",
            priority: 600,
            action_kind_pattern: "shell.exec",
            resource_pattern: "git push*",
            decision: .RequireApproval,
            risk_tier: .High,
            required_approvals: 1,
            allowed_roles: &.{ "lead" },
            ttl_ms: 3_600_000,
            reason: "Remote push requires lead approval",
        })?;

        // Submit 20 tickets on tenant-alpha (first ticket gets 1/2 vote before hibernation)
        let i: usize = 0;
        while (i < 20) {
            let id_buf: [32]u8 = undefined;
            const tk_id = std.fmt.bufPrint(&id_buf, "alpha-wire-{d}", .{i}) catch unreachable;
            let sub = hub1.submitApproval(alloc, ApprovalRequestInput {
                tenant_id: "tenant-alpha",
                ticket_id: tk_id,
                idempotency_key: tk_id,
                agent_id: "capclaw-treasury-bot",
                requester_id: "agent_treasury",
                action_kind: "mcp.finance.transfer",
                resource_target: "wire/vendor-acme-usd",
                action_preview: "Transfer $45,000 USD to Acme Cloud Infrastructure (Invoice #2026-Q4)",
                payload_bytes: "wire:vendor-acme-usd:4500000:USD",
                justification: "Quarterly infrastructure settlement awaiting CFO + Treasury sign-off",
                now_ms: now + (@as(i64, @intCast(i)) * 1_000),
            })?;
            defer sub.deinit();
            i += 1;
        }

        // First vote cast before Agent hibernates to 0 bytes
        let pre_vote = hub1.approve(alloc, "tenant-alpha", "alpha-wire-0", "cfo_jane", "cfo", "Budget verified", now + 50_000)?;
        defer pre_vote.deinit();
        expect_eq(pre_vote.status, TicketStatus.Pending);
        expect_eq(pre_vote.approvals_count, 1);

        // Tenant-beta ticket
        let sub_b = hub1.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: "tenant-beta",
            ticket_id: "beta-push-1",
            agent_id: "capcode-bot",
            requester_id: "dev_bob",
            action_kind: "shell.exec",
            resource_target: "git push origin main",
            action_preview: "git push origin main",
            payload_bytes: "git push origin main",
            now_ms: now,
        })?;
        defer sub_b.deinit();

        // Export full "APG1" archive
        const full_archive = hub1.exportArchive(alloc)?;
        defer alloc.free(full_archive);

        const hdr = inspectArchiveHeader(full_archive)?;
        expect_eq(hdr.tenant_count, 2);
        expect_eq(hdr.ticket_count, 21);
        expect(hdr.compressed_size < hdr.raw_size);

        const ratio_pct = (@as(f64, @floatFromInt(full_archive.len)) * 100.0) / @as(f64, @floatFromInt(hdr.raw_size));
        std.debug.print(
            "\n[APG1 Archive] raw={d}B, zstd_frame={d}B (payload={d}B), ratio={d:.1}%\n",
            .{ hdr.raw_size, full_archive.len, hdr.compressed_size, ratio_pct },
        );

        // Single-bit tamper test -> ChecksumMismatch
        let tampered = alloc.dupe(u8, full_archive) catch unreachable;
        defer alloc.free(tampered);
        tampered[APG_HEADER_SIZE + (tampered.len - APG_HEADER_SIZE) / 2] ^= 0x01;
        expect(inspectArchiveHeader(tampered) == ApprovalGateError.ChecksumMismatch);

        let hub_tamper = ApprovalGateHub.init(alloc);
        defer hub_tamper.deinit();
        expect(hub_tamper.importArchive(tampered) == ApprovalGateError.ChecksumMismatch);
        expect_eq(hub_tamper.stats().tenant_count, 0);

        // Cold restore into fresh hub2 (simulating wake-up after 0B hibernation)
        let hub2 = ApprovalGateHub.init(alloc);
        defer hub2.deinit();
        const report = hub2.importArchive(full_archive)?;
        expect_eq(report.tenants_restored, 2);
        expect_eq(report.rules_restored, 2);
        expect_eq(report.tickets_restored, 21);
        expect_eq(report.votes_restored, 1);

        // Complete 2nd Quorum vote AFTER cold restore and consume the one-time grant!
        let post_vote = hub2.approve(alloc, "tenant-alpha", "alpha-wire-0", "treasury_kim", "treasury", "Wire approved after wake-up", now + 3_600_000)?;
        defer post_vote.deinit();
        expect_eq(post_vote.status, TicketStatus.Approved);
        expect_eq(post_vote.approvals_count, 2);
        expect(post_vote.quorum_reached);

        let receipt = hub2.consumeExecutionGrant(alloc, ConsumeGrantInput {
            tenant_id: "tenant-alpha",
            ticket_id: "alpha-wire-0",
            grant_token: post_vote.grant_token,
            payload_bytes: "wire:vendor-acme-usd:4500000:USD",
            executor_id: "capclaw-treasury-bot",
            now_ms: now + 3_605_000,
        })?;
        defer receipt.deinit();
        expect_eq(receipt.approvals_count, 2);

        // Tenant-scoped export restores only tenant-beta into hub3
        const beta_archive = hub1.exportTenantArchive(alloc, "tenant-beta")?;
        defer alloc.free(beta_archive);
        let hub3 = ApprovalGateHub.init(alloc);
        defer hub3.deinit();
        const beta_rep = hub3.importArchive(beta_archive)?;
        expect_eq(beta_rep.tenants_restored, 1);
        expect_eq(beta_rep.tickets_restored, 1);
        expect_eq(hub3.stats().tenant_count, 1);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});
