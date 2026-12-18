# `@cap/agent-rbac-policy`

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII（经 `DebugAllocator` 验证 **0 bytes leaked**）的多租户企业级 **RBAC + ABAC + Agent 最小权限限时委托授权引擎**，面向 **Capdux / CapClaw / CapCode** 企业多成员组织的零信任权限治理。

## 核心能力

1. **多租户层级角色继承 RBAC（`Role` + `inheritRole`）**
   - 按租户物理隔离角色、主体、规则与委托，支持权限通配符（如 `workspace:*`、`tool:read_*`、`billing:view`、`*:*`）。
   - 写时迭代 DFS **循环继承检测**（`CyclicRoleInheritance`）与最大继承深度限制（`InheritanceDepthExceeded`）。
   - 严格跨租户边界隔离（`DeniedCrossTenant`）。
2. **属性条件 ABAC（`PolicyCondition` + `AbacRule`）与可解释决策追踪**
   - 支持主体（`Subject`）、资源（`Resource`）、环境（`Environment`）三类属性与 13 种比较算子（`Equals`/`NotEquals`/`Prefix`/`Suffix`/`Contains`/`InList`/`NotInList`/`GreaterThan`/`GreaterOrEqual`/`LessThan`/`LessOrEqual`/`Exists`/`NotExists`）。
   - **显式拒绝优先**：无论规则优先级如何，ABAC 或角色层级的 `ExplicitDeny` 永远胜过 `Allow`。
   - 返回完整可解释 `DecisionTrace`（`allowed`、`effect`、`reason`、`matched_rule_id`、`matched_role_id`、`matched_grant_id`、`explanation`）。
3. **Agent 最小权限限时委托（`issueDelegatedGrant` / `verifyDelegatedAction` / `revokeDelegatedGrant`）**
   - 基于严格的通配符包含关系检查（`isPermissionSubsetOf`）：人类或父级 Agent 仅可授予自身有效权限与资源作用域的**严格子集**，任何越权或通配符放宽请求立即触发 `PrivilegeEscalationDenied`。
   - 支持链式子委托深度限制（`DelegationDepthExceeded`）、子委托过期时间自动钳制（不晚于父委托）、毫秒级 TTL 过期（`DeniedGrantExpired`）、一键级联吊销（`revokeDelegatedGrant` -> `DeniedGrantRevoked`），并实时受动态 ABAC `ExplicitDeny` 与根委托人权限存续校验约束。
4. **RFC 8878 Zstd（`"RBP1"`）策略与委托冷归档**
   - 36 字节双 FNV-1a64 自校验帧头（`inspectArchiveHeader`），支持单比特篡改检测（`ChecksumMismatch`）。
   - 支持全量导出（`exportArchive`）、单租户隐私隔离导出（`exportTenantArchive`）及跨实例原子无损冷恢复（`importArchive`），实测压缩率约 **19.5%**（5.1x 压缩）。

## 快速上手

```cp
const std = @import("std");
import {
    RbacPolicyEngine,
    RoleInput,
    PrincipalInput,
    AbacRuleInput,
    PolicyCondition,
    AttrKv,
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

    // 合法最小权限子集委托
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

## 许可协议

MIT
