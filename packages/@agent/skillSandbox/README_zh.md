# `@agent/skillSandbox`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 的多租户 AI Agent 技能插件清单目录、最小权限能力沙箱、确定性依赖 DAG 拓扑解析器与 RFC 8878 Zstd（`"SKL1"`）租户配置归档/跨实例恢复引擎。

## 核心特性

1. **全局只读技能目录 + 多租户安装隔离（`SkillSandbox` / `SkillManifest`）**
   - 公共只读技能清单（`skill_id`、`version`、`sha256_hex`、`requested_perms: u32`、`allowed_domains`、`deps`）在全局目录中仅存一份，上万租户零拷贝共享引用。
   - 租户按需独立安装、原地升级、启停或卸载技能（`installForTenant` / `uninstallForTenant` / `setSkillEnabled`），并支持租户全局上限策略（`setTenantGlobalPolicy`）与单技能细粒度权限/域名白名单。
2. **最小权限能力沙箱（`SkillPerm` 位掩码）**
   - 能力位掩码：`PERM_WORKSPACE_READ`、`PERM_WORKSPACE_WRITE`、`PERM_NETWORK_EGRESS`、`PERM_VAULT_READ`、`PERM_MCP_INVOKE`、`PERM_SCHEDULER`。
   - `checkCapability(tenant_id, skill_id, required_perm, target_domain)` 严格按交集计算 `effective_perms = manifest.requested_perms & tenant.max_allowed_perms & install.allowed_perms`：对未授权能力返回 `CapabilityDenied`，对不在清单与租户白名单交集内的目标域名返回 `EgressDomainDenied`（支持精确匹配与安全 `*.example.com` 子域通配，防裸域/后缀仿冒）。
3. **确定性技能依赖 DAG 解析与环检测（`resolveInstallOrder`）**
   - 基于确定性 Kahn 拓扑排序（同层按 `skill_id` 字典序稳定输出），精准检测缺失依赖（`MissingDependency`）与自环/多节点循环依赖（`CycleDetected`）。
4. **RFC 8878 Zstd（`"SKL1"`）租户状态归档与跨实例无损恢复**
   - `exportTenantState` / `importTenantState` / `inspectStateHeader` 采用 36 字节 `"SKL1"` 自校验帧 + 双 FNV-1a 64 位校验和 + `cap:pack` Zstd 压缩，支持篡改检测、跨租户隔离校验与原子无损恢复。
5. **零分配环境变量过滤、工具能力策略与技能 Top-K 匹配子模块（`src/envFilter.cp`、`src/toolPolicy.cp`、`src/skillMatcher.cp`）**
   - `isSensitiveEnvKey` 与 `filterEnvIndices`：子进程敏感环境变量识别与白名单过滤。
   - `ToolSandboxPolicy`（`SandboxRule`、`SandboxRequest`、`SandboxPolicyDecision`、`SandboxAuditStats`、`CapabilityKind`、`RiskTier`、`PolicyAction`、`matchScopePattern`）：零堆分配作用域模式匹配、人工审批门禁与按规则会话配额引擎。
   - `SkillRegistry`（`SkillDescriptor`、`SkillQuery`、`SkillMatch`、`SkillStatus`、`SkillRegistryStats`、`skillTagHash`、`SKILL_NO_DEP`）：固定池技能/插件标签 Top-K 匹配器与确定性依赖解析。

## 快速开始

```cp
const std = @import("std");
import {
    PERM_WORKSPACE_READ,
    PERM_NETWORK_EGRESS,
    SkillManifestSpec,
    TenantSkillPolicy,
    SkillSandbox,
    computePayloadSha256Hex,
} from "@agent/skillSandbox";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer * = gpa.deinit();
    const alloc = gpa.allocator();

    let sb = SkillSandbox.init(alloc);
    defer sb.deinit();

    const sha = computePayloadSha256Hex("skill:git-ops:1.0.0");
    * = sb.registerSkill(SkillManifestSpec {
        skill_id: "git-ops",
        version: "1.0.0",
        sha256_hex: &sha,
        requested_perms: PERM_WORKSPACE_READ | PERM_NETWORK_EGRESS,
        allowed_domains: &.{ "api.github.com", "*.githubusercontent.com" },
    })?;

    sb.registerTenant("tenant-acme")?;
    * = sb.installForTenant("tenant-acme", "git-ops", "1.0.0", TenantSkillPolicy {
        allowed_perms: PERM_WORKSPACE_READ | PERM_NETWORK_EGRESS,
        allowed_domains: &.{ "api.github.com" },
    })?;

    const grant = sb.checkCapability("tenant-acme", "git-ops", PERM_NETWORK_EGRESS, "api.github.com")?;
    * = grant;
}
```

## 许可证

MIT
