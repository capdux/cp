// Multi-Tenant Zero-Trust RBAC/ABAC & Least-Privilege Delegation Full-Stack E2E Test (Batch 134a)
//
// Exercises 7 pure-CP, zero-FFI packages in a unified enterprise zero-trust access control,
// least-privilege agent delegation, secrets brokering, MCP tool governance, safety guardrail,
// HITL Quorum escalation, tamper-evident audit & tiered cold-hibernation pipeline under a
// single `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-rbac-policy    — Hierarchical RBAC (`Owner > Admin > Dev > Viewer`), ABAC
//                                  `ExplicitDeny` precedence, least-privilege time-bounded agent
//                                  delegation, escalation prevention, cascading revocation & "RBP1"
//   2. @cap/agent-approval-gate  — 2-of-2 Quorum HITL escalation for high-risk actions, anti-self-
//                                  approval, one-time payload-bound grants & "APG1" Zstd archive
//   3. @cap/agent-secrets-broker — HKDF-SHA256 + ChaCha20-Poly1305 envelope vault & least-privilege
//                                  scoped HMAC-SHA256 capability tokens
//   4. @cap/agent-mcp-hub        — Multi-tenant MCP server/tool registry, risk policy auth & "MCP1"
//   5. @cap/agent-guardrail-kit  — Input injection scoring & output DLP/canary verification
//   6. @cap/agent-audit-trail    — Tamper-evident SHA-256 audit hash chain, redaction & "AUD1"
//   7. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Human `Dev` issues strict-subset 5-min delegated grant (`workspace:read`, `tool:run_tests`)
//      to coding Agent -> `verifyDelegatedAction` allow -> `SecretsBroker` scoped token unseal ->
//      `McpHub` tool call authorization -> `GuardrailHub` output safety & canary verification ->
//      `AuditTrailHub` SHA-256 tamper-evident auto-redacted trail
//   2. Zero-trust boundary verification: Agent escalation attempt (`prod:deploy`) blocked by
//      `PrivilegeEscalationDenied` + ABAC `ExplicitDeny` (`off_hours == "true"`) overriding role
//      `Allow` + `revokeDelegatedGrant` cascading child revocation (`DeniedGrantRevoked`) +
//      high-risk action escalated to `ApprovalGateHub` 2-of-2 Quorum sign-off & grant consumption
//   3. Multi-tenant "RBP1" + "APG1" + "MCP1" + "AUD1" Zstd archives via `TieredMemoryPool`
//      ("AMS1") -> cross-tenant isolation & single-bit `ChecksumMismatch` tamper detection ->
//      cold restore into brand-new instances verifying role inheritance, ABAC rules, delegation/
//      revocation state, pending approval continuation & audit chain parity (0 bytes leaked)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    RBP_MAGIC,
    RBP_HEADER_SIZE,
    RbacPolicyError,
    PolicyEffect,
    DecisionReason,
    AttrScope,
    ConditionOp,
    PrincipalKind,
    PolicyEngineConfig,
    AttrKv,
    PolicyCondition,
    RoleInput,
    PrincipalInput,
    AbacRuleInput,
    AccessRequest,
    DelegatedGrantInput,
    DelegatedActionRequest,
    RbacPolicyEngine,
    inspectArchiveHeader as inspectRbpArchiveHeader,
} from "@cap/agent-rbac-policy";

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
    computePayloadHash,
    inspectArchiveHeader as inspectApgArchiveHeader,
} from "@cap/agent-approval-gate";

import {
    SCOPE_SECRET_READ,
    SCOPE_SECRET_LIST,
    SecretsError,
    SecretsBrokerConfig,
    IssueTokenRequest,
    SecretsBroker,
} from "@cap/agent-secrets-broker";

import {
    MCP_MAGIC,
    MCP_HEADER_SIZE,
    McpError,
    ToolRiskLevel,
    AuthDecisionKind,
    McpServerSpec,
    McpToolSpec,
    TenantRiskPolicy,
    McpHub,
    inspectSnapshotHeader as inspectMcpSnapshotHeader,
} from "@cap/agent-mcp-hub";

import {
    GuardDecision,
    OutputDecision,
    GuardrailConfig,
    TenantGuardPolicy,
    GuardrailHub,
} from "@cap/agent-guardrail-kit";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditError,
    AuditCategory,
    AuditEventInput,
    AuditQuery,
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

fn seedEnterpriseHierarchy(engine: *RbacPolicyEngine, tenant_id: []const u8, now_ms: i64): void! {
    engine.defineRole(RoleInput {
        tenant_id: tenant_id,
        role_id: "Viewer",
        description: "Read-only observer",
        allow_permissions: &.{ "workspace:read", "workspace:read_*", "tool:read_*" },
        now_ms: now_ms,
    })?;

    engine.defineRole(RoleInput {
        tenant_id: tenant_id,
        role_id: "Dev",
        description: "Application developer",
        allow_permissions: &.{ "workspace:write_*", "tool:run_tests", "tool:lint_*", "deploy:staging" },
        now_ms: now_ms,
    })?;
    engine.inheritRole(tenant_id, "Dev", "Viewer", now_ms)?;

    engine.defineRole(RoleInput {
        tenant_id: tenant_id,
        role_id: "Admin",
        description: "Tenant administrator",
        allow_permissions: &.{ "workspace:*", "tool:*", "deploy:*", "prod:deploy" },
        now_ms: now_ms,
    })?;
    engine.inheritRole(tenant_id, "Admin", "Dev", now_ms)?;

    engine.defineRole(RoleInput {
        tenant_id: tenant_id,
        role_id: "Owner",
        description: "Tenant owner",
        allow_permissions: &.{ "billing:*", "org:*" },
        now_ms: now_ms,
    })?;
    engine.inheritRole(tenant_id, "Owner", "Admin", now_ms)?;
}

const RUN_TESTS_SCHEMA: []const u8 =
    "{\"type\":\"object\",\"required\":[\"suite\"],\"properties\":{\"suite\":{\"type\":\"string\"}}}";

// ============================================================================
// Scenario 1:
// Human `Dev` Delegates Strict Subset (`workspace:read`, `tool:run_tests`, TTL 5m)
// -> `verifyDelegatedAction` Allow -> `SecretsBroker` Scoped Capability Token ->
// `McpHub` Tool Execution Auth -> `GuardrailHub` Output Safety & Canary Check ->
// `AuditTrailHub` SHA-256 Tamper-Evident Auto-Redacted Trail
// ============================================================================
test("Scenario 1: Dev Least-Privilege Delegation -> SecretsBroker -> McpHub -> GuardrailHub -> AuditTrailHub", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-zt-rbac-01";
        const t0_i64: i64 = 1_795_000_000_000;
        const t0_u64: u64 = 1_795_000_000_000;
        const master_key = "cap-zt-rbac-134a-master-key-32bytes!";
        const ci_runner_secret = "sk-proj-134a999988887777666655554444";
        const canary = "CANARY-RBP-134A-DO-NOT-LEAK";

        let rbac = RbacPolicyEngine.init(alloc)?;
        defer rbac.deinit();

        let broker = SecretsBroker.init(alloc, master_key, SecretsBrokerConfig {})?;
        defer broker.deinit();

        let mcp = McpHub.init(alloc);
        defer mcp.deinit();

        let guard = GuardrailHub.init(alloc, GuardrailConfig {})?;
        defer guard.deinit();

        let aud = AuditTrailHub.init(alloc);
        defer aud.deinit();

        // 1. Seed role hierarchy & register human Dev + coding Agent
        seedEnterpriseHierarchy(&rbac, tenant, t0_i64)?;
        rbac.registerPrincipal(PrincipalInput {
            tenant_id: tenant,
            principal_id: "human-dev-alice",
            kind: .Human,
            roles: &.{"Dev"},
            attributes: &.{ AttrKv { key: "team", value: "core-compiler" } },
            now_ms: t0_i64,
        })?;
        rbac.registerPrincipal(PrincipalInput {
            tenant_id: tenant,
            principal_id: "agent-coder-01",
            kind: .Agent,
            now_ms: t0_i64,
        })?;

        // 2. Human Dev delegates strict subset (`workspace:read`, `tool:run_tests`) for 5 minutes (300,000 ms)
        rbac.issueDelegatedGrant(DelegatedGrantInput {
            grant_id: "grant-dev-test-5m",
            tenant_id: tenant,
            delegator_id: "human-dev-alice",
            agent_id: "agent-coder-01",
            permissions: &.{ "workspace:read", "tool:run_tests" },
            resource_scope: "repo:cap/core/*",
            max_sub_delegation_depth: 1,
            ttl_ms: 5 * 60 * 1000,
            now_ms: t0_i64,
            justification: "Run unit tests on PR #134a with read-only repo access",
        })?;

        // Verify delegated actions are allowed within scope & TTL
        let v_read = rbac.verifyDelegatedAction(alloc, DelegatedActionRequest {
            tenant_id: tenant,
            grant_id: "grant-dev-test-5m",
            agent_id: "agent-coder-01",
            action: "workspace:read",
            resource: "repo:cap/core/src/index.cp",
            now_ms: t0_i64 + 10_000,
        })?;
        defer v_read.deinit();
        expect(v_read.allowed);
        expect(v_read.reason == DecisionReason.AllowedByDelegatedGrant);
        expect(std.mem.eql(u8, v_read.matched_grant_id, "grant-dev-test-5m"));

        let v_test = rbac.verifyDelegatedAction(alloc, DelegatedActionRequest {
            tenant_id: tenant,
            grant_id: "grant-dev-test-5m",
            agent_id: "agent-coder-01",
            action: "tool:run_tests",
            resource: "repo:cap/core/tests/suite",
            now_ms: t0_i64 + 12_000,
        })?;
        defer v_test.deinit();
        expect(v_test.allowed);
        expect(v_test.reason == DecisionReason.AllowedByDelegatedGrant);

        // Out-of-scope write action must be denied by delegation scope
        let v_write_denied = rbac.verifyDelegatedAction(alloc, DelegatedActionRequest {
            tenant_id: tenant,
            grant_id: "grant-dev-test-5m",
            agent_id: "agent-coder-01",
            action: "workspace:write_file",
            resource: "repo:cap/core/src/index.cp",
            now_ms: t0_i64 + 15_000,
        })?;
        defer v_write_denied.deinit();
        expect(!v_write_denied.allowed);
        expect(v_write_denied.reason == DecisionReason.DeniedGrantScopeMismatch);

        // 3. SecretsBroker: store CI runner token and mint least-privilege scoped capability token
        const sec_meta = broker.putSecret(tenant, "ci_test_runner_key", ci_runner_secret, t0_u64)?;
        expect_eq(sec_meta.version, 1 as u32);

        // Insufficient-scope token (list-only) MUST be rejected with InsufficientScope
        let list_tok = broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: tenant,
            subject_id: "agent-coder-01",
            scope_mask: SCOPE_SECRET_LIST,
            now_ms: t0_u64 + 12_000,
            ttl_ms: 60_000,
        })?;
        defer list_tok.deinit();

        let scope_blocked = false;
        * = broker.verifyAndGetSecret(
            alloc,
            list_tok.token,
            tenant,
            "ci_test_runner_key",
            t0_u64 + 12_500,
        ) catch |e| {
            if (e == SecretsError.InsufficientScope) scope_blocked = true;
        };
        expect(scope_blocked);

        // Scoped read token (TTL aligned to 5m delegation) unseals CI runner secret
        let read_tok = broker.issueScopedToken(alloc, IssueTokenRequest {
            tenant_id: tenant,
            subject_id: "agent-coder-01",
            scope_mask: SCOPE_SECRET_READ,
            now_ms: t0_u64 + 13_000,
            ttl_ms: 5 * 60 * 1000,
        })?;
        defer read_tok.deinit();

        let unsealed_ci = broker.verifyAndGetSecret(
            alloc,
            read_tok.token,
            tenant,
            "ci_test_runner_key",
            t0_u64 + 13_500,
        )?;
        defer unsealed_ci.deinit();
        expect(std.mem.eql(u8, unsealed_ci.asSlice(), ci_runner_secret));

        // 4. McpHub: register shared test-runner server & authorize `run_tests` execution
        * = mcp.registerSharedServer(McpServerSpec {
            name: "srv-ci-runner",
            version: "2.0.0",
            description: "Sandboxed unit test execution MCP server",
        })?;
        * = mcp.registerSharedTool("srv-ci-runner", McpToolSpec {
            name: "run_tests",
            description: "Execute repository test suite in read-only sandbox",
            input_schema_json: RUN_TESTS_SCHEMA,
            risk_level: ToolRiskLevel.ReadOnly,
        })?;
        * = mcp.registerTenant(tenant, TenantRiskPolicy {
            allow_read_only: true,
            max_calls_per_min: 60,
        })?;
        mcp.bindSharedServer(tenant, "srv-ci-runner")?;

        const mcp_auth = mcp.authorizeCall(tenant, "run_tests", t0_i64 + 14_000)?;
        expect(mcp_auth.kind == AuthDecisionKind.Allow);

        // 5. GuardrailHub: verify tool output is clean and blocks canary leakage
        const blocked_terms: [1][]const u8 = [ "exfiltrate_master_key" ];
        guard.setTenantPolicy(tenant, TenantGuardPolicy {
            block_score_threshold: 7000,
            flag_score_threshold: 3000,
            block_injections: true,
            mask_pii: true,
            allow_api_key_unmask: false,
            block_on_canary_leak: true,
            redact_output_secrets: true,
            system_prompt_canary: canary,
            custom_blocked_terms: &blocked_terms,
        })?;

        const tool_output = "{\"suite\":\"rbac-core\",\"passed\":24,\"failed\":0,\"leaked_bytes\":0}";
        let out_ok = guard.inspectOutput(alloc, tenant, tool_output)?;
        defer out_ok.deinit();
        expect(out_ok.decision == OutputDecision.Allow);

        const leaky_output = "{\"suite\":\"rbac-core\",\"debug\":\"CANARY-RBP-134A-DO-NOT-LEAK\"}";
        let out_leak = guard.inspectOutput(alloc, tenant, leaky_output)?;
        defer out_leak.deinit();
        expect(out_leak.decision == OutputDecision.Block);
        expect(out_leak.canary_leaked);

        // 6. AuditTrailHub: SHA-256 tamper-evident trail with automatic secret redaction
        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 10_000,
            category: AuditCategory.AuthEvent,
            actor_id: "human-dev-alice",
            action: "rbac.delegation_issued",
            summary: "Delegated [workspace:read, tool:run_tests] to agent-coder-01 (TTL=300s)",
        })?;
        const sec_ev_id = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 14_500,
            category: AuditCategory.ToolExec,
            actor_id: "agent-coder-01",
            action: "mcp.run_tests_completed",
            summary: "Executed run_tests via srv-ci-runner using bearer sk-proj-134a999988887777666655554444",
        })?;
        expect(sec_ev_id > 0);

        const ver = aud.verifyTenantChain(tenant)?;
        expect(ver.ok);
        expect_eq(ver.verified_events, 2 as u64);

        const ndjson = aud.exportNdjson(alloc, tenant, AuditQuery {})?;
        defer alloc.free(ndjson);
        expect(containsSubstr(ndjson, REDACTED_MARKER));
        expect(!containsSubstr(ndjson, ci_runner_secret));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// Zero-Trust Boundary Enforcement:
//   - Privilege Escalation Blocked (`prod:deploy` -> `PrivilegeEscalationDenied`)
//   - ABAC `ExplicitDeny` (`off_hours == "true"`) Overrides Role `Allow`
//   - Cascading Sub-Delegation Revocation (`revokeDelegatedGrant` -> `DeniedGrantRevoked`)
//   - High-Risk Action Escalation to `ApprovalGateHub` 2-of-2 Quorum Sign-Off
// ============================================================================
test("Scenario 2: Zero-Trust Escalation Block, ABAC ExplicitDeny, Cascading Revocation & 2-of-2 Quorum Approval", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-zt-boundary-02";
        const t0_i64: i64 = 1_796_000_000_000;

        let rbac = RbacPolicyEngine.initWithConfig(alloc, PolicyEngineConfig {
            max_delegation_depth: 2,
        })?;
        defer rbac.deinit();

        let gate = ApprovalGateHub.init(alloc);
        defer gate.deinit();

        let aud = AuditTrailHub.init(alloc);
        defer aud.deinit();

        // 1. Seed hierarchy & principals (Dev, Admin, Orchestrator Agent, Sub-Agent)
        seedEnterpriseHierarchy(&rbac, tenant, t0_i64)?;
        rbac.registerPrincipal(PrincipalInput {
            tenant_id: tenant,
            principal_id: "dev-bob",
            kind: .Human,
            roles: &.{"Dev"},
            now_ms: t0_i64,
        })?;
        rbac.registerPrincipal(PrincipalInput {
            tenant_id: tenant,
            principal_id: "admin-carol",
            kind: .Human,
            roles: &.{"Admin"},
            attributes: &.{ AttrKv { key: "clearance", value: "5" } },
            now_ms: t0_i64,
        })?;
        rbac.registerPrincipal(PrincipalInput {
            tenant_id: tenant,
            principal_id: "agent-planner",
            kind: .Agent,
            now_ms: t0_i64,
        })?;
        rbac.registerPrincipal(PrincipalInput {
            tenant_id: tenant,
            principal_id: "agent-worker",
            kind: .Agent,
            now_ms: t0_i64,
        })?;

        // 2. Escalation Defense: Dev tries to delegate `prod:deploy` -> PrivilegeEscalationDenied
        let esc_prod_blocked = false;
        rbac.issueDelegatedGrant(DelegatedGrantInput {
            grant_id: "grant-escalate-prod",
            tenant_id: tenant,
            delegator_id: "dev-bob",
            agent_id: "agent-planner",
            permissions: &.{"prod:deploy"},
            ttl_ms: 120_000,
            now_ms: t0_i64,
        }) catch |e| {
            if (e == RbacPolicyError.PrivilegeEscalationDenied) esc_prod_blocked = true;
        };
        expect(esc_prod_blocked);

        // Wildcard broadening attempt (`workspace:*` from Dev who lacks it) -> PrivilegeEscalationDenied
        let esc_wild_blocked = false;
        rbac.issueDelegatedGrant(DelegatedGrantInput {
            grant_id: "grant-escalate-wild",
            tenant_id: tenant,
            delegator_id: "dev-bob",
            agent_id: "agent-planner",
            permissions: &.{"workspace:*"},
            ttl_ms: 120_000,
            now_ms: t0_i64,
        }) catch |e| {
            if (e == RbacPolicyError.PrivilegeEscalationDenied) esc_wild_blocked = true;
        };
        expect(esc_wild_blocked);

        // 3. ABAC ExplicitDeny (`off_hours == "true"`) MUST override Admin role Allow (`prod:deploy`)
        rbac.addAbacRule(AbacRuleInput {
            tenant_id: tenant,
            rule_id: "deny-prod-offhours",
            description: "Block production deployments during off-hours regardless of role",
            effect: .Deny,
            priority: 100,
            action_pattern: "prod:*",
            resource_pattern: "cluster:prod-*",
            conditions: &.{
                PolicyCondition { scope: .Environment, key: "off_hours", op: .Equals, value: "true" },
            },
            now_ms: t0_i64,
        })?;

        // During business hours (`off_hours == "false"`), Admin is allowed
        let tr_biz = rbac.evaluateAccess(alloc, AccessRequest {
            tenant_id: tenant,
            principal_id: "admin-carol",
            action: "prod:deploy",
            resource: "cluster:prod-eu-1",
            env_attrs: &.{ AttrKv { key: "off_hours", value: "false" } },
            now_ms: t0_i64 + 1_000,
        })?;
        defer tr_biz.deinit();
        expect(tr_biz.allowed);
        expect(tr_biz.reason == DecisionReason.AllowedByRolePermission);

        // During off-hours (`off_hours == "true"`), ExplicitDeny overrides Admin's role Allow!
        let tr_off = rbac.evaluateAccess(alloc, AccessRequest {
            tenant_id: tenant,
            principal_id: "admin-carol",
            action: "prod:deploy",
            resource: "cluster:prod-eu-1",
            env_attrs: &.{ AttrKv { key: "off_hours", value: "true" } },
            now_ms: t0_i64 + 2_000,
        })?;
        defer tr_off.deinit();
        expect(!tr_off.allowed);
        expect(tr_off.effect == PolicyEffect.Deny);
        expect(tr_off.reason == DecisionReason.DeniedByExplicitAbacRule);
        expect(std.mem.eql(u8, tr_off.matched_rule_id, "deny-prod-offhours"));

        // 4. Chained Sub-Delegation + Instant Cascading Revocation (`DeniedGrantRevoked`)
        rbac.issueDelegatedGrant(DelegatedGrantInput {
            grant_id: "grant-root-ci",
            tenant_id: tenant,
            delegator_id: "dev-bob",
            agent_id: "agent-planner",
            permissions: &.{ "workspace:read", "tool:run_tests" },
            resource_scope: "repo:cap/*",
            max_sub_delegation_depth: 1,
            ttl_ms: 300_000,
            now_ms: t0_i64 + 3_000,
        })?;
        rbac.issueDelegatedGrant(DelegatedGrantInput {
            grant_id: "grant-child-worker",
            tenant_id: tenant,
            delegator_id: "agent-planner",
            agent_id: "agent-worker",
            parent_grant_id: "grant-root-ci",
            permissions: &.{"tool:run_tests"},
            resource_scope: "repo:cap/core/*",
            max_sub_delegation_depth: 0,
            ttl_ms: 120_000,
            now_ms: t0_i64 + 4_000,
        })?;

        // Child grant works before revocation
        let v_child_ok = rbac.verifyDelegatedAction(alloc, DelegatedActionRequest {
            tenant_id: tenant,
            grant_id: "grant-child-worker",
            agent_id: "agent-worker",
            action: "tool:run_tests",
            resource: "repo:cap/core/tests",
            now_ms: t0_i64 + 5_000,
        })?;
        defer v_child_ok.deinit();
        expect(v_child_ok.allowed);

        // Revoking root grant cascades immediately to child grant
        const rev_rep = rbac.revokeDelegatedGrant(tenant, "grant-root-ci", t0_i64 + 6_000, "anomalous access detected")?;
        expect_eq(rev_rep.revoked_count, 2 as usize);
        expect_eq(rev_rep.cascaded_children, 1 as usize);

        let v_root_rev = rbac.verifyDelegatedAction(alloc, DelegatedActionRequest {
            tenant_id: tenant,
            grant_id: "grant-root-ci",
            agent_id: "agent-planner",
            action: "workspace:read",
            resource: "repo:cap/core/src",
            now_ms: t0_i64 + 6_001,
        })?;
        defer v_root_rev.deinit();
        expect(!v_root_rev.allowed);
        expect(v_root_rev.reason == DecisionReason.DeniedGrantRevoked);

        let v_child_rev = rbac.verifyDelegatedAction(alloc, DelegatedActionRequest {
            tenant_id: tenant,
            grant_id: "grant-child-worker",
            agent_id: "agent-worker",
            action: "tool:run_tests",
            resource: "repo:cap/core/tests",
            now_ms: t0_i64 + 6_002,
        })?;
        defer v_child_rev.deinit();
        expect(!v_child_rev.allowed);
        expect(v_child_rev.reason == DecisionReason.DeniedGrantRevoked);

        // 5. Escalate blocked high-risk `prod:deploy` to ApprovalGateHub 2-of-2 Quorum
        const quorum_roles: [2][]const u8 = [ "security-lead", "release-mgr" ];
        gate.addPolicyRule(tenant, PolicyRuleInput {
            rule_id: "rule-prod-deploy-2of2",
            priority: 300,
            action_kind_pattern: "prod:deploy*",
            resource_pattern: "cluster:prod-*",
            decision: .RequireApproval,
            risk_tier: .Critical,
            required_approvals: 2,
            allowed_roles: &quorum_roles,
            ttl_ms: 30 * 60 * 1000,
            grant_ttl_ms: 10 * 60 * 1000,
            allow_self_approval: false,
            reason: "Off-hours production deployment requires 2-of-2 Quorum sign-off",
            enabled: true,
        })?;

        let eval_apg = gate.evaluateAction(alloc, ActionEvaluationInput {
            tenant_id: tenant,
            action_kind: "prod:deploy",
            resource_target: "cluster:prod-eu-1",
        })?;
        defer eval_apg.deinit();
        expect(eval_apg.decision == PolicyDecision.RequireApproval);
        expect(eval_apg.risk_tier == RiskTier.Critical);
        expect_eq(eval_apg.required_approvals, 2 as u16);

        const deploy_payload = "{\"cluster\":\"prod-eu-1\",\"image\":\"cap-api:v2.8.0-hotfix\"}";
        let ticket = gate.submitApproval(alloc, ApprovalRequestInput {
            tenant_id: tenant,
            idempotency_key: "idem-prod-deploy-134a",
            agent_id: "agent-planner",
            requester_id: "admin-carol",
            session_id: "sess-prod-hotfix-134a",
            channel_hint: "slack:#prod-quorum",
            action_kind: "prod:deploy",
            resource_target: "cluster:prod-eu-1",
            action_preview: "Emergency hotfix deployment to cluster:prod-eu-1",
            payload_bytes: deploy_payload,
            justification: "Security hotfix escalated after RBAC/ABAC off-hours gate",
            now_ms: t0_i64 + 7_000,
        })?;
        defer ticket.deinit();
        expect(ticket.status == TicketStatus.Pending);
        expect_eq(ticket.required_approvals, 2 as u16);

        // Enforce anti-self-approval & role allowlist
        expect(
            gate.approve(alloc, tenant, ticket.ticket_id, "admin-carol", "security-lead", "self-sign", t0_i64 + 7_100)
                == ApprovalGateError.SelfApprovalForbidden
        );
        expect(
            gate.approve(alloc, tenant, ticket.ticket_id, "dev-bob", "developer", "lgtm", t0_i64 + 7_200)
                == ApprovalGateError.ApproverNotAuthorized
        );

        // Vote 1/2
        let v1 = gate.approve(
            alloc,
            tenant,
            ticket.ticket_id,
            "approver-sec-lead",
            "security-lead",
            "Security diff verified",
            t0_i64 + 7_300,
        )?;
        defer v1.deinit();
        expect(v1.status == TicketStatus.Pending);
        expect_eq(v1.approvals_count, 1 as u16);

        // Duplicate vote blocked
        expect(
            gate.approve(alloc, tenant, ticket.ticket_id, "approver-sec-lead", "security-lead", "dup", t0_i64 + 7_350)
                == ApprovalGateError.DuplicateVote
        );

        // Vote 2/2 reaches Quorum and issues one-time execution grant
        let v2 = gate.approve(
            alloc,
            tenant,
            ticket.ticket_id,
            "approver-rel-mgr",
            "release-mgr",
            "Release window approved",
            t0_i64 + 7_400,
        )?;
        defer v2.deinit();
        expect(v2.status == TicketStatus.Approved);
        expect(v2.quorum_reached);
        expect(containsSubstr(v2.grant_token, "apg_grant_"));

        // Payload tampering & replay protection on grant consumption
        expect(
            gate.consumeExecutionGrant(alloc, ConsumeGrantInput {
                tenant_id: tenant,
                ticket_id: ticket.ticket_id,
                grant_token: v2.grant_token,
                payload_bytes: "{\"cluster\":\"prod-eu-1\",\"image\":\"tampered:latest\"}",
                executor_id: "agent-planner",
                now_ms: t0_i64 + 7_500,
            }) == ApprovalGateError.PayloadHashMismatch
        );

        let receipt = gate.consumeExecutionGrant(alloc, ConsumeGrantInput {
            tenant_id: tenant,
            ticket_id: ticket.ticket_id,
            grant_token: v2.grant_token,
            payload_bytes: deploy_payload,
            executor_id: "agent-planner",
            now_ms: t0_i64 + 7_600,
        })?;
        defer receipt.deinit();
        expect_eq(receipt.approvals_count, 2 as u16);
        expect_eq(receipt.payload_hash, computePayloadHash(deploy_payload));

        expect(
            gate.consumeExecutionGrant(alloc, ConsumeGrantInput {
                tenant_id: tenant,
                ticket_id: ticket.ticket_id,
                grant_token: v2.grant_token,
                payload_bytes: deploy_payload,
                executor_id: "agent-planner",
                now_ms: t0_i64 + 7_700,
            }) == ApprovalGateError.GrantAlreadyConsumed
        );

        // 6. Record all boundary events in AuditTrailHub & verify SHA-256 chain
        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 2_000,
            category: AuditCategory.AuthEvent,
            actor_id: "admin-carol",
            action: "rbac.abac_explicit_deny",
            summary: "Blocked prod:deploy via deny-prod-offhours; escalated to 2-of-2 Quorum",
        })?;
        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 6_000,
            category: AuditCategory.AuthEvent,
            actor_id: "dev-bob",
            action: "rbac.delegation_cascaded_revoke",
            summary: "Revoked grant-root-ci and cascaded to grant-child-worker",
        })?;
        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 7_600,
            category: AuditCategory.HitlDecision,
            actor_id: "agent-planner",
            action: "approval.quorum_grant_consumed",
            summary: "2-of-2 Quorum grant consumed for cluster:prod-eu-1 hotfix",
        })?;

        const ver = aud.verifyTenantChain(tenant)?;
        expect(ver.ok);
        expect_eq(ver.verified_events, 3 as u64);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// Multi-Tenant "RBP1" + "APG1" + "MCP1" + "AUD1" Zstd Archives via
// `TieredMemoryPool` ("AMS1") -> Cross-Tenant Isolation Block + Single-Bit
// Tamper Detection (`ChecksumMismatch`) -> Cold Restore to Brand-New Instances
// Verifying Role Inheritance, ABAC Rules, Delegation/Revocation State, Pending
// Approval Continuation & Audit Chain Parity (0 Bytes Leaked)
// ============================================================================
test("Scenario 3: Multi-Tenant RBP1 + APG1 + MCP1 + AUD1 via AMS1 Cold Hibernation, Tamper Check & Lossless Restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_a = "tenant-alpha-134a";
        const tenant_b = "tenant-beta-134a";
        const t0_i64: i64 = 1_797_000_000_000;
        const deploy_payload = "{\"cluster\":\"prod-eu-1\",\"release\":\"v3.0.0\"}";

        let cold_frames: ColdFrameBatch = undefined;
        let pending_ticket_id: []u8 = undefined;
        let pre_aud_head: [32]u8 = undefined;
        let pre_aud_events: u64 = 0;
        let rbp_raw_bytes: usize = 0;
        let rbp_frame_bytes: usize = 0;
        let ams_frame_bytes: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Populate Source Instances -> Export RBP1 + APG1 + MCP1 + AUD1
        //          -> TieredMemoryPool Hot -> Warm -> Cold ("AMS1")
        // --------------------------------------------------------------------
        {
            // 1. RbacPolicyEngine: seed tenant_a & tenant_b, export tenant_a isolated RBP1
            let rbac_a = RbacPolicyEngine.init(alloc)?;
            defer rbac_a.deinit();

            seedEnterpriseHierarchy(&rbac_a, tenant_a, t0_i64)?;
            seedEnterpriseHierarchy(&rbac_a, tenant_b, t0_i64)?;

            rbac_a.registerPrincipal(PrincipalInput {
                tenant_id: tenant_a,
                principal_id: "alpha-owner",
                kind: .Human,
                roles: &.{"Owner"},
                now_ms: t0_i64,
            })?;
            rbac_a.registerPrincipal(PrincipalInput {
                tenant_id: tenant_a,
                principal_id: "alpha-dev",
                kind: .Human,
                roles: &.{"Dev"},
                now_ms: t0_i64,
            })?;
            rbac_a.registerPrincipal(PrincipalInput {
                tenant_id: tenant_a,
                principal_id: "alpha-agent",
                kind: .Agent,
                now_ms: t0_i64,
            })?;
            rbac_a.registerPrincipal(PrincipalInput {
                tenant_id: tenant_b,
                principal_id: "beta-owner",
                kind: .Human,
                roles: &.{"Owner"},
                now_ms: t0_i64,
            })?;

            rbac_a.addAbacRule(AbacRuleInput {
                tenant_id: tenant_a,
                rule_id: "alpha-deny-offhours",
                description: "Block off-hours prod deploy for tenant alpha",
                effect: .Deny,
                priority: 900,
                action_pattern: "prod:*",
                resource_pattern: "cluster:prod-*",
                conditions: &.{
                    PolicyCondition { scope: .Environment, key: "off_hours", op: .Equals, value: "true" },
                },
                now_ms: t0_i64,
            })?;

            // Issue one active grant and one revoked grant on tenant_a
            rbac_a.issueDelegatedGrant(DelegatedGrantInput {
                grant_id: "grant-alpha-active",
                tenant_id: tenant_a,
                delegator_id: "alpha-dev",
                agent_id: "alpha-agent",
                permissions: &.{ "workspace:read", "tool:run_tests" },
                resource_scope: "repo:alpha/*",
                max_sub_delegation_depth: 1,
                ttl_ms: 600_000,
                now_ms: t0_i64,
            })?;
            rbac_a.issueDelegatedGrant(DelegatedGrantInput {
                grant_id: "grant-alpha-revoked",
                tenant_id: tenant_a,
                delegator_id: "alpha-dev",
                agent_id: "alpha-agent",
                permissions: &.{"tool:run_tests"},
                resource_scope: "repo:alpha/*",
                max_sub_delegation_depth: 0,
                ttl_ms: 600_000,
                now_ms: t0_i64 + 100,
            })?;
            const rev_a = rbac_a.revokeDelegatedGrant(tenant_a, "grant-alpha-revoked", t0_i64 + 500, "rotated")?;
            expect_eq(rev_a.revoked_count, 1 as usize);

            const rbp_archive = rbac_a.exportTenantArchive(alloc, tenant_a)?;
            defer alloc.free(rbp_archive);
            expect(std.mem.eql(u8, rbp_archive[0..4], RBP_MAGIC));
            const rbp_hdr = inspectRbpArchiveHeader(rbp_archive)?;
            expect_eq(rbp_hdr.tenant_count, 1 as u32);
            rbp_raw_bytes = rbp_hdr.raw_len as usize;
            rbp_frame_bytes = rbp_archive.len;

            // 2. ApprovalGateHub: 1/2 pending Quorum ticket -> export APG1
            let gate_a = ApprovalGateHub.init(alloc);
            defer gate_a.deinit();

            const roles_a: [2][]const u8 = [ "sec-lead", "sre-lead" ];
            gate_a.addPolicyRule(tenant_a, PolicyRuleInput {
                rule_id: "rule-alpha-prod",
                priority: 200,
                action_kind_pattern: "prod:deploy*",
                resource_pattern: "cluster:prod-*",
                decision: .RequireApproval,
                risk_tier: .Critical,
                required_approvals: 2,
                allowed_roles: &roles_a,
                ttl_ms: 2 * 3600 * 1000,
                grant_ttl_ms: 10 * 60 * 1000,
                allow_self_approval: false,
                reason: "2-of-2 Quorum required",
                enabled: true,
            })?;

            let sub_a = gate_a.submitApproval(alloc, ApprovalRequestInput {
                tenant_id: tenant_a,
                idempotency_key: "idem-alpha-134a-hib",
                agent_id: "alpha-agent",
                requester_id: "alpha-dev",
                session_id: "sess-alpha-hib",
                channel_hint: "slack:#alpha-ops",
                action_kind: "prod:deploy",
                resource_target: "cluster:prod-eu-1",
                action_preview: "Deploy v3.0.0 to prod-eu-1",
                payload_bytes: deploy_payload,
                justification: "Scheduled release after hibernation",
                now_ms: t0_i64 + 1_000,
            })?;
            defer sub_a.deinit();
            pending_ticket_id = alloc.dupe(u8, sub_a.ticket_id) catch return error.OutOfMemory;

            let vote_a1 = gate_a.approve(
                alloc,
                tenant_a,
                sub_a.ticket_id,
                "approver-sec-1",
                "sec-lead",
                "Security sign-off prior to hibernation",
                t0_i64 + 1_200,
            )?;
            defer vote_a1.deinit();
            expect_eq(vote_a1.approvals_count, 1 as u16);

            const apg_archive = gate_a.exportArchive(alloc)?;
            defer alloc.free(apg_archive);
            expect(std.mem.eql(u8, apg_archive[0..4], APG_MAGIC));
            * = inspectApgArchiveHeader(apg_archive)?;

            // 3. McpHub: shared server + tenant_a private tool -> export MCP1
            let mcp_a = McpHub.init(alloc);
            defer mcp_a.deinit();

            * = mcp_a.registerSharedServer(McpServerSpec {
                name: "srv-ci-runner",
                version: "2.0.0",
            })?;
            * = mcp_a.registerSharedTool("srv-ci-runner", McpToolSpec {
                name: "run_tests",
                description: "Run test suite",
                input_schema_json: RUN_TESTS_SCHEMA,
                risk_level: ToolRiskLevel.ReadOnly,
            })?;
            * = mcp_a.registerTenant(tenant_a, TenantRiskPolicy {
                allow_read_only: true,
                max_calls_per_min: 100,
            })?;
            mcp_a.bindSharedServer(tenant_a, "srv-ci-runner")?;
            * = mcp_a.registerPrivateTool(tenant_a, McpToolSpec {
                name: "alpha_policy_probe",
                description: "Tenant Alpha private policy probe",
                input_schema_json: RUN_TESTS_SCHEMA,
                risk_level: ToolRiskLevel.ReadOnly,
            })?;

            let mcp_snap = mcp_a.exportTenantSnapshot(alloc, tenant_a)?;
            defer mcp_snap.deinit(alloc);
            expect(std.mem.eql(u8, mcp_snap.bytes[0..4], MCP_MAGIC));
            * = inspectMcpSnapshotHeader(mcp_snap.bytes)?;

            // 4. AuditTrailHub: SHA-256 chain for tenant_a -> export AUD1
            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            * = aud_a.recordEvent(tenant_a, AuditEventInput {
                ts_ms: t0_i64 + 500,
                category: AuditCategory.AuthEvent,
                actor_id: "alpha-dev",
                action: "rbac.grant_revoked",
                summary: "Revoked grant-alpha-revoked prior to cold hibernation",
            })?;
            * = aud_a.recordEvent(tenant_a, AuditEventInput {
                ts_ms: t0_i64 + 1_200,
                category: AuditCategory.HitlDecision,
                actor_id: "approver-sec-1",
                action: "approval.vote_1_of_2",
                summary: "1/2 Quorum vote recorded before entering 0B hibernation",
            })?;
            const aud_ver_a = aud_a.verifyTenantChain(tenant_a)?;
            expect(aud_ver_a.ok);
            pre_aud_head = aud_ver_a.head_hash;
            pre_aud_events = aud_ver_a.verified_events;

            let aud_arch: AuditArchive = aud_a.exportArchive(alloc, tenant_a)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            * = inspectAudArchiveHeader(aud_arch.bytes)?;

            // 5. Store all 4 archives into TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 512 * 1024,
                warm_budget_bytes: 512 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = t0_i64 + 2_000;
            * = pool_a.put(tenant_a, "rbp_archive", rbp_archive, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant_a, "apg_archive", apg_archive, t_put, EntryPriority.High)?;
            * = pool_a.put(tenant_a, "mcp_archive", mcp_snap.bytes, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "aud_archive", aud_arch.bytes, t_put, EntryPriority.High)?;

            expect(pool_a.peekTier(tenant_a, "rbp_archive").? == MemoryTier.Hot);
            const warm_rep = pool_a.tick(t_put + 2_000)?;
            expect_eq(warm_rep.demoted_hot_to_warm, 4 as usize);
            const cold_rep = pool_a.tick(t_put + 10_000)?;
            expect_eq(cold_rep.evicted_warm_to_cold, 4 as usize);
            expect_eq(pool_a.pendingColdFrameCount(tenant_a), 4 as usize);

            cold_frames = pool_a.exportColdFrames(alloc, tenant_a)?;
            ams_frame_bytes = cold_frames.totalFrameBytes();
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
        // Phase B: Brand-New Instance B -> Cross-Tenant Isolation ->
        //          Single-Bit Tamper Detection (`ChecksumMismatch`) ->
        //          Lossless Cold Restore & 100% Stateful Continuation
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // 1. Cross-tenant AMS1 hydration MUST be rejected with TenantMismatch
            let cross_ams_blocked = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                tenant_b,
                cold_frames.frames.items[0].frame_bytes,
                t0_i64 + 30_000,
            ) catch |e| {
                if (e == MemorySyncError.TenantMismatch) cross_ams_blocked = true;
            };
            expect(cross_ams_blocked);

            // Authorized tenant_a hydrates all 4 AMS1 frames
            let hi: usize = 0;
            while (hi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant_a,
                    cold_frames.frames.items[hi].frame_bytes,
                    t0_i64 + 30_000 + ((hi as i64) * 10),
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let rbp_get = pool_b.get(alloc, tenant_a, "rbp_archive", t0_i64 + 30_100)?;
            defer rbp_get.deinit(alloc);
            let apg_get = pool_b.get(alloc, tenant_a, "apg_archive", t0_i64 + 30_110)?;
            defer apg_get.deinit(alloc);
            let mcp_get = pool_b.get(alloc, tenant_a, "mcp_archive", t0_i64 + 30_120)?;
            defer mcp_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant_a, "aud_archive", t0_i64 + 30_130)?;
            defer aud_get.deinit(alloc);

            // 2. Single-bit tamper detection -> ChecksumMismatch across RBP1, APG1, MCP1, AUD1
            {
                let bad_rbp = alloc.dupe(u8, rbp_get.payload) catch return error.OutOfMemory;
                defer alloc.free(bad_rbp);
                expect(bad_rbp.len > RBP_HEADER_SIZE);
                bad_rbp[bad_rbp.len - 1] ^= 0x01;
                let rbp_tampered = false;
                * = inspectRbpArchiveHeader(bad_rbp) catch |e| {
                    if (e == RbacPolicyError.ChecksumMismatch) rbp_tampered = true;
                };
                expect(rbp_tampered);
            }
            {
                let bad_apg = alloc.dupe(u8, apg_get.payload) catch return error.OutOfMemory;
                defer alloc.free(bad_apg);
                expect(bad_apg.len > APG_HEADER_SIZE);
                bad_apg[APG_HEADER_SIZE] ^= 0x01;
                expect(inspectApgArchiveHeader(bad_apg) == ApprovalGateError.ChecksumMismatch);
            }
            {
                let bad_mcp = alloc.dupe(u8, mcp_get.payload) catch return error.OutOfMemory;
                defer alloc.free(bad_mcp);
                expect(bad_mcp.len > MCP_HEADER_SIZE);
                bad_mcp[MCP_HEADER_SIZE] ^= 0x01;
                expect(inspectMcpSnapshotHeader(bad_mcp) == McpError.ChecksumMismatch);
            }
            {
                let bad_aud = alloc.dupe(u8, aud_get.payload) catch return error.OutOfMemory;
                defer alloc.free(bad_aud);
                bad_aud[bad_aud.len - 1] ^= 0x01;
                let aud_tampered = false;
                * = inspectAudArchiveHeader(bad_aud) catch |e| {
                    if (e == AuditError.ChecksumMismatch) aud_tampered = true;
                };
                expect(aud_tampered);
            }

            // 3. Cold restore RBP1 -> verify tenant isolation, role inheritance, ABAC & delegation/revocation
            let rbac_b = RbacPolicyEngine.init(alloc)?;
            defer rbac_b.deinit();
            const rbp_rep = rbac_b.importArchive(rbp_get.payload)?;
            expect_eq(rbp_rep.tenants_imported, 1 as usize);
            expect_eq(rbp_rep.roles_imported, 4 as usize);
            expect_eq(rbp_rep.principals_imported, 3 as usize);
            expect_eq(rbp_rep.rules_imported, 1 as usize);
            expect_eq(rbp_rep.grants_imported, 2 as usize);
            expect(rbac_b.hasTenant(tenant_a));
            expect(!rbac_b.hasTenant(tenant_b)); // Strict single-tenant export isolation

            // Verify 4-level role inheritance (`Owner > Admin > Dev > Viewer`)
            let tr_inh = rbac_b.evaluateAccess(alloc, AccessRequest {
                tenant_id: tenant_a,
                principal_id: "alpha-owner",
                action: "workspace:read",
                resource: "repo:alpha/README.md",
                now_ms: t0_i64 + 31_000,
            })?;
            defer tr_inh.deinit();
            expect(tr_inh.allowed);
            expect_eq(tr_inh.effective_role_count, 4 as usize);

            // Verify cross-tenant resource access is still rejected
            let tr_x = rbac_b.evaluateAccess(alloc, AccessRequest {
                tenant_id: tenant_a,
                principal_id: "alpha-owner",
                action: "workspace:read",
                resource: "repo:beta/secret.cp",
                resource_tenant_id: tenant_b,
                now_ms: t0_i64 + 31_100,
            })?;
            defer tr_x.deinit();
            expect(!tr_x.allowed);
            expect(tr_x.reason == DecisionReason.DeniedCrossTenant);

            // Verify ABAC ExplicitDeny (`off_hours == "true"`) survived cold restore
            let tr_abac = rbac_b.evaluateAccess(alloc, AccessRequest {
                tenant_id: tenant_a,
                principal_id: "alpha-owner",
                action: "prod:deploy",
                resource: "cluster:prod-eu-1",
                env_attrs: &.{ AttrKv { key: "off_hours", value: "true" } },
                now_ms: t0_i64 + 31_200,
            })?;
            defer tr_abac.deinit();
            expect(!tr_abac.allowed);
            expect(tr_abac.reason == DecisionReason.DeniedByExplicitAbacRule);
            expect(std.mem.eql(u8, tr_abac.matched_rule_id, "alpha-deny-offhours"));

            // Verify active grant works & revoked grant remains DeniedGrantRevoked
            let tr_act = rbac_b.verifyDelegatedAction(alloc, DelegatedActionRequest {
                tenant_id: tenant_a,
                grant_id: "grant-alpha-active",
                agent_id: "alpha-agent",
                action: "tool:run_tests",
                resource: "repo:alpha/tests",
                now_ms: t0_i64 + 31_300,
            })?;
            defer tr_act.deinit();
            expect(tr_act.allowed);
            expect(tr_act.reason == DecisionReason.AllowedByDelegatedGrant);

            let tr_rev = rbac_b.verifyDelegatedAction(alloc, DelegatedActionRequest {
                tenant_id: tenant_a,
                grant_id: "grant-alpha-revoked",
                agent_id: "alpha-agent",
                action: "tool:run_tests",
                resource: "repo:alpha/tests",
                now_ms: t0_i64 + 31_400,
            })?;
            defer tr_rev.deinit();
            expect(!tr_rev.allowed);
            expect(tr_rev.reason == DecisionReason.DeniedGrantRevoked);

            // 4. Cold restore APG1 -> cast 2/2 final vote & consume one-time execution grant
            let gate_b = ApprovalGateHub.init(alloc);
            defer gate_b.deinit();
            const apg_rep = gate_b.importArchive(apg_get.payload)?;
            expect_eq(apg_rep.tenants_restored, 1 as usize);
            expect_eq(apg_rep.votes_restored, 1 as usize);

            let final_vote = gate_b.approve(
                alloc,
                tenant_a,
                pending_ticket_id,
                "approver-sre-2",
                "sre-lead",
                "Approved post-hibernation",
                t0_i64 + 32_000,
            )?;
            defer final_vote.deinit();
            expect(final_vote.status == TicketStatus.Approved);
            expect(final_vote.quorum_reached);

            let post_receipt = gate_b.consumeExecutionGrant(alloc, ConsumeGrantInput {
                tenant_id: tenant_a,
                ticket_id: pending_ticket_id,
                grant_token: final_vote.grant_token,
                payload_bytes: deploy_payload,
                executor_id: "alpha-agent",
                now_ms: t0_i64 + 32_100,
            })?;
            defer post_receipt.deinit();
            expect_eq(post_receipt.approvals_count, 2 as u16);

            // 5. Cold restore MCP1 (with cross-tenant TenantMismatch guard)
            let mcp_b = McpHub.init(alloc);
            defer mcp_b.deinit();
            * = mcp_b.registerSharedServer(McpServerSpec {
                name: "srv-ci-runner",
                version: "2.0.0",
            })?;
            * = mcp_b.registerSharedTool("srv-ci-runner", McpToolSpec {
                name: "run_tests",
                description: "Run test suite",
                input_schema_json: RUN_TESTS_SCHEMA,
                risk_level: ToolRiskLevel.ReadOnly,
            })?;

            let mcp_cross_blocked = false;
            * = mcp_b.importTenantSnapshot(tenant_b, mcp_get.payload, true) catch |e| {
                if (e == McpError.TenantMismatch) mcp_cross_blocked = true;
            };
            expect(mcp_cross_blocked);

            const mcp_rep = mcp_b.importTenantSnapshot(tenant_a, mcp_get.payload, true)?;
            expect_eq(mcp_rep.bound_server_count, 1 as usize);
            expect_eq(mcp_rep.private_tool_count, 1 as usize);
            const mcp_cont = mcp_b.authorizeCall(tenant_a, "alpha_policy_probe", t0_i64 + 32_200)?;
            expect(mcp_cont.kind == AuthDecisionKind.Allow);
            expect(mcp_cont.is_private);

            // 6. Cold restore AUD1 -> verify SHA-256 head_hash parity & append continuation
            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            * = aud_b.importArchive(tenant_a, aud_get.payload, true)?;
            const aud_ver_b = aud_b.verifyTenantChain(tenant_a)?;
            expect(aud_ver_b.ok);
            expect_eq(aud_ver_b.verified_events, pre_aud_events);
            expect(hashEql(aud_ver_b.head_hash, pre_aud_head));

            * = aud_b.recordEvent(tenant_a, AuditEventInput {
                ts_ms: t0_i64 + 32_300,
                category: AuditCategory.AuthEvent,
                actor_id: "alpha-agent",
                action: "rbac.post_restore_verified",
                summary: "Cold restore verified lossless across RBP1, APG1, MCP1 and AUD1",
            })?;
            const aud_ver_cont = aud_b.verifyTenantChain(tenant_a)?;
            expect(aud_ver_cont.ok);
            expect_eq(aud_ver_cont.verified_events, pre_aud_events + 1);

            std.debug.print(
                "[Batch 134a S3] RBP1: raw={d}B -> frame={d}B | AMS1 total={d}B | chains_verified=100%\n",
                .{ rbp_raw_bytes, rbp_frame_bytes, ams_frame_bytes },
            );
        }
    }

    expect(gpa.deinit() == .ok);
});
