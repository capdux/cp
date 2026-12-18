# `@agent/skillSandbox`

100% Pure-CP, zero-FFI multi-tenant skill plugin manifest catalog, least-privilege capability sandbox, deterministic dependency DAG resolver with cycle detection, and RFC 8878 Zstd (`"SKL1"`) tenant state archive/restore.

## Features

1. **Global Read-Only Skill Catalog + Multi-Tenant Install Isolation (`SkillSandbox` / `SkillManifest`)**
   - Register immutable public skill manifests once (`skill_id`, `version`, `sha256_hex`, `requested_perms`, `allowed_domains`, `deps`) and share them zero-copy across tens of thousands of tenants.
   - Tenants independently install, upgrade, enable/disable, or uninstall skills (`installForTenant` / `uninstallForTenant` / `setSkillEnabled`) with per-skill and global permission caps and egress domain whitelists.
2. **Least-Privilege Capability Sandbox (`SkillPerm` Bitmask)**
   - Capability flags: `PERM_WORKSPACE_READ`, `PERM_WORKSPACE_WRITE`, `PERM_NETWORK_EGRESS`, `PERM_VAULT_READ`, `PERM_MCP_INVOKE`, `PERM_SCHEDULER`.
   - `checkCapability(tenant_id, skill_id, required_perm, target_domain)` enforces `effective_perms = manifest.requested_perms & tenant.max_allowed_perms & install.allowed_perms`, returning `CapabilityDenied` for unauthorized capabilities and `EgressDomainDenied` for domains outside the intersection of manifest and tenant whitelists (supporting exact and safe `*.example.com` wildcard matching).
3. **Deterministic Dependency DAG Resolution & Cycle Detection (`resolveInstallOrder`)**
   - Deterministic Kahn topological sort with lexicographical `skill_id` tie-breaking.
   - Immediately rejects missing dependencies (`MissingDependency`) and cycles (`CycleDetected`: self-loops, 2-node, and N-node cycles).
4. **RFC 8878 Zstd (`"SKL1"`) Tenant State Archive & Cross-Instance Lossless Restore**
   - `exportTenantState` / `importTenantState` / `inspectStateHeader` serialize a tenant's full policy and installed skill bindings into a 36-byte `"SKL1"` self-verifying frame with dual FNV-1a 64-bit checksums and Zstd compression via `cap:pack`.
   - Deterministic `~init()` / `deinit()` RAII with zero memory leaks verified by `std.heap.DebugAllocator(.{})`.
5. **Zero-Allocation Env Filter, Tool Capability Policy & Skill Top-K Matcher (`src/envFilter.cp`, `src/toolPolicy.cp`, `src/skillMatcher.cp`)**
   - `isSensitiveEnvKey` & `filterEnvIndices`: subprocess sensitive environment-variable detection and allowlist filtering.
   - `ToolSandboxPolicy` (`SandboxRule`, `SandboxRequest`, `SandboxPolicyDecision`, `SandboxAuditStats`, `CapabilityKind`, `RiskTier`, `PolicyAction`, `matchScopePattern`): zero-heap scope pattern matcher, human-approval gate, and per-rule session quota engine.
   - `SkillRegistry` (`SkillDescriptor`, `SkillQuery`, `SkillMatch`, `SkillStatus`, `SkillRegistryStats`, `skillTagHash`, `SKILL_NO_DEP`): fixed-pool skill/plugin capability & tag Top-K matcher with deterministic dependency resolution.

## Quick Start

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

## License

MIT
