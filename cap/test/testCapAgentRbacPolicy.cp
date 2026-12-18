// Comprehensive end-to-end test suite for @cap/agent-rbac-policy
// Covers 5 enterprise zero-trust scenarios with `std.heap.DebugAllocator(.{})` 0-byte leak verification:
//   1. Multi-tenant hierarchical RBAC (`Owner > Admin > Dev > Viewer`), wildcard matching,
//      cyclic inheritance detection (`CyclicRoleInheritance`), and strict cross-tenant isolation
//   2. ABAC attribute condition evaluation (`PolicyCondition`), `ExplicitDeny` overriding `Allow`,
//      and explainable `DecisionTrace` (`matched_rule_id`, `effect`, `reason`, `explanation`)
//   3. Agent least-privilege time-bounded delegation (`issueDelegatedGrant` / `verifyDelegatedAction` /
//      `revokeDelegatedGrant`): legal subset allow, `PrivilegeEscalationDenied`, delegation depth limit,
//      TTL expiration, dynamic ABAC ExplicitDeny override, and cascading instant revocation
//   4. Policy evaluation statistics (`EngineMetrics`, `TenantPolicyStatsView`), effective permission
//      resolution, and Markdown operations report (`renderMarkdownReport`)
//   5. RFC 8878 Zstd ("RBP1") cold archive, single-bit tamper detection (`ChecksumMismatch`),
//      full & single-tenant privacy-isolated export, cross-instance lossless restore & real compression ratio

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
    GrantStatus,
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
    matchPermission,
    isPermissionSubsetOf,
    evaluateCondition,
    inspectArchiveHeader,
} from "@cap/agent-rbac-policy";

fn seedEnterpriseHierarchy(engine: *RbacPolicyEngine, tenant_id: []const u8, now_ms: i64): void! {
    // Viewer (base read-only role)
    engine.defineRole(RoleInput {
        tenant_id: tenant_id,
        role_id: "Viewer",
        description: "Read-only observer",
        allow_permissions: &.{ "workspace:read_*", "tool:read_*", "billing:view" },
        now_ms: now_ms,
    })?;

    // Dev inherits Viewer + adds workspace write & tool execution
    engine.defineRole(RoleInput {
        tenant_id: tenant_id,
        role_id: "Dev",
        description: "Application developer",
        allow_permissions: &.{ "workspace:write_*", "tool:*", "deploy:staging" },
        now_ms: now_ms,
    })?;
    engine.inheritRole(tenant_id, "Dev", "Viewer", now_ms)?;

    // Admin inherits Dev + full workspace & deployment control
    engine.defineRole(RoleInput {
        tenant_id: tenant_id,
        role_id: "Admin",
        description: "Organization administrator",
        allow_permissions: &.{ "workspace:*", "deploy:*", "member:manage" },
        now_ms: now_ms,
    })?;
    engine.inheritRole(tenant_id, "Admin", "Dev", now_ms)?;

    // Owner inherits Admin + billing & root org governance
    engine.defineRole(RoleInput {
        tenant_id: tenant_id,
        role_id: "Owner",
        description: "Tenant owner",
        allow_permissions: &.{ "billing:*", "org:*" },
        now_ms: now_ms,
    })?;
    engine.inheritRole(tenant_id, "Owner", "Admin", now_ms)?;
}

test("1. Multi-tenant hierarchical RBAC, wildcards, cycle detection & cross-tenant isolation", () => {
    let dba = std.heap.DebugAllocator(.{}).init;
    {
        const alloc = dba.allocator();

    let engine = RbacPolicyEngine.init(alloc)?;
    defer engine.deinit();

    const t0: i64 = 1_700_000_000_000;
    seedEnterpriseHierarchy(&engine, "tenant-acme", t0)?;
    seedEnterpriseHierarchy(&engine, "tenant-beta", t0)?;

    // Verify wildcard & subsumption utility correctness
    expect(matchPermission("workspace:*", "workspace:delete_branch"));
    expect(matchPermission("tool:read_*", "tool:read_file"));
    expect(!matchPermission("tool:read_*", "tool:write_file"));
    expect(isPermissionSubsetOf("tool:read_*", "tool:*"));
    expect(isPermissionSubsetOf("tool:read_file", "tool:read_*"));
    expect(!isPermissionSubsetOf("tool:*", "tool:read_*"));
    expect(!isPermissionSubsetOf("tool:read_*", "tool:read_file"));

    // Cycle detection: direct self-inheritance & transitive cycle Viewer -> Owner must fail!
    let self_cycle_err = false;
    engine.inheritRole("tenant-acme", "Dev", "Dev", t0) catch |e| {
        if (e == error.CyclicRoleInheritance) self_cycle_err = true;
    };
    expect(self_cycle_err);

    let trans_cycle_err = false;
    engine.inheritRole("tenant-acme", "Viewer", "Owner", t0) catch |e| {
        if (e == error.CyclicRoleInheritance) trans_cycle_err = true;
    };
    expect(trans_cycle_err);

    // Register principals in tenant-acme and tenant-beta
    engine.registerPrincipal(PrincipalInput {
        tenant_id: "tenant-acme",
        principal_id: "alice-owner",
        kind: .Human,
        roles: &.{"Owner"},
        now_ms: t0,
    })?;
    engine.registerPrincipal(PrincipalInput {
        tenant_id: "tenant-acme",
        principal_id: "bob-dev",
        kind: .Human,
        roles: &.{"Dev"},
        now_ms: t0,
    })?;
    engine.registerPrincipal(PrincipalInput {
        tenant_id: "tenant-beta",
        principal_id: "carol-viewer",
        kind: .Human,
        roles: &.{"Viewer"},
        now_ms: t0,
    })?;

    // Owner transitively inherits Viewer's `tool:read_*` and Admin's `deploy:*`
    let tr1 = engine.evaluateAccess(alloc, AccessRequest {
        tenant_id: "tenant-acme",
        principal_id: "alice-owner",
        action: "tool:read_logs",
        resource: "svc:gateway",
        now_ms: t0,
    })?;
    defer tr1.deinit();
    expect(tr1.allowed);
    expect(tr1.effect == .Allow);
    expect(tr1.reason == .AllowedByRolePermission);
    expect_eq(tr1.effective_role_count, 4);

    // Dev inherits Viewer's `billing:view` but cannot `billing:refund`
    let tr2 = engine.evaluateAccess(alloc, AccessRequest {
        tenant_id: "tenant-acme",
        principal_id: "bob-dev",
        action: "billing:view",
        now_ms: t0,
    })?;
    defer tr2.deinit();
    expect(tr2.allowed);
    expect(std.mem.eql(u8, tr2.matched_role_id, "Viewer"));

    let tr3 = engine.evaluateAccess(alloc, AccessRequest {
        tenant_id: "tenant-acme",
        principal_id: "bob-dev",
        action: "billing:refund",
        now_ms: t0,
    })?;
    defer tr3.deinit();
    expect(!tr3.allowed);
    expect(tr3.reason == .DeniedByDefaultImplicit);

    // Strict cross-tenant isolation: alice-owner in tenant-acme CANNOT access tenant-beta resources!
    let tr4 = engine.evaluateAccess(alloc, AccessRequest {
        tenant_id: "tenant-acme",
        principal_id: "alice-owner",
        action: "workspace:read_docs",
        resource: "doc:secret",
        resource_tenant_id: "tenant-beta",
        now_ms: t0,
    })?;
    defer tr4.deinit();
    expect(!tr4.allowed);
    expect(tr4.reason == .DeniedCrossTenant);

    // Principal registered in tenant-beta is invisible in tenant-acme
    let tr5 = engine.evaluateAccess(alloc, AccessRequest {
        tenant_id: "tenant-acme",
        principal_id: "carol-viewer",
        action: "billing:view",
        now_ms: t0,
    })?;
    defer tr5.deinit();
    expect(!tr5.allowed);
    expect(tr5.reason == .DeniedPrincipalNotFound);
    }
    expect(dba.deinit() == .ok);
});

test("2. ABAC PolicyCondition evaluation, ExplicitDeny precedence & explainable DecisionTrace", () => {
    let dba = std.heap.DebugAllocator(.{}).init;
    {
        const alloc = dba.allocator();

    let engine = RbacPolicyEngine.init(alloc)?;
    defer engine.deinit();

    const t0: i64 = 1_700_000_000_000;
    seedEnterpriseHierarchy(&engine, "tenant-fin", t0)?;

    engine.registerPrincipal(PrincipalInput {
        tenant_id: "tenant-fin",
        principal_id: "dave-dev",
        kind: .Human,
        roles: &.{"Dev"},
        attributes: &.{
            AttrKv { key: "clearance", value: "4" },
            AttrKv { key: "team", value: "payments" },
        },
        now_ms: t0,
    })?;

    // ABAC Allow rule (high priority 500): allow deploy:* when env == "staging" AND clearance >= 3 AND off_hours != "true"
    engine.addAbacRule(AbacRuleInput {
        tenant_id: "tenant-fin",
        rule_id: "allow-staging-deploy-cleared",
        description: "Cleared engineers may deploy to staging during business hours",
        effect: .Allow,
        priority: 500,
        action_pattern: "deploy:*",
        resource_pattern: "cluster:*",
        conditions: &.{
            PolicyCondition { scope: .Resource, key: "env", op: .Equals, value: "staging" },
            PolicyCondition { scope: .Subject, key: "clearance", op: .GreaterOrEqual, value: "3" },
            PolicyCondition { scope: .Environment, key: "off_hours", op: .NotEquals, value: "true" },
        },
        now_ms: t0,
    })?;

    // ABAC ExplicitDeny rule (lower priority 100): block all deploys when freeze_window == "active"
    // Must STILL override both the priority-500 ABAC Allow AND RBAC Dev `deploy:staging`!
    engine.addAbacRule(AbacRuleInput {
        tenant_id: "tenant-fin",
        rule_id: "deny-during-freeze",
        description: "Hard freeze window blocks all deployments",
        effect: .Deny,
        priority: 100,
        action_pattern: "deploy:*",
        resource_pattern: "*",
        conditions: &.{
            PolicyCondition { scope: .Environment, key: "freeze_window", op: .Equals, value: "active" },
        },
        now_ms: t0,
    })?;

    // 1. Conditions satisfied -> Allowed by ABAC rule with explainable DecisionTrace
    let tr_ok = engine.evaluateAccess(alloc, AccessRequest {
        tenant_id: "tenant-fin",
        principal_id: "dave-dev",
        action: "deploy:canary",
        resource: "cluster:eu-staging-1",
        resource_attrs: &.{ AttrKv { key: "env", value: "staging" } },
        env_attrs: &.{
            AttrKv { key: "off_hours", value: "false" },
            AttrKv { key: "freeze_window", value: "inactive" },
        },
        now_ms: t0,
    })?;
    defer tr_ok.deinit();
    expect(tr_ok.allowed);
    expect(tr_ok.effect == .Allow);
    expect(tr_ok.reason == .AllowedByAbacRule);
    expect(std.mem.eql(u8, tr_ok.matched_rule_id, "allow-staging-deploy-cleared"));
    expect_eq(tr_ok.evaluated_rules, 2);
    expect_eq(tr_ok.matched_rules, 1);
    expect(std.mem.indexOf(u8, tr_ok.explanation, "allow-staging-deploy-cleared") != null);

    // 2. Same request during freeze_window == "active" -> ExplicitDeny overrides Allow!
    let tr_deny = engine.evaluateAccess(alloc, AccessRequest {
        tenant_id: "tenant-fin",
        principal_id: "dave-dev",
        action: "deploy:canary",
        resource: "cluster:eu-staging-1",
        resource_attrs: &.{ AttrKv { key: "env", value: "staging" } },
        env_attrs: &.{
            AttrKv { key: "off_hours", value: "false" },
            AttrKv { key: "freeze_window", value: "active" },
        },
        now_ms: t0,
    })?;
    defer tr_deny.deinit();
    expect(!tr_deny.allowed);
    expect(tr_deny.effect == .Deny);
    expect(tr_deny.reason == .DeniedByExplicitAbacRule);
    expect(std.mem.eql(u8, tr_deny.matched_rule_id, "deny-during-freeze"));
    expect_eq(tr_deny.matched_rules, 2);

    // 3. off_hours == "true" breaks ABAC Allow condition -> falls back to default deny for `deploy:canary`
    let tr_off = engine.evaluateAccess(alloc, AccessRequest {
        tenant_id: "tenant-fin",
        principal_id: "dave-dev",
        action: "deploy:canary",
        resource: "cluster:eu-staging-1",
        resource_attrs: &.{ AttrKv { key: "env", value: "staging" } },
        env_attrs: &.{ AttrKv { key: "off_hours", value: "true" } },
        now_ms: t0,
    })?;
    defer tr_off.deinit();
    expect(!tr_off.allowed);
    expect(tr_off.reason == .DeniedByDefaultImplicit);

    // 4. Role-level explicit deny overrides role-level allow
    engine.denyRolePermission("tenant-fin", "Dev", "tool:exec_*", t0)?;
    let tr_rdeny = engine.evaluateAccess(alloc, AccessRequest {
        tenant_id: "tenant-fin",
        principal_id: "dave-dev",
        action: "tool:exec_shell",
        now_ms: t0,
    })?;
    defer tr_rdeny.deinit();
    expect(!tr_rdeny.allowed);
    expect(tr_rdeny.reason == .DeniedByRoleExplicitDeny);
    expect(std.mem.eql(u8, tr_rdeny.matched_role_id, "Dev"));
    }
    expect(dba.deinit() == .ok);
});

test("3. Agent least-privilege delegation, escalation block, depth limit, TTL & instant revocation", () => {
    let dba = std.heap.DebugAllocator(.{}).init;
    {
        const alloc = dba.allocator();

    let engine = RbacPolicyEngine.initWithConfig(alloc, PolicyEngineConfig {
        max_delegation_depth: 2,
    })?;
    defer engine.deinit();

    const t0: i64 = 1_700_000_000_000;
    seedEnterpriseHierarchy(&engine, "tenant-code", t0)?;

    // Register human developer + two AI Agents
    engine.registerPrincipal(PrincipalInput {
        tenant_id: "tenant-code",
        principal_id: "human-dev",
        kind: .Human,
        roles: &.{"Dev"},
        now_ms: t0,
    })?;
    engine.registerPrincipal(PrincipalInput {
        tenant_id: "tenant-code",
        principal_id: "agent-orchestrator",
        kind: .Agent,
        now_ms: t0,
    })?;
    engine.registerPrincipal(PrincipalInput {
        tenant_id: "tenant-code",
        principal_id: "agent-sub-linter",
        kind: .Agent,
        now_ms: t0,
    })?;
    engine.registerPrincipal(PrincipalInput {
        tenant_id: "tenant-code",
        principal_id: "agent-sub-leaf",
        kind: .Agent,
        now_ms: t0,
    })?;

    // 1. Escalation attempt: Dev does NOT have `billing:refund` -> PrivilegeEscalationDenied!
    let esc_blocked = false;
    engine.issueDelegatedGrant(DelegatedGrantInput {
        grant_id: "grant-bad-1",
        tenant_id: "tenant-code",
        delegator_id: "human-dev",
        agent_id: "agent-orchestrator",
        permissions: &.{"billing:refund"},
        ttl_ms: 60_000,
        now_ms: t0,
    }) catch |e| {
        if (e == error.PrivilegeEscalationDenied) esc_blocked = true;
    };
    expect(esc_blocked);

    // 2. Wildcard escalation attempt: Dev has `workspace:write_*` (not `workspace:*`) -> blocked!
    let wild_esc_blocked = false;
    engine.issueDelegatedGrant(DelegatedGrantInput {
        grant_id: "grant-bad-2",
        tenant_id: "tenant-code",
        delegator_id: "human-dev",
        agent_id: "agent-orchestrator",
        permissions: &.{"workspace:*"},
        ttl_ms: 60_000,
        now_ms: t0,
    }) catch |e| {
        if (e == error.PrivilegeEscalationDenied) wild_esc_blocked = true;
    };
    expect(wild_esc_blocked);

    // 3. Legal least-privilege grant: Dev (`tool:*`) delegates `tool:read_*` scoped to `repo:acme/api/*`
    engine.issueDelegatedGrant(DelegatedGrantInput {
        grant_id: "grant-root-1",
        tenant_id: "tenant-code",
        delegator_id: "human-dev",
        agent_id: "agent-orchestrator",
        permissions: &.{"tool:read_*"},
        resource_scope: "repo:acme/api/*",
        max_sub_delegation_depth: 1,
        ttl_ms: 300_000,
        now_ms: t0,
        justification: "PR code review",
    })?;

    // Verify legal action succeeds
    let v_ok = engine.verifyDelegatedAction(alloc, DelegatedActionRequest {
        tenant_id: "tenant-code",
        grant_id: "grant-root-1",
        agent_id: "agent-orchestrator",
        action: "tool:read_diff",
        resource: "repo:acme/api/src/main.cp",
        now_ms: t0 + 10_000,
    })?;
    defer v_ok.deinit();
    expect(v_ok.allowed);
    expect(v_ok.reason == .AllowedByDelegatedGrant);
    expect(std.mem.eql(u8, v_ok.matched_grant_id, "grant-root-1"));

    // Verify out-of-scope action & resource are denied
    let v_act = engine.verifyDelegatedAction(alloc, DelegatedActionRequest {
        tenant_id: "tenant-code",
        grant_id: "grant-root-1",
        agent_id: "agent-orchestrator",
        action: "tool:write_file",
        resource: "repo:acme/api/src/main.cp",
        now_ms: t0 + 10_000,
    })?;
    defer v_act.deinit();
    expect(!v_act.allowed);
    expect(v_act.reason == .DeniedGrantScopeMismatch);

    let v_res = engine.verifyDelegatedAction(alloc, DelegatedActionRequest {
        tenant_id: "tenant-code",
        grant_id: "grant-root-1",
        agent_id: "agent-orchestrator",
        action: "tool:read_diff",
        resource: "repo:acme/secrets/keys.pem",
        now_ms: t0 + 10_000,
    })?;
    defer v_res.deinit();
    expect(!v_res.allowed);
    expect(v_res.reason == .DeniedGrantResourceMismatch);

    // 4. Chained sub-delegation (depth 2): narrower permission & narrower resource scope
    // Attempting to broaden resource_scope to `repo:acme/*` must fail with PrivilegeEscalationDenied!
    let sub_esc = false;
    engine.issueDelegatedGrant(DelegatedGrantInput {
        grant_id: "grant-sub-bad",
        tenant_id: "tenant-code",
        delegator_id: "agent-orchestrator",
        agent_id: "agent-sub-linter",
        parent_grant_id: "grant-root-1",
        permissions: &.{"tool:read_file"},
        resource_scope: "repo:acme/*",
        max_sub_delegation_depth: 0,
        ttl_ms: 120_000,
        now_ms: t0 + 5_000,
    }) catch |e| {
        if (e == error.PrivilegeEscalationDenied) sub_esc = true;
    };
    expect(sub_esc);

    // Legal sub-delegation with TTL longer than parent -> clamped to parent's expiry!
    engine.issueDelegatedGrant(DelegatedGrantInput {
        grant_id: "grant-sub-1",
        tenant_id: "tenant-code",
        delegator_id: "agent-orchestrator",
        agent_id: "agent-sub-linter",
        parent_grant_id: "grant-root-1",
        permissions: &.{"tool:read_file"},
        resource_scope: "repo:acme/api/src/*",
        max_sub_delegation_depth: 0,
        ttl_ms: 900_000,
        now_ms: t0 + 5_000,
    })?;

    let sub_view = engine.getDelegatedGrant(alloc, "tenant-code", "grant-sub-1", t0 + 5_000)?;
    defer sub_view.deinit();
    expect_eq(sub_view.depth, 2);
    expect_eq(sub_view.expires_at_ms, t0 + 300_000); // clamped to parent's expiry!

    // Depth 3 sub-delegation exceeds max_delegation_depth (2) -> DelegationDepthExceeded!
    let depth_err = false;
    engine.issueDelegatedGrant(DelegatedGrantInput {
        grant_id: "grant-sub-too-deep",
        tenant_id: "tenant-code",
        delegator_id: "agent-sub-linter",
        agent_id: "agent-sub-leaf",
        parent_grant_id: "grant-sub-1",
        permissions: &.{"tool:read_file"},
        resource_scope: "repo:acme/api/src/*",
        max_sub_delegation_depth: 0,
        ttl_ms: 30_000,
        now_ms: t0 + 6_000,
    }) catch |e| {
        if (e == error.DelegationDepthExceeded) depth_err = true;
    };
    expect(depth_err);

    // 5. TTL expiration check at t0 + 300_000
    let v_exp = engine.verifyDelegatedAction(alloc, DelegatedActionRequest {
        tenant_id: "tenant-code",
        grant_id: "grant-sub-1",
        agent_id: "agent-sub-linter",
        action: "tool:read_file",
        resource: "repo:acme/api/src/index.cp",
        now_ms: t0 + 300_000,
    })?;
    defer v_exp.deinit();
    expect(!v_exp.allowed);
    expect(v_exp.reason == .DeniedGrantExpired);

    // 6. Instant cascading revocation of root grant immediately revokes child sub-grant too!
    let rev_rep = engine.revokeDelegatedGrant("tenant-code", "grant-root-1", t0 + 20_000, "task completed early")?;
    expect_eq(rev_rep.revoked_count, 2);
    expect_eq(rev_rep.cascaded_children, 1);

    let v_rev = engine.verifyDelegatedAction(alloc, DelegatedActionRequest {
        tenant_id: "tenant-code",
        grant_id: "grant-sub-1",
        agent_id: "agent-sub-linter",
        action: "tool:read_file",
        resource: "repo:acme/api/src/index.cp",
        now_ms: t0 + 20_001,
    })?;
    defer v_rev.deinit();
    expect(!v_rev.allowed);
    expect(v_rev.reason == .DeniedGrantRevoked);
    }
    expect(dba.deinit() == .ok);
});

test("4. Governance metrics, effective permission resolution & Markdown operations report", () => {
    let dba = std.heap.DebugAllocator(.{}).init;
    {
        const alloc = dba.allocator();

    let engine = RbacPolicyEngine.init(alloc)?;
    defer engine.deinit();

    const t0: i64 = 1_700_000_000_000;
    seedEnterpriseHierarchy(&engine, "tenant-ops", t0)?;

    engine.registerPrincipal(PrincipalInput {
        tenant_id: "tenant-ops",
        principal_id: "ops-admin",
        kind: .Human,
        roles: &.{"Admin"},
        now_ms: t0,
    })?;
    engine.registerPrincipal(PrincipalInput {
        tenant_id: "tenant-ops",
        principal_id: "ops-bot",
        kind: .Agent,
        now_ms: t0,
    })?;

    // Resolve transitive effective permissions for Admin (Admin -> Dev -> Viewer)
    let eff = engine.resolveEffectivePermissions(alloc, "tenant-ops", "ops-admin")?;
    defer eff.deinit();
    expect_eq(eff.roles.len, 3);
    expect(eff.allow_permissions.len >= 6);

    // Issue two grants: one short-lived (expired by t0+5000), one long-lived
    engine.issueDelegatedGrant(DelegatedGrantInput {
        grant_id: "grant-short",
        tenant_id: "tenant-ops",
        delegator_id: "ops-admin",
        agent_id: "ops-bot",
        permissions: &.{"workspace:read_*"},
        ttl_ms: 1_000,
        now_ms: t0,
    })?;
    engine.issueDelegatedGrant(DelegatedGrantInput {
        grant_id: "grant-long",
        tenant_id: "tenant-ops",
        delegator_id: "ops-admin",
        agent_id: "ops-bot",
        permissions: &.{"tool:read_*"},
        ttl_ms: 60_000,
        now_ms: t0,
    })?;

    // Run some evaluations
    let t_allow = engine.evaluateAccess(alloc, AccessRequest {
        tenant_id: "tenant-ops",
        principal_id: "ops-admin",
        action: "deploy:prod",
        now_ms: t0,
    })?;
    defer t_allow.deinit();
    expect(t_allow.allowed);

    let t_del = engine.verifyDelegatedAction(alloc, DelegatedActionRequest {
        tenant_id: "tenant-ops",
        grant_id: "grant-long",
        agent_id: "ops-bot",
        action: "tool:read_metrics",
        now_ms: t0 + 500,
    })?;
    defer t_del.deinit();
    expect(t_del.allowed);

    // Prune expired grant at t0 + 5_000
    const pruned = engine.pruneExpiredGrants("tenant-ops", t0 + 5_000)?;
    expect_eq(pruned, 1);

    let stats = engine.getTenantStats(alloc, "tenant-ops", t0 + 5_000)?;
    defer stats.deinit();
    expect_eq(stats.role_count, 4);
    expect_eq(stats.principal_count, 2);
    expect_eq(stats.active_grant_count, 1);
    expect_eq(stats.allows, 2);
    expect_eq(stats.delegated_allows, 1);

    const metrics = engine.getMetrics(t0 + 5_000);
    expect_eq(metrics.tenant_count, 1);
    expect_eq(metrics.total_evaluations, 2);

    // Render Markdown operations report and verify key sections
    const md = engine.renderMarkdownReport(alloc, "Capdux Zero-Trust RBAC Report", t0 + 5_000)?;
    defer alloc.free(md);
    expect(std.mem.indexOf(u8, md, "# Capdux Zero-Trust RBAC Report") != null);
    expect(std.mem.indexOf(u8, md, "## Global Summary") != null);
    expect(std.mem.indexOf(u8, md, "## Tenant Breakdown") != null);
    expect(std.mem.indexOf(u8, md, "`tenant-ops`") != null);
    }
    expect(dba.deinit() == .ok);
});

test("5. RBP1 Zstd cold archive, single-bit tamper detection, tenant isolation & lossless recovery", () => {
    let dba = std.heap.DebugAllocator(.{}).init;
    {
        const alloc = dba.allocator();

    let src = RbacPolicyEngine.init(alloc)?;
    defer src.deinit();

    const t0: i64 = 1_700_000_000_000;

    // Seed 3 tenants with rich hierarchies, ABAC rules & delegated grants for realistic compression
    const tenant_names: [3][]const u8 = .{ "tenant-alpha", "tenant-bravo", "tenant-charlie" };
    let ti: usize = 0;
    while (ti < tenant_names.len) {
        const tid = tenant_names[ti];
        seedEnterpriseHierarchy(&src, tid, t0)?;

        src.registerPrincipal(PrincipalInput {
            tenant_id: tid,
            principal_id: "lead-admin",
            kind: .Human,
            roles: &.{"Admin"},
            attributes: &.{ AttrKv { key: "clearance", value: "5" } },
            now_ms: t0,
        })?;
        src.registerPrincipal(PrincipalInput {
            tenant_id: tid,
            principal_id: "coder-agent",
            kind: .Agent,
            now_ms: t0,
        })?;

        src.addAbacRule(AbacRuleInput {
            tenant_id: tid,
            rule_id: "deny-prod-offhours",
            description: "Deny production mutations during off-hours",
            effect: .Deny,
            priority: 900,
            action_pattern: "deploy:prod*",
            resource_pattern: "cluster:prod-*",
            conditions: &.{
                PolicyCondition { scope: .Environment, key: "off_hours", op: .Equals, value: "true" },
            },
            now_ms: t0,
        })?;

        src.issueDelegatedGrant(DelegatedGrantInput {
            grant_id: "grant-ci-1",
            tenant_id: tid,
            delegator_id: "lead-admin",
            agent_id: "coder-agent",
            permissions: &.{ "workspace:read_*", "tool:read_*" },
            resource_scope: "repo:org/*",
            max_sub_delegation_depth: 1,
            ttl_ms: 600_000,
            now_ms: t0,
            justification: "Automated CI code analysis",
        })?;
        ti += 1;
    }

    // Export full archive
    const full_archive = src.exportArchive(alloc)?;
    defer alloc.free(full_archive);

    const hdr = inspectArchiveHeader(full_archive)?;
    expect_eq(hdr.version, 1);
    expect_eq(hdr.tenant_count, 3);
    expect(full_archive.len > RBP_HEADER_SIZE);
    expect(hdr.compressed_len < hdr.raw_len);
    const ratio_bps = hdr.compressionRatioBps();
    std.debug.print(
        "\n[RBP1 Zstd Archive] raw={d}B, compressed={d}B (frame={d}B), ratio={d}.{d:0>2}% ({d} bps)\n",
        .{ hdr.raw_len, hdr.compressed_len, full_archive.len, ratio_bps / 100, ratio_bps % 100, ratio_bps },
    );

    // Single-bit tamper detection on compressed payload -> ChecksumMismatch
    let tampered = alloc.dupe(u8, full_archive) catch return error.OutOfMemory;
    defer alloc.free(tampered);
    tampered[RBP_HEADER_SIZE + (hdr.compressed_len / 2)] ^= 0x01;
    let payload_tamper_caught = false;
    * = inspectArchiveHeader(tampered) catch |e| {
        if (e == error.ChecksumMismatch) payload_tamper_caught = true;
    };
    expect(payload_tamper_caught);

    // Single-bit tamper detection on raw_fnv64 in header -> ChecksumMismatch on importArchive
    let tampered_raw_hash = alloc.dupe(u8, full_archive) catch return error.OutOfMemory;
    defer alloc.free(tampered_raw_hash);
    tampered_raw_hash[20] ^= 0x01;
    let dst_bad = RbacPolicyEngine.init(alloc)?;
    defer dst_bad.deinit();
    let raw_tamper_caught = false;
    * = dst_bad.importArchive(tampered_raw_hash) catch |e| {
        if (e == error.ChecksumMismatch) raw_tamper_caught = true;
    };
    expect(raw_tamper_caught);

    // Full cross-instance lossless cold recovery
    let dst = RbacPolicyEngine.init(alloc)?;
    defer dst.deinit();
    const rep = dst.importArchive(full_archive)?;
    expect_eq(rep.tenants_imported, 3);
    expect_eq(rep.roles_imported, 12);
    expect_eq(rep.principals_imported, 6);
    expect_eq(rep.rules_imported, 3);
    expect_eq(rep.grants_imported, 3);

    // Verify recovered ABAC ExplicitDeny & delegated grant work identically
    let tr_deny = dst.evaluateAccess(alloc, AccessRequest {
        tenant_id: "tenant-alpha",
        principal_id: "lead-admin",
        action: "deploy:prod_eu",
        resource: "cluster:prod-eu-1",
        env_attrs: &.{ AttrKv { key: "off_hours", value: "true" } },
        now_ms: t0 + 1_000,
    })?;
    defer tr_deny.deinit();
    expect(!tr_deny.allowed);
    expect(tr_deny.reason == .DeniedByExplicitAbacRule);

    let tr_grant = dst.verifyDelegatedAction(alloc, DelegatedActionRequest {
        tenant_id: "tenant-charlie",
        grant_id: "grant-ci-1",
        agent_id: "coder-agent",
        action: "tool:read_ast",
        resource: "repo:org/service",
        now_ms: t0 + 1_000,
    })?;
    defer tr_grant.deinit();
    expect(tr_grant.allowed);
    expect(tr_grant.reason == .AllowedByDelegatedGrant);

    // Single-tenant privacy-isolated export (only tenant-bravo)
    const bravo_archive = src.exportTenantArchive(alloc, "tenant-bravo")?;
    defer alloc.free(bravo_archive);
    const bravo_hdr = inspectArchiveHeader(bravo_archive)?;
    expect_eq(bravo_hdr.tenant_count, 1);

    let isolated = RbacPolicyEngine.init(alloc)?;
    defer isolated.deinit();
    const iso_rep = isolated.importArchive(bravo_archive)?;
    expect_eq(iso_rep.tenants_imported, 1);
    expect(isolated.hasTenant("tenant-bravo"));
    expect(!isolated.hasTenant("tenant-alpha"));
    expect(!isolated.hasTenant("tenant-charlie"));
    }
    expect(dba.deinit() == .ok);
});
