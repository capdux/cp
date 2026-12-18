# CP 多租户 AI Agent 平台 — 5 分钟开发者快速上手指南

> **100% 纯 CP、零 FFI、零 GC、0 Bytes Leaked** —— 基于确定性 `~init()` / `deinit()` RAII 与 RFC 8878 Zstd 0B 内存休眠，5 分钟构建本地 CapClaw/CapCode 智能体或单机万级租户 Capdux 云端平台。
> **关联文档**：[English Version](./AGENT_PLATFORM_QUICKSTART.md) | [全景架构指南（31 个包）](./AGENT_PLATFORM_ARCHITECTURE_zh.md) | [性能与超低内存基准测试报告](./AGENT_PLATFORM_BENCHMARK_zh.md)

---

## 0. 项目配置（`cap.json`）

全部 31 个 `@cap/*` Agent 平台包均为纯 CP 零 FFI 实现，且已登记于 `packages/registry.json`，核心状态零依赖 Redis / Postgres / 向量库或 Python/Node.js 边车：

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

## 1. 5 分钟本地独立多租户 Agent（`@cap/agent-sdk`）

`AgentPlatformRuntime` 是顶层统一门面，单次导入即可一键编排 8 大核心引擎（`channel-router`、`guardrail-kit`、`tenant-quota`、`billing-ledger`、`rate-shield`、`tool-cache`、`audit-trail`、`memory-sync`）。一次 `executeAgentTurn` 调用透明完成 PII 可逆脱敏/还原、配额准入、Singleflight 工具缓存（二次命中零费用）、精确微美元结算与 SHA-256 防篡改审计。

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
    defer rt.deinit(); // 确定性 RAII 析构，0 bytes leaked

    const now_ms: i64 = 1_776_200_000_000;

    // 1. 一步完成租户在配额、复式账本、多渠道、护栏、抗 429 密钥池与缓存中的联合初始化
    let prov = rt.provisionTenant(alloc, TenantProvisionInput {
        tenant_id: "tenant-acme",
        tier: .Pro,
        initial_balance_micro_usd: 50 * SDK_MICRO_USD_PER_USD, // 预充 $50.00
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

    // 2. 首轮对话：上行 PII 脱敏 -> 工具缓存 Miss 填充 -> 精确微美元结算 -> 下行 PII 无损还原
    let turn1 = rt.executeAgentTurn(alloc, AgentTurnInput {
        tenant_id: "tenant-acme",
        channel: .Telegram,
        account_id: "tg-acme-bot",
        peer_id: "peer-alice",
        message_id: "msg-001",
        sender_name: "Alice",
        prompt: "请查询 alice.wang@acme-corp.io 的发票状态",
        tool_name: "erp.invoice_status",
        tool_args: "{\"invoice\":\"INV-2026-01\"}",
        tool_result_on_miss: "{\"invoice\":\"INV-2026-01\",\"paid\":true}",
        assistant_reply: "已确认 {{MASKED_PROMPT}} => {{TOOL_RESULT}}",
        input_tokens: 2_000,
        cached_input_tokens: 800,
        output_tokens: 500,
        now_ms: now_ms + 1_000,
    })?;
    defer turn1.deinit();
    // turn1.masked_prompt 不含明文邮箱；turn1.final_reply 自动还原；turn1.audit_chain_ok == true

    // 3. 次轮相同工具调用：命中 Singleflight 工具缓存，走零成本快路径（actual_cost_micro_usd == 0）
    let turn2 = rt.executeAgentTurn(alloc, AgentTurnInput {
        tenant_id: "tenant-acme",
        channel: .Telegram,
        account_id: "tg-acme-bot",
        peer_id: "peer-alice",
        message_id: "msg-002",
        prompt: "再次确认 alice.wang@acme-corp.io 的发票",
        tool_name: "erp.invoice_status",
        tool_args: "{\"invoice\":\"INV-2026-01\"}",
        tool_result_on_miss: "{\"unused\":true}",
        assistant_reply: "缓存秒回：{{TOOL_RESULT}}",
        now_ms: now_ms + 2_000,
    })?;
    defer turn2.deinit();

    // 4. 一键渲染全局健康、余额、缓存命中率与审计状态 Markdown 面板
    const md = rt.renderPlatformHealthMarkdown(alloc)?;
    defer alloc.free(md);
}
```

---

## 2. Capdux 0B 休眠 Actor 集成（`"SDK1"` Zstd 落盘与跨节点恢复）

为实现 **每 1 GB 内存承载 756,156+ 休眠租户**（落盘至 NVMe / SQLite / S3 后常驻内存趋近 0B），只需调用 `hibernateTenant` 导出单一 `"SDK1"` 自校验 Zstd 复核包，销毁原 Actor 释放全部内存，待下一条消息抵达时在任意节点调用 `restoreTenant` 毫秒级无损续跑：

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
    // 1. 将 8 大引擎切片（"CHR1","BLG1","RSH1","TLC1","AUD1","GRD1","QTA1",SdkMeta）
    //    打包为单一 40B 双 FNV-1a64 自校验 "SDK1" Zstd 休眠复核包
    let bundle = rt_source.hibernateTenant(alloc, tenant_id, now_ms)?;
    defer bundle.deinit();

    // 2. 落盘前校验魔数与压缩帧头（单比特翻转即触发 ChecksumMismatch）
    const hdr = inspectBundleHeader(bundle.bytes)?;
    std.debug.assert(std.mem.eql(u8, bundle.bytes[0..4], SDK_MAGIC));
    std.debug.assert(hdr.section_count == 8);

    // ... 将 `bundle.bytes` 持久化至冷存储，并调用 `rt_source.deinit()` 释放至 0B 常驻内存 ...

    // 3. 收到新消息时，在全新 Runtime 实例（可跨节点）无损唤醒租户
    let rt_target = AgentPlatformRuntime.init(alloc)?;
    defer rt_target.deinit();

    let summary = rt_target.restoreTenant(alloc, bundle.bytes, now_ms + 60_000)?;
    defer summary.deinit();
    // summary.aud_chain_verified == true；粘性会话、微美元余额与热工具缓存 100% 完整保留！
}
```

> **防篡改保护**：`"SDK1"` 复核包内任意字节发生单比特翻转，`inspectBundleHeader` 或 `restoreTenant` 均会立即拦截并返回 `AgentSdkError.ChecksumMismatch`。

---

## 3. CapClaw 全渠道主动晨报 Bot（`@cap/agent-cron-scheduler` + `@cap/agent-channel-router`）

当万级租户同时订阅 `0 9 * * *` 主动晨报时，`@cap/agent-cron-scheduler` 通过 FNV-1a64 + SplitMix64 确定性防惊群抖动将唤醒均匀打散，配合排他执行租约与 `CoalesceOne` 离线补发；`@cap/agent-channel-router` 自动按 Telegram（4096B）/ Discord（2000B）上限执行 UTF-8 中文与 Markdown ```` ``` ```` 代码围栏感知智能分块推送：

```cp
const std = @import("std");
import { CronJobConfig, CronSchedulerHub } from "@cap/agent-cron-scheduler";
import { ChannelEndpointConfig, OutboundMessageInput, ChannelRouterHub } from "@cap/agent-channel-router";

pub fn runProactiveMorningBriefing(alloc: std.mem.Allocator, now_ms: i64): void! {
    let cron = CronSchedulerHub.init(alloc);
    defer cron.deinit();

    let router = ChannelRouterHub.init(alloc);
    defer router.deinit();

    // 1. 注册每日 09:00 UTC+8 主动晨报，开启 60 秒确定性防惊群抖动窗口
    cron.registerCronJob(CronJobConfig {
        tenant_id: "tenant-alpha",
        job_id: "morning-briefing",
        agent_id: "agent-briefing",
        cron_expr: "0 9 * * *",
        payload: "{\"kind\":\"morning_briefing\"}",
        tz_offset_minutes: 480, // UTC+8
        jitter_max_ms: 60_000,  // 按 (tenant_id, job_id, slot) 确定性打散至 [09:00:00, 09:01:00]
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

    // 2. 拉取到期任务，返回排他执行租约（租约有效期内重复拉取返回 0，天然防重入）
    let due = cron.pollDueRuns(alloc, now_ms + 86_400_000, 16)?;
    defer due.deinit();

    let i: usize = 0;
    while (i < due.len()) {
        const lease = due.items[i];
        // 3. 入队智能分块出站消息（超 2000B 时自动安全闭合 Markdown 代码围栏）
        * = router.enqueueChunkedOutbound(OutboundMessageInput {
            tenant_id: lease.tenant_id,
            delivery_id: "dlv-brief-01",
            channel: .Discord,
            account_id: "dc-briefing-bot",
            peer_id: "exec-user-01",
            thread_id: "daily-briefing",
            agent_session_id: lease.run_id,
            payload: "### 每日 09:00 主动晨报\n全集群 12 节点运行健康。",
            now_ms: now_ms + 86_400_100,
        })?;
        // 4. 确认投递并完结本次 Cron 租约（若 Worker 宕机可由 `reclaimExpiredLeases` 自动回收）
        cron.completeRun(lease.tenant_id, lease.job_id, lease.run_id, now_ms + 86_400_200)?;
        i += 1;
    }
}
```

---

## 4. CapCode 多智能体编程蜂群（`@cap/agent-handoff-bus` + `@cap/agent-approval-gate` + `@cap/code-workspace`）

串联 `Planner -> Coder -> Reviewer` 编程蜂群：使用防环能力交接总线与乐观锁 CAS 共享黑板协作产出补丁，经 **2-of-3 Quorum 人工审批门禁**签发一次性载荷绑定授权令牌（`apg_grant_*`），最终在 `TenantPathJail` 路径沙箱内原子应用 `SEARCH/REPLACE` 补丁：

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

    // 1. 注册蜂群角色并在乐观锁 CAS 共享黑板发布 v1 设计稿
    bus.registerAgent(tenant, AgentRegistrationInput {
        agent_id: "agent-planner", role: "Planner",
        capabilities: &.{ "plan" }, weight: 1, max_inflight: 4, now_ms: now_ms,
    })?;
    bus.registerAgent(tenant, AgentRegistrationInput {
        agent_id: "agent-coder", role: "Coder",
        capabilities: &.{ "code" }, weight: 1, max_inflight: 4, now_ms: now_ms,
    })?;
    * = bus.putBlackboard(tenant, BlackboardPutInput {
        namespace: "sprint-01", key: "auth_patch", value: "启用常量时间 MAC 校验",
        author_agent_id: "agent-planner", expected_version: 0, now_ms: now_ms + 10,
    })?;

    // 2. 防环能力交接：Planner 按能力 "code" 自动路由至负载最低的 agent-coder
    let h = bus.handoff(tenant, HandoffRequestInput {
        handoff_id: "hnd-01", correlation_id: "corr-01",
        from_agent_id: "agent-planner", target_capability: "code",
        priority: .High, max_hops: 6, lease_ttl_ms: 60_000,
        context_summary: "加固 src/auth/token_guard.cp",
        payload_json: "{\"key\":\"auth_patch\",\"version\":1}", now_ms: now_ms + 20,
    }, alloc)?;
    defer h.deinit();

    // 3. 为 `src/auth/*` 高危代码变更配置 2-of-3 Quorum 多人审批策略
    const roles: [3][]const u8 = ["sec-lead", "tech-lead", "release-mgr"];
    gate.addPolicyRule(tenant, PolicyRuleInput {
        rule_id: "rule-auth-2of3", priority: 100,
        action_kind_pattern: "code.apply_patch", resource_pattern: "src/auth/*",
        decision: .RequireApproval, risk_tier: .High,
        required_approvals: 2, allowed_roles: &roles,
        reason: "鉴权核心文件变更须经 2-of-3 Quorum 签批", enabled: true,
    })?;

    const patch = "ENFORCE_MAC=true";
    let ticket = gate.submitApproval(alloc, ApprovalRequestInput {
        tenant_id: tenant, idempotency_key: "idem-auth-01",
        agent_id: "agent-coder", requester_id: "agent-planner", session_id: "sess-01",
        action_kind: "code.apply_patch", resource_target: "src/auth/token_guard.cp",
        action_preview: "启用常量时间 MAC", payload_bytes: patch,
        justification: "消除时序侧信道风险", now_ms: now_ms + 30,
    })?;
    defer ticket.deinit();

    // 两位授权审批人依次签批（自动拦截自批、越权角色与重复投票）
    let v1 = gate.approve(alloc, tenant, ticket.ticket_id, "alice", "sec-lead", "LGTM", now_ms + 40)?;
    defer v1.deinit();
    let v2 = gate.approve(alloc, tenant, ticket.ticket_id, "bob", "tech-lead", "同意合入", now_ms + 50)?;
    defer v2.deinit(); // v2.status == .Approved，签发一次性令牌 v2.grant_token == "apg_grant_..."

    // 4. 核销载荷绑定一次性执行授权，并在 TenantPathJail 沙箱内原子应用补丁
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

## 5. 一键运行零泄漏实弹验收套件

在本地直接运行以下 `std.heap.DebugAllocator(.{})` 零泄漏套件复现上述 4 大场景：

```bash
cap test -m cap/test/testCapAgentSdk.cp
cap test -m cap/test/testCapClawProactiveCronE2E.cp
cap test -m cap/test/testCapSwarmCollaborationE2E.cp
cap test -m cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp
```
