# CP Multi-Tenant AI Agent Platform — 5-Minute Developer Quickstart

> **Zero FFI, Zero GC, 0 Bytes Leaked** — Build local CapClaw/CapCode agents or 10,000+ tenant Capdux cloud deployments in pure CP with deterministic `~init()` / `deinit()` RAII and RFC 8878 Zstd 0B-RAM hibernation.
> **Related Docs**: [中文版 (Chinese)](./AGENT_PLATFORM_QUICKSTART_zh.md) | [Full Platform Architecture (31 Packages)](./AGENT_PLATFORM_ARCHITECTURE.md) | [Performance & Hibernation Benchmark](./AGENT_PLATFORM_BENCHMARK.md)

---

## 0. Setup (`cap.json`)

Every `@cap/*` agent platform package is 100% pure CP and registered in `packages/registry.json` — no Redis, Postgres, Pinecone, or Python/Node.js sidecars required.

```json
{
  "name": "my-cp-agent",
  "version": "0.1.0",
  "dependencies": {
    "@cap/agent-sdk": "0.1.0",
    "@cap/agent-cron-scheduler": "0.1.0",
    "@cap/agent-channel-router": "0.1.0",
    "@cap/agent-handoff-bus": "0.1.0",
    "@cap/agent-approval-gate": "0.1.0",
    "@cap/code-workspace": "0.1.0"
  }
}
```

---

## 1. Local Standalone Multi-Tenant Agent in 5 Minutes (`@cap/agent-sdk`)

`AgentPlatformRuntime` is the unified top-level facade orchestrating 8 core engines (`channel-router`, `guardrail-kit`, `tenant-quota`, `billing-ledger`, `rate-shield`, `tool-cache`, `audit-trail`, `memory-sync`). A single `executeAgentTurn` call runs PII masking/unmasking, quota admission, Singleflight tool caching (zero-cost on cache hit), exact micro-USD billing, and SHA-256 audit chaining.

```cp
const std = @import("std");
import {
    SDK_MICRO_USD_PER_USD,
    TenantProvisionInput,
    AgentTurnInput,
    AgentPlatformRuntime,
} from "@cap/agent-sdk";

pub fn runQuickstartAgent(alloc: std.mem.Allocator): void! {
    let rt = AgentPlatformRuntime.init(alloc)?;
    defer rt.deinit(); // deterministic RAII, 0 bytes leaked

    const now_ms: i64 = 1_776_200_000_000;

    // 1. Provision a tenant across quota, billing, channels, guardrails, keys & cache
    let prov = rt.provisionTenant(alloc, TenantProvisionInput {
        tenant_id: "tenant-acme",
        tier: .Pro,
        initial_balance_micro_usd: 50 * SDK_MICRO_USD_PER_USD, // $50.00
        credit_limit_micro_usd: 10 * SDK_MICRO_USD_PER_USD,
        channel: .Telegram,
        account_id: "tg-acme-bot",
        default_agent_id: "agent-ops",
        dm_policy: .Open,
        provider: "openai",
        model_id: "claude-sonnet-4",
        key_id: "key-openai-primary",
        system_prompt_canary: "CANARY-ACME-7712",
        now_ms: now_ms,
    })?;
    defer prov.deinit();

    // 2. First turn: PII masked before LLM, tool cache miss -> fill, exact micro-USD settle
    let turn1 = rt.executeAgentTurn(alloc, AgentTurnInput {
        tenant_id: "tenant-acme",
        channel: .Telegram,
        account_id: "tg-acme-bot",
        peer_id: "peer-alice",
        message_id: "msg-001",
        sender_name: "Alice",
        prompt: "Check invoice status for alice.wang@acme-corp.io",
        tool_name: "erp.invoice_status",
        tool_args: "{\"invoice\":\"INV-2026-01\"}",
        tool_result_on_miss: "{\"invoice\":\"INV-2026-01\",\"paid\":true}",
        assistant_reply: "Confirmed for {{MASKED_PROMPT}} => {{TOOL_RESULT}}",
        input_tokens: 2_000,
        cached_input_tokens: 800,
        output_tokens: 500,
        now_ms: now_ms + 1_000,
    })?;
    defer turn1.deinit();
    // turn1.masked_prompt hides raw email; turn1.final_reply restores it; turn1.audit_chain_ok == true

    // 3. Second turn with identical tool call: zero-cost cache hit (actual_cost_micro_usd == 0)
    let turn2 = rt.executeAgentTurn(alloc, AgentTurnInput {
        tenant_id: "tenant-acme",
        channel: .Telegram,
        account_id: "tg-acme-bot",
        peer_id: "peer-alice",
        message_id: "msg-002",
        prompt: "Recheck invoice for alice.wang@acme-corp.io",
        tool_name: "erp.invoice_status",
        tool_args: "{\"invoice\":\"INV-2026-01\"}",
        tool_result_on_miss: "{\"unused\":true}",
        assistant_reply: "Cached update: {{TOOL_RESULT}}",
        now_ms: now_ms + 2_000,
    })?;
    defer turn2.deinit();

    // 4. Optional: inspect live platform health & cost dashboard
    const md = rt.renderPlatformHealthMarkdown(alloc)?;
    defer alloc.free(md);
}
```

---

## 2. Capdux 0B-RAM Hibernating Actor (`"SDK1"` Zstd Persist & Restore)

To pack **756,156+ hibernated tenants per 1 GB RAM** (or spill to NVMe/SQLite/S3 for true 0B resident RAM), serialize an idle tenant into a self-verifying `"SDK1"` RFC 8878 Zstd bundle (`hibernateTenant`), tear down the Actor, and seamlessly resume on any node via `restoreTenant`.

```cp
const std = @import("std");
import {
    SDK_MAGIC,
    AgentPlatformRuntime,
    inspectBundleHeader,
} from "@cap/agent-sdk";

pub fn hibernateAndWakeTenant(
    alloc: std.mem.Allocator,
    rt_source: *AgentPlatformRuntime,
    tenant_id: []const u8,
    now_ms: i64,
): void! {
    // 1. Export all 8 engine slices ("CHR1","BLG1","RSH1","TLC1","AUD1","GRD1","QTA1",SdkMeta)
    //    into a single 40B dual-FNV-1a64 self-verifying "SDK1" Zstd bundle
    let bundle = rt_source.hibernateTenant(alloc, tenant_id, now_ms)?;
    defer bundle.deinit();

    // 2. Verify magic & inspect compressed size before writing to disk / SQLite / S3
    const hdr = inspectBundleHeader(bundle.bytes)?;
    std.debug.assert(std.mem.eql(u8, bundle.bytes[0..4], SDK_MAGIC));
    std.debug.assert(hdr.section_count == 8);

    // ... persist `bundle.bytes` to cold storage and deinit `rt_source` (0B resident RAM) ...

    // 3. On next inbound event (even on another host), wake into a fresh runtime
    let rt_target = AgentPlatformRuntime.init(alloc)?;
    defer rt_target.deinit();

    let summary = rt_target.restoreTenant(alloc, bundle.bytes, now_ms + 60_000)?;
    defer summary.deinit();
    // summary.aud_chain_verified == true; sticky sessions, balances & tool cache are 100% lossless!
}
```

> **Tamper Defense**: Flipping even a single bit anywhere in the `"SDK1"` bundle triggers `AgentSdkError.ChecksumMismatch` during `inspectBundleHeader` or `restoreTenant`.

---

## 3. CapClaw Omnichannel Proactive Morning-Briefing Bot (`@cap/agent-cron-scheduler` + `@cap/agent-channel-router`)

When thousands of tenants schedule a `0 9 * * *` morning briefing, naive cron triggers a thundering herd. `@cap/agent-cron-scheduler` applies deterministic FNV-1a64 + SplitMix64 jitter, exclusive run leases, and `CoalesceOne` misfire catch-up, while `@cap/agent-channel-router` delivers UTF-8 & Markdown ```` ``` ```` code-fence-aware chunks to Telegram (4096B) and Discord (2000B).

```cp
const std = @import("std");
import { CronJobConfig, CronSchedulerHub } from "@cap/agent-cron-scheduler";
import { ChannelEndpointConfig, OutboundMessageInput, ChannelRouterHub } from "@cap/agent-channel-router";

pub fn runProactiveMorningBriefing(alloc: std.mem.Allocator, now_ms: i64): void! {
    let cron = CronSchedulerHub.init(alloc);
    defer cron.deinit();

    let router = ChannelRouterHub.init(alloc);
    defer router.deinit();

    // 1. Register 09:00 UTC+8 daily briefing with 60s deterministic anti-thundering-herd jitter
    cron.registerCronJob(CronJobConfig {
        tenant_id: "tenant-alpha",
        job_id: "morning-briefing",
        agent_id: "agent-briefing",
        cron_expr: "0 9 * * *",
        payload: "{\"kind\":\"morning_briefing\"}",
        tz_offset_minutes: 480, // UTC+8
        jitter_max_ms: 60_000,  // spreads tenants deterministically across [09:00:00, 09:01:00]
        misfire_policy: .CoalesceOne,
        lease_ttl_ms: 30_000,
        now_ms: now_ms,
    })?;

    router.registerChannel(ChannelEndpointConfig {
        tenant_id: "tenant-alpha",
        channel: .Discord,
        account_id: "dc-briefing-bot",
        dm_policy: .Open,
        default_agent_id: "agent-briefing",
        created_at_ms: now_ms,
    })?;

    // 2. Poll due jobs -> returns exclusive leases (re-polling while leased returns 0 duplicates)
    let due = cron.pollDueRuns(alloc, now_ms + 86_400_000, 16)?;
    defer due.deinit();

    let i: usize = 0;
    while (i < due.len()) {
        const lease = due.items[i];
        // 3. Enqueue smart-chunked Markdown briefing (auto-splits >2000B Discord fences cleanly)
        * = router.enqueueChunkedOutbound(OutboundMessageInput {
            tenant_id: lease.tenant_id,
            delivery_id: "dlv-brief-01",
            channel: .Discord,
            account_id: "dc-briefing-bot",
            peer_id: "exec-user-01",
            thread_id: "daily-briefing",
            agent_session_id: lease.run_id,
            payload: "### Daily 09:00 Briefing\nAll 12 cluster nodes healthy.",
            now_ms: now_ms + 86_400_100,
        })?;
        // 4. Ack delivery & mark Cron run complete (or let `reclaimExpiredLeases` recover crashes)
        cron.completeRun(lease.tenant_id, lease.job_id, lease.run_id, now_ms + 86_400_200)?;
        i += 1;
    }
}
```

---

## 4. CapCode Multi-Agent Coding Swarm (`@cap/agent-handoff-bus` + `@cap/agent-approval-gate` + `@cap/code-workspace`)

Coordinate a `Planner -> Coder -> Reviewer` swarm with cycle-safe capability handoffs, optimistic-CAS shared blackboards, **2-of-3 Quorum human approval** (`apg_grant_*` payload-bound execution tokens), and `TenantPathJail`-protected atomic `SEARCH/REPLACE` patching.

```cp
const std = @import("std");
import {
    AgentRegistrationInput,
    BlackboardPutInput,
    HandoffRequestInput,
    HandoffBusHub,
} from "@cap/agent-handoff-bus";
import {
    PolicyRuleInput,
    ApprovalRequestInput,
    ConsumeGrantInput,
    ApprovalGateHub,
} from "@cap/agent-approval-gate";
import { TenantQuota, CodeWorkspaceHub } from "@cap/code-workspace";

pub fn runCodingSwarmWithQuorumGate(alloc: std.mem.Allocator, now_ms: i64): void! {
    const tenant = "tenant-capcode";
    let bus = HandoffBusHub.init(alloc);
    defer bus.deinit();
    let gate = ApprovalGateHub.init(alloc);
    defer gate.deinit();
    let ws = CodeWorkspaceHub.initWithQuota(alloc, TenantQuota{ max_files: 64 });
    defer ws.deinit();

    // 1. Register swarm agents & publish design v1 on optimistic-CAS blackboard
    bus.registerAgent(tenant, AgentRegistrationInput {
        agent_id: "agent-planner", role: "Planner",
        capabilities: &.{ "plan" }, weight: 1, max_inflight: 4, now_ms: now_ms,
    })?;
    bus.registerAgent(tenant, AgentRegistrationInput {
        agent_id: "agent-coder", role: "Coder",
        capabilities: &.{ "code" }, weight: 1, max_inflight: 4, now_ms: now_ms,
    })?;
    * = bus.putBlackboard(tenant, BlackboardPutInput {
        namespace: "sprint-01", key: "auth_patch", value: "Enable constant-time MAC",
        author_agent_id: "agent-planner", expected_version: 0, now_ms: now_ms + 10,
    })?;

    // 2. Cycle-safe capability handoff: Planner -> capability "code" (routes to agent-coder)
    let h = bus.handoff(tenant, HandoffRequestInput {
        handoff_id: "hnd-01", correlation_id: "corr-01",
        from_agent_id: "agent-planner", target_capability: "code",
        priority: .High, max_hops: 6, lease_ttl_ms: 60_000,
        context_summary: "Harden src/auth/token_guard.cp",
        payload_json: "{\"key\":\"auth_patch\",\"version\":1}", now_ms: now_ms + 20,
    }, alloc)?;
    defer h.deinit();

    // 3. Configure 2-of-3 Quorum approval rule for `src/auth/*` mutations
    const roles: [3][]const u8 = ["sec-lead", "tech-lead", "release-mgr"];
    gate.addPolicyRule(tenant, PolicyRuleInput {
        rule_id: "rule-auth-2of3", priority: 100,
        action_kind_pattern: "code.apply_patch", resource_pattern: "src/auth/*",
        decision: .RequireApproval, risk_tier: .High,
        required_approvals: 2, allowed_roles: &roles,
        reason: "Auth files require 2-of-3 Quorum sign-off", enabled: true,
    })?;

    const patch = "ENFORCE_MAC=true";
    let ticket = gate.submitApproval(alloc, ApprovalRequestInput {
        tenant_id: tenant, idempotency_key: "idem-auth-01",
        agent_id: "agent-coder", requester_id: "agent-planner", session_id: "sess-01",
        action_kind: "code.apply_patch", resource_target: "src/auth/token_guard.cp",
        action_preview: "Enable constant-time MAC", payload_bytes: patch,
        justification: "Eliminate timing side-channel", now_ms: now_ms + 30,
    })?;
    defer ticket.deinit();

    // Two distinct authorized approvers sign off (self-approval & duplicate votes are rejected)
    let v1 = gate.approve(alloc, tenant, ticket.ticket_id, "alice", "sec-lead", "LGTM", now_ms + 40)?;
    defer v1.deinit();
    let v2 = gate.approve(alloc, tenant, ticket.ticket_id, "bob", "tech-lead", "Approved", now_ms + 50)?;
    defer v2.deinit(); // v2.status == .Approved, v2.grant_token == "apg_grant_..."

    // 4. Consume one-time payload-bound grant & apply atomic patch inside TenantPathJail
    let receipt = gate.consumeExecutionGrant(alloc, ConsumeGrantInput {
        tenant_id: tenant, ticket_id: ticket.ticket_id,
        grant_token: v2.grant_token, payload_bytes: patch,
        executor_id: "agent-coder", now_ms: now_ms + 60,
    })?;
    defer receipt.deinit();

    * = ws.writeFile(tenant, "src/auth/token_guard.cp", "ENFORCE_MAC=false\n", now_ms + 65)?;
    * = ws.applySearchReplace(tenant, "src/auth/token_guard.cp", "ENFORCE_MAC=false", "ENFORCE_MAC=true", true, now_ms + 70)?;
}
```

---

## 5. Run the Live Zero-Leak Acceptance Suites

Verify every recipe above on your machine under `std.heap.DebugAllocator(.{})` (0 bytes leaked):

```bash
cap test -m cap/test/testCapAgentSdk.cp
cap test -m cap/test/testCapClawProactiveCronE2E.cp
cap test -m cap/test/testCapSwarmCollaborationE2E.cp
cap test -m cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp
```
