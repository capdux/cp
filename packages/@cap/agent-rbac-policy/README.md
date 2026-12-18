# `@cap/agent-rbac-policy`

Pure-CP, zero-FFI multi-tenant enterprise **RBAC + ABAC + Agent Least-Privilege Time-Bounded Delegation** authorization engine for **Capdux / CapClaw / CapCode**, with deterministic `~init()`/`deinit()` RAII (`DebugAllocator` **0 bytes leaked**), explainable `DecisionTrace`, Markdown operations reporting, and RFC 8878 Zstd (`"RBP1"`) cold archive & lossless recovery.

## Core Capabilities

1. **Multi-Tenant Hierarchical RBAC (`Role` + `inheritRole`)**
   - Tenant-isolated roles with wildcard `allow_permissions` and `deny_permissions` (e.g. `workspace:*`, `tool:read_*`, `billing:view`, `*:*`).
   - Write-time iterative DFS **cyclic inheritance detection** (`CyclicRoleInheritance`) and configurable max inheritance depth (`InheritanceDepthExceeded`).
   - Strict cross-tenant isolation (`DeniedCrossTenant`).
2. **Attribute-Based Access Control (`PolicyCondition` + `AbacRule`)**
   - Evaluates `Subject`, `Resource`, and `Environment` attributes using 13 operators: `Equals`, `NotEquals`, `Prefix`, `Suffix`, `Contains`, `InList`, `NotInList`, `GreaterThan`, `GreaterOrEqual`, `LessThan`, `LessOrEqual`, `Exists`, `NotExists`.
   - Strict precedence: **`ExplicitDeny` (ABAC or Role) ALWAYS overrides `Allow`** regardless of rule priority.
   - Returns an explainable `DecisionTrace` (`allowed`, `effect`, `reason`, `matched_rule_id`, `matched_role_id`, `matched_grant_id`, `explanation`, `evaluated_rules`, `matched_rules`, `effective_role_count`).
3. **Agent Least-Privilege Time-Bounded Delegation (`issueDelegatedGrant` / `verifyDelegatedAction` / `revokeDelegatedGrant`)**
   - Sound wildcard permission & resource subsumption (`isPermissionSubsetOf`): delegating any permission or resource scope exceeding the delegator's effective privileges or parent grant immediately fails with `PrivilegeEscalationDenied`.
   - Chained sub-delegation with max depth enforcement (`DelegationDepthExceeded`) and automatic TTL clamping (`expires_at_ms <= parent.expires_at_ms`).
   - Millisecond-accurate TTL expiration (`DeniedGrantExpired`), instant cascading revocation (`revokeDelegatedGrant` -> `DeniedGrantRevoked`), live dynamic ABAC `ExplicitDeny` guard, and root-delegator privilege re-verification (`DeniedDelegatorLostPrivilege`).
4. **RFC 8878 Zstd (`"RBP1"`) Cold Archive & Atomic Lossless Recovery**
   - 36-byte dual FNV-1a64 self-verifying `"RBP1"` frame header (`inspectArchiveHeader`).
   - Full-engine (`exportArchive`) and single-tenant privacy-isolated (`exportTenantArchive`) export, single-bit tamper detection (`ChecksumMismatch`), and atomic staged cross-instance restore (`importArchive`).

## Quick Start

```cp
const std = @import("std");
import {
    RbacPolicyEngine,
    RoleInput,
    PrincipalInput,
    AbacRuleInput,
    PolicyCondition,
    AttrKv,
    AccessRequest,
    DelegatedGrantInput,
    DelegatedActionRequest,
} from "@cap/agent-rbac-policy";

pub fn main(): void! {
    let dba = std.heap.DebugAllocator(.{}).init;
    defer std.debug.assert(dba.deinit() == .ok);
    const alloc = dba.allocator();

    let engine = RbacPolicyEngine.init(alloc)?;
    defer engine.deinit();

    const now_ms: i64 = 1_700_000_000_000;

    // 1. Hierarchical RBAC: Dev inherits Viewer
    engine.defineRole(RoleInput {
        tenant_id: "acme",
        role_id: "Viewer",
        allow_permissions: &.{ "workspace:read_*", "tool:read_*", "billing:view" },
        now_ms: now_ms,
    })?;
    engine.defineRole(RoleInput {
        tenant_id: "acme",
        role_id: "Dev",
        allow_permissions: &.{ "tool:*", "deploy:staging" },
        now_ms: now_ms,
    })?;
    engine.inheritRole("acme", "Dev", "Viewer", now_ms)?;

    // 2. Principals
    engine.registerPrincipal(PrincipalInput {
        tenant_id: "acme",
        principal_id: "alice",
        kind: .Human,
        roles: &.{"Dev"},
        attributes: &.{ AttrKv { key: "clearance", value: "4" } },
        now_ms: now_ms,
    })?;
    engine.registerPrincipal(PrincipalInput {
        tenant_id: "acme",
        principal_id: "code-agent",
        kind: .Agent,
        now_ms: now_ms,
    })?;

    // 3. ABAC ExplicitDeny rule
    engine.addAbacRule(AbacRuleInput {
        tenant_id: "acme",
        rule_id: "deny-offhours-deploy",
        effect: .Deny,
        priority: 100,
        action_pattern: "deploy:*",
        conditions: &.{
            PolicyCondition { scope: .Environment, key: "off_hours", op: .Equals, value: "true" },
        },
        now_ms: now_ms,
    })?;

    // 4. Least-privilege Agent delegation (strict subset of alice's `tool:*`)
    engine.issueDelegatedGrant(DelegatedGrantInput {
        grant_id: "grant-pr-42",
        tenant_id: "acme",
        delegator_id: "alice",
        agent_id: "code-agent",
        permissions: &.{"tool:read_*"},
        resource_scope: "repo:acme/api/*",
        ttl_ms: 300_000,
        now_ms: now_ms,
    })?;

    let trace = engine.verifyDelegatedAction(alloc, DelegatedActionRequest {
        tenant_id: "acme",
        grant_id: "grant-pr-42",
        agent_id: "code-agent",
        action: "tool:read_diff",
        resource: "repo:acme/api/src/main.cp",
        now_ms: now_ms + 5_000,
    })?;
    defer trace.deinit();
}
```

## License

MIT
