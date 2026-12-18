# `@cap/agent-sdk`

Pure-CP, zero-FFI **Multi-Tenant AI Agent Platform Unified Facade SDK & Starter Kit** with deterministic `~init()` / `deinit()` RAII and verified **0 bytes leaked** (`std.heap.DebugAllocator(.{})`).

Instead of manually wiring 8 independent enterprise engines, import `@cap/agent-sdk` once to get a complete, batteries-included multi-tenant AI Agent runtime for **Capdux**, **CapClaw**, **CapCode**, and standalone CP services.

## Orchestrated Core Engines (8 Pure-CP Packages)

| Engine | Responsibility |
| --- | --- |
| `@cap/agent-channel-router` | Omnichannel IM/Web routing (Telegram/Discord/WebChat), sliding-window dedup, pairing & UTF-8/Markdown chunking |
| `@cap/agent-guardrail-kit` | Prompt-injection defense, reversible PII masking/unmasking & output DLP/canary leak protection |
| `@cap/agent-tenant-quota` | Tiered tenant limits (`Free`/`Pro`/`Enterprise`/`Custom`), concurrent run leases & daily cost caps |
| `@cap/agent-billing-ledger` | Exact micro-USD integer double-entry ledger, hold/settle pre-authorization & SHA-256 ledger chain |
| `@cap/agent-rate-shield` | Anti-429 upstream LLM key pool routing, AIMD concurrency control & automatic failover |
| `@cap/agent-tool-cache` | Deterministic tool-call cache, hard byte-budget LRU eviction & Singleflight request coalescing |
| `@cap/agent-audit-trail` | Tamper-evident SHA-256 hash-chained audit trail with automatic secret redaction |
| `@cap/agent-memory-sync` | Hot/Warm/Cold tiered RFC 8878 Zstd memory pool & `"AMS1"` cold frame archival |

## Quick Start 1: Standalone Local Runtime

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

    // 1. One-step multi-engine tenant provisioning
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

    // 2. Execute full zero-trust pipeline in a single call
    let turn = rt.executeAgentTurn(alloc, AgentTurnInput {
        tenant_id: "acme-prod",
        channel: .Telegram,
        account_id: "tg-acme-bot",
        peer_id: "user-001",
        message_id: "msg-001",
        prompt: "Check order for alice@acme.io",
        tool_name: "erp.order_lookup",
        tool_args: "{\"order\":\"ORD-99\"}",
        tool_result_on_miss: "{\"status\":\"shipped\"}",
        assistant_reply: "Order update for {{MASKED_PROMPT}} => {{TOOL_RESULT}}",
        now_ms: 1_776_000_001_000,
    })?;
    defer turn.deinit();

    // 3. Render global multi-tenant health, billing & audit Markdown dashboard
    const md = rt.renderPlatformHealthMarkdown(alloc)?;
    defer alloc.free(md);
}
```

## Quick Start 2: Capdux 0B Hibernating Actor Mode

```cp
// Before Actor hibernation: pack CHR1/BLG1/RSH1/TLC1/AUD1/GRD1/QTA1/SDKM into "SDK1" Zstd bundle
let bundle = rt.hibernateTenant(alloc, "acme-prod", now_ms)?;
defer bundle.deinit();
// Persist `bundle.bytes` to SQLite/object storage and call `rt.deinit()` -> 0B resident RAM!

// On Actor wake-up (fresh runtime instance): restore losslessly and resume immediately
let rt2 = AgentPlatformRuntime.init(alloc)?;
defer rt2.deinit();
let summary = rt2.restoreTenant(alloc, bundle.bytes, now_ms + 60_000)?;
defer summary.deinit();
```
