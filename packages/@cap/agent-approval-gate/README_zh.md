# `@cap/agent-approval-gate`

100% 纯 CP、零 FFI、确定性 `~init()` / `deinit()` RAII 多租户 AI Agent **人工审批门禁、策略路由、多人 Quorum 签批工作流、一次性执行令牌核销、IM Markdown 审批卡片渲染与 RFC 8878 Zstd（`"APG1"`）休眠归档引擎**。

同时服务 **CapCode**（高危 Shell 命令、`git push`、删除文件、生产数据库写操作）与 **CapClaw**（对外发邮件、资金转账、高危 MCP 工具调用），让高危操作在可控的人类签批护栏下运行，并支持 Agent 在等待人类审批数小时期间实现 0B 内存休眠与无损冷恢复。

---

## 核心特性

1. **通配符与优先级策略引擎（`PolicyRuleInput`、`evaluateAction`、`wildcardMatch`）**
   - 按租户独立配置策略规则，支持自动放行（`AutoAllow`，如 `git status`、`cap test`）、强制拒绝（`AutoDeny`，如 `rm -rf /*`）、需人工审批（`RequireApproval`，可指定 `risk_tier`、`required_approvals` Quorum 人数、`allowed_roles`、票据 `ttl_ms` 与执行令牌 `grant_ttl_ms`）。
   - 零堆分配 O(N + M) 线性通配符匹配（支持 `*` 与 `?`），无指数回溯风险。
   - 确定性裁决优先级：高 `priority` 优先；同优先级按安全等级 `AutoDeny > RequireApproval > AutoAllow`、模式精确度与插入顺序裁决。
2. **审批单全生命周期与多人 Quorum 签批（`ApprovalGateHub`）**
   - 幂等提交（`idempotency_key`）并绑定 FNV-1a64 负载摘要（相同幂等键若负载被篡改则报 `IdempotencyPayloadConflict`）。
   - 多审批人独立投票（`approve` / `reject` / `castVote`），内置三道安全防线：
     - `SelfApprovalForbidden`：禁止发起人自批（除非策略显式允许）；
     - `ApproverNotAuthorized`：校验审批人角色是否在 `allowed_roles` 白名单内；
     - `DuplicateVote`：禁止同一审批人重复刷票。
   - 达到 Quorum 人数自动流转为 `Approved` 并签发高熵一次性执行令牌（`apg_grant_<32hex>`）；任一有效否决即刻流转为 `Rejected`（一票否决）。
   - 支持全量/单租户超时过期扫描（`expireDueTickets` / `expireTenantDueTickets`）与主动撤销（`cancelTicket`）。
3. **一次性执行令牌核销与防篡改校验（`consumeExecutionGrant`）**
   - 恒定时间令牌比对（`constantTimeEql`）、执行窗口 TTL 校验（`GrantExpired`）、防重放执行（`GrantAlreadyConsumed`）及批准后负载哈希一致性校验（`PayloadHashMismatch`）。
4. **IM / WebChat 结构化审批卡片渲染（`renderApprovalCardMarkdown` / `renderTicketCardMarkdown`）**
   - 一键渲染适用于 Telegram / Slack / Discord / WebChat 的 Markdown 审批卡片，包含风险徽章、票据状态、动作预览代码块、Quorum 进度条、已签批人列表、载荷摘要、过期倒计时与快捷 `/approve` / `/reject` 指令提示。
5. **RFC 8878 Zstd `"APG1"` 归档与 0B 休眠冷恢复**
   - 使用 `cap:pack`（`zstdCompressWithLevel` / `zstdDecompress`）+ 36 字节双 FNV-1a64 自校验 `"APG1"` 帧头，支持全量/单租户导出与原子事务级冷恢复；任意单比特篡改返回 `ChecksumMismatch` 且不污染实时状态。

---

## 快速上手

```cp
const std = @import("std");
import {
    ApprovalGateHub,
    PolicyRuleInput,
    ApprovalRequestInput,
    ConsumeGrantInput,
    ApprovalCardOptions,
} from "@cap/agent-approval-gate";

pub fn runExample(alloc: std.mem.Allocator, now_ms: i64): void! {
    let hub = ApprovalGateHub.init(alloc);
    defer hub.deinit();

    // 1. 为租户配置策略规则
    hub.addPolicyRule("acme-prod", PolicyRuleInput {
        rule_id: "prod-db-2of3",
        priority: 800,
        action_kind_pattern: "db.write",
        resource_pattern: "prod/*",
        decision: .RequireApproval,
        risk_tier: .Critical,
        required_approvals: 2,
        allowed_roles: &.{ "dba", "sre", "security" },
        ttl_ms: 1_800_000,
        grant_ttl_ms: 300_000,
        reason: "生产库写操作需 2-of-3 多人 Quorum 签批",
    })?;

    // 2. Agent 提交审批请求
    const sql_payload = "ALTER TABLE orders ADD COLUMN risk_score INT;";
    let sub = hub.submitApproval(alloc, ApprovalRequestInput {
        tenant_id: "acme-prod",
        idempotency_key: "migration-2026-04-orders",
        agent_id: "capcode-agent-1",
        requester_id: "dev_alice",
        action_kind: "db.write",
        resource_target: "prod/orders",
        action_preview: sql_payload,
        payload_bytes: sql_payload,
        justification: "为 Q4 风控新增 risk_score 字段",
        now_ms: now_ms,
    })?;
    defer sub.deinit();

    // 3. 渲染 Markdown 审批卡片推送至 Slack / Telegram / Discord
    const card = hub.renderTicketCardMarkdown(alloc, "acme-prod", sub.ticket_id, ApprovalCardOptions {
        now_ms: now_ms,
    })?;
    defer alloc.free(card);

    // 4. 多人 Quorum 签批（2 / 3 达成即自动签发一次性执行令牌）
    let v1 = hub.approve(alloc, "acme-prod", sub.ticket_id, "dba_bob", "dba", "索引影响已确认", now_ms + 5_000)?;
    defer v1.deinit();

    let v2 = hub.approve(alloc, "acme-prod", sub.ticket_id, "sec_carol", "security", "同意执行", now_ms + 9_000)?;
    defer v2.deinit();

    // 5. 执行高危工具前核销一次性执行令牌（同时校验负载哈希防篡改）
    let receipt = hub.consumeExecutionGrant(alloc, ConsumeGrantInput {
        tenant_id: "acme-prod",
        ticket_id: sub.ticket_id,
        grant_token: v2.grant_token,
        payload_bytes: sql_payload,
        executor_id: "capcode-agent-1",
        now_ms: now_ms + 10_000,
    })?;
    defer receipt.deinit();

    // 6. 导出 RFC 8878 Zstd ("APG1") 归档支持 0B 休眠与无损冷恢复
    const archive = hub.exportArchive(alloc)?;
    defer alloc.free(archive);
}
```

---

## 开源协议

MIT
