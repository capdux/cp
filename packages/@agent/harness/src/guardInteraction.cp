// @agent/harness — Pre-Tool Zero-Trust Guard Pipeline & Structured HITL Interaction Broker
// 100% Pure-CP Zero-FFI Strict-RAII (`~init()` / `deinit()`), zero `unsafe` blocks.

const std = @import("std");
import { OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";

const GUARD_FNV_OFFSET: u64 = 14695981039346656037;
const GUARD_FNV_PRIME: u64 = 1099511628211;
const DEFAULT_TOKEN_SALT: u64 = 0x517cc1b727220a95;

pub err GuardInteractionError {
    OutOfMemory,
    EmptyRuleId,
    EmptySessionId,
    EmptyToolName,
    DuplicateRule,
    RuleNotFound,
    EmptyTenantId,
    EmptyRunId,
    EmptyTicketId,
    EmptyPrompt,
    TicketNotFound,
    InvalidToken,
    TicketNotPending,
    TicketExpired,
    InvalidExpiry,
}

// ============================================================================
// 1. Pre-Tool Zero-Trust Guard Types
// ============================================================================

pub enum ToolRiskLevel: u8 {
    Low = 0,
    Medium = 1,
    High = 2,
    Critical = 3,

    pub static fn fromU8(v: u8): ToolRiskLevel? {
        return switch (v) { 0 => .Low, 1 => .Medium, 2 => .High, 3 => .Critical, else => null };
    }

    pub fn rank(): u8 {
        return switch (_) { .Low => 0, .Medium => 1, .High => 2, .Critical => 3 };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) { .Low => "low", .Medium => "medium", .High => "high", .Critical => "critical" };
    }
}

pub enum GuardAction: u8 {
    Allow = 0,
    Deny = 1,
    AskHuman = 2,

    pub static fn fromU8(v: u8): GuardAction? {
        return switch (v) { 0 => .Allow, 1 => .Deny, 2 => .AskHuman, else => null };
    }

    pub fn severityRank(): u8 {
        return switch (_) { .Allow => 0, .AskHuman => 1, .Deny => 2 };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) { .Allow => "allow", .Deny => "deny", .AskHuman => "ask_human" };
    }
}

pub struct GuardRule {
    pub rule_id: []const u8 = "",
    pub tool_pattern: []const u8 = "*",
    pub arg_substring: []const u8 = "",
    pub min_risk: ToolRiskLevel = .Low,
    pub action: GuardAction = .AskHuman,
    pub priority: i32 = 0,
    pub reason: []const u8 = "",
}

pub struct GuardEvaluation {
    pub action: GuardAction = .Allow,
    pub matched_rule_id: []const u8 = "",
    pub reason: []const u8 = "",
    pub from_cache: bool = false,
}

struct StoredGuardRule {
    rule_id: OwnedStr,
    tool_pattern: OwnedStr,
    arg_substring: OwnedStr,
    min_risk: ToolRiskLevel,
    action: GuardAction,
    priority: i32,
    reason: OwnedStr,

    fn deinit(*_) {
        _.rule_id.deinit();
        _.tool_pattern.deinit();
        _.arg_substring.deinit();
        _.reason.deinit();
    }

    fn toView(): GuardRule {
        return GuardRule {
            rule_id: _.rule_id.asSlice(),
            tool_pattern: _.tool_pattern.asSlice(),
            arg_substring: _.arg_substring.asSlice(),
            min_risk: _.min_risk,
            action: _.action,
            priority: _.priority,
            reason: _.reason.asSlice(),
        };
    }
}

struct StoredSessionApproval {
    session_id: OwnedStr,
    tool_name: OwnedStr,
    scope_key: OwnedStr,

    fn deinit(*_) {
        _.session_id.deinit();
        _.tool_name.deinit();
        _.scope_key.deinit();
    }
}

// ============================================================================
// 2. Internal Pattern, Hash & Safe String Helpers
// ============================================================================

fn dupGuardStr(alloc: std.mem.Allocator, src: []const u8): OwnedStr! {
    return OwnedStr.fromSlice(alloc, src) catch return GuardInteractionError.OutOfMemory;
}

fn replaceGuardStr(dst: *OwnedStr, src: []const u8): void! {
    if (src.len > dst.capacity()) {
        dst.reserve(src.len - dst.length()) catch return GuardInteractionError.OutOfMemory;
    }
    dst.clearRetainingCapacity();
    if (src.len > 0) {
        dst.appendSlice(src) catch return GuardInteractionError.OutOfMemory;
    }
}

fn hashUpdateBytes(seed: u64, data: []const u8): u64 {
    let h: u64 = seed;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= data[i] as u64;
        h = h *% GUARD_FNV_PRIME;
    }
    return h;
}

fn hashUpdateU64(seed: u64, val: u64): u64 {
    let buf: [8]u8 = [0; 8];
    let shift: u6 = 0;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        buf[i] = ((val >> shift) & 0xFF) as u8;
        if (i < 7) shift += 8;
    }
    return hashUpdateBytes(seed, buf[0..]);
}

fn constantTimeEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

fn matchToolPattern(pattern: []const u8, tool_name: []const u8): bool {
    if (pattern.len == 0 || std.mem.eql(u8, pattern, "*")) return true;
    if (star_idx := std.mem.indexOfScalar(u8, pattern, '*')) {
        const prefix = pattern[0..star_idx];
        const suffix = pattern[star_idx + 1 .. pattern.len];
        if (tool_name.len < prefix.len + suffix.len) return false;
        if (prefix.len > 0 && !std.mem.startsWith(u8, tool_name, prefix)) return false;
        if (suffix.len > 0 && !std.mem.endsWith(u8, tool_name, suffix)) return false;
        return true;
    }
    return std.mem.eql(u8, pattern, tool_name);
}

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn approvalScopeMatches(scope_key: []const u8, args_summary: []const u8): bool {
    if (scope_key.len == 0 || std.mem.eql(u8, scope_key, "*")) return true;
    return std.mem.eql(u8, args_summary, scope_key) || containsSubstr(args_summary, scope_key);
}

// ============================================================================
// 3. ToolGuardPipeline — Pre-Tool Zero-Trust Rule & Approval Cache Engine
// ============================================================================

pub struct ToolGuardPipeline {
    alloc: std.mem.Allocator,
    rules: ManagedVec<StoredGuardRule>,
    approvals: ManagedVec<StoredSessionApproval>,
    high_risk_default: GuardAction = .AskHuman,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): ToolGuardPipeline {
        return ToolGuardPipeline {
            alloc: alloc,
            rules: ManagedVec<StoredGuardRule>.init(alloc),
            approvals: ManagedVec<StoredSessionApproval>.init(alloc),
            high_risk_default: .AskHuman,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let ri: usize = 0;
            while (ri < _.rules.items.len) : (ri += 1) { _.rules.items[ri].deinit(); }
            _.rules.deinit();
            let ai: usize = 0;
            while (ai < _.approvals.items.len) : (ai += 1) { _.approvals.items[ai].deinit(); }
            _.approvals.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn setHighRiskDefault(*_, action: GuardAction) { _.high_risk_default = action; }
    pub fn ruleCount(): usize { return _.rules.items.len; }
    pub fn approvalCount(): usize { return _.approvals.items.len; }

    pub fn getRule(rule_id: []const u8): GuardRule? {
        let i: usize = 0;
        while (i < _.rules.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.rules.items[i].rule_id.asSlice(), rule_id)) {
                return _.rules.items[i].toView();
            }
        }
        return null;
    }

    /// Registers a zero-trust guard rule. Higher `priority` wins; ties break fail-closed (`Deny > AskHuman > Allow`).
    pub fn addRule(*_, rule: GuardRule): void! {
        if (rule.rule_id.len == 0) return GuardInteractionError.EmptyRuleId;
        let i: usize = 0;
        while (i < _.rules.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.rules.items[i].rule_id.asSlice(), rule.rule_id)) {
                return GuardInteractionError.DuplicateRule;
            }
        }

        const pattern_src = if (rule.tool_pattern.len > 0) rule.tool_pattern else "*";
        let owned_id = dupGuardStr(_.alloc, rule.rule_id)?;
        errdefer owned_id.deinit();
        let owned_pattern = dupGuardStr(_.alloc, pattern_src)?;
        errdefer owned_pattern.deinit();
        let owned_arg = dupGuardStr(_.alloc, rule.arg_substring)?;
        errdefer owned_arg.deinit();
        let owned_reason = dupGuardStr(_.alloc, rule.reason)?;
        errdefer owned_reason.deinit();

        _.rules.push(StoredGuardRule {
            rule_id: owned_id,
            tool_pattern: owned_pattern,
            arg_substring: owned_arg,
            min_risk: rule.min_risk,
            action: rule.action,
            priority: rule.priority,
            reason: owned_reason,
        }) catch return GuardInteractionError.OutOfMemory;
    }

    pub fn removeRule(*_, rule_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.rules.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.rules.items[i].rule_id.asSlice(), rule_id)) {
                _.rules.items[i].deinit();
                * = _.rules.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    /// Caches a session-scoped human approval so subsequent `AskHuman` matches pass without re-prompting.
    /// Explicit `Deny` rules can never be bypassed by cached approvals.
    pub fn grantSessionApproval(*_, session_id: []const u8, tool_name: []const u8, scope_key: []const u8): void! {
        if (session_id.len == 0) return GuardInteractionError.EmptySessionId;
        if (tool_name.len == 0) return GuardInteractionError.EmptyToolName;
        let i: usize = 0;
        while (i < _.approvals.items.len) : (i += 1) {
            const item = &_.approvals.items[i];
            if (std.mem.eql(u8, item.session_id.asSlice(), session_id) &&
                std.mem.eql(u8, item.tool_name.asSlice(), tool_name) &&
                std.mem.eql(u8, item.scope_key.asSlice(), scope_key))
            {
                return;
            }
        }

        let owned_session = dupGuardStr(_.alloc, session_id)?;
        errdefer owned_session.deinit();
        let owned_tool = dupGuardStr(_.alloc, tool_name)?;
        errdefer owned_tool.deinit();
        let owned_scope = dupGuardStr(_.alloc, scope_key)?;
        errdefer owned_scope.deinit();

        _.approvals.push(StoredSessionApproval {
            session_id: owned_session,
            tool_name: owned_tool,
            scope_key: owned_scope,
        }) catch return GuardInteractionError.OutOfMemory;
    }

    pub fn hasSessionApproval(session_id: []const u8, tool_name: []const u8, args_summary: []const u8): bool {
        if (session_id.len == 0 || tool_name.len == 0) return false;
        let i: usize = 0;
        while (i < _.approvals.items.len) : (i += 1) {
            const item = &_.approvals.items[i];
            if (std.mem.eql(u8, item.session_id.asSlice(), session_id) &&
                matchToolPattern(item.tool_name.asSlice(), tool_name) &&
                approvalScopeMatches(item.scope_key.asSlice(), args_summary))
            {
                return true;
            }
        }
        return false;
    }

    /// Revokes all cached approvals for `session_id` and returns the removed count.
    pub fn revokeSessionApprovals(*_, session_id: []const u8): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.approvals.items.len) {
            if (std.mem.eql(u8, _.approvals.items[i].session_id.asSlice(), session_id)) {
                _.approvals.items[i].deinit();
                * = _.approvals.orderedRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    /// Evaluates a proposed tool call against priority-ordered guard rules and session approval cache.
    pub fn evaluate(
        session_id: []const u8,
        tool_name: []const u8,
        args_summary: []const u8,
        risk: ToolRiskLevel,
    ): GuardEvaluation {
        let best_idx: usize? = null;
        let i: usize = 0;
        while (i < _.rules.items.len) : (i += 1) {
            const r = &_.rules.items[i];
            if (risk.rank() >= r.min_risk.rank() &&
                matchToolPattern(r.tool_pattern.asSlice(), tool_name) &&
                containsSubstr(args_summary, r.arg_substring.asSlice()))
            {
                if (cur := best_idx) {
                    const prev = &_.rules.items[cur];
                    if (r.priority > prev.priority ||
                        (r.priority == prev.priority && r.action.severityRank() > prev.action.severityRank()))
                    {
                        best_idx = i;
                    }
                } else {
                    best_idx = i;
                }
            }
        }

        if (idx := best_idx) {
            const matched = &_.rules.items[idx];
            if (matched.action == .AskHuman && _.hasSessionApproval(session_id, tool_name, args_summary)) {
                return GuardEvaluation {
                    action: .Allow,
                    matched_rule_id: matched.rule_id.asSlice(),
                    reason: matched.reason.asSlice(),
                    from_cache: true,
                };
            }
            return GuardEvaluation {
                action: matched.action,
                matched_rule_id: matched.rule_id.asSlice(),
                reason: matched.reason.asSlice(),
                from_cache: false,
            };
        }

        if (risk.rank() >= ToolRiskLevel.High.rank()) {
            if (_.high_risk_default == .AskHuman && _.hasSessionApproval(session_id, tool_name, args_summary)) {
                return GuardEvaluation { action: .Allow, matched_rule_id: "", reason: "approved by session cache", from_cache: true };
            }
            return GuardEvaluation { action: _.high_risk_default, matched_rule_id: "", reason: "default high-risk policy", from_cache: false };
        }
        return GuardEvaluation { action: .Allow, matched_rule_id: "", reason: "default allow", from_cache: false };
    }
}

// ============================================================================
// 4. Structured HITL Interaction & Takeover Manager (`InteractionBroker`)
// ============================================================================

pub enum InteractionKind: u8 {
    AskUser = 0,
    ApprovalPrompt = 1,
    BrowserTakeover = 2,
    SecretInput = 3,

    pub static fn fromU8(v: u8): InteractionKind? {
        return switch (v) { 0 => .AskUser, 1 => .ApprovalPrompt, 2 => .BrowserTakeover, 3 => .SecretInput, else => null };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) { .AskUser => "ask_user", .ApprovalPrompt => "approval_prompt", .BrowserTakeover => "browser_takeover", .SecretInput => "secret_input" };
    }
}

pub enum InteractionStatus: u8 {
    Pending = 0,
    Resolved = 1,
    Denied = 2,
    TimedOut = 3,
    Cancelled = 4,

    pub static fn fromU8(v: u8): InteractionStatus? {
        return switch (v) { 0 => .Pending, 1 => .Resolved, 2 => .Denied, 3 => .TimedOut, 4 => .Cancelled, else => null };
    }

    pub fn isTerminal(): bool {
        return switch (_) { .Pending => false, else => true };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) { .Pending => "pending", .Resolved => "resolved", .Denied => "denied", .TimedOut => "timed_out", .Cancelled => "cancelled" };
    }
}

pub struct InteractionRequest {
    pub ticket_id: []const u8 = "",
    pub tenant_id: []const u8 = "",
    pub run_id: []const u8 = "",
    pub kind: InteractionKind = .AskUser,
    pub prompt: []const u8 = "",
    pub continuation_token: []const u8 = "",
    pub created_at_ms: i64 = 0,
    pub expires_at_ms: i64 = 0,
    pub status: InteractionStatus = .Pending,
    pub response: []const u8 = "",
}

struct StoredInteractionRequest {
    ticket_id: OwnedStr,
    tenant_id: OwnedStr,
    run_id: OwnedStr,
    kind: InteractionKind,
    prompt: OwnedStr,
    continuation_token: OwnedStr,
    created_at_ms: i64,
    expires_at_ms: i64,
    status: InteractionStatus,
    response: OwnedStr,

    fn deinit(*_) {
        _.ticket_id.deinit();
        _.tenant_id.deinit();
        _.run_id.deinit();
        _.prompt.deinit();
        _.continuation_token.deinit();
        _.response.deinit();
    }

    fn toView(): InteractionRequest {
        return InteractionRequest {
            ticket_id: _.ticket_id.asSlice(),
            tenant_id: _.tenant_id.asSlice(),
            run_id: _.run_id.asSlice(),
            kind: _.kind,
            prompt: _.prompt.asSlice(),
            continuation_token: _.continuation_token.asSlice(),
            created_at_ms: _.created_at_ms,
            expires_at_ms: _.expires_at_ms,
            status: _.status,
            response: _.response.asSlice(),
        };
    }
}

pub struct InteractionBroker {
    alloc: std.mem.Allocator,
    tickets: ManagedVec<StoredInteractionRequest>,
    ticket_index: ManagedStringMap<usize>,
    next_seq: u64 = 1,
    token_salt: u64 = DEFAULT_TOKEN_SALT,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): InteractionBroker {
        return InteractionBroker.initWithSalt(alloc, DEFAULT_TOKEN_SALT);
    }

    pub static fn initWithSalt(alloc: std.mem.Allocator, salt: u64): InteractionBroker {
        return InteractionBroker {
            alloc: alloc,
            tickets: ManagedVec<StoredInteractionRequest>.init(alloc),
            ticket_index: ManagedStringMap<usize>.init(alloc),
            next_seq: 1,
            token_salt: salt,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.ticket_index.deinit();
            let i: usize = 0;
            while (i < _.tickets.items.len) : (i += 1) { _.tickets.items[i].deinit(); }
            _.tickets.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn totalTicketCount(): usize { return _.tickets.items.len; }

    pub fn getTicket(ticket_id: []const u8): InteractionRequest? {
        if (idx := _.ticket_index.get(ticket_id)) {
            return _.tickets.items[idx].toView();
        }
        return null;
    }

    /// Creates a tracked HITL ticket with unique `ticket_id` and deterministic `continuation_token`.
    pub fn createTicket(
        *_,
        tenant_id: []const u8,
        run_id: []const u8,
        kind: InteractionKind,
        prompt: []const u8,
        now_ms: i64,
        ttl_ms: i64,
    ): InteractionRequest! {
        if (tenant_id.len == 0) return GuardInteractionError.EmptyTenantId;
        if (run_id.len == 0) return GuardInteractionError.EmptyRunId;
        if (prompt.len == 0) return GuardInteractionError.EmptyPrompt;
        if (ttl_ms < 0) return GuardInteractionError.InvalidExpiry;

        const seq = _.next_seq;
        const expires_at_ms: i64 = if (ttl_ms > 0) (now_ms +| ttl_ms) else 0;

        let id_buf: [40]u8 = [0; 40];
        const id_slice = std.fmt.bufPrint(id_buf[0..], "hitl-{d}", .{seq}) catch return GuardInteractionError.OutOfMemory;

        let h1 = hashUpdateU64(GUARD_FNV_OFFSET, _.token_salt);
        h1 = hashUpdateU64(h1, seq);
        h1 = hashUpdateBytes(h1, tenant_id);
        h1 = hashUpdateBytes(h1, "|");
        h1 = hashUpdateBytes(h1, run_id);
        h1 = hashUpdateBytes(h1, "|");
        h1 = hashUpdateBytes(h1, kind.asLabel());

        let h2 = hashUpdateU64(GUARD_FNV_OFFSET ^ 0x9e3779b97f4a7c15, _.token_salt);
        h2 = hashUpdateU64(h2, now_ms as u64);
        h2 = hashUpdateU64(h2, expires_at_ms as u64);
        h2 = hashUpdateBytes(h2, prompt);
        h2 = hashUpdateU64(h2, h1);

        let tok_buf: [64]u8 = [0; 64];
        const tok_slice = std.fmt.bufPrint(tok_buf[0..], "ctok-{x:0>16}-{x:0>16}", .{h1, h2}) catch return GuardInteractionError.OutOfMemory;

        let owned_id = dupGuardStr(_.alloc, id_slice)?;
        errdefer owned_id.deinit();
        let owned_tenant = dupGuardStr(_.alloc, tenant_id)?;
        errdefer owned_tenant.deinit();
        let owned_run = dupGuardStr(_.alloc, run_id)?;
        errdefer owned_run.deinit();
        let owned_prompt = dupGuardStr(_.alloc, prompt)?;
        errdefer owned_prompt.deinit();
        let owned_tok = dupGuardStr(_.alloc, tok_slice)?;
        errdefer owned_tok.deinit();
        let owned_resp = OwnedStr.init(_.alloc);
        errdefer owned_resp.deinit();

        const idx = _.tickets.items.len;
        _.tickets.push(StoredInteractionRequest {
            ticket_id: owned_id,
            tenant_id: owned_tenant,
            run_id: owned_run,
            kind: kind,
            prompt: owned_prompt,
            continuation_token: owned_tok,
            created_at_ms: now_ms,
            expires_at_ms: expires_at_ms,
            status: .Pending,
            response: owned_resp,
        }) catch return GuardInteractionError.OutOfMemory;

        _.ticket_index.put(id_slice, idx) catch {
            if (popped := _.tickets.pop()) {
                let p = popped;
                p.deinit();
            }
            return GuardInteractionError.OutOfMemory;
        };

        _.next_seq += 1;
        return _.tickets.items[idx].toView();
    }

    /// Resolves a pending ticket after verifying `continuation_token` and expiration against `now_ms`.
    pub fn resolveTicket(
        *_,
        ticket_id: []const u8,
        continuation_token: []const u8,
        approved: bool,
        response: []const u8,
        now_ms: i64,
    ): InteractionRequest! {
        if (ticket_id.len == 0) return GuardInteractionError.EmptyTicketId;
        const idx = _.ticket_index.get(ticket_id) orelse return GuardInteractionError.TicketNotFound;
        let item = &_.tickets.items[idx];

        if (item.status != .Pending) return GuardInteractionError.TicketNotPending;
        if (!constantTimeEql(item.continuation_token.asSlice(), continuation_token)) return GuardInteractionError.InvalidToken;
        if (item.expires_at_ms > 0 && now_ms >= item.expires_at_ms) {
            item.status = .TimedOut;
            return GuardInteractionError.TicketExpired;
        }

        replaceGuardStr(&item.response, response)?;
        item.status = if (approved) .Resolved else .Denied;
        return item.toView();
    }

    pub fn cancelTicket(*_, ticket_id: []const u8): void! {
        const idx = _.ticket_index.get(ticket_id) orelse return GuardInteractionError.TicketNotFound;
        let item = &_.tickets.items[idx];
        if (item.status != .Pending) return GuardInteractionError.TicketNotPending;
        item.status = .Cancelled;
    }

    /// Sweeps all expired `Pending` tickets to `TimedOut` and returns the count transitioned.
    pub fn sweepExpired(*_, now_ms: i64): usize {
        let swept: usize = 0;
        let i: usize = 0;
        while (i < _.tickets.items.len) : (i += 1) {
            let item = &_.tickets.items[i];
            if (item.status == .Pending && item.expires_at_ms > 0 && now_ms >= item.expires_at_ms) {
                item.status = .TimedOut;
                swept += 1;
            }
        }
        return swept;
    }

    pub fn pendingCountForRun(tenant_id: []const u8, run_id: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.tickets.items.len) : (i += 1) {
            const item = &_.tickets.items[i];
            if (item.status == .Pending &&
                std.mem.eql(u8, item.tenant_id.asSlice(), tenant_id) &&
                std.mem.eql(u8, item.run_id.asSlice(), run_id))
            {
                count += 1;
            }
        }
        return count;
    }
}
