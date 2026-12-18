# `@cap/agent-approval-gate`

100% pure-CP, zero-FFI, deterministic `~init()` / `deinit()` RAII multi-tenant AI Agent **human-in-the-loop approval gate, wildcard policy router, multi-approver Quorum sign-off workflow, one-time execution grant verifier, IM Markdown approval card renderer, and RFC 8878 Zstd (`"APG1"`) hibernation archive**.

Built for both **CapCode** (high-risk shell commands, `git push`, file deletion, production database writes) and **CapClaw** (outbound customer emails, wire transfers, high-risk MCP tool calls).

---

## Key Capabilities

1. **Wildcard & Priority Policy Engine (`PolicyRuleInput`, `evaluateAction`, `wildcardMatch`)**
   - Per-tenant policy tables supporting `AutoAllow` (e.g. `git status`, `cap test`), `AutoDeny` (e.g. `rm -rf /*`), and `RequireApproval` (configurable `risk_tier`, `required_approvals` Quorum, `allowed_roles`, ticket `ttl_ms`, and grant `grant_ttl_ms`).
   - Linear-time O(N + M) zero-allocation wildcard glob matching (`*`, `?`) across `action_kind_pattern` and `resource_pattern`.
   - Deterministic precedence: higher numeric `priority` wins; ties break by safety severity (`AutoDeny > RequireApproval > AutoAllow`), then pattern specificity, then insertion order.
2. **Approval Ticket Lifecycle & Multi-Approver Quorum (`ApprovalGateHub`)**
   - Idempotent submission (`idempotency_key`) bound to an FNV-1a64 payload digest (`IdempotencyPayloadConflict` on conflicting reuse).
   - Independent voting (`approve`, `reject`, `castVote`) with built-in guards:
     - `SelfApprovalForbidden` — requesters cannot approve their own actions unless explicitly allowed by policy.
     - `ApproverNotAuthorized` — enforces `allowed_roles`.
     - `DuplicateVote` — blocks ballot stuffing by the same approver.
   - Automatic transition to `Approved` upon reaching Quorum, minting a one-time high-entropy execution token (`apg_grant_<32hex>`).
   - Single-veto safety: any valid `Reject` vote immediately transitions the ticket to `Rejected`.
   - Deterministic timeout sweeping (`expireDueTickets`, `expireTenantDueTickets`) and task cancellation (`cancelTicket`).
3. **One-Time Execution Grant Verification (`consumeExecutionGrant`)**
   - Constant-time token verification (`constantTimeEql`), TTL enforcement (`GrantExpired`), single-use replay defense (`GrantAlreadyConsumed`), and FNV-1a64 payload integrity verification (`PayloadHashMismatch`) preventing post-approval payload tampering.
4. **IM / WebChat Structured Markdown Approval Cards (`renderApprovalCardMarkdown`, `renderTicketCardMarkdown`)**
   - Generates structured Markdown cards for Telegram, Slack, Discord, and WebChat showing risk tier badge, status, action preview, Quorum progress bar, sign-off history, payload digest, expiry countdown, and quick `/approve` / `/reject` hints.
5. **RFC 8878 Zstd `"APG1"` Hibernation Archive & Lossless Cold Restore**
   - 36-byte dual FNV-1a64 self-verifying `"APG1"` frame compressed with `cap:pack` (`zstdCompressWithLevel` / `zstdDecompress`).
   - Allows waiting Agents to hibernate to 0 bytes of live RAM and cold-restore atomically across restarts; single-bit corruption returns `ChecksumMismatch` without mutating live state.

---

## Quick Start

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

    // 1. Configure tenant policy rules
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
        reason: "Production DB writes require 2-of-3 Quorum sign-off",
    })?;

    // 2. Agent submits an approval request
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
        justification: "Add risk_score column for Q4 fraud checks",
        now_ms: now_ms,
    })?;
    defer sub.deinit();

    // 3. Render Markdown approval card for Slack / Telegram / Discord
    const card = hub.renderTicketCardMarkdown(alloc, "acme-prod", sub.ticket_id, ApprovalCardOptions {
        now_ms: now_ms,
    })?;
    defer alloc.free(card);

    // 4. Multi-approver Quorum sign-off (2 of 3)
    let v1 = hub.approve(alloc, "acme-prod", sub.ticket_id, "dba_bob", "dba", "Index impact verified", now_ms + 5_000)?;
    defer v1.deinit();

    let v2 = hub.approve(alloc, "acme-prod", sub.ticket_id, "sec_carol", "security", "Approved", now_ms + 9_000)?;
    defer v2.deinit();

    // 5. Consume one-time execution grant before running the tool
    let receipt = hub.consumeExecutionGrant(alloc, ConsumeGrantInput {
        tenant_id: "acme-prod",
        ticket_id: sub.ticket_id,
        grant_token: v2.grant_token,
        payload_bytes: sql_payload,
        executor_id: "capcode-agent-1",
        now_ms: now_ms + 10_000,
    })?;
    defer receipt.deinit();

    // 6. Export RFC 8878 Zstd ("APG1") archive for 0B Agent hibernation
    const archive = hub.exportArchive(alloc)?;
    defer alloc.free(archive);
}
```

---

## License

MIT
