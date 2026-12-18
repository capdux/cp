# `@cap/agent-sdk`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 的**多租户 AI Agent 平台统一门面 SDK 与开箱即用启动套件**（经 `std.heap.DebugAllocator(.{})` 严格验证 **0 bytes leaked**）。

无需手工拼装 8 套企业级底层 Hub，只需单次导入 `@cap/agent-sdk`，即可在 **Capdux**、**CapClaw**、**CapCode** 及独立 CP 服务中开箱即用全套多租户安全、计费、路由、缓存、审计与冷休眠能力。

## 一键编排的核心 8 大引擎

| 引擎包 | 核心职责 |
| --- | --- |
| `@cap/agent-channel-router` | 全渠道 IM/Web 路由（Telegram/Discord/WebChat）、滑动窗口去重、配对码准入与 UTF-8/Markdown 安全分块 |
| `@cap/agent-guardrail-kit` | 提示词注入拦截、可逆 PII 脱敏/还原与输出侧 DLP/Canary 泄漏防护 |
| `@cap/agent-tenant-quota` | 多租户分级配额（`Free`/`Pro`/`Enterprise`/`Custom`）、并发运行租约与日消费上限 |
| `@cap/agent-billing-ledger` | 精确微美元整型复式账本、预授权 Hold/Settle 对账与 SHA-256 账本防篡改链 |
| `@cap/agent-rate-shield` | 抗 429 上游 LLM 密钥池路由、AIMD 并发控制与自动故障切换 |
| `@cap/agent-tool-cache` | 确定性工具调用缓存、硬字节预算 LRU 淘汰与 Singleflight 请求合并 |
| `@cap/agent-audit-trail` | 防篡改 SHA-256 哈希链审计日志与密钥自动脱敏 |
| `@cap/agent-memory-sync` | 热/温/冷三级 RFC 8878 Zstd 分层内存池与 `"AMS1"` 冷帧归档 |

## 快速上手 1：本地独立运行模式

```cp
const std = @import("std");
import {
    AgentPlatformRuntime,
    TenantProvisionInput,
    AgentTurnInput,
    SDK_MICRO_USD_PER_USD,
} from "@cap/agent-sdk";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    let rt = AgentPlatformRuntime.init(alloc)?;
    defer rt.deinit();

    // 1. 一步完成租户在配额、复式账本、渠道、护栏、密钥池与缓存中的联合初始化
    let prov = rt.provisionTenant(alloc, TenantProvisionInput {
        tenant_id: "acme-prod",
        tier: .Pro,
        initial_balance_micro_usd: 50 * SDK_MICRO_USD_PER_USD,
        credit_limit_micro_usd: 10 * SDK_MICRO_USD_PER_USD,
        channel: .Telegram,
        account_id: "tg-acme-bot",
        default_agent_id: "agent-ops",
        dm_policy: .Open,
        provider: "openai",
        model_id: "claude-sonnet-4",
        key_id: "key-openai-primary",
        now_ms: 1_776_000_000_000,
    })?;
    defer prov.deinit();

    // 2. 单次调用透明串联 9 步企业级零信任执行流水线
    let turn = rt.executeAgentTurn(alloc, AgentTurnInput {
        tenant_id: "acme-prod",
        channel: .Telegram,
        account_id: "tg-acme-bot",
        peer_id: "user-001",
        message_id: "msg-001",
        prompt: "请查询 alice@acme.io 的订单状态",
        tool_name: "erp.order_lookup",
        tool_args: "{\"order\":\"ORD-99\"}",
        tool_result_on_miss: "{\"status\":\"shipped\"}",
        assistant_reply: "已为您查到 {{MASKED_PROMPT}} => {{TOOL_RESULT}}",
        now_ms: 1_776_000_001_000,
    })?;
    defer turn.deinit();

    // 3. 一键渲染全局多租户健康、成本、缓存命中与审计链 Markdown 仪表盘
    const md = rt.renderPlatformHealthMarkdown(alloc)?;
    defer alloc.free(md);
}
```

## 快速上手 2：Capdux 0B 休眠 Actor 托管模式

```cp
// Actor 休眠前：将 CHR1/BLG1/RSH1/TLC1/AUD1/GRD1/QTA1/SDKM 统一打包为 "SDK1" Zstd 复核包
let bundle = rt.hibernateTenant(alloc, "acme-prod", now_ms)?;
defer bundle.deinit();
// 将 `bundle.bytes` 持久化至 SQLite/对象存储，调用 `rt.deinit()` 释放全部内存至 0B！

// Actor 唤醒时（全新运行时实例）：跨实例无损冷恢复并立即续跑
let rt2 = AgentPlatformRuntime.init(alloc)?;
defer rt2.deinit();
let summary = rt2.restoreTenant(alloc, bundle.bytes, now_ms + 60_000)?;
defer summary.deinit();
```
