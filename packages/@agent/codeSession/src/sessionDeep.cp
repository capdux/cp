// Origin: /data/dev/capcode/src/opencode/core/sessionDeep.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// @agent/codeSession/sessionDeep — Pure LLM session semantics extension for @agent/codeSession.
// Provides 6-bucket ContextUsageCalculator, SessionCompactor, event-sourced SessionProjector + revert,
// SessionAssetStore, SessionSearchIndex, SessionExecutionRestart, and SubagentReportAggregator.
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero manual heap allocations).

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

pub const PRUNED_PLACEHOLDER: []const u8 = "[pruned]";
pub const DEFAULT_CONTEXT_WINDOW: u64 = 128000;
pub const DEFAULT_RESERVED_OUTPUT: u64 = 8192;
pub const DEFAULT_COMPACTION_THRESHOLD_BPS: u32 = 8500;
pub const DEFAULT_PROTECTED_TOOL_TOKENS: u64 = 4000;
pub const DEFAULT_MAX_RESTART_ATTEMPTS: u32 = 10;
pub const DEFAULT_SESSION_ASSET_QUOTA_BYTES: usize = 16 * 1024 * 1024;
pub const DEFAULT_GLOBAL_ASSET_QUOTA_BYTES: usize = 256 * 1024 * 1024;
pub const SEARCH_SNIPPET_CONTEXT: usize = 120;
pub const SEARCH_MAX_MATCHES_PER_SESSION: usize = 3;

pub err SessionDeepError {
    OutOfMemory,
    InvalidArgument,
    NotFound,
    QuotaExceeded,
    AlreadyExists,
    InvalidState,
    MaxAttemptsExhausted,
}

fn fnv1aContentHash(content: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < content.len) : (i += 1) {
        h ^= content[i] as u64;
        h = h *% 1099511628211;
    }
    return h;
}

fn copyBuf(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    if (n > 0) @memcpy(dst[0..n], src[0..n]);
    return n;
}

fn asciiLower(c: u8): u8 {
    return if (c >= 'A' && c <= 'Z') (c + 32) else c;
}

/// Deterministic rough token estimator (4 bytes/token ceiling) when explicit counts are absent.
pub fn estimateTokenCount(byte_len: usize): u64 {
    return if (byte_len == 0) 0 else (((byte_len as u64) + 3) / 4);
}

fn indexOfIgnoreCase(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        let j: usize = 0;
        let matched = true;
        while (j < needle.len) : (j += 1) {
            if (asciiLower(haystack[i + j]) != asciiLower(needle[j])) {
                matched = false;
                break;
            }
        }
        if (matched) return i;
    }
    return null;
}

pub enum TurnRole { System, User, Assistant, Tool, CompactionSummary }

pub fn turnRoleName(role: TurnRole): []const u8 {
    return match (role) {
        TurnRole.System => "system",
        TurnRole.User => "user",
        TurnRole.Assistant => "assistant",
        TurnRole.Tool => "tool",
        TurnRole.CompactionSummary => "compaction",
    };
}

// ============================================================================
// 1. ContextUsageCalculator (6-bucket token accounting)
// ============================================================================

pub enum TokenBucket { System, User, Assistant, Tool, Cached, Reasoning }

pub struct ContextWindowBudget {
    pub context_window: u64 = DEFAULT_CONTEXT_WINDOW,
    pub reserved_output: u64 = DEFAULT_RESERVED_OUTPUT,
    pub compaction_threshold_bps: u32 = DEFAULT_COMPACTION_THRESHOLD_BPS,
    pub overflow_threshold_bps: u32 = 10000,
}

pub struct ContextUsageReport {
    pub system_tokens: u64 = 0,
    pub user_tokens: u64 = 0,
    pub assistant_tokens: u64 = 0,
    pub tool_tokens: u64 = 0,
    pub cached_tokens: u64 = 0,
    pub reasoning_tokens: u64 = 0,
    pub total_tokens: u64 = 0,
    pub uncached_tokens: u64 = 0,
    pub usable_limit: u64 = 0,
    pub remaining_tokens: u64 = 0,
    pub utilization_bps: u32 = 0,
    pub needs_compaction: bool = false,
    pub is_overflow: bool = false,
}

/// Exact per-bucket token accounting, utilization in basis points (0..10000),
/// and overflow / compaction trigger evaluation.
pub struct ContextUsageCalculator {
    budget: ContextWindowBudget = ContextWindowBudget {},
    system_tokens: u64 = 0,
    user_tokens: u64 = 0,
    assistant_tokens: u64 = 0,
    tool_tokens: u64 = 0,
    cached_tokens: u64 = 0,
    reasoning_tokens: u64 = 0,

    pub static fn init(budget: ContextWindowBudget): ContextUsageCalculator {
        return ContextUsageCalculator { budget: budget };
    }

    pub fn setBudget(*_, budget: ContextWindowBudget) { _.budget = budget; }

    pub fn reset(*_) {
        _.system_tokens = 0;
        _.user_tokens = 0;
        _.assistant_tokens = 0;
        _.tool_tokens = 0;
        _.cached_tokens = 0;
        _.reasoning_tokens = 0;
    }

    pub fn addSystem(*_, tokens: u64) { _.system_tokens += tokens; }
    pub fn addUser(*_, tokens: u64) { _.user_tokens += tokens; }
    pub fn addAssistant(*_, tokens: u64) { _.assistant_tokens += tokens; }
    pub fn addTool(*_, tokens: u64) { _.tool_tokens += tokens; }
    pub fn addCached(*_, tokens: u64) { _.cached_tokens += tokens; }
    pub fn addReasoning(*_, tokens: u64) { _.reasoning_tokens += tokens; }

    pub fn addTokens(*_, bucket: TokenBucket, tokens: u64) {
        match (bucket) {
            TokenBucket.System => { _.system_tokens += tokens; },
            TokenBucket.User => { _.user_tokens += tokens; },
            TokenBucket.Assistant => { _.assistant_tokens += tokens; },
            TokenBucket.Tool => { _.tool_tokens += tokens; },
            TokenBucket.Cached => { _.cached_tokens += tokens; },
            TokenBucket.Reasoning => { _.reasoning_tokens += tokens; },
        }
    }

    pub fn usableLimit(): u64 {
        return if (_.budget.context_window <= _.budget.reserved_output) 0 else (_.budget.context_window - _.budget.reserved_output);
    }

    pub fn compute(): ContextUsageReport {
        const total: u64 = _.system_tokens + _.user_tokens + _.assistant_tokens + _.tool_tokens + _.reasoning_tokens;
        const uncached: u64 = if (total > _.cached_tokens) (total - _.cached_tokens) else 0;
        const limit: u64 = _.usableLimit();
        const remaining: u64 = if (limit > total) (limit - total) else 0;

        let bps: u32 = 0;
        if (limit == 0) {
            bps = if (total > 0) 10000 else 0;
        } else if (total >= limit) {
            bps = 10000;
        } else {
            const raw_bps: u128 = ((total as u128) * 10000) / (limit as u128);
            bps = if (raw_bps > 10000) 10000 else (raw_bps as u32);
        }

        const overflow = if (limit == 0) (total > 0) else (total >= limit || bps >= _.budget.overflow_threshold_bps);
        return ContextUsageReport {
            system_tokens: _.system_tokens,
            user_tokens: _.user_tokens,
            assistant_tokens: _.assistant_tokens,
            tool_tokens: _.tool_tokens,
            cached_tokens: _.cached_tokens,
            reasoning_tokens: _.reasoning_tokens,
            total_tokens: total,
            uncached_tokens: uncached,
            usable_limit: limit,
            remaining_tokens: remaining,
            utilization_bps: bps,
            needs_compaction: overflow || (bps >= _.budget.compaction_threshold_bps),
            is_overflow: overflow,
        };
    }

    pub fn isOverflow(): bool { return _.compute().is_overflow; }
    pub fn needsCompaction(): bool { return _.compute().needs_compaction; }
}

// ============================================================================
// 2. SessionCompactor
// ============================================================================

pub struct CompactionConfig {
    pub context_window: u64 = DEFAULT_CONTEXT_WINDOW,
    pub reserved_output: u64 = DEFAULT_RESERVED_OUTPUT,
    pub protected_tool_tokens: u64 = DEFAULT_PROTECTED_TOOL_TOKENS,
    pub min_prune_savings: u64 = 0,
    pub summary_max_chars: usize = 512,
}

pub struct CompactionTurnEntry {
    pub id: u64 = 0,
    pub role: TurnRole = TurnRole.User,
    pub tool_name_buf: [64]u8 = [0; 64],
    pub tool_name_len: usize = 0,
    pub content: OwnedBytes,
    pub tokens: u64 = 0,
    pub pruned: bool = false,
    pub protected: bool = false,
    pub active: bool = true,

    pub fn toolNameSlice(): []const u8 { return _.tool_name_buf[0.._.tool_name_len]; }
    pub fn contentSlice(): []const u8 { return _.content.asSlice(); }
    pub fn deinit(*_) { if (_.active) { _.content.deinit(); _.active = false; } }
}

pub struct PruneResult {
    pub pruned_count: usize = 0,
    pub saved_tokens: u64 = 0,
    pub kept_protected_tokens: u64 = 0,
}

pub struct CompactionSummaryNode {
    pub node_id: u64 = 0,
    pub compacted_turn_count: usize = 0,
    pub before_tokens: u64 = 0,
    pub after_tokens: u64 = 0,
    pub pruned_tool_outputs: usize = 0,
    pub summary: OwnedBytes,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): CompactionSummaryNode {
        return CompactionSummaryNode { summary: OwnedBytes.init(alloc), active: true };
    }
    ~init() { if (_.active) { _.summary.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
    pub fn summarySlice(): []const u8 { return _.summary.asSlice(); }
}

/// Context overflow detection, reverse-chronological tool-output pruning with
/// recent-token protection, and deterministic compaction summary synthesis.
pub struct SessionCompactor {
    alloc: std.mem.Allocator,
    cfg: CompactionConfig,
    turns: ManagedVec<CompactionTurnEntry>,
    next_turn_id: u64 = 1,
    compaction_pass: u32 = 0,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, cfg: CompactionConfig): SessionCompactor {
        return SessionCompactor {
            alloc: alloc,
            cfg: cfg,
            turns: ManagedVec<CompactionTurnEntry>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.turns.length()) : (i += 1) {
                if (entry := _.turns.atMut(i)) entry.deinit();
            }
            _.turns.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }

    pub fn usableLimit(): u64 {
        return if (_.cfg.context_window <= _.cfg.reserved_output) 0 else (_.cfg.context_window - _.cfg.reserved_output);
    }

    pub fn appendTurn(*_, role: TurnRole, tool_name: []const u8, content: []const u8, tokens: u64, protected: bool): u64 ! SessionDeepError {
        let owned = OwnedBytes.fromSlice(_.alloc, content) catch return SessionDeepError.OutOfMemory;
        const id = _.next_turn_id;
        _.next_turn_id += 1;
        let entry = CompactionTurnEntry {
            id: id,
            role: role,
            content: move owned,
            tokens: if (tokens > 0) tokens else estimateTokenCount(content.len),
            pruned: false,
            protected: protected,
            active: true,
        };
        entry.tool_name_len = copyBuf(entry.tool_name_buf[0..], tool_name);
        _.turns.push(move entry) catch return SessionDeepError.OutOfMemory;
        return id;
    }

    pub fn totalTokens(): u64 {
        let sum: u64 = 0;
        const slice = _.turns.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) sum += slice[i].tokens;
        return sum;
    }

    pub fn isOverflow(): bool {
        const limit = _.usableLimit();
        const total = _.totalTokens();
        return if (limit == 0) (total > 0) else (total >= limit);
    }

    pub fn turnCount(): usize { return _.turns.length(); }

    pub fn turnAt(idx: usize): (*const CompactionTurnEntry)? {
        const slice = _.turns.asSlice();
        return if (idx >= slice.len) null else &slice[idx];
    }

    /// Keeps recent `cfg.protected_tool_tokens` of tool output intact and replaces
    /// older un-protected tool outputs with `[pruned]` when savings >= `min_prune_savings`.
    pub fn pruneToolOutputs(*_): PruneResult ! SessionDeepError {
        const placeholder_tokens = estimateTokenCount(PRUNED_PLACEHOLDER.len);
        const count = _.turns.length();
        if (count == 0) return PruneResult {};

        let kept_protected: u64 = 0;
        let candidate_savings: u64 = 0;
        let candidate_count: usize = 0;
        let idx: usize = count;
        while (idx > 0) {
            idx -= 1;
            let e = _.turns.atMut(idx) orelse continue;
            if (e.role != TurnRole.Tool || e.pruned) continue;
            if (e.protected || (kept_protected + e.tokens <= _.cfg.protected_tool_tokens)) {
                kept_protected += e.tokens;
                continue;
            }
            if (e.tokens > placeholder_tokens) {
                candidate_savings += (e.tokens - placeholder_tokens);
                candidate_count += 1;
            }
        }
        if (candidate_count == 0 || candidate_savings < _.cfg.min_prune_savings) {
            return PruneResult { pruned_count: 0, saved_tokens: 0, kept_protected_tokens: kept_protected };
        }

        let kept_pass2: u64 = 0;
        let pruned_count: usize = 0;
        let saved_tokens: u64 = 0;
        idx = count;
        while (idx > 0) {
            idx -= 1;
            let e = _.turns.atMut(idx) orelse continue;
            if (e.role != TurnRole.Tool || e.pruned) continue;
            if (e.protected || (kept_pass2 + e.tokens <= _.cfg.protected_tool_tokens)) {
                kept_pass2 += e.tokens;
                continue;
            }
            if (e.tokens > placeholder_tokens) {
                const delta = e.tokens - placeholder_tokens;
                e.content.clearRetainingCapacity();
                e.content.appendSlice(PRUNED_PLACEHOLDER) catch return SessionDeepError.OutOfMemory;
                e.tokens = placeholder_tokens;
                e.pruned = true;
                pruned_count += 1;
                saved_tokens += delta;
            }
        }
        return PruneResult { pruned_count: pruned_count, saved_tokens: saved_tokens, kept_protected_tokens: kept_pass2 };
    }

    /// Synthesizes a deterministic compaction summary node over older turns while
    /// preserving the last `keep_recent_turns` turns verbatim.
    pub fn synthesizeSummary(*_, keep_recent_turns: usize, goal_hint: []const u8): CompactionSummaryNode ! SessionDeepError {
        const count = _.turns.length();
        const before_tokens = _.totalTokens();
        const compact_end: usize = if (count > keep_recent_turns) (count - keep_recent_turns) else 0;

        let node = CompactionSummaryNode.init(_.alloc);
        errdefer node.deinit();
        if (compact_end == 0) {
            node.before_tokens = before_tokens;
            node.after_tokens = before_tokens;
            return node;
        }

        _.compaction_pass += 1;
        let user_turns: usize = 0;
        let assistant_turns: usize = 0;
        let tool_turns: usize = 0;
        let pruned_tools: usize = 0;
        let compacted_tokens: u64 = 0;
        let i: usize = 0;
        while (i < compact_end) : (i += 1) {
            const e = _.turns.atMut(i) orelse continue;
            compacted_tokens += e.tokens;
            match (e.role) {
                TurnRole.User => { user_turns += 1; },
                TurnRole.Assistant => { assistant_turns += 1; },
                TurnRole.Tool => {
                    tool_turns += 1;
                    if (e.pruned) pruned_tools += 1;
                },
                TurnRole.System => {},
                TurnRole.CompactionSummary => {},
            }
        }

        const hint = if (goal_hint.len > 0) goal_hint else "continue active session";
        node.summary.appendFmt(
            "[Compaction Summary #{d}] goal={s}; compacted_turns={d} (user={d}, assistant={d}, tool={d}, pruned_tools={d}); compacted_tokens={d}",
            .{ _.compaction_pass, hint, compact_end, user_turns, assistant_turns, tool_turns, pruned_tools, compacted_tokens },
        ) catch return SessionDeepError.OutOfMemory;
        if (_.cfg.summary_max_chars > 0 && node.summary.length() > _.cfg.summary_max_chars) {
            node.summary.truncate(_.cfg.summary_max_chars);
        }

        const summary_id = _.next_turn_id;
        _.next_turn_id += 1;
        let rebuilt = ManagedVec<CompactionTurnEntry>.init(_.alloc);
        let summary_copy = OwnedBytes.fromSlice(_.alloc, node.summary.asSlice()) catch {
            rebuilt.deinit();
            return SessionDeepError.OutOfMemory;
        };
        rebuilt.push(CompactionTurnEntry {
            id: summary_id,
            role: TurnRole.CompactionSummary,
            content: move summary_copy,
            tokens: estimateTokenCount(node.summary.length()),
            pruned: false,
            protected: true,
            active: true,
        }) catch {
            rebuilt.deinit();
            return SessionDeepError.OutOfMemory;
        };

        let r: usize = 0;
        while (r < compact_end) : (r += 1) {
            if (old := _.turns.atMut(r)) old.deinit();
        }
        let k: usize = compact_end;
        while (k < count) : (k += 1) {
            let src = _.turns.atMut(k) orelse continue;
            let cloned = OwnedBytes.fromSlice(_.alloc, src.content.asSlice()) catch {
                let c: usize = 0;
                while (c < rebuilt.length()) : (c += 1) { if (ri := rebuilt.atMut(c)) ri.deinit(); }
                rebuilt.deinit();
                return SessionDeepError.OutOfMemory;
            };
            rebuilt.push(CompactionTurnEntry {
                id: src.id,
                role: src.role,
                tool_name_buf: src.tool_name_buf,
                tool_name_len: src.tool_name_len,
                content: move cloned,
                tokens: src.tokens,
                pruned: src.pruned,
                protected: src.protected,
                active: true,
            }) catch {
                let c: usize = 0;
                while (c < rebuilt.length()) : (c += 1) { if (ri := rebuilt.atMut(c)) ri.deinit(); }
                rebuilt.deinit();
                return SessionDeepError.OutOfMemory;
            };
            src.deinit();
        }

        _.turns.deinit();
        _.turns = move rebuilt;
        node.node_id = summary_id;
        node.compacted_turn_count = compact_end;
        node.before_tokens = before_tokens;
        node.after_tokens = _.totalTokens();
        node.pruned_tool_outputs = pruned_tools;
        return node;
    }
}

// ============================================================================
// 3. SessionProjector (event-sourced state + revert)
// ============================================================================

pub enum SessionEventKind {
    SessionCreated,
    MessageUpdated,
    PartDelta,
    ToolCompleted,
    SessionCompacted,
    SessionInterrupted,
    SessionReverted,
}

pub fn sessionEventKindName(kind: SessionEventKind): []const u8 {
    return match (kind) {
        SessionEventKind.SessionCreated => "session.created",
        SessionEventKind.MessageUpdated => "message.updated",
        SessionEventKind.PartDelta => "part.delta",
        SessionEventKind.ToolCompleted => "tool.completed",
        SessionEventKind.SessionCompacted => "session.compacted",
        SessionEventKind.SessionInterrupted => "session.interrupted",
        SessionEventKind.SessionReverted => "session.reverted",
    };
}

pub struct SessionEvent {
    pub seq: u64 = 0,
    pub kind: SessionEventKind = SessionEventKind.SessionCreated,
    pub timestamp_ms: i64 = 0,
    pub session_id: []const u8 = "",
    pub message_id: []const u8 = "",
    pub part_id: []const u8 = "",
    pub role: TurnRole = TurnRole.User,
    pub text: []const u8 = "",
    pub tool_name: []const u8 = "",
    pub tokens: u64 = 0,
    pub revert_to_seq: u64 = 0,
    pub is_error: bool = false,
}

pub enum ProjectedStatus { Idle, Active, Interrupted, Compacted, Reverted }

pub struct ProjectedPart {
    pub part_id_buf: [64]u8 = [0; 64],
    pub part_id_len: usize = 0,
    pub tool_name_buf: [64]u8 = [0; 64],
    pub tool_name_len: usize = 0,
    pub content: OwnedBytes,
    pub completed: bool = false,
    pub is_error: bool = false,
    pub active: bool = true,

    pub fn partIdSlice(): []const u8 { return _.part_id_buf[0.._.part_id_len]; }
    pub fn toolNameSlice(): []const u8 { return _.tool_name_buf[0.._.tool_name_len]; }
    pub fn contentSlice(): []const u8 { return _.content.asSlice(); }
    pub fn deinit(*_) { if (_.active) { _.content.deinit(); _.active = false; } }
}

pub struct ProjectedMessage {
    pub message_id_buf: [64]u8 = [0; 64],
    pub message_id_len: usize = 0,
    pub role: TurnRole = TurnRole.User,
    pub seq: u64 = 0,
    pub tokens: u64 = 0,
    pub content: OwnedBytes,
    pub parts: ManagedVec<ProjectedPart>,
    pub active: bool = true,

    pub fn messageIdSlice(): []const u8 { return _.message_id_buf[0.._.message_id_len]; }
    pub fn contentSlice(): []const u8 { return _.content.asSlice(); }
    pub fn partCount(): usize { return _.parts.length(); }

    pub fn findPart(part_id: []const u8): (*const ProjectedPart)? {
        const slice = _.parts.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (std.mem.eql(u8, slice[i].partIdSlice(), part_id)) return &slice[i];
        }
        return null;
    }

    pub fn deinit(*_) {
        if (_.active) {
            let i: usize = 0;
            while (i < _.parts.length()) : (i += 1) { if (p := _.parts.atMut(i)) p.deinit(); }
            _.parts.deinit();
            _.content.deinit();
            _.active = false;
        }
    }
}

pub struct ProjectedSessionState {
    pub session_id_buf: [64]u8 = [0; 64],
    pub session_id_len: usize = 0,
    pub title: OwnedBytes,
    pub status: ProjectedStatus = ProjectedStatus.Idle,
    pub last_seq: u64 = 0,
    pub created_at_ms: i64 = 0,
    pub updated_at_ms: i64 = 0,
    pub total_tokens: u64 = 0,
    pub compaction_count: u32 = 0,
    pub interrupt_count: u32 = 0,
    pub revert_count: u32 = 0,
    pub last_interrupt_reason: OwnedBytes,
    pub last_compaction_summary: OwnedBytes,
    pub messages: ManagedVec<ProjectedMessage>,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): ProjectedSessionState {
        return ProjectedSessionState {
            title: OwnedBytes.init(alloc),
            last_interrupt_reason: OwnedBytes.init(alloc),
            last_compaction_summary: OwnedBytes.init(alloc),
            messages: ManagedVec<ProjectedMessage>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.messages.length()) : (i += 1) { if (m := _.messages.atMut(i)) m.deinit(); }
            _.messages.deinit();
            _.title.deinit();
            _.last_interrupt_reason.deinit();
            _.last_compaction_summary.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }
    pub fn sessionIdSlice(): []const u8 { return _.session_id_buf[0.._.session_id_len]; }
    pub fn titleSlice(): []const u8 { return _.title.asSlice(); }
    pub fn lastInterruptReasonSlice(): []const u8 { return _.last_interrupt_reason.asSlice(); }
    pub fn lastCompactionSummarySlice(): []const u8 { return _.last_compaction_summary.asSlice(); }
    pub fn messageCount(): usize { return _.messages.length(); }
}

/// Deterministic event-sourced projector producing materialized `ProjectedSessionState`.
pub struct SessionProjector {
    alloc: std.mem.Allocator,
    projected: ProjectedSessionState,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): SessionProjector {
        return SessionProjector { alloc: alloc, projected: ProjectedSessionState.init(alloc), active: true };
    }
    ~init() { if (_.active) { _.projected.deinit(); _.active = false; } }
    pub fn deinit(*_) { _.~init(); }
    pub fn state(*_): *const ProjectedSessionState { return &_.projected; }

    pub fn reset(*_) {
        _.projected.deinit();
        _.projected = ProjectedSessionState.init(_.alloc);
    }

    pub fn findMessage(message_id: []const u8): (*const ProjectedMessage)? {
        const slice = _.projected.messages.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (std.mem.eql(u8, slice[i].messageIdSlice(), message_id)) return &slice[i];
        }
        return null;
    }

    fn findOrCreateMessage(*_, message_id: []const u8, role: TurnRole, seq: u64): (*ProjectedMessage) ! SessionDeepError {
        if (message_id.len == 0) return SessionDeepError.InvalidArgument;
        let i: usize = 0;
        while (i < _.projected.messages.length()) : (i += 1) {
            if (m := _.projected.messages.atMut(i)) {
                if (std.mem.eql(u8, m.messageIdSlice(), message_id)) return m;
            }
        }
        let msg = ProjectedMessage {
            role: role,
            seq: seq,
            tokens: 0,
            content: OwnedBytes.init(_.alloc),
            parts: ManagedVec<ProjectedPart>.init(_.alloc),
            active: true,
        };
        msg.message_id_len = copyBuf(msg.message_id_buf[0..], message_id);
        _.projected.messages.push(move msg) catch return SessionDeepError.OutOfMemory;
        return _.projected.messages.atMut(_.projected.messages.length() - 1) orelse return SessionDeepError.InvalidState;
    }

    fn findOrCreatePart(*_, msg: *ProjectedMessage, part_id: []const u8, tool_name: []const u8): (*ProjectedPart) ! SessionDeepError {
        const eff_id = if (part_id.len > 0) part_id else "default";
        let i: usize = 0;
        while (i < msg.parts.length()) : (i += 1) {
            if (p := msg.parts.atMut(i)) {
                if (std.mem.eql(u8, p.partIdSlice(), eff_id)) {
                    if (tool_name.len > 0 && p.tool_name_len == 0) {
                        p.tool_name_len = copyBuf(p.tool_name_buf[0..], tool_name);
                    }
                    return p;
                }
            }
        }
        let part = ProjectedPart { content: OwnedBytes.init(_.alloc), completed: false, is_error: false, active: true };
        part.part_id_len = copyBuf(part.part_id_buf[0..], eff_id);
        part.tool_name_len = copyBuf(part.tool_name_buf[0..], tool_name);
        msg.parts.push(move part) catch return SessionDeepError.OutOfMemory;
        return msg.parts.atMut(msg.parts.length() - 1) orelse return SessionDeepError.InvalidState;
    }

    fn recomputeTotalTokens(*_) {
        let sum: u64 = 0;
        const slice = _.projected.messages.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) sum += slice[i].tokens;
        _.projected.total_tokens = sum;
    }

    pub fn apply(*_, ev: SessionEvent): void ! SessionDeepError {
        if (ev.seq > _.projected.last_seq) _.projected.last_seq = ev.seq;
        if (ev.timestamp_ms > _.projected.updated_at_ms) _.projected.updated_at_ms = ev.timestamp_ms;

        match (ev.kind) {
            SessionEventKind.SessionCreated => {
                _.projected.session_id_len = copyBuf(_.projected.session_id_buf[0..], ev.session_id);
                _.projected.title.clearRetainingCapacity();
                _.projected.title.appendSlice(ev.text) catch return SessionDeepError.OutOfMemory;
                _.projected.created_at_ms = ev.timestamp_ms;
                _.projected.status = ProjectedStatus.Active;
            },
            SessionEventKind.MessageUpdated => {
                let msg = _.findOrCreateMessage(ev.message_id, ev.role, ev.seq) catch |e| return e;
                msg.role = ev.role;
                msg.content.clearRetainingCapacity();
                msg.content.appendSlice(ev.text) catch return SessionDeepError.OutOfMemory;
                msg.tokens = if (ev.tokens > 0) ev.tokens else estimateTokenCount(ev.text.len);
                _.projected.status = ProjectedStatus.Active;
                _.recomputeTotalTokens();
            },
            SessionEventKind.PartDelta => {
                let msg = _.findOrCreateMessage(ev.message_id, ev.role, ev.seq) catch |e| return e;
                let part = _.findOrCreatePart(msg, ev.part_id, ev.tool_name) catch |e| return e;
                part.content.appendSlice(ev.text) catch return SessionDeepError.OutOfMemory;
                msg.content.appendSlice(ev.text) catch return SessionDeepError.OutOfMemory;
                msg.tokens = if (ev.tokens > 0) (msg.tokens + ev.tokens) else estimateTokenCount(msg.content.length());
                _.projected.status = ProjectedStatus.Active;
                _.recomputeTotalTokens();
            },
            SessionEventKind.ToolCompleted => {
                let msg = _.findOrCreateMessage(ev.message_id, TurnRole.Tool, ev.seq) catch |e| return e;
                let part = _.findOrCreatePart(msg, ev.part_id, ev.tool_name) catch |e| return e;
                part.content.clearRetainingCapacity();
                part.content.appendSlice(ev.text) catch return SessionDeepError.OutOfMemory;
                part.completed = true;
                part.is_error = ev.is_error;
                if (ev.tokens > 0) {
                    msg.tokens = ev.tokens;
                } else if (msg.tokens == 0) {
                    msg.tokens = estimateTokenCount(ev.text.len);
                }
                _.projected.status = ProjectedStatus.Active;
                _.recomputeTotalTokens();
            },
            SessionEventKind.SessionCompacted => {
                _.projected.compaction_count += 1;
                _.projected.last_compaction_summary.clearRetainingCapacity();
                _.projected.last_compaction_summary.appendSlice(ev.text) catch return SessionDeepError.OutOfMemory;
                if (ev.tokens > 0) _.projected.total_tokens = ev.tokens;
                _.projected.status = ProjectedStatus.Compacted;
            },
            SessionEventKind.SessionInterrupted => {
                _.projected.interrupt_count += 1;
                _.projected.last_interrupt_reason.clearRetainingCapacity();
                _.projected.last_interrupt_reason.appendSlice(ev.text) catch return SessionDeepError.OutOfMemory;
                _.projected.status = ProjectedStatus.Interrupted;
            },
            SessionEventKind.SessionReverted => {
                _.projected.revert_count += 1;
                let i: usize = _.projected.messages.length();
                while (i > 0) {
                    i -= 1;
                    const keep = if (m := _.projected.messages.atMut(i)) (m.seq <= ev.revert_to_seq) else true;
                    if (!keep) {
                        if (removed := _.projected.messages.orderedRemove(i)) {
                            let dead = removed;
                            dead.deinit();
                        }
                    }
                }
                _.projected.status = ProjectedStatus.Reverted;
                _.recomputeTotalTokens();
            },
        }
    }

    pub fn applyAll(*_, events: []const SessionEvent): void ! SessionDeepError {
        let i: usize = 0;
        while (i < events.len) : (i += 1) { _.apply(events[i]) catch |e| return e; }
    }
}

// ============================================================================
// 4. SessionAssetStore
// ============================================================================

pub struct SessionAsset {
    pub asset_id_buf: [64]u8 = [0; 64],
    pub asset_id_len: usize = 0,
    pub session_id_buf: [64]u8 = [0; 64],
    pub session_id_len: usize = 0,
    pub mime_type_buf: [96]u8 = [0; 96],
    pub mime_type_len: usize = 0,
    pub filename_buf: [128]u8 = [0; 128],
    pub filename_len: usize = 0,
    pub content_hash: u64 = 0,
    pub byte_size: usize = 0,
    pub created_at_ms: i64 = 0,
    pub data: OwnedBytes,
    pub active: bool = true,

    pub fn assetIdSlice(): []const u8 { return _.asset_id_buf[0.._.asset_id_len]; }
    pub fn sessionIdSlice(): []const u8 { return _.session_id_buf[0.._.session_id_len]; }
    pub fn mimeTypeSlice(): []const u8 { return _.mime_type_buf[0.._.mime_type_len]; }
    pub fn filenameSlice(): []const u8 { return _.filename_buf[0.._.filename_len]; }
    pub fn dataSlice(): []const u8 { return _.data.asSlice(); }
    pub fn deinit(*_) { if (_.active) { _.data.deinit(); _.active = false; } }
}

pub struct AssetStoreStats {
    pub total_assets: usize = 0,
    pub total_bytes: usize = 0,
    pub per_session_quota_bytes: usize = 0,
    pub global_quota_bytes: usize = 0,
}

/// Per-session binary/text asset storage with content hash, MIME type,
/// per-session & global byte quota enforcement, and cascading session cleanup.
pub struct SessionAssetStore {
    alloc: std.mem.Allocator,
    per_session_quota_bytes: usize,
    global_quota_bytes: usize,
    total_bytes: usize = 0,
    assets: ManagedStringMap<SessionAsset>,
    session_bytes: ManagedStringMap<usize>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, per_session_quota_bytes: usize, global_quota_bytes: usize): SessionAssetStore {
        return SessionAssetStore {
            alloc: alloc,
            per_session_quota_bytes: per_session_quota_bytes,
            global_quota_bytes: global_quota_bytes,
            assets: ManagedStringMap<SessionAsset>.init(alloc),
            session_bytes: ManagedStringMap<usize>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            const slots = _.assets.slotCount();
            let i: usize = 0;
            while (i < slots) : (i += 1) {
                if (_.assets.isOccupied(i)) _.assets.valuePtrAt(i).deinit();
            }
            _.assets.deinit();
            _.session_bytes.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }

    pub fn putAsset(
        *_,
        session_id: []const u8,
        asset_id: []const u8,
        mime_type: []const u8,
        filename: []const u8,
        payload: []const u8,
        now_ms: i64,
    ): u64 ! SessionDeepError {
        if (session_id.len == 0 || asset_id.len == 0) return SessionDeepError.InvalidArgument;

        const existing_size: usize = if (prev := _.assets.getPtr(asset_id)) blk: {
            if (!std.mem.eql(u8, prev.sessionIdSlice(), session_id)) return SessionDeepError.AlreadyExists;
            break :blk prev.byte_size;
        } else 0;

        const cur_sess = _.session_bytes.get(session_id) orelse 0;
        const next_sess = (cur_sess - existing_size) + payload.len;
        const next_global = (_.total_bytes - existing_size) + payload.len;
        if (_.per_session_quota_bytes > 0 && next_sess > _.per_session_quota_bytes) return SessionDeepError.QuotaExceeded;
        if (_.global_quota_bytes > 0 && next_global > _.global_quota_bytes) return SessionDeepError.QuotaExceeded;

        const hash = fnv1aContentHash(payload);
        let owned = OwnedBytes.fromSlice(_.alloc, payload) catch return SessionDeepError.OutOfMemory;
        let asset = SessionAsset {
            content_hash: hash,
            byte_size: payload.len,
            created_at_ms: now_ms,
            data: move owned,
            active: true,
        };
        asset.asset_id_len = copyBuf(asset.asset_id_buf[0..], asset_id);
        asset.session_id_len = copyBuf(asset.session_id_buf[0..], session_id);
        asset.mime_type_len = copyBuf(asset.mime_type_buf[0..], if (mime_type.len > 0) mime_type else "application/octet-stream");
        asset.filename_len = copyBuf(asset.filename_buf[0..], filename);

        if (prev := _.assets.getPtr(asset_id)) prev.deinit();
        _.assets.put(asset_id, move asset) catch return SessionDeepError.OutOfMemory;
        _.session_bytes.put(session_id, next_sess) catch return SessionDeepError.OutOfMemory;
        _.total_bytes = next_global;
        return hash;
    }

    pub fn getAsset(*_, asset_id: []const u8): (*const SessionAsset)? {
        if (ptr := _.assets.getPtr(asset_id)) return ptr;
        return null;
    }

    pub fn findByHash(*_, session_id: []const u8, content_hash: u64): (*const SessionAsset)? {
        const slots = _.assets.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (!_.assets.isOccupied(i)) continue;
            const ptr = _.assets.valuePtrAt(i);
            if (ptr.content_hash == content_hash && std.mem.eql(u8, ptr.sessionIdSlice(), session_id)) return ptr;
        }
        return null;
    }

    pub fn deleteAsset(*_, asset_id: []const u8): bool {
        let removed_size: usize = 0;
        let sess_buf: [64]u8 = [0; 64];
        let sess_len: usize = 0;
        if (ptr := _.assets.getPtr(asset_id)) {
            removed_size = ptr.byte_size;
            sess_len = copyBuf(sess_buf[0..], ptr.sessionIdSlice());
            ptr.deinit();
        } else {
            return false;
        }
        * = _.assets.remove(asset_id);
        _.total_bytes = if (_.total_bytes >= removed_size) (_.total_bytes - removed_size) else 0;
        const sess_slice = sess_buf[0..sess_len];
        const cur_sess = _.session_bytes.get(sess_slice) orelse 0;
        const next_sess = if (cur_sess >= removed_size) (cur_sess - removed_size) else 0;
        if (next_sess == 0) {
            * = _.session_bytes.remove(sess_slice);
        } else {
            _.session_bytes.put(sess_slice, next_sess) catch {};
        }
        return true;
    }

    /// Removes all assets belonging to `session_id` and reclaims quota accounting.
    pub fn deleteSession(*_, session_id: []const u8): usize ! SessionDeepError {
        let keys_to_delete = ManagedVec<OwnedBytes>.init(_.alloc);
        defer {
            let k: usize = 0;
            while (k < keys_to_delete.length()) : (k += 1) { if (item := keys_to_delete.atMut(k)) item.deinit(); }
            keys_to_delete.deinit();
        }
        const slots = _.assets.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (!_.assets.isOccupied(i)) continue;
            const ptr = _.assets.valuePtrAt(i);
            if (std.mem.eql(u8, ptr.sessionIdSlice(), session_id)) {
                let key_copy = OwnedBytes.fromSlice(_.alloc, ptr.assetIdSlice()) catch return SessionDeepError.OutOfMemory;
                keys_to_delete.push(move key_copy) catch return SessionDeepError.OutOfMemory;
            }
        }
        let deleted: usize = 0;
        let j: usize = 0;
        while (j < keys_to_delete.length()) : (j += 1) {
            if (key_item := keys_to_delete.atMut(j)) {
                if (_.deleteAsset(key_item.asSlice())) deleted += 1;
            }
        }
        * = _.session_bytes.remove(session_id);
        return deleted;
    }

    pub fn sessionBytes(session_id: []const u8): usize { return _.session_bytes.get(session_id) orelse 0; }

    pub fn sessionAssetCount(*_, session_id: []const u8): usize {
        let cnt: usize = 0;
        const slots = _.assets.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (_.assets.isOccupied(i) && std.mem.eql(u8, _.assets.valuePtrAt(i).sessionIdSlice(), session_id)) cnt += 1;
        }
        return cnt;
    }

    pub fn stats(): AssetStoreStats {
        return AssetStoreStats {
            total_assets: _.assets.count(),
            total_bytes: _.total_bytes,
            per_session_quota_bytes: _.per_session_quota_bytes,
            global_quota_bytes: _.global_quota_bytes,
        };
    }
}

// ============================================================================
// 5. SessionSearchIndex
// ============================================================================

pub struct SearchDocument {
    pub session_id_buf: [64]u8 = [0; 64],
    pub session_id_len: usize = 0,
    pub message_id_buf: [64]u8 = [0; 64],
    pub message_id_len: usize = 0,
    pub role: TurnRole = TurnRole.User,
    pub content: OwnedBytes,
    pub timestamp_ms: i64 = 0,
    pub active: bool = true,

    pub fn sessionIdSlice(): []const u8 { return _.session_id_buf[0.._.session_id_len]; }
    pub fn messageIdSlice(): []const u8 { return _.message_id_buf[0.._.message_id_len]; }
    pub fn contentSlice(): []const u8 { return _.content.asSlice(); }
    pub fn deinit(*_) { if (_.active) { _.content.deinit(); _.active = false; } }
}

pub struct SearchMatch {
    pub session_id_buf: [64]u8 = [0; 64],
    pub session_id_len: usize = 0,
    pub message_id_buf: [64]u8 = [0; 64],
    pub message_id_len: usize = 0,
    pub match_offset: usize = 0,
    pub snippet: OwnedBytes,
    pub active: bool = true,

    pub fn sessionIdSlice(): []const u8 { return _.session_id_buf[0.._.session_id_len]; }
    pub fn messageIdSlice(): []const u8 { return _.message_id_buf[0.._.message_id_len]; }
    pub fn snippetSlice(): []const u8 { return _.snippet.asSlice(); }
    pub fn deinit(*_) { if (_.active) { _.snippet.deinit(); _.active = false; } }
}

/// Case-insensitive session message search with snippet extraction and per-session capping.
pub struct SessionSearchIndex {
    alloc: std.mem.Allocator,
    docs: ManagedVec<SearchDocument>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): SessionSearchIndex {
        return SessionSearchIndex { alloc: alloc, docs: ManagedVec<SearchDocument>.init(alloc), active: true };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.docs.length()) : (i += 1) { if (d := _.docs.atMut(i)) d.deinit(); }
            _.docs.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }

    pub fn indexMessage(*_, session_id: []const u8, message_id: []const u8, role: TurnRole, content: []const u8, timestamp_ms: i64): void ! SessionDeepError {
        if (session_id.len == 0 || message_id.len == 0) return SessionDeepError.InvalidArgument;
        let owned = OwnedBytes.fromSlice(_.alloc, content) catch return SessionDeepError.OutOfMemory;
        let doc = SearchDocument { role: role, content: move owned, timestamp_ms: timestamp_ms, active: true };
        doc.session_id_len = copyBuf(doc.session_id_buf[0..], session_id);
        doc.message_id_len = copyBuf(doc.message_id_buf[0..], message_id);
        _.docs.push(move doc) catch return SessionDeepError.OutOfMemory;
    }

    pub fn search(*_, query: []const u8, session_filter: []const u8, max_results: usize): ManagedVec<SearchMatch> ! SessionDeepError {
        let out = ManagedVec<SearchMatch>.init(_.alloc);
        errdefer {
            let c: usize = 0;
            while (c < out.length()) : (c += 1) { if (m := out.atMut(c)) m.deinit(); }
            out.deinit();
        }
        if (query.len == 0 || max_results == 0) return out;

        let per_session_counts = ManagedStringMap<usize>.init(_.alloc);
        defer per_session_counts.deinit();
        const slice = _.docs.asSlice();
        let i: usize = 0;
        while (i < slice.len && out.length() < max_results) : (i += 1) {
            const doc = &slice[i];
            if (session_filter.len > 0 && !std.mem.eql(u8, doc.sessionIdSlice(), session_filter)) continue;
            const seen = per_session_counts.get(doc.sessionIdSlice()) orelse 0;
            if (seen >= SEARCH_MAX_MATCHES_PER_SESSION) continue;
            if (pos := indexOfIgnoreCase(doc.contentSlice(), query)) {
                const start = if (pos > SEARCH_SNIPPET_CONTEXT / 2) (pos - SEARCH_SNIPPET_CONTEXT / 2) else 0;
                const end_raw = pos + query.len + SEARCH_SNIPPET_CONTEXT / 2;
                const end = if (end_raw < doc.contentSlice().len) end_raw else doc.contentSlice().len;
                let snip = OwnedBytes.fromSlice(_.alloc, doc.contentSlice()[start..end]) catch return SessionDeepError.OutOfMemory;
                let m = SearchMatch { match_offset: pos, snippet: move snip, active: true };
                m.session_id_len = copyBuf(m.session_id_buf[0..], doc.sessionIdSlice());
                m.message_id_len = copyBuf(m.message_id_buf[0..], doc.messageIdSlice());
                out.push(move m) catch return SessionDeepError.OutOfMemory;
                per_session_counts.put(doc.sessionIdSlice(), seen + 1) catch return SessionDeepError.OutOfMemory;
            }
        }
        return out;
    }

    pub fn documentCount(): usize { return _.docs.length(); }
}

// ============================================================================
// 6. SessionExecutionRestart & SubagentReportAggregator
// ============================================================================

pub enum RestartTurnStatus { InFlight, Interrupted, Resuming, Recovered, Exhausted, Completed }

pub struct InFlightTurn {
    pub session_id_buf: [64]u8 = [0; 64],
    pub session_id_len: usize = 0,
    pub turn_id_buf: [64]u8 = [0; 64],
    pub turn_id_len: usize = 0,
    pub checkpoint_seq: u64 = 0,
    pub attempt_count: u32 = 0,
    pub max_attempts: u32 = DEFAULT_MAX_RESTART_ATTEMPTS,
    pub status: RestartTurnStatus = RestartTurnStatus.InFlight,
    pub started_at_ms: i64 = 0,
    pub updated_at_ms: i64 = 0,
    pub last_reason: OwnedBytes,
    pub active: bool = true,

    pub fn sessionIdSlice(): []const u8 { return _.session_id_buf[0.._.session_id_len]; }
    pub fn turnIdSlice(): []const u8 { return _.turn_id_buf[0.._.turn_id_len]; }
    pub fn lastReasonSlice(): []const u8 { return _.last_reason.asSlice(); }
    pub fn deinit(*_) { if (_.active) { _.last_reason.deinit(); _.active = false; } }
}

/// Crash-safe execution tracker for in-flight turns across server restarts,
/// with bounded retry attempts and deterministic recovery candidate selection.
pub struct SessionExecutionRestart {
    alloc: std.mem.Allocator,
    default_max_attempts: u32,
    turns: ManagedVec<InFlightTurn>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, default_max_attempts: u32): SessionExecutionRestart {
        return SessionExecutionRestart {
            alloc: alloc,
            default_max_attempts: if (default_max_attempts > 0) default_max_attempts else DEFAULT_MAX_RESTART_ATTEMPTS,
            turns: ManagedVec<InFlightTurn>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.turns.length()) : (i += 1) { if (t := _.turns.atMut(i)) t.deinit(); }
            _.turns.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }

    fn findMut(*_, session_id: []const u8, turn_id: []const u8): (*InFlightTurn)? {
        let i: usize = 0;
        while (i < _.turns.length()) : (i += 1) {
            if (t := _.turns.atMut(i)) {
                if (std.mem.eql(u8, t.sessionIdSlice(), session_id) && std.mem.eql(u8, t.turnIdSlice(), turn_id)) return t;
            }
        }
        return null;
    }

    pub fn beginTurn(*_, session_id: []const u8, turn_id: []const u8, checkpoint_seq: u64, now_ms: i64): void ! SessionDeepError {
        if (session_id.len == 0 || turn_id.len == 0) return SessionDeepError.InvalidArgument;
        if (_.findMut(session_id, turn_id) != null) return SessionDeepError.AlreadyExists;
        let t = InFlightTurn {
            checkpoint_seq: checkpoint_seq,
            attempt_count: 0,
            max_attempts: _.default_max_attempts,
            status: RestartTurnStatus.InFlight,
            started_at_ms: now_ms,
            updated_at_ms: now_ms,
            last_reason: OwnedBytes.init(_.alloc),
            active: true,
        };
        t.session_id_len = copyBuf(t.session_id_buf[0..], session_id);
        t.turn_id_len = copyBuf(t.turn_id_buf[0..], turn_id);
        _.turns.push(move t) catch return SessionDeepError.OutOfMemory;
    }

    pub fn completeTurn(*_, session_id: []const u8, turn_id: []const u8, now_ms: i64): bool {
        if (t := _.findMut(session_id, turn_id)) {
            t.status = RestartTurnStatus.Completed;
            t.updated_at_ms = now_ms;
            return true;
        }
        return false;
    }

    /// Marks all currently `InFlight` or `Resuming` turns as `Interrupted` upon restart.
    pub fn markServerRestart(*_, now_ms: i64, reason: []const u8): usize ! SessionDeepError {
        const eff_reason = if (reason.len > 0) reason else "server_restart";
        let affected: usize = 0;
        let i: usize = 0;
        while (i < _.turns.length()) : (i += 1) {
            if (t := _.turns.atMut(i)) {
                if (t.status == RestartTurnStatus.InFlight || t.status == RestartTurnStatus.Resuming) {
                    t.status = RestartTurnStatus.Interrupted;
                    t.updated_at_ms = now_ms;
                    t.last_reason.clearRetainingCapacity();
                    t.last_reason.appendSlice(eff_reason) catch return SessionDeepError.OutOfMemory;
                    affected += 1;
                }
            }
        }
        return affected;
    }

    pub fn nextRecoveryCandidate(): (*const InFlightTurn)? {
        const slice = _.turns.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (slice[i].status == RestartTurnStatus.Interrupted && slice[i].attempt_count < slice[i].max_attempts) {
                return &slice[i];
            }
        }
        return null;
    }

    pub fn beginResume(*_, session_id: []const u8, turn_id: []const u8, now_ms: i64): u32 ! SessionDeepError {
        let t = _.findMut(session_id, turn_id) orelse return SessionDeepError.NotFound;
        if (t.status != RestartTurnStatus.Interrupted) return SessionDeepError.InvalidState;
        if (t.attempt_count >= t.max_attempts) {
            t.status = RestartTurnStatus.Exhausted;
            t.updated_at_ms = now_ms;
            return SessionDeepError.MaxAttemptsExhausted;
        }
        t.attempt_count += 1;
        t.status = RestartTurnStatus.Resuming;
        t.updated_at_ms = now_ms;
        return t.attempt_count;
    }

    pub fn markRecovered(*_, session_id: []const u8, turn_id: []const u8, now_ms: i64): bool {
        if (t := _.findMut(session_id, turn_id)) {
            if (t.status == RestartTurnStatus.Resuming) {
                t.status = RestartTurnStatus.Recovered;
                t.updated_at_ms = now_ms;
                return true;
            }
        }
        return false;
    }

    pub fn countByStatus(status: RestartTurnStatus): usize {
        let cnt: usize = 0;
        const slice = _.turns.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) { if (slice[i].status == status) cnt += 1; }
        return cnt;
    }
}

pub enum SubagentOutcome { Succeeded, Failed, Interrupted, Cancelled }

pub fn subagentOutcomeName(outcome: SubagentOutcome): []const u8 {
    return match (outcome) {
        SubagentOutcome.Succeeded => "succeeded",
        SubagentOutcome.Failed => "failed",
        SubagentOutcome.Interrupted => "interrupted",
        SubagentOutcome.Cancelled => "cancelled",
    };
}

/// Succeeded outcomes may be held for batched parent join.
pub fn shouldHoldSubagentOutcome(outcome: SubagentOutcome): bool {
    return outcome == SubagentOutcome.Succeeded;
}

pub struct SubagentReport {
    pub parent_session_id_buf: [64]u8 = [0; 64],
    pub parent_session_id_len: usize = 0,
    pub child_session_id_buf: [64]u8 = [0; 64],
    pub child_session_id_len: usize = 0,
    pub role_buf: [64]u8 = [0; 64],
    pub role_len: usize = 0,
    pub outcome: SubagentOutcome = SubagentOutcome.Succeeded,
    pub summary: OwnedBytes,
    pub tokens_used: u64 = 0,
    pub completed_at_ms: i64 = 0,
    pub held: bool = false,
    pub delivered: bool = false,
    pub active: bool = true,

    pub fn parentSessionIdSlice(): []const u8 { return _.parent_session_id_buf[0.._.parent_session_id_len]; }
    pub fn childSessionIdSlice(): []const u8 { return _.child_session_id_buf[0.._.child_session_id_len]; }
    pub fn roleSlice(): []const u8 { return _.role_buf[0.._.role_len]; }
    pub fn summarySlice(): []const u8 { return _.summary.asSlice(); }
    pub fn deinit(*_) { if (_.active) { _.summary.deinit(); _.active = false; } }
}

/// Aggregates child subagent completion reports and synthesizes deterministic
/// parent-session context blocks upon join/flush.
pub struct SubagentReportAggregator {
    alloc: std.mem.Allocator,
    reports: ManagedVec<SubagentReport>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): SubagentReportAggregator {
        return SubagentReportAggregator { alloc: alloc, reports: ManagedVec<SubagentReport>.init(alloc), active: true };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.reports.length()) : (i += 1) { if (r := _.reports.atMut(i)) r.deinit(); }
            _.reports.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) { _.~init(); }

    pub fn recordReport(
        *_,
        parent_session_id: []const u8,
        child_session_id: []const u8,
        role: []const u8,
        outcome: SubagentOutcome,
        summary: []const u8,
        tokens_used: u64,
        completed_at_ms: i64,
    ): void ! SessionDeepError {
        if (parent_session_id.len == 0 || child_session_id.len == 0) return SessionDeepError.InvalidArgument;
        let owned = OwnedBytes.fromSlice(_.alloc, summary) catch return SessionDeepError.OutOfMemory;
        let rep = SubagentReport {
            outcome: outcome,
            summary: move owned,
            tokens_used: tokens_used,
            completed_at_ms: completed_at_ms,
            held: shouldHoldSubagentOutcome(outcome),
            delivered: false,
            active: true,
        };
        rep.parent_session_id_len = copyBuf(rep.parent_session_id_buf[0..], parent_session_id);
        rep.child_session_id_len = copyBuf(rep.child_session_id_buf[0..], child_session_id);
        rep.role_len = copyBuf(rep.role_buf[0..], if (role.len > 0) role else "subagent");
        _.reports.push(move rep) catch return SessionDeepError.OutOfMemory;
    }

    pub fn pendingCount(parent_session_id: []const u8): usize {
        let cnt: usize = 0;
        const slice = _.reports.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (!slice[i].delivered && std.mem.eql(u8, slice[i].parentSessionIdSlice(), parent_session_id)) cnt += 1;
        }
        return cnt;
    }

    pub fn heldCount(parent_session_id: []const u8): usize {
        let cnt: usize = 0;
        const slice = _.reports.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (!slice[i].delivered && slice[i].held && std.mem.eql(u8, slice[i].parentSessionIdSlice(), parent_session_id)) cnt += 1;
        }
        return cnt;
    }

    pub fn totalChildTokens(parent_session_id: []const u8): u64 {
        let sum: u64 = 0;
        const slice = _.reports.asSlice();
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            if (std.mem.eql(u8, slice[i].parentSessionIdSlice(), parent_session_id)) sum += slice[i].tokens_used;
        }
        return sum;
    }

    /// Aggregates all undelivered child reports for `parent_session_id` into a
    /// structured parent-session context block and marks them delivered.
    pub fn flushParentContext(*_, parent_session_id: []const u8): OwnedBytes ! SessionDeepError {
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();
        let count: usize = 0;
        let tokens: u64 = 0;
        let i: usize = 0;
        while (i < _.reports.length()) : (i += 1) {
            if (r := _.reports.atMut(i)) {
                if (!r.delivered && std.mem.eql(u8, r.parentSessionIdSlice(), parent_session_id)) {
                    if (count == 0) {
                        out.appendFmt("[Subagent Reports for {s}]\n", .{parent_session_id}) catch return SessionDeepError.OutOfMemory;
                    }
                    out.appendFmt(
                        "- child={s} role={s} outcome={s} tokens={d}: {s}\n",
                        .{ r.childSessionIdSlice(), r.roleSlice(), subagentOutcomeName(r.outcome), r.tokens_used, r.summarySlice() },
                    ) catch return SessionDeepError.OutOfMemory;
                    r.delivered = true;
                    r.held = false;
                    count += 1;
                    tokens += r.tokens_used;
                }
            }
        }
        if (count > 0) {
            out.appendFmt("total_reports={d} total_tokens={d}", .{ count, tokens }) catch return SessionDeepError.OutOfMemory;
        }
        return out;
    }

    pub fn clearParent(*_, parent_session_id: []const u8): usize {
        let removed_count: usize = 0;
        let i: usize = _.reports.length();
        while (i > 0) {
            i -= 1;
            const matches = if (r := _.reports.atMut(i)) std.mem.eql(u8, r.parentSessionIdSlice(), parent_session_id) else false;
            if (matches) {
                if (dead_opt := _.reports.orderedRemove(i)) {
                    let dead = dead_opt;
                    dead.deinit();
                    removed_count += 1;
                }
            }
        }
        return removed_count;
    }
}
