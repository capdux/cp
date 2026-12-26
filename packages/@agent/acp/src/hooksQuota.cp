// Origin: _ref/orca/src/main/agent-hooks/ & src/main/antigravity/accounts/{agy-quota-group,agy-account-selection}.ts (stablyai/orca MIT, absorbed 2026-12-27)
// Pure Safe Strict-RAII Agent Hooks "Needs You" state machine and
// Multi-Account Quota Group & Auto-Rotation Pool.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

// ============================================================================
// Pure-CP ASCII Helpers (zero-alloc)
// ============================================================================

fn toLowerByte(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn eqSlice(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

fn eqSliceIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (toLowerByte(a[i]) != toLowerByte(b[i])) return false;
        i += 1;
    }
    return true;
}

fn hasPrefixIC(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return eqSliceIgnoreCase(s[0..prefix.len], prefix);
}

fn containsIC(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len + 1;
    while (i < limit) {
        if (eqSliceIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
        i += 1;
    }
    return false;
}

fn trimWs(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        end -= 1;
    }
    return s[start..end];
}

fn replaceOwned(dst: *OwnedStr, src: []const u8): void! {
    dst.clear();
    if (src.len > 0) {
        dst.appendSlice(src)?;
    }
}

// ============================================================================
// 1. Agent Hooks "Needs You" State Machine
// ============================================================================

pub enum AgentHookKind {
    SessionStart,
    PreToolUse,
    PostToolUse,
    PermissionPrompt,
    Notification,
    IdleWaiting,
    TurnComplete,
    SessionExit,
}

pub enum NeedsYouReason {
    None,
    ApprovalRequired,
    QuestionAsked,
    QuotaExhausted,
    TurnFinished,
    ProcessExitedError,
}

pub struct SessionHookEntry {
    pub session_id: OwnedStr,
    pub last_hook: AgentHookKind,
    pub reason: NeedsYouReason,
    pub detail: OwnedStr,
    pub waiting: bool,
    pub acknowledged: bool,
    pub updated_at_ms: i64,
    pub waiting_since_ms: i64,

    pub static fn initEmpty(alloc: std.mem.Allocator): SessionHookEntry {
        return SessionHookEntry{
            session_id: OwnedStr.init(alloc),
            last_hook: .SessionStart,
            reason: .None,
            detail: OwnedStr.init(alloc),
            waiting: false,
            acknowledged: false,
            updated_at_ms: 0,
            waiting_since_ms: 0,
        };
    }

    pub fn deinit(*_) {
        _.session_id.deinit();
        _.detail.deinit();
    }
}

fn isQuotaDetail(detail: []const u8): bool {
    return containsIC(detail, "quota") ||
        containsIC(detail, "rate_limit") ||
        containsIC(detail, "rate limit") ||
        containsIC(detail, "429") ||
        containsIC(detail, "exhausted");
}

fn isQuestionDetail(detail: []const u8): bool {
    return containsIC(detail, "question") ||
        containsIC(detail, "ask_question") ||
        containsIC(detail, "askuserquestion") ||
        containsIC(detail, "elicitation") ||
        containsIC(detail, "input required") ||
        containsIC(detail, "?");
}

fn isApprovalDetail(detail: []const u8): bool {
    return containsIC(detail, "permission") ||
        containsIC(detail, "approval") ||
        containsIC(detail, "approve");
}

fn isCleanExitDetail(detail: []const u8): bool {
    const t = trimWs(detail);
    if (t.len == 0) return true;
    return eqSliceIgnoreCase(t, "0") ||
        eqSliceIgnoreCase(t, "ok") ||
        eqSliceIgnoreCase(t, "clean") ||
        eqSliceIgnoreCase(t, "normal") ||
        eqSliceIgnoreCase(t, "exit=0") ||
        eqSliceIgnoreCase(t, "code=0");
}

pub struct NeedsYouTracker {
    pub alloc: std.mem.Allocator,
    pub sessions: ManagedVec<SessionHookEntry>,

    pub static fn init(alloc: std.mem.Allocator): NeedsYouTracker {
        return NeedsYouTracker{
            alloc: alloc,
            sessions: ManagedVec<SessionHookEntry>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            _.sessions.items[i].deinit();
            i += 1;
        }
        _.sessions.deinit();
    }

    ~init() {
        _.deinit();
    }

    fn findSessionIndex(session_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            if (eqSlice(_.sessions.items[i].session_id.asSlice(), session_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn ingestHook(
        *_,
        session_id: []const u8,
        kind: AgentHookKind,
        detail: []const u8,
        now_ms: i64,
    ): void! {
        let idx: usize = 0;
        if (found := _.findSessionIndex(session_id)) {
            idx = found;
        } else {
            _.sessions.push(SessionHookEntry.initEmpty(_.alloc))?;
            idx = _.sessions.items.len - 1;
            _.sessions.items[idx].session_id.appendSlice(session_id)?;
        }

        let entry = *_.sessions.items[idx];
        entry.last_hook = kind;
        entry.updated_at_ms = now_ms;
        replaceOwned(*entry.detail, detail)?;

        switch (kind) {
            .SessionStart => {
                entry.waiting = false;
                entry.acknowledged = false;
                entry.reason = .None;
                entry.waiting_since_ms = 0;
            },
            .PreToolUse => {
                if (isQuestionDetail(detail)) {
                    entry.waiting = true;
                    entry.acknowledged = false;
                    entry.reason = .QuestionAsked;
                    entry.waiting_since_ms = now_ms;
                } else {
                    entry.waiting = false;
                    entry.acknowledged = false;
                    entry.reason = .None;
                    entry.waiting_since_ms = 0;
                }
            },
            .PostToolUse => {
                if (entry.reason != .ApprovalRequired) {
                    entry.waiting = false;
                    entry.reason = .None;
                    entry.waiting_since_ms = 0;
                }
            },
            .PermissionPrompt => {
                entry.waiting = true;
                entry.acknowledged = false;
                entry.reason = .ApprovalRequired;
                entry.waiting_since_ms = now_ms;
            },
            .Notification => {
                if (isQuotaDetail(detail)) {
                    entry.waiting = true;
                    entry.acknowledged = false;
                    entry.reason = .QuotaExhausted;
                    entry.waiting_since_ms = now_ms;
                } else if (isApprovalDetail(detail)) {
                    entry.waiting = true;
                    entry.acknowledged = false;
                    entry.reason = .ApprovalRequired;
                    entry.waiting_since_ms = now_ms;
                } else if (isQuestionDetail(detail)) {
                    entry.waiting = true;
                    entry.acknowledged = false;
                    entry.reason = .QuestionAsked;
                    entry.waiting_since_ms = now_ms;
                } else if (containsIC(detail, "error") || containsIC(detail, "failed") || containsIC(detail, "crash")) {
                    entry.waiting = true;
                    entry.acknowledged = false;
                    entry.reason = .ProcessExitedError;
                    entry.waiting_since_ms = now_ms;
                }
            },
            .IdleWaiting => {
                entry.waiting = true;
                entry.acknowledged = false;
                entry.waiting_since_ms = now_ms;
                if (isQuotaDetail(detail)) {
                    entry.reason = .QuotaExhausted;
                } else if (isApprovalDetail(detail)) {
                    entry.reason = .ApprovalRequired;
                } else {
                    entry.reason = .QuestionAsked;
                }
            },
            .TurnComplete => {
                entry.waiting = true;
                entry.acknowledged = false;
                entry.waiting_since_ms = now_ms;
                if (isQuotaDetail(detail)) {
                    entry.reason = .QuotaExhausted;
                } else {
                    entry.reason = .TurnFinished;
                }
            },
            .SessionExit => {
                if (isCleanExitDetail(detail)) {
                    entry.waiting = false;
                    entry.reason = .None;
                    entry.waiting_since_ms = 0;
                } else {
                    entry.waiting = true;
                    entry.acknowledged = false;
                    entry.reason = .ProcessExitedError;
                    entry.waiting_since_ms = now_ms;
                }
            },
        }
    }

    pub fn acknowledgeUser(*_, session_id: []const u8): bool {
        if (idx := _.findSessionIndex(session_id)) {
            _.sessions.items[idx].waiting = false;
            _.sessions.items[idx].acknowledged = true;
            _.sessions.items[idx].reason = .None;
            _.sessions.items[idx].waiting_since_ms = 0;
            return true;
        }
        return false;
    }

    pub fn getNeedsYouCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            if (_.sessions.items[i].waiting) count += 1;
            i += 1;
        }
        return count;
    }

    pub fn isSessionWaiting(session_id: []const u8): bool {
        if (idx := _.findSessionIndex(session_id)) {
            return _.sessions.items[idx].waiting;
        }
        return false;
    }

    pub fn getReason(session_id: []const u8): NeedsYouReason {
        if (idx := _.findSessionIndex(session_id)) {
            if (_.sessions.items[idx].waiting) {
                return _.sessions.items[idx].reason;
            }
        }
        return .None;
    }

    pub fn getDetail(session_id: []const u8): []const u8 {
        if (idx := _.findSessionIndex(session_id)) {
            return _.sessions.items[idx].detail.asSlice();
        }
        return "";
    }

    pub fn sessionCount(): usize {
        return _.sessions.items.len;
    }
}

// ============================================================================
// 2. Multi-Account Quota Group & Auto-Rotation Pool
// ============================================================================

/// Maps an Antigravity model ID to its shared quota group (`"gemini"`, `"3p"`, or `"all"`),
/// matching Orca's `agyQuotaGroup`.
pub fn classifyAgyQuotaGroup(model_id: []const u8): []const u8 {
    const trimmed = trimWs(model_id);
    if (trimmed.len == 0) return "all";
    if (hasPrefixIC(trimmed, "tab_")) return "gemini";

    let bare = trimmed;
    if (hasPrefixIC(bare, "google/")) {
        bare = bare[7..];
    } else if (hasPrefixIC(bare, "anthropic/")) {
        bare = bare[10..];
    } else if (hasPrefixIC(bare, "openai/")) {
        bare = bare[7..];
    }

    if (hasPrefixIC(bare, "gemini-") || hasPrefixIC(bare, "gemma-")) {
        return "gemini";
    }
    if (hasPrefixIC(bare, "claude-") || hasPrefixIC(bare, "gpt-")) {
        return "3p";
    }
    if (bare.len >= 2 && (bare[0] == 'o' || bare[0] == 'O') &&
        (bare[1] == '1' || bare[1] == '3' || bare[1] == '4') &&
        (bare.len == 2 || bare[2] == '-'))
    {
        return "3p";
    }
    return "all";
}

pub struct AccountQuotaEntry {
    pub account_id: OwnedStr,
    pub provider: OwnedStr,
    pub quota_group: OwnedStr,
    pub remaining_pct: u8,
    pub resets_at_ms: i64,
    pub rate_limited: bool,
    pub active_sessions: u32,
    pub priority: u8,
    pub disabled: bool,

    pub static fn initEmpty(alloc: std.mem.Allocator): AccountQuotaEntry {
        return AccountQuotaEntry{
            account_id: OwnedStr.init(alloc),
            provider: OwnedStr.init(alloc),
            quota_group: OwnedStr.init(alloc),
            remaining_pct: 100,
            resets_at_ms: 0,
            rate_limited: false,
            active_sessions: 0,
            priority: 0,
            disabled: false,
        };
    }

    pub fn deinit(*_) {
        _.account_id.deinit();
        _.provider.deinit();
        _.quota_group.deinit();
    }

    pub fn isEligible(): bool {
        return !_.disabled && !_.rate_limited && _.remaining_pct > 0;
    }
}

fn quotaGroupMatches(entry_group: []const u8, req_group: []const u8): bool {
    if (eqSliceIgnoreCase(entry_group, req_group)) return true;
    if (eqSliceIgnoreCase(entry_group, "all") || eqSliceIgnoreCase(req_group, "all")) return true;
    return false;
}

pub struct AccountQuotaPool {
    pub alloc: std.mem.Allocator,
    pub accounts: ManagedVec<AccountQuotaEntry>,

    pub static fn init(alloc: std.mem.Allocator): AccountQuotaPool {
        return AccountQuotaPool{
            alloc: alloc,
            accounts: ManagedVec<AccountQuotaEntry>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.accounts.items.len) {
            _.accounts.items[i].deinit();
            i += 1;
        }
        _.accounts.deinit();
    }

    ~init() {
        _.deinit();
    }

    fn findAccountIndex(account_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.accounts.items.len) {
            if (eqSlice(_.accounts.items[i].account_id.asSlice(), account_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn registerAccount(
        *_,
        account_id: []const u8,
        provider: []const u8,
        quota_group: []const u8,
        remaining_pct: u8,
        priority: u8,
    ): void! {
        const clamped_pct: u8 = if (remaining_pct > 100) 100 else remaining_pct;
        let idx: usize = 0;
        if (found := _.findAccountIndex(account_id)) {
            idx = found;
        } else {
            _.accounts.push(AccountQuotaEntry.initEmpty(_.alloc))?;
            idx = _.accounts.items.len - 1;
            _.accounts.items[idx].account_id.appendSlice(account_id)?;
        }

        let entry = *_.accounts.items[idx];
        replaceOwned(*entry.provider, provider)?;
        replaceOwned(*entry.quota_group, quota_group)?;
        entry.remaining_pct = clamped_pct;
        entry.priority = priority;
        entry.disabled = false;
        if (clamped_pct == 0) {
            entry.rate_limited = true;
        } else {
            entry.rate_limited = false;
            entry.resets_at_ms = 0;
        }
    }

    pub fn setDisabled(*_, account_id: []const u8, disabled: bool): bool {
        if (idx := _.findAccountIndex(account_id)) {
            _.accounts.items[idx].disabled = disabled;
            return true;
        }
        return false;
    }

    pub fn setActiveSessions(*_, account_id: []const u8, count: u32): bool {
        if (idx := _.findAccountIndex(account_id)) {
            _.accounts.items[idx].active_sessions = count;
            return true;
        }
        return false;
    }

    pub fn incrementActiveSessions(*_, account_id: []const u8): bool {
        if (idx := _.findAccountIndex(account_id)) {
            _.accounts.items[idx].active_sessions +|= 1;
            return true;
        }
        return false;
    }

    pub fn decrementActiveSessions(*_, account_id: []const u8): bool {
        if (idx := _.findAccountIndex(account_id)) {
            _.accounts.items[idx].active_sessions -|= 1;
            return true;
        }
        return false;
    }

    pub fn reportRateLimit(*_, account_id: []const u8, resets_at_ms: i64, now_ms: i64): bool {
        if (idx := _.findAccountIndex(account_id)) {
            let entry = *_.accounts.items[idx];
            if (resets_at_ms > 0 && now_ms >= resets_at_ms) {
                entry.rate_limited = false;
                entry.resets_at_ms = 0;
                if (entry.remaining_pct == 0) entry.remaining_pct = 100;
            } else {
                entry.rate_limited = true;
                entry.remaining_pct = 0;
                entry.resets_at_ms = resets_at_ms;
            }
            return true;
        }
        return false;
    }

    pub fn reportQuotaPct(*_, account_id: []const u8, remaining_pct: u8): bool {
        if (idx := _.findAccountIndex(account_id)) {
            const clamped: u8 = if (remaining_pct > 100) 100 else remaining_pct;
            let entry = *_.accounts.items[idx];
            entry.remaining_pct = clamped;
            if (clamped == 0) {
                entry.rate_limited = true;
            } else {
                entry.rate_limited = false;
                entry.resets_at_ms = 0;
            }
            return true;
        }
        return false;
    }

    pub fn refreshExpiredLimits(*_, now_ms: i64): usize {
        let recovered: usize = 0;
        let i: usize = 0;
        while (i < _.accounts.items.len) {
            let entry = *_.accounts.items[i];
            if (entry.rate_limited && entry.resets_at_ms > 0 && now_ms >= entry.resets_at_ms) {
                entry.rate_limited = false;
                entry.resets_at_ms = 0;
                if (entry.remaining_pct == 0) {
                    entry.remaining_pct = 100;
                }
                recovered += 1;
            }
            i += 1;
        }
        return recovered;
    }

    /// Selects the best healthy account for `(provider, quota_group)` at `now_ms`.
    /// 1. Automatically refreshes expired cooldown limits (`now_ms >= resets_at_ms`).
    /// 2. Preserves sticky affinity if `preferred_id` is healthy and matches.
    /// 3. Otherwise picks the non-limited account with highest `remaining_pct`,
    ///    then lowest `active_sessions`, then highest `priority`.
    pub fn selectBestAccount(
        *_,
        provider: []const u8,
        quota_group: []const u8,
        preferred_id: ([]const u8)?,
        now_ms: i64,
    ): ([]const u8)? {
        * = _.refreshExpiredLimits(now_ms);

        // Sticky affinity check
        if (pref := preferred_id) {
            if (pref.len > 0) {
                if (pidx := _.findAccountIndex(pref)) {
                    const pe = _.accounts.items[pidx];
                    if (pe.isEligible() &&
                        eqSliceIgnoreCase(pe.provider.asSlice(), provider) &&
                        quotaGroupMatches(pe.quota_group.asSlice(), quota_group))
                    {
                        return _.accounts.items[pidx].account_id.asSlice();
                    }
                }
            }
        }

        // Best candidate scan
        let best_idx: usize? = null;
        let i: usize = 0;
        while (i < _.accounts.items.len) {
            const cand = _.accounts.items[i];
            if (cand.isEligible() &&
                eqSliceIgnoreCase(cand.provider.asSlice(), provider) &&
                quotaGroupMatches(cand.quota_group.asSlice(), quota_group))
            {
                if (bidx := best_idx) {
                    const cur = _.accounts.items[bidx];
                    let better = false;
                    if (cand.remaining_pct > cur.remaining_pct) {
                        better = true;
                    } else if (cand.remaining_pct == cur.remaining_pct) {
                        if (cand.active_sessions < cur.active_sessions) {
                            better = true;
                        } else if (cand.active_sessions == cur.active_sessions && cand.priority > cur.priority) {
                            better = true;
                        }
                    }
                    if (better) {
                        best_idx = i;
                    }
                } else {
                    best_idx = i;
                }
            }
            i += 1;
        }

        if (bidx := best_idx) {
            return _.accounts.items[bidx].account_id.asSlice();
        }
        return null;
    }

    pub fn earliestResetMs(provider: []const u8, quota_group: []const u8): i64? {
        let earliest: i64? = null;
        let i: usize = 0;
        while (i < _.accounts.items.len) {
            const entry = _.accounts.items[i];
            if (!entry.disabled &&
                entry.rate_limited &&
                entry.resets_at_ms > 0 &&
                eqSliceIgnoreCase(entry.provider.asSlice(), provider) &&
                quotaGroupMatches(entry.quota_group.asSlice(), quota_group))
            {
                if (cur := earliest) {
                    if (entry.resets_at_ms < cur) {
                        earliest = entry.resets_at_ms;
                    }
                } else {
                    earliest = entry.resets_at_ms;
                }
            }
            i += 1;
        }
        return earliest;
    }

    pub fn accountCount(): usize {
        return _.accounts.items.len;
    }

    pub fn healthyAccountCount(provider: []const u8, quota_group: []const u8, now_ms: i64): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.accounts.items.len) {
            const entry = _.accounts.items[i];
            const recovered_now = entry.rate_limited && entry.resets_at_ms > 0 && now_ms >= entry.resets_at_ms;
            const healthy = !entry.disabled && (recovered_now || (!entry.rate_limited && entry.remaining_pct > 0));
            if (healthy &&
                eqSliceIgnoreCase(entry.provider.asSlice(), provider) &&
                quotaGroupMatches(entry.quota_group.asSlice(), quota_group))
            {
                count += 1;
            }
            i += 1;
        }
        return count;
    }
}
