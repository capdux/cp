# `@cap/agent-feature-flags`

面向 Capdux / CapClaw / CapCode 生产灰度发布与实验治理的 **100% 纯 CP、零 FFI** 多租户 AI Agent **特性开关、渐进式灰度发布、紧急熔断 Kill-Switch 与多变量 A/B/n 实验引擎**。

## 核心能力

1. **确定性 FNV-1a64 + SplitMix64 粘性分桶（Basis Points `0..10000`）**：
   - `computeBucketBps(salt, flag_key, subject_key)` 保证同一租户/用户在同一 salt 下始终命中同一桶与变体。
   - **单调扩量不漂移**：支持 `1% (100 bps) -> 10% (1000 bps) -> 50% (5000 bps) -> 100% (10000 bps)` 渐进式灰度，低比例已命中的租户在扩量后 100% 保持命中。
   - **多变量 A/B/n 权重分流**：如 `control: 5000 bps`、`deepseek_v3: 3000 bps`、`claude_sonnet: 2000 bps`，严格校验总权重 `<= 10000`。
2. **分层精准定向规则与严格评估优先级**：
   - 严格优先级顺序：
     `KillSwitchGlobal > KillSwitchTenant > FlagDisabled > PrerequisiteFailed > TenantDenylist > TenantOverride > TargetingRule（按 priority 升序）> PercentageRollout > DefaultFallback`。
   - 原生支持租户等级（`Free`/`Pro`/`Enterprise`）、区域（`region`）、`tenant_id`、`user_id` 及任意自定义属性 `AttributeKv`，支持 `Equals`/`NotEquals`/`InList`/`NotInList`/`Prefix`/`Suffix`/`Contains`/`TierAtLeast` 匹配算子。
3. **前置特性开关依赖链与防循环检测**：
   - 通过 `addPrerequisite` 声明前置开关依赖（如 `agent_auto_checkout` 依赖 `agent_browser_tools == "on"`），写时 DFS 拦截直接/间接环路（`CyclicPrerequisite`），评估时双重深度守卫。
4. **毫秒级全局/租户/全站紧急熔断与运维报表**：
   - 支持 `emergencyKillFlag`/`restoreFlag`（全局开关）、`emergencyKillTenantFlag`/`restoreTenantFlag`（单租户隔离熔断）与 `emergencyKillAll`（全站紧急熔断），一键回退至 `fallback_variant_key` 并保留完整曝光与熔断审计日志。
   - 内置 `getFlagStats`、`listExposures`、`listKillSwitchEvents` 与 `renderMarkdownReport` 运维报表渲染。
5. **RFC 8878 Zstd `"FFL1"` 规则集快照归档与冷恢复**：
   - 36 字节双 FNV-1a64 自校验帧头，经 `cap:pack` Zstd 压缩，支持全量导出（`exportArchive`）、单租户隐私隔离导出（`exportTenantArchive`）、单比特篡改检测（`ChecksumMismatch`）与原子跨实例无损恢复（`importArchive`）。
   - 全量显式 `std.mem.Allocator` + 幂等 `~init()`/`deinit()` RAII，`std.heap.DebugAllocator(.{})` 验证 **0 bytes leaked**。

## 快速开始

```cp
const std = @import("std");
import {
    BPS_SCALE,
    TenantTier,
    MatchOp,
    VariantInput,
    RuleConditionInput,
    TargetingRuleInput,
    FlagDefinitionInput,
    EvalContext,
    FeatureFlagEngine,
} from "@cap/agent-feature-flags";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer * = gpa.deinit();
    const alloc = gpa.allocator();

    let engine = FeatureFlagEngine.init(alloc)?;
    defer engine.deinit();

    const variants: []const VariantInput = &.{
        VariantInput { key: "control", payload: "gpt-4o-mini", weight_bps: 5_000 },
        VariantInput { key: "deepseek_v3", payload: "deepseek-v3", weight_bps: 3_000 },
        VariantInput { key: "claude_sonnet", payload: "claude-3.7-sonnet", weight_bps: 2_000 },
    };

    * = engine.registerFlag(FlagDefinitionInput {
        flag_key: "llm_router_v2",
        salt: "exp-2026-q4",
        default_variant_key: "control",
        fallback_variant_key: "control",
        rollout_bps: BPS_SCALE,
        variants: variants,
    })?;

    // 针对华东/华北 Enterprise 租户定向路由至 claude_sonnet
    const conds: []const RuleConditionInput = &.{
        RuleConditionInput { attr_key: "tier", op: MatchOp.TierAtLeast, value: "enterprise" },
        RuleConditionInput { attr_key: "region", op: MatchOp.InList, value: "cn-east,cn-north" },
    };
    * = engine.addTargetingRule("llm_router_v2", TargetingRuleInput {
        rule_id: "ent-cn",
        priority: 10,
        conditions: conds,
        serve_variant_key: "claude_sonnet",
        rollout_bps: BPS_SCALE,
    }, 1000)?;

    let decision = engine.evaluate(alloc, "llm_router_v2", EvalContext {
        tenant_id: "tenant-0042",
        tier: TenantTier.Enterprise,
        region: "cn-east",
        now_ms: 2000,
    })?;
    defer decision.deinit();

    // 上游模型故障时一键紧急熔断并恢复
    * = engine.emergencyKillFlag("llm_router_v2", "upstream 503", 2500)?;
    * = engine.restoreFlag("llm_router_v2", 3000)?;

    // 导出 RFC 8878 Zstd "FFL1" 规则快照
    const snapshot = engine.exportArchive(alloc)?;
    defer alloc.free(snapshot);
}
```

## 许可证

MIT
