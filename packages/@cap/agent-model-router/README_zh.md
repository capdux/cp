# `@cap/agent-model-router`

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 多租户 AI Agent **智能大模型路由、成本/延迟/能力 Pareto 择优、数据驻留合规与自动级联降级引擎**，服务于 Capdux / CapClaw / CapCode 多模型异构调度（OpenAI / Anthropic / DeepSeek / Gemini / 本地 Ollama/vLLM）。

## 核心能力

- **多维模型目录（`ModelProfileInput` / `ModelProfileView`）**：
  - 能力位掩码（`CAP_TOOL_CALL`、`CAP_VISION`、`CAP_REASONING`、`CAP_JSON_SCHEMA`、`CAP_PROMPT_CACHE`、`CAP_STREAMING`、`CAP_CODE_EXEC`、`CAP_LONG_CONTEXT`）；
  - 上下文与输出 Token 窗口上限、128 位防溢出每百万 Token 微美元单价（未缓存输入、输出、缓存命中输入）、质量分（`0..10000`）、数据驻留区域（`US` / `EU` / `CN` / `APAC` / `Local`）、纯整数 EMA 延迟与实时健康状态（`Healthy` / `Degraded` / `CircuitOpen`）。
- **四大确定性路由策略（`RoutingStrategy`）**：
  - `CheapestQualified`：满足能力、上下文窗口与合规约束的最低预估微美元费用模型；
  - `LowestLatency`：实时 EMA 延迟最低的健康合规模型；
  - `QualityFirst`：在有效 `max_cost_micro_usd` 预算上限内质量分最高的模型；
  - `BalancedPareto`：纯整数归一化加权 Pareto 综合择优（`cost_weight_bps + latency_weight_bps + quality_weight_bps == 10000`）。
- **严格数据驻留防线与租户策略**：
  - 绑定 `REGION_MASK_EU`（GDPR）或 `REGION_MASK_LOCAL`（内网隐私）的租户**绝不**越界路由至非合规区域模型——即使合规模型全部熔断也严格返回 `error.NoQualifiedModel`；
  - 支持按租户配置模型白名单、黑名单、供应商黑名单、默认/单次微美元预算上限及是否允许降级至 `Degraded` 模型。
- **动态健康反馈与有序级联降级链**：
  - `recordOutcome` 自动更新 EMA 延迟，连续失败触发 `Healthy -> Degraded -> CircuitOpen` 熔断，支持冷却期半开探针与手动 `resetModelHealth` / `tripModelCircuit`；
  - `routeAndPlanFallback` 单次返回有序级联降级链（`primary -> secondary -> fallback`），附带预估微美元费用与淘汰原因诊断（`ExcludedCandidate` / `ExclusionReason`）。
- **RFC 8878 Zstd（`"MRT1"`）路由状态归档与无损冷恢复**：
  - 36 字节双 FNV-1a64 自校验帧头，通过 `cap:pack` 进行 Zstd 压缩/解压；
  - 支持全量导出与单租户隐私隔离导出（单租户导出仅包含该租户合规驻留区域的模型）、单比特篡改检测（`ChecksumMismatch`）与跨实例原子无损冷恢复，`DebugAllocator` **0 bytes leaked**。

## 快速上手

```cp
const std = @import("std");
import {
    CAP_TOOL_CALL,
    CAP_REASONING,
    REGION_MASK_EU,
    ModelProfileInput,
    TenantPolicyInput,
    RouteRequest,
    OutcomeInput,
    ModelRouter,
} from "@cap/agent-model-router";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer _ = gpa.deinit();
    const alloc = gpa.allocator();

    let router = ModelRouter.init(alloc)?;
    defer router.deinit();

    router.registerModel(ModelProfileInput {
        model_id: "claude-3-7-sonnet-eu",
        provider: "anthropic-eu",
        capabilities: CAP_TOOL_CALL | CAP_REASONING,
        max_context_tokens: 200_000,
        max_output_tokens: 16_384,
        input_price_micro_usd_per_m: 3_300_000,
        output_price_micro_usd_per_m: 16_500_000,
        cached_input_price_micro_usd_per_m: 330_000,
        quality_score: 9_600,
        residency: .EU,
        initial_latency_ms: 820,
    })?;

    router.upsertTenantPolicy(TenantPolicyInput {
        tenant_id: "tenant-eu-bank",
        allowed_residency_mask: REGION_MASK_EU,
        default_strategy: .BalancedPareto,
    })?;

    let plan = router.routeAndPlanFallback(alloc, RouteRequest {
        tenant_id: "tenant-eu-bank",
        required_capabilities: CAP_TOOL_CALL | CAP_REASONING,
        estimated_input_tokens: 4_000,
        estimated_output_tokens: 1_000,
        max_fallback_count: 2,
    })?;
    defer plan.deinit();

    * = router.recordOutcome(OutcomeInput {
        tenant_id: "tenant-eu-bank",
        model_id: plan.primary().model_id,
        success: true,
        latency_ms: 740,
        actual_cost_micro_usd: plan.primary().estimated_cost_micro_usd,
    })?;
}
```

## 运行测试

```bash
cap test -m cap/test/testCapAgentModelRouter.cp
```

## 许可证

MIT
