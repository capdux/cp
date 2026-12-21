// @agent/approval — Pure-CP, zero-FFI multi-tenant AI Agent
// human-in-the-loop approval gate, wildcard policy router, multi-approver
// Quorum sign-off workflow, one-time execution grant verifier, IM Markdown
// approval card renderer, and RFC 8878 Zstd ("APG1") hibernation archive.
//
// Architecture:
//   1. Wildcard & Priority Policy Engine (`PolicyRule`, `evaluateAction`,
//      `wildcardMatch`):
//      - Per-tenant rule tables supporting `AutoAllow` (e.g. `git status`,
//        `cap test`), `AutoDeny` (e.g. `rm -rf /`), and `RequireApproval`
//        (configurable `risk_tier`, `required_approvals` Quorum, `allowed_roles`,
//        ticket `ttl_ms`, and execution `grant_ttl_ms`).
//      - Linear-time O(N+M) wildcard glob matching (`*` and `?`) across both
//        `action_kind_pattern` and `resource_pattern`.
//      - Deterministic precedence resolution: higher numeric `priority` wins;
//        ties break by safety severity (`AutoDeny` > `RequireApproval` >
//        `AutoAllow`), then pattern specificity, then rule insertion order.
//   2. Approval Ticket Lifecycle & Multi-Approver Quorum (`ApprovalGateHub`):
//      - Idempotent submission (`idempotency_key`) with FNV-1a64 payload digest
//        binding (`IdempotencyPayloadConflict` on conflicting reuse).
//      - Independent multi-approver voting (`approve`, `reject`, `castVote`)
//        enforcing anti-duplicate voting (`DuplicateVote`), role authorization
//        (`ApproverNotAuthorized`), and anti-self-approval
//        (`SelfApprovalForbidden`).
//      - Reaches `Approved` automatically when Quorum is met and mints a
//        high-entropy one-time execution grant token (`apg_grant_<32hex>`).
//      - Any valid `Reject` vote immediately transitions the ticket to
//        `Rejected` (single-veto safety).
//      - Deterministic timeout sweeper (`expireDueTickets`), requester/admin
//        cancellation (`cancelTicket`), and constant-time one-time grant
//        verification (`consumeExecutionGrant`) checking payload hash integrity
//        (`PayloadHashMismatch`) and replay protection (`GrantAlreadyConsumed`).
//   3. Structured IM / WebChat Approval Card Renderer
//      (`renderApprovalCardMarkdown`, `renderTicketCardMarkdown`):
//      - Renders clean Markdown cards ready for Telegram, Slack, Discord, and
//        WebChat with risk badge, status, action preview, Quorum progress bar,
//        sign-off list, payload digest, expiry info, and quick action commands.
//   4. RFC 8878 Zstd ("APG1") Hibernation Archive & Lossless Cold Restore
//      (`exportArchive`, `exportTenantArchive`, `importArchive`,
//      `inspectArchiveHeader`):
//      - 36-byte dual FNV-1a64 self-verifying `"APG1"` frame compressed via
//        `cap:pack`.
//      - Enables 0-byte Agent hibernation while waiting hours for human sign-off
//        and atomic staged cold restore preserving rules, tickets, votes, grant
//        states, sequence counters, and audit logs.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const APG_MAGIC: []const u8 = "APG1";
pub const APG_VERSION: u8 = 1;
pub const APG_HEADER_SIZE: usize = 36;
pub const APG_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_MAX_TENANTS: usize = 4_096;
pub const DEFAULT_MAX_RULES_PER_TENANT: usize = 1_024;
pub const DEFAULT_MAX_TICKETS_PER_TENANT: usize = 8_192;
pub const DEFAULT_MAX_ROLES_PER_RULE: usize = 16;
pub const DEFAULT_MAX_VOTES_PER_TICKET: usize = 64;
pub const DEFAULT_MAX_AUDIT_EVENTS_PER_TENANT: usize = 4_096;
pub const DEFAULT_APPROVAL_TTL_MS: i64 = 30 * 60 * 1000;
pub const DEFAULT_EXECUTION_GRANT_TTL_MS: i64 = 10 * 60 * 1000;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// 1. Errors, Enums & Public Data Structures
// ============================================================================

pub err ApprovalGateError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyRuleId,
    EmptyTicketId,
    EmptyAgentId,
    EmptyRequesterId,
    EmptyApproverId,
    EmptyActionKind,
    EmptyResourceTarget,
    EmptyActionPattern,
    EmptyGrantToken,
    InvalidQuorum,
    InvalidTtl,
    TenantNotFound,
    TenantCapacityExceeded,
    RuleAlreadyExists,
    RuleNotFound,
    RuleCapacityExceeded,
    RoleCapacityExceeded,
    TicketAlreadyExists,
    TicketNotFound,
    TicketCapacityExceeded,
    TicketNotPending,
    TicketExpired,
    TicketNotApproved,
    DuplicateVote,
    ApproverNotAuthorized,
    SelfApprovalForbidden,
    VoteCapacityExceeded,
    GrantInvalid,
    GrantAlreadyConsumed,
    GrantExpired,
    PayloadHashMismatch,
    IdempotencyPayloadConflict,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
    CompressionFailed,
    DecompressionFailed,
}

pub enum PolicyDecision: u8 {
    AutoAllow = 0,
    AutoDeny = 1,
    RequireApproval = 2,
}

pub enum RiskTier: u8 {
    Low = 0,
    Medium = 1,
    High = 2,
    Critical = 3,
}

pub enum TicketStatus: u8 {
    Pending = 0,
    Approved = 1,
    Rejected = 2,
    Expired = 3,
    Cancelled = 4,
    Executed = 5,
}

pub enum VoteDecision: u8 {
    Approve = 0,
    Reject = 1,
}

pub enum AuditEventKind: u8 {
    PolicyAdded = 0,
    PolicyRemoved = 1,
    TicketSubmitted = 2,
    VoteCast = 3,
    TicketApproved = 4,
    TicketRejected = 5,
    TicketExpired = 6,
    TicketCancelled = 7,
    GrantConsumed = 8,
}

pub struct ApprovalGateConfig {
    pub max_tenants: usize = DEFAULT_MAX_TENANTS,
    pub max_rules_per_tenant: usize = DEFAULT_MAX_RULES_PER_TENANT,
    pub max_tickets_per_tenant: usize = DEFAULT_MAX_TICKETS_PER_TENANT,
    pub max_audit_events_per_tenant: usize = DEFAULT_MAX_AUDIT_EVENTS_PER_TENANT,
    pub default_ticket_ttl_ms: i64 = DEFAULT_APPROVAL_TTL_MS,
    pub default_grant_ttl_ms: i64 = DEFAULT_EXECUTION_GRANT_TTL_MS,
    pub allow_self_approval: bool = false,
    pub default_decision: PolicyDecision = .RequireApproval,
    pub default_risk_tier: RiskTier = .Medium,
    pub default_required_approvals: u16 = 1,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        if (_.max_tenants == 0) return ApprovalGateError.InvalidConfig;
        if (_.max_rules_per_tenant == 0) return ApprovalGateError.InvalidConfig;
        if (_.max_tickets_per_tenant == 0) return ApprovalGateError.InvalidConfig;
        if (_.default_ticket_ttl_ms <= 0) return ApprovalGateError.InvalidConfig;
        if (_.default_grant_ttl_ms <= 0) return ApprovalGateError.InvalidConfig;
        if (_.default_decision == .RequireApproval and _.default_required_approvals == 0) {
            return ApprovalGateError.InvalidConfig;
        }
        if (_.max_archive_bytes < APG_HEADER_SIZE + 64) {
            return ApprovalGateError.InvalidConfig;
        }
    }
}

pub struct PolicyRuleInput {
    pub rule_id: []const u8,
    pub priority: i32 = 100,
    pub action_kind_pattern: []const u8,
    pub resource_pattern: []const u8 = "*",
    pub decision: PolicyDecision = .RequireApproval,
    pub risk_tier: RiskTier = .Medium,
    pub required_approvals: u16 = 1,
    pub allowed_roles: []const []const u8 = &.{},
    pub ttl_ms: i64 = 0,
    pub grant_ttl_ms: i64 = 0,
    pub allow_self_approval: bool = false,
    pub reason: []const u8 = "",
    pub enabled: bool = true,
}

pub struct ActionEvaluationInput {
    pub tenant_id: []const u8,
    pub action_kind: []const u8,
    pub resource_target: []const u8,
}

pub struct PolicyEvaluationResult {
    alloc: std.mem.Allocator,
    pub decision: PolicyDecision,
    pub risk_tier: RiskTier,
    pub required_approvals: u16,
    pub ttl_ms: i64,
    pub grant_ttl_ms: i64,
    pub allow_self_approval: bool,
    pub matched_rule_id: []u8,
    pub reason: []u8,
    pub allowed_roles: [][]u8,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        freeBytes(_.alloc, _.matched_rule_id);
        freeBytes(_.alloc, _.reason);
        freeStringSlice(_.alloc, _.allowed_roles);
    }

    ~init() {
        _.deinit();
    }
}

pub struct ApprovalRequestInput {
    pub tenant_id: []const u8,
    pub ticket_id: []const u8 = "",
    pub idempotency_key: []const u8 = "",
    pub agent_id: []const u8,
    pub requester_id: []const u8,
    pub session_id: []const u8 = "",
    pub channel_hint: []const u8 = "",
    pub action_kind: []const u8,
    pub resource_target: []const u8,
    pub action_preview: []const u8 = "",
    pub payload_bytes: []const u8 = "",
    pub justification: []const u8 = "",
    pub now_ms: i64,
    pub ttl_override_ms: i64 = 0,
    pub required_approvals_override: u16 = 0,
}

pub struct SubmitApprovalResult {
    alloc: std.mem.Allocator,
    pub decision: PolicyDecision,
    pub deduplicated: bool,
    pub ticket_id: []u8,
    pub status: TicketStatus,
    pub risk_tier: RiskTier,
    pub required_approvals: u16,
    pub expires_at_ms: i64,
    pub payload_hash: u64,
    pub payload_hash_hex: [16]u8,
    pub matched_rule_id: []u8,
    pub reason: []u8,
    pub grant_token: []u8,
    pub grant_expires_at_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        freeBytes(_.alloc, _.ticket_id);
        freeBytes(_.alloc, _.matched_rule_id);
        freeBytes(_.alloc, _.reason);
        freeBytes(_.alloc, _.grant_token);
    }

    ~init() {
        _.deinit();
    }
}

pub struct VoteInput {
    pub tenant_id: []const u8,
    pub ticket_id: []const u8,
    pub approver_id: []const u8,
    pub approver_role: []const u8 = "",
    pub decision: VoteDecision = .Approve,
    pub comment: []const u8 = "",
    pub now_ms: i64,
}

pub struct VoteOutcome {
    alloc: std.mem.Allocator,
    pub ticket_id: []u8,
    pub status: TicketStatus,
    pub approvals_count: u16,
    pub rejections_count: u16,
    pub required_approvals: u16,
    pub quorum_reached: bool,
    pub grant_token: []u8,
    pub grant_expires_at_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        freeBytes(_.alloc, _.ticket_id);
        freeBytes(_.alloc, _.grant_token);
    }

    ~init() {
        _.deinit();
    }
}

pub struct ConsumeGrantInput {
    pub tenant_id: []const u8,
    pub ticket_id: []const u8,
    pub grant_token: []const u8,
    pub payload_bytes: []const u8,
    pub executor_id: []const u8 = "",
    pub now_ms: i64,
}

pub struct ExecutionGrantReceipt {
    alloc: std.mem.Allocator,
    pub tenant_id: []u8,
    pub ticket_id: []u8,
    pub action_kind: []u8,
    pub resource_target: []u8,
    pub executor_id: []u8,
    pub payload_hash: u64,
    pub executed_at_ms: i64,
    pub approvals_count: u16,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        freeBytes(_.alloc, _.tenant_id);
        freeBytes(_.alloc, _.ticket_id);
        freeBytes(_.alloc, _.action_kind);
        freeBytes(_.alloc, _.resource_target);
        freeBytes(_.alloc, _.executor_id);
    }

    ~init() {
        _.deinit();
    }
}

pub struct VoteRecordView {
    pub approver_id: []u8,
    pub approver_role: []u8,
    pub decision: VoteDecision,
    pub comment: []u8,
    pub voted_at_ms: i64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.approver_id);
        freeBytes(alloc, _.approver_role);
        freeBytes(alloc, _.comment);
    }
}

pub struct ApprovalTicketView {
    alloc: std.mem.Allocator,
    pub tenant_id: []u8,
    pub ticket_id: []u8,
    pub idempotency_key: []u8,
    pub agent_id: []u8,
    pub requester_id: []u8,
    pub session_id: []u8,
    pub channel_hint: []u8,
    pub action_kind: []u8,
    pub resource_target: []u8,
    pub action_preview: []u8,
    pub justification: []u8,
    pub matched_rule_id: []u8,
    pub policy_reason: []u8,
    pub decision: PolicyDecision,
    pub risk_tier: RiskTier,
    pub status: TicketStatus,
    pub required_approvals: u16,
    pub approvals_count: u16,
    pub rejections_count: u16,
    pub allow_self_approval: bool,
    pub allowed_roles: [][]u8,
    pub payload_hash: u64,
    pub payload_hash_hex: [16]u8,
    pub created_at_ms: i64,
    pub updated_at_ms: i64,
    pub expires_at_ms: i64,
    pub grant_issued: bool,
    pub grant_consumed: bool,
    pub grant_expires_at_ms: i64,
    pub executed_at_ms: i64,
    pub executor_id: []u8,
    pub votes: []VoteRecordView,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        freeBytes(_.alloc, _.tenant_id);
        freeBytes(_.alloc, _.ticket_id);
        freeBytes(_.alloc, _.idempotency_key);
        freeBytes(_.alloc, _.agent_id);
        freeBytes(_.alloc, _.requester_id);
        freeBytes(_.alloc, _.session_id);
        freeBytes(_.alloc, _.channel_hint);
        freeBytes(_.alloc, _.action_kind);
        freeBytes(_.alloc, _.resource_target);
        freeBytes(_.alloc, _.action_preview);
        freeBytes(_.alloc, _.justification);
        freeBytes(_.alloc, _.matched_rule_id);
        freeBytes(_.alloc, _.policy_reason);
        freeStringSlice(_.alloc, _.allowed_roles);
        freeBytes(_.alloc, _.executor_id);
        let i: usize = 0;
        while (i < _.votes.len) {
            _.votes[i].deinit(_.alloc);
            i += 1;
        }
        unsafe {
            _.alloc.free(_.votes);
        }
    }

    ~init() {
        _.deinit();
    }
}

pub struct PolicyRuleView {
    pub rule_id: []u8,
    pub priority: i32,
    pub action_kind_pattern: []u8,
    pub resource_pattern: []u8,
    pub decision: PolicyDecision,
    pub risk_tier: RiskTier,
    pub required_approvals: u16,
    pub allowed_roles: [][]u8,
    pub ttl_ms: i64,
    pub grant_ttl_ms: i64,
    pub allow_self_approval: bool,
    pub reason: []u8,
    pub enabled: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.rule_id);
        freeBytes(alloc, _.action_kind_pattern);
        freeBytes(alloc, _.resource_pattern);
        freeStringSlice(alloc, _.allowed_roles);
        freeBytes(alloc, _.reason);
    }
}

pub struct PolicyRuleList {
    alloc: std.mem.Allocator,
    pub items: []PolicyRuleView,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit(_.alloc);
            i += 1;
        }
        unsafe {
            _.alloc.free(_.items);
        }
    }

    ~init() {
        _.deinit();
    }
}

pub struct TicketSummaryView {
    pub tenant_id: []u8,
    pub ticket_id: []u8,
    pub agent_id: []u8,
    pub requester_id: []u8,
    pub action_kind: []u8,
    pub resource_target: []u8,
    pub risk_tier: RiskTier,
    pub status: TicketStatus,
    pub approvals_count: u16,
    pub required_approvals: u16,
    pub expires_at_ms: i64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.tenant_id);
        freeBytes(alloc, _.ticket_id);
        freeBytes(alloc, _.agent_id);
        freeBytes(alloc, _.requester_id);
        freeBytes(alloc, _.action_kind);
        freeBytes(alloc, _.resource_target);
    }
}

pub struct TicketSummaryList {
    alloc: std.mem.Allocator,
    pub items: []TicketSummaryView,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit(_.alloc);
            i += 1;
        }
        unsafe {
            _.alloc.free(_.items);
        }
    }

    ~init() {
        _.deinit();
    }
}

pub struct AuditEventView {
    pub seq: u64,
    pub kind: AuditEventKind,
    pub timestamp_ms: i64,
    pub actor_id: []u8,
    pub target_id: []u8,
    pub detail: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.actor_id);
        freeBytes(alloc, _.target_id);
        freeBytes(alloc, _.detail);
    }
}

pub struct AuditEventList {
    alloc: std.mem.Allocator,
    pub items: []AuditEventView,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit(_.alloc);
            i += 1;
        }
        unsafe {
            _.alloc.free(_.items);
        }
    }

    ~init() {
        _.deinit();
    }
}

pub struct ApprovalCardOptions {
    pub now_ms: i64 = 0,
    pub include_command_hints: bool = true,
    pub include_payload_hash: bool = true,
    pub include_votes: bool = true,
    pub max_preview_chars: usize = 320,
}

pub struct ExpireSweepReport {
    pub scanned_tickets: usize,
    pub expired_tickets: usize,
}

pub struct HubStats {
    pub tenant_count: usize,
    pub rule_count: usize,
    pub ticket_count: usize,
    pub pending_tickets: usize,
    pub approved_tickets: usize,
    pub rejected_tickets: usize,
    pub expired_tickets: usize,
    pub cancelled_tickets: usize,
    pub executed_tickets: usize,
    pub total_votes: usize,
    pub audit_event_count: usize,
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub tenant_count: u16,
    pub ticket_count: u16,
    pub raw_fnv1a64: u64,
    pub compressed_fnv1a64: u64,
}

pub struct RestoreReport {
    pub tenants_restored: usize,
    pub rules_restored: usize,
    pub tickets_restored: usize,
    pub votes_restored: usize,
    pub audit_events_restored: usize,
    pub raw_bytes: usize,
    pub compressed_bytes: usize,
}

// ============================================================================
// 2. Hashing, Constant-Time Compare, Wildcard Matching & Binary Codec Helpers
// ============================================================================

/// Deterministic 64-bit FNV-1a hash over raw bytes.
pub fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= (data[i] as u64);
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

fn fnv1a64Feed(seed: u64, data: []const u8): u64 {
    let h: u64 = seed;
    let i: usize = 0;
    while (i < data.len) {
        h ^= (data[i] as u64);
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

fn splitmix64(x_in: u64): u64 {
    let z: u64 = x_in +% 0x9e3779b97f4a7c15;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

/// Formats a 64-bit hash into 16 lowercase hexadecimal characters.
pub fn formatHex64(val: u64): [16]u8 {
    const hex_chars: []const u8 = "0123456789abcdef";
    let out: [16]u8 = undefined;
    let i: usize = 0;
    while (i < 16) {
        const shift: u6 = @intCast((15 - i) * 4);
        const nibble: usize = ((val >> shift) & 0xf) as usize;
        out[i] = hex_chars[nibble];
        i += 1;
    }
    return out;
}

/// Computes the 64-bit FNV-1a payload digest used for tamper detection.
pub fn computePayloadHash(payload_bytes: []const u8): u64 {
    return fnv1a64(payload_bytes);
}

/// Constant-time byte slice equality comparison to resist timing side-channels.
pub fn constantTimeEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < a.len) {
        diff |= (a[i] ^ b[i]);
        i += 1;
    }
    return diff == 0;
}

/// Linear-time O(N + M) wildcard glob matcher supporting `*` (0+ chars) and `?`
/// (single char). Zero heap allocations and immune to catastrophic backtracking.
pub fn wildcardMatch(pattern: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize = 0;
    let has_star: bool = false;
    let match_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len and (pattern[pi] == '?' or pattern[pi] == text[ti])) {
            pi += 1;
            ti += 1;
        } else if (pi < pattern.len and pattern[pi] == '*') {
            has_star = true;
            star_pi = pi;
            match_ti = ti;
            pi += 1;
        } else if (has_star) {
            pi = star_pi + 1;
            match_ti += 1;
            ti = match_ti;
        } else {
            return false;
        }
    }

    while (pi < pattern.len and pattern[pi] == '*') {
        pi += 1;
    }
    return pi == pattern.len;
}

fn patternSpecificity(pattern: []const u8): usize {
    let score: usize = 0;
    let i: usize = 0;
    while (i < pattern.len) {
        const ch = pattern[i];
        if (ch == '*') {
            // Wildcard contributes zero specificity
        } else if (ch == '?') {
            score += 1;
        } else {
            score += 2;
        }
        i += 1;
    }
    return score;
}

fn decisionPrecedence(d: PolicyDecision): u8 {
    return switch (d) {
        .AutoDeny => 3,
        .RequireApproval => 2,
        .AutoAllow => 1,
    };
}

pub fn riskTierLabel(tier: RiskTier): []const u8 {
    return switch (tier) {
        .Low => "LOW",
        .Medium => "MEDIUM",
        .High => "HIGH",
        .Critical => "CRITICAL",
    };
}

pub fn ticketStatusLabel(status: TicketStatus): []const u8 {
    return switch (status) {
        .Pending => "PENDING",
        .Approved => "APPROVED",
        .Rejected => "REJECTED",
        .Expired => "EXPIRED",
        .Cancelled => "CANCELLED",
        .Executed => "EXECUTED",
    };
}

pub fn policyDecisionLabel(decision: PolicyDecision): []const u8 {
    return switch (decision) {
        .AutoAllow => "AUTO_ALLOW",
        .AutoDeny => "AUTO_DENY",
        .RequireApproval => "REQUIRE_APPROVAL",
    };
}

fn dupeBytes(alloc: std.mem.Allocator, src: []const u8): []u8! {
    return unsafe { alloc.dupe(u8, src) } catch return ApprovalGateError.OutOfMemory;
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    unsafe {
        alloc.free(s);
    }
}

fn dupeStringSlice(alloc: std.mem.Allocator, src: []const []const u8): [][]u8! {
    if (src.len == 0) {
        return unsafe { alloc.alloc([]u8, 0) } catch return ApprovalGateError.OutOfMemory;
    }
    let out = unsafe { alloc.alloc([]u8, src.len) } catch return ApprovalGateError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < built) {
            freeBytes(alloc, out[j]);
            j += 1;
        }
        unsafe {
            alloc.free(out);
        }
    }
    while (built < src.len) {
        out[built] = dupeBytes(alloc, src[built])?;
        built += 1;
    }
    return out;
}

fn dupeOwnedStringSlice(alloc: std.mem.Allocator, src: []const []u8): [][]u8! {
    if (src.len == 0) {
        return unsafe { alloc.alloc([]u8, 0) } catch return ApprovalGateError.OutOfMemory;
    }
    let out = unsafe { alloc.alloc([]u8, src.len) } catch return ApprovalGateError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < built) {
            freeBytes(alloc, out[j]);
            j += 1;
        }
        unsafe {
            alloc.free(out);
        }
    }
    while (built < src.len) {
        out[built] = dupeBytes(alloc, src[built])?;
        built += 1;
    }
    return out;
}

fn freeStringSlice(alloc: std.mem.Allocator, items: [][]u8) {
    let i: usize = 0;
    while (i < items.len) {
        freeBytes(alloc, items[i]);
        i += 1;
    }
    unsafe {
        alloc.free(items);
    }
}

fn roleIsAllowed(allowed_roles: []const []u8, approver_role: []const u8): bool {
    if (allowed_roles.len == 0) return true;
    if (approver_role.len == 0) return false;
    let i: usize = 0;
    while (i < allowed_roles.len) {
        if (std.mem.eql(u8, allowed_roles[i], "*") or std.mem.eql(u8, allowed_roles[i], approver_role)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn mintGrantToken(
    alloc: std.mem.Allocator,
    tenant_id: []const u8,
    ticket_id: []const u8,
    payload_hash: u64,
    nonce: u64,
    now_ms: i64,
): []u8! {
    let h1: u64 = FNV_OFFSET_BASIS;
    h1 = fnv1a64Feed(h1, "APG1_GRANT_V1|");
    h1 = fnv1a64Feed(h1, tenant_id);
    h1 = fnv1a64Feed(h1, "|");
    h1 = fnv1a64Feed(h1, ticket_id);
    h1 ^= payload_hash;
    h1 = splitmix64(h1 ^ nonce ^ @as(u64, @bitCast(now_ms)));

    let h2: u64 = splitmix64(h1 ^ (nonce *% 0x9e3779b97f4a7c15) ^ 0x517cc1b727220a95);

    const hex1 = formatHex64(h1);
    const hex2 = formatHex64(h2);

    const prefix: []const u8 = "apg_grant_";
    let buf = OwnedBytes.init(alloc);
    errdefer buf.deinit();
    buf.reserve(prefix.len + 32) catch return ApprovalGateError.OutOfMemory;
    buf.appendSlice(prefix) catch return ApprovalGateError.OutOfMemory;
    buf.appendSlice(hex1[0..16]) catch return ApprovalGateError.OutOfMemory;
    buf.appendSlice(hex2[0..16]) catch return ApprovalGateError.OutOfMemory;
    return buf.toOwnedSlice() catch return ApprovalGateError.OutOfMemory;
}

// ============================================================================
// 3. Binary Writer / Reader for "APG1" Archive Serialization
// ============================================================================

struct BinWriter {
    buf: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter { buf: OwnedBytes.init(alloc) };
    }

    fn deinit(*_) {
        _.buf.deinit();
    }

    fn writeU8(*_, v: u8): void! {
        _.buf.appendByte(v) catch return ApprovalGateError.OutOfMemory;
    }

    fn writeBool(*_, v: bool): void! {
        _.writeU8(if (v) 1 else 0)?;
    }

    fn writeU16LE(*_, v: u16): void! {
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(u16, tmp[0..2], v, .little);
        _.buf.appendSlice(tmp[0..2]) catch return ApprovalGateError.OutOfMemory;
    }

    fn writeU32LE(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, tmp[0..4], v, .little);
        _.buf.appendSlice(tmp[0..4]) catch return ApprovalGateError.OutOfMemory;
    }

    fn writeI32LE(*_, v: i32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(i32, tmp[0..4], v, .little);
        _.buf.appendSlice(tmp[0..4]) catch return ApprovalGateError.OutOfMemory;
    }

    fn writeU64LE(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, tmp[0..8], v, .little);
        _.buf.appendSlice(tmp[0..8]) catch return ApprovalGateError.OutOfMemory;
    }

    fn writeI64LE(*_, v: i64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(i64, tmp[0..8], v, .little);
        _.buf.appendSlice(tmp[0..8]) catch return ApprovalGateError.OutOfMemory;
    }

    fn writeStr(*_, s: []const u8): void! {
        if (s.len > std.math.maxInt(u32)) return ApprovalGateError.InvalidArchive;
        _.writeU32LE(@intCast(s.len))?;
        if (s.len > 0) {
            _.buf.appendSlice(s) catch return ApprovalGateError.OutOfMemory;
        }
    }

    fn writeStringSlice(*_, items: []const []u8): void! {
        if (items.len > std.math.maxInt(u16)) return ApprovalGateError.InvalidArchive;
        _.writeU16LE(@intCast(items.len))?;
        let i: usize = 0;
        while (i < items.len) {
            _.writeStr(items[i])?;
            i += 1;
        }
    }
}

struct BinReader {
    data: []const u8,
    pos: usize = 0,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return ApprovalGateError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readBool(*_): bool! {
        const b = _.readU8()?;
        if (b == 0) return false;
        if (b == 1) return true;
        return ApprovalGateError.InvalidArchive;
    }

    fn readU16LE(*_): u16! {
        if (_.pos + 2 > _.data.len) return ApprovalGateError.InvalidArchive;
        const v = std.mem.readInt(u16, _.data[_.pos .. _.pos + 2][0..2], .little);
        _.pos += 2;
        return v;
    }

    fn readU32LE(*_): u32! {
        if (_.pos + 4 > _.data.len) return ApprovalGateError.InvalidArchive;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readI32LE(*_): i32! {
        if (_.pos + 4 > _.data.len) return ApprovalGateError.InvalidArchive;
        const v = std.mem.readInt(i32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64LE(*_): u64! {
        if (_.pos + 8 > _.data.len) return ApprovalGateError.InvalidArchive;
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readI64LE(*_): i64! {
        if (_.pos + 8 > _.data.len) return ApprovalGateError.InvalidArchive;
        const v = std.mem.readInt(i64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readStrOwned(*_, alloc: std.mem.Allocator): []u8! {
        const n = (_.readU32LE()?) as usize;
        if (_.pos + n > _.data.len) return ApprovalGateError.InvalidArchive;
        const slice = _.data[_.pos .. _.pos + n];
        _.pos += n;
        return dupeBytes(alloc, slice);
    }

    fn readStringSliceOwned(*_, alloc: std.mem.Allocator): [][]u8! {
        const count = (_.readU16LE()?) as usize;
        if (count > DEFAULT_MAX_ROLES_PER_RULE * 4) return ApprovalGateError.InvalidArchive;
        let out = unsafe { alloc.alloc([]u8, count) } catch return ApprovalGateError.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < built) {
                freeBytes(alloc, out[j]);
                j += 1;
            }
            unsafe {
                alloc.free(out);
            }
        }
        while (built < count) {
            out[built] = _.readStrOwned(alloc)?;
            built += 1;
        }
        return out;
    }
}

fn decodePolicyDecision(raw: u8): PolicyDecision! {
    return switch (raw) {
        0 => .AutoAllow,
        1 => .AutoDeny,
        2 => .RequireApproval,
        else => ApprovalGateError.InvalidArchive,
    };
}

fn decodeRiskTier(raw: u8): RiskTier! {
    return switch (raw) {
        0 => .Low,
        1 => .Medium,
        2 => .High,
        3 => .Critical,
        else => ApprovalGateError.InvalidArchive,
    };
}

fn decodeTicketStatus(raw: u8): TicketStatus! {
    return switch (raw) {
        0 => .Pending,
        1 => .Approved,
        2 => .Rejected,
        3 => .Expired,
        4 => .Cancelled,
        5 => .Executed,
        else => ApprovalGateError.InvalidArchive,
    };
}

fn decodeVoteDecision(raw: u8): VoteDecision! {
    return switch (raw) {
        0 => .Approve,
        1 => .Reject,
        else => ApprovalGateError.InvalidArchive,
    };
}

fn decodeAuditEventKind(raw: u8): AuditEventKind! {
    return switch (raw) {
        0 => .PolicyAdded,
        1 => .PolicyRemoved,
        2 => .TicketSubmitted,
        3 => .VoteCast,
        4 => .TicketApproved,
        5 => .TicketRejected,
        6 => .TicketExpired,
        7 => .TicketCancelled,
        8 => .GrantConsumed,
        else => ApprovalGateError.InvalidArchive,
    };
}

/// Inspects and validates an `"APG1"` archive header and compressed payload
/// checksum without decompressing the body.
pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < APG_HEADER_SIZE) return ApprovalGateError.InvalidArchive;
    if (!std.mem.eql(u8, archive[0..4], APG_MAGIC)) return ApprovalGateError.InvalidArchive;

    const version = archive[4];
    if (version != APG_VERSION) return ApprovalGateError.UnsupportedArchiveVersion;

    const flags = archive[5];
    if ((flags & APG_FLAG_ZSTD) == 0) return ApprovalGateError.InvalidArchive;

    const raw_size = std.mem.readInt(u32, archive[8..12], .little);
    const comp_size = std.mem.readInt(u32, archive[12..16], .little);
    const tenant_count = std.mem.readInt(u16, archive[16..18], .little);
    const ticket_count = std.mem.readInt(u16, archive[18..20], .little);
    const raw_hash = std.mem.readInt(u64, archive[20..28], .little);
    const comp_hash = std.mem.readInt(u64, archive[28..36], .little);

    if (archive.len != APG_HEADER_SIZE + (comp_size as usize)) {
        return ApprovalGateError.InvalidArchive;
    }

    const comp_payload = archive[APG_HEADER_SIZE..];
    if (fnv1a64(comp_payload) != comp_hash) {
        return ApprovalGateError.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: comp_size,
        tenant_count: tenant_count,
        ticket_count: ticket_count,
        raw_fnv1a64: raw_hash,
        compressed_fnv1a64: comp_hash,
    };
}

// ============================================================================
// 4. Internal State Models (Owned, Deterministic RAII Cleanup)
// ============================================================================

struct PolicyRuleState {
    rule_id: []u8,
    priority: i32,
    action_kind_pattern: []u8,
    resource_pattern: []u8,
    decision: PolicyDecision,
    risk_tier: RiskTier,
    required_approvals: u16,
    allowed_roles: [][]u8,
    ttl_ms: i64,
    grant_ttl_ms: i64,
    allow_self_approval: bool,
    reason: []u8,
    enabled: bool,
    order_seq: u64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.rule_id);
        freeBytes(alloc, _.action_kind_pattern);
        freeBytes(alloc, _.resource_pattern);
        freeStringSlice(alloc, _.allowed_roles);
        freeBytes(alloc, _.reason);
    }

    fn toView(alloc: std.mem.Allocator): PolicyRuleView! {
        const rid = dupeBytes(alloc, _.rule_id)?;
        errdefer freeBytes(alloc, rid);
        const ap = dupeBytes(alloc, _.action_kind_pattern)?;
        errdefer freeBytes(alloc, ap);
        const rp = dupeBytes(alloc, _.resource_pattern)?;
        errdefer freeBytes(alloc, rp);
        const roles = dupeOwnedStringSlice(alloc, _.allowed_roles)?;
        errdefer freeStringSlice(alloc, roles);
        const rsn = dupeBytes(alloc, _.reason)?;
        return PolicyRuleView {
            rule_id: rid,
            priority: _.priority,
            action_kind_pattern: ap,
            resource_pattern: rp,
            decision: _.decision,
            risk_tier: _.risk_tier,
            required_approvals: _.required_approvals,
            allowed_roles: roles,
            ttl_ms: _.ttl_ms,
            grant_ttl_ms: _.grant_ttl_ms,
            allow_self_approval: _.allow_self_approval,
            reason: rsn,
            enabled: _.enabled,
        };
    }
}

struct VoteRecordState {
    approver_id: []u8,
    approver_role: []u8,
    decision: VoteDecision,
    comment: []u8,
    voted_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.approver_id);
        freeBytes(alloc, _.approver_role);
        freeBytes(alloc, _.comment);
    }

    fn toView(alloc: std.mem.Allocator): VoteRecordView! {
        const aid = dupeBytes(alloc, _.approver_id)?;
        errdefer freeBytes(alloc, aid);
        const arole = dupeBytes(alloc, _.approver_role)?;
        errdefer freeBytes(alloc, arole);
        const cmt = dupeBytes(alloc, _.comment)?;
        return VoteRecordView {
            approver_id: aid,
            approver_role: arole,
            decision: _.decision,
            comment: cmt,
            voted_at_ms: _.voted_at_ms,
        };
    }
}

struct ApprovalTicketState {
    ticket_id: []u8,
    idempotency_key: []u8,
    agent_id: []u8,
    requester_id: []u8,
    session_id: []u8,
    channel_hint: []u8,
    action_kind: []u8,
    resource_target: []u8,
    action_preview: []u8,
    justification: []u8,
    matched_rule_id: []u8,
    policy_reason: []u8,
    decision: PolicyDecision,
    risk_tier: RiskTier,
    status: TicketStatus,
    required_approvals: u16,
    approvals_count: u16,
    rejections_count: u16,
    allow_self_approval: bool,
    allowed_roles: [][]u8,
    payload_hash: u64,
    created_at_ms: i64,
    updated_at_ms: i64,
    expires_at_ms: i64,
    grant_ttl_ms: i64,
    grant_token: []u8,
    grant_issued: bool,
    grant_consumed: bool,
    grant_expires_at_ms: i64,
    executed_at_ms: i64,
    executor_id: []u8,
    votes: ManagedVec<VoteRecordState>,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.ticket_id);
        freeBytes(alloc, _.idempotency_key);
        freeBytes(alloc, _.agent_id);
        freeBytes(alloc, _.requester_id);
        freeBytes(alloc, _.session_id);
        freeBytes(alloc, _.channel_hint);
        freeBytes(alloc, _.action_kind);
        freeBytes(alloc, _.resource_target);
        freeBytes(alloc, _.action_preview);
        freeBytes(alloc, _.justification);
        freeBytes(alloc, _.matched_rule_id);
        freeBytes(alloc, _.policy_reason);
        freeStringSlice(alloc, _.allowed_roles);
        freeBytes(alloc, _.grant_token);
        freeBytes(alloc, _.executor_id);
        let i: usize = 0;
        while (i < _.votes.items.len) {
            _.votes.items[i].deinit(alloc);
            i += 1;
        }
        _.votes.deinit();
    }

    fn hasVoted(approver_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.votes.items.len) {
            if (std.mem.eql(u8, _.votes.items[i].approver_id, approver_id)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    fn toView(alloc: std.mem.Allocator, tenant_id: []const u8): ApprovalTicketView! {
        const tid = dupeBytes(alloc, tenant_id)?;
        errdefer freeBytes(alloc, tid);
        const tkid = dupeBytes(alloc, _.ticket_id)?;
        errdefer freeBytes(alloc, tkid);
        const idem = dupeBytes(alloc, _.idempotency_key)?;
        errdefer freeBytes(alloc, idem);
        const ag = dupeBytes(alloc, _.agent_id)?;
        errdefer freeBytes(alloc, ag);
        const req = dupeBytes(alloc, _.requester_id)?;
        errdefer freeBytes(alloc, req);
        const sess = dupeBytes(alloc, _.session_id)?;
        errdefer freeBytes(alloc, sess);
        const ch = dupeBytes(alloc, _.channel_hint)?;
        errdefer freeBytes(alloc, ch);
        const ak = dupeBytes(alloc, _.action_kind)?;
        errdefer freeBytes(alloc, ak);
        const rt = dupeBytes(alloc, _.resource_target)?;
        errdefer freeBytes(alloc, rt);
        const prev = dupeBytes(alloc, _.action_preview)?;
        errdefer freeBytes(alloc, prev);
        const just = dupeBytes(alloc, _.justification)?;
        errdefer freeBytes(alloc, just);
        const mrid = dupeBytes(alloc, _.matched_rule_id)?;
        errdefer freeBytes(alloc, mrid);
        const prsn = dupeBytes(alloc, _.policy_reason)?;
        errdefer freeBytes(alloc, prsn);
        const roles = dupeOwnedStringSlice(alloc, _.allowed_roles)?;
        errdefer freeStringSlice(alloc, roles);
        const ex = dupeBytes(alloc, _.executor_id)?;
        errdefer freeBytes(alloc, ex);

        let votes_out = unsafe { alloc.alloc(VoteRecordView, _.votes.items.len) } catch return ApprovalGateError.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < built) {
                votes_out[j].deinit(alloc);
                j += 1;
            }
            unsafe {
                alloc.free(votes_out);
            }
        }
        while (built < _.votes.items.len) {
            votes_out[built] = _.votes.items[built].toView(alloc)?;
            built += 1;
        }

        return ApprovalTicketView {
            alloc: alloc,
            tenant_id: tid,
            ticket_id: tkid,
            idempotency_key: idem,
            agent_id: ag,
            requester_id: req,
            session_id: sess,
            channel_hint: ch,
            action_kind: ak,
            resource_target: rt,
            action_preview: prev,
            justification: just,
            matched_rule_id: mrid,
            policy_reason: prsn,
            decision: _.decision,
            risk_tier: _.risk_tier,
            status: _.status,
            required_approvals: _.required_approvals,
            approvals_count: _.approvals_count,
            rejections_count: _.rejections_count,
            allow_self_approval: _.allow_self_approval,
            allowed_roles: roles,
            payload_hash: _.payload_hash,
            payload_hash_hex: formatHex64(_.payload_hash),
            created_at_ms: _.created_at_ms,
            updated_at_ms: _.updated_at_ms,
            expires_at_ms: _.expires_at_ms,
            grant_issued: _.grant_issued,
            grant_consumed: _.grant_consumed,
            grant_expires_at_ms: _.grant_expires_at_ms,
            executed_at_ms: _.executed_at_ms,
            executor_id: ex,
            votes: votes_out,
            freed: false,
        };
    }
}

struct AuditEventState {
    seq: u64,
    kind: AuditEventKind,
    timestamp_ms: i64,
    actor_id: []u8,
    target_id: []u8,
    detail: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.actor_id);
        freeBytes(alloc, _.target_id);
        freeBytes(alloc, _.detail);
    }

    fn toView(alloc: std.mem.Allocator): AuditEventView! {
        const actor = dupeBytes(alloc, _.actor_id)?;
        errdefer freeBytes(alloc, actor);
        const target = dupeBytes(alloc, _.target_id)?;
        errdefer freeBytes(alloc, target);
        const det = dupeBytes(alloc, _.detail)?;
        return AuditEventView {
            seq: _.seq,
            kind: _.kind,
            timestamp_ms: _.timestamp_ms,
            actor_id: actor,
            target_id: target,
            detail: det,
        };
    }
}

struct TenantApprovalState {
    tenant_id: []u8,
    next_rule_seq: u64 = 1,
    next_ticket_seq: u64 = 1,
    next_grant_nonce: u64 = 1,
    next_audit_seq: u64 = 1,
    rules: ManagedVec<PolicyRuleState>,
    tickets: ManagedVec<ApprovalTicketState>,
    audit_events: ManagedVec<AuditEventState>,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.tenant_id);
        let i: usize = 0;
        while (i < _.rules.items.len) {
            _.rules.items[i].deinit(alloc);
            i += 1;
        }
        _.rules.deinit();

        let j: usize = 0;
        while (j < _.tickets.items.len) {
            _.tickets.items[j].deinit(alloc);
            j += 1;
        }
        _.tickets.deinit();

        let k: usize = 0;
        while (k < _.audit_events.items.len) {
            _.audit_events.items[k].deinit(alloc);
            k += 1;
        }
        _.audit_events.deinit();
    }

    fn findRuleIndex(rule_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.rules.items.len) {
            if (std.mem.eql(u8, _.rules.items[i].rule_id, rule_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findTicketIndex(ticket_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tickets.items.len) {
            if (std.mem.eql(u8, _.tickets.items[i].ticket_id, ticket_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findTicketByIdempotencyKey(key: []const u8): usize? {
        if (key.len == 0) return null;
        let i: usize = 0;
        while (i < _.tickets.items.len) {
            if (_.tickets.items[i].idempotency_key.len > 0 and
                std.mem.eql(u8, _.tickets.items[i].idempotency_key, key))
            {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn appendAudit(
        *_,
        alloc: std.mem.Allocator,
        max_events: usize,
        kind: AuditEventKind,
        timestamp_ms: i64,
        actor_id: []const u8,
        target_id: []const u8,
        detail: []const u8,
    ): void! {
        if (max_events == 0) return;
        const actor = dupeBytes(alloc, actor_id)?;
        errdefer freeBytes(alloc, actor);
        const target = dupeBytes(alloc, target_id)?;
        errdefer freeBytes(alloc, target);
        const det = dupeBytes(alloc, detail)?;
        errdefer freeBytes(alloc, det);

        const seq = _.next_audit_seq;
        _.next_audit_seq += 1;

        if (_.audit_events.items.len >= max_events) {
            if (oldest := _.audit_events.orderedRemove(0)) {
                let mut_oldest = oldest;
                mut_oldest.deinit(alloc);
            }
        }

        _.audit_events.push(AuditEventState {
            seq: seq,
            kind: kind,
            timestamp_ms: timestamp_ms,
            actor_id: actor,
            target_id: target,
            detail: det,
        }) catch return ApprovalGateError.OutOfMemory;
    }
}

// ============================================================================
// 5. Structured IM / WebChat Approval Card Markdown Renderer
// ============================================================================

fn appendBuf(buf: *OwnedBytes, s: []const u8): void! {
    buf.appendSlice(s) catch return ApprovalGateError.OutOfMemory;
}

fn appendInt(buf: *OwnedBytes, val: i64): void! {
    let tmp: [32]u8 = undefined;
    const text = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return ApprovalGateError.OutOfMemory;
    appendBuf(buf, text)?;
}

fn appendUsize(buf: *OwnedBytes, val: usize): void! {
    let tmp: [32]u8 = undefined;
    const text = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return ApprovalGateError.OutOfMemory;
    appendBuf(buf, text)?;
}

/// Renders a structured Markdown approval card suitable for Telegram, Slack,
/// Discord, and WebChat directly from an `ApprovalTicketView`.
pub fn renderApprovalCardMarkdown(
    alloc: std.mem.Allocator,
    ticket: *const ApprovalTicketView,
    options: ApprovalCardOptions,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    // Header banner with Risk Tier and Ticket Status
    appendBuf(&out, "### [")?;
    appendBuf(&out, riskTierLabel(ticket.risk_tier))?;
    appendBuf(&out, "] Approval Request — `")?;
    appendBuf(&out, ticket.ticket_id)?;
    appendBuf(&out, "` (")?;
    appendBuf(&out, ticketStatusLabel(ticket.status))?;
    appendBuf(&out, ")\n\n")?;

    // Metadata summary table
    appendBuf(&out, "- **Tenant**: `")?;
    appendBuf(&out, ticket.tenant_id)?;
    appendBuf(&out, "`\n")?;

    appendBuf(&out, "- **Agent / Requester**: `")?;
    appendBuf(&out, ticket.agent_id)?;
    appendBuf(&out, "` / `")?;
    appendBuf(&out, ticket.requester_id)?;
    appendBuf(&out, "`\n")?;

    appendBuf(&out, "- **Action**: `")?;
    appendBuf(&out, ticket.action_kind)?;
    appendBuf(&out, "` -> `")?;
    appendBuf(&out, ticket.resource_target)?;
    appendBuf(&out, "`\n")?;

    if (ticket.matched_rule_id.len > 0) {
        appendBuf(&out, "- **Matched Policy**: `")?;
        appendBuf(&out, ticket.matched_rule_id)?;
        appendBuf(&out, "`")?;
        if (ticket.policy_reason.len > 0) {
            appendBuf(&out, " — ")?;
            appendBuf(&out, ticket.policy_reason)?;
        }
        appendBuf(&out, "\n")?;
    }

    // Quorum progress line
    appendBuf(&out, "- **Quorum**: ")?;
    appendUsize(&out, ticket.approvals_count as usize)?;
    appendBuf(&out, " / ")?;
    appendUsize(&out, ticket.required_approvals as usize)?;
    appendBuf(&out, " approvals")?;
    if (ticket.rejections_count > 0) {
        appendBuf(&out, " (")?;
        appendUsize(&out, ticket.rejections_count as usize)?;
        appendBuf(&out, " rejected)")?;
    }
    appendBuf(&out, " `[")?;
    const total_slots: usize = if (ticket.required_approvals == 0) 1 else (ticket.required_approvals as usize);
    const filled_slots: usize = if ((ticket.approvals_count as usize) > total_slots) total_slots else (ticket.approvals_count as usize);
    let si: usize = 0;
    while (si < total_slots) {
        if (si < filled_slots) {
            appendBuf(&out, "#")?;
        } else {
            appendBuf(&out, "-")?;
        }
        si += 1;
    }
    appendBuf(&out, "]`\n")?;

    if (ticket.allowed_roles.len > 0) {
        appendBuf(&out, "- **Allowed Roles**: ")?;
        let ri: usize = 0;
        while (ri < ticket.allowed_roles.len) {
            if (ri > 0) appendBuf(&out, ", ")?;
            appendBuf(&out, "`")?;
            appendBuf(&out, ticket.allowed_roles[ri])?;
            appendBuf(&out, "`")?;
            ri += 1;
        }
        appendBuf(&out, "\n")?;
    }

    // Expiry timestamp & remaining window
    appendBuf(&out, "- **Expires At (ms)**: `")?;
    appendInt(&out, ticket.expires_at_ms)?;
    appendBuf(&out, "`")?;
    if (options.now_ms > 0) {
        const rem_ms = ticket.expires_at_ms - options.now_ms;
        if (rem_ms > 0) {
            const rem_sec = @divTrunc(rem_ms, 1000);
            appendBuf(&out, " (")?;
            appendInt(&out, rem_sec)?;
            appendBuf(&out, "s remaining)")?;
        } else {
            appendBuf(&out, " (expired)")?;
        }
    }
    appendBuf(&out, "\n")?;

    if (options.include_payload_hash) {
        appendBuf(&out, "- **Payload Digest**: `fnv1a64:")?;
        appendBuf(&out, ticket.payload_hash_hex[0..16])?;
        appendBuf(&out, "`\n")?;
    }

    if (ticket.justification.len > 0) {
        appendBuf(&out, "\n**Justification**: ")?;
        appendBuf(&out, ticket.justification)?;
        appendBuf(&out, "\n")?;
    }

    if (ticket.action_preview.len > 0) {
        appendBuf(&out, "\n**Action Preview**:\n```text\n")?;
        const max_len = if (options.max_preview_chars == 0) ticket.action_preview.len else options.max_preview_chars;
        if (ticket.action_preview.len <= max_len) {
            appendBuf(&out, ticket.action_preview)?;
        } else {
            appendBuf(&out, ticket.action_preview[0..max_len])?;
            appendBuf(&out, "...(truncated)")?;
        }
        appendBuf(&out, "\n```\n")?;
    }

    if (options.include_votes and ticket.votes.len > 0) {
        appendBuf(&out, "\n**Votes**:\n")?;
        let vi: usize = 0;
        while (vi < ticket.votes.len) {
            const v = ticket.votes[vi];
            appendBuf(&out, "- ")?;
            appendBuf(&out, if (v.decision == .Approve) "[APPROVE] `" else "[REJECT] `")?;
            appendBuf(&out, v.approver_id)?;
            appendBuf(&out, "`")?;
            if (v.approver_role.len > 0) {
                appendBuf(&out, " (")?;
                appendBuf(&out, v.approver_role)?;
                appendBuf(&out, ")")?;
            }
            if (v.comment.len > 0) {
                appendBuf(&out, ": ")?;
                appendBuf(&out, v.comment)?;
            }
            appendBuf(&out, "\n")?;
            vi += 1;
        }
    }

    if (options.include_command_hints and ticket.status == .Pending) {
        appendBuf(&out, "\n> Reply `/approve ")?;
        appendBuf(&out, ticket.ticket_id)?;
        appendBuf(&out, "` or `/reject ")?;
        appendBuf(&out, ticket.ticket_id)?;
        appendBuf(&out, " <reason>`\n")?;
    }

    return out.toOwnedSlice() catch return ApprovalGateError.OutOfMemory;
}

// ============================================================================
// 6. Multi-Tenant Approval Gate Hub
// ============================================================================

pub struct ApprovalGateHub {
    alloc: std.mem.Allocator,
    config: ApprovalGateConfig,
    tenants: ManagedVec<TenantApprovalState>,
    freed: bool = false,

    pub static fn init(alloc: std.mem.Allocator): ApprovalGateHub {
        return ApprovalGateHub {
            alloc: alloc,
            config: ApprovalGateConfig {},
            tenants: ManagedVec<TenantApprovalState>.init(alloc),
            freed: false,
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: ApprovalGateConfig): ApprovalGateHub! {
        config.validate()?;
        return ApprovalGateHub {
            alloc: alloc,
            config: config,
            tenants: ManagedVec<TenantApprovalState>.init(alloc),
            freed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit();
    }

    ~init() {
        _.deinit();
    }

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn getOrCreateTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return idx;
        }
        if (_.tenants.items.len >= _.config.max_tenants) {
            return ApprovalGateError.TenantCapacityExceeded;
        }
        const tid = dupeBytes(_.alloc, tenant_id)?;
        errdefer freeBytes(_.alloc, tid);
        _.tenants.push(TenantApprovalState {
            tenant_id: tid,
            rules: ManagedVec<PolicyRuleState>.init(_.alloc),
            tickets: ManagedVec<ApprovalTicketState>.init(_.alloc),
            audit_events: ManagedVec<AuditEventState>.init(_.alloc),
        }) catch return ApprovalGateError.OutOfMemory;
        return _.tenants.items.len - 1;
    }

    // ------------------------------------------------------------------------
    // 6.1 Policy Rule Management & Evaluation
    // ------------------------------------------------------------------------

    fn validateRuleInput(input: PolicyRuleInput): void! {
        if (input.rule_id.len == 0) return ApprovalGateError.EmptyRuleId;
        if (input.action_kind_pattern.len == 0) return ApprovalGateError.EmptyActionPattern;
        if (input.resource_pattern.len == 0) return ApprovalGateError.EmptyActionPattern;
        if (input.decision == .RequireApproval and input.required_approvals == 0) {
            return ApprovalGateError.InvalidQuorum;
        }
        if (input.allowed_roles.len > DEFAULT_MAX_ROLES_PER_RULE) {
            return ApprovalGateError.RoleCapacityExceeded;
        }
        if (input.ttl_ms < 0 or input.grant_ttl_ms < 0) {
            return ApprovalGateError.InvalidTtl;
        }
    }

    fn buildRuleState(input: PolicyRuleInput, seq: u64): PolicyRuleState! {
        const rid = dupeBytes(_.alloc, input.rule_id)?;
        errdefer freeBytes(_.alloc, rid);
        const ap = dupeBytes(_.alloc, input.action_kind_pattern)?;
        errdefer freeBytes(_.alloc, ap);
        const rp = dupeBytes(_.alloc, input.resource_pattern)?;
        errdefer freeBytes(_.alloc, rp);
        const roles = dupeStringSlice(_.alloc, input.allowed_roles)?;
        errdefer freeStringSlice(_.alloc, roles);
        const rsn = dupeBytes(_.alloc, input.reason)?;
        return PolicyRuleState {
            rule_id: rid,
            priority: input.priority,
            action_kind_pattern: ap,
            resource_pattern: rp,
            decision: input.decision,
            risk_tier: input.risk_tier,
            required_approvals: if (input.decision == .RequireApproval) input.required_approvals else 0,
            allowed_roles: roles,
            ttl_ms: input.ttl_ms,
            grant_ttl_ms: input.grant_ttl_ms,
            allow_self_approval: input.allow_self_approval,
            reason: rsn,
            enabled: input.enabled,
            order_seq: seq,
        };
    }

    /// Registers a new policy rule for a tenant. Fails if `rule_id` already exists.
    pub fn addPolicyRule(*_, tenant_id: []const u8, input: PolicyRuleInput): void! {
        _.validateRuleInput(input)?;
        const t_idx = _.getOrCreateTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        if (tenant.findRuleIndex(input.rule_id) != null) {
            return ApprovalGateError.RuleAlreadyExists;
        }
        if (tenant.rules.items.len >= _.config.max_rules_per_tenant) {
            return ApprovalGateError.RuleCapacityExceeded;
        }
        const seq = tenant.next_rule_seq;
        let rule = _.buildRuleState(input, seq)?;
        errdefer rule.deinit(_.alloc);

        tenant.rules.push(rule) catch return ApprovalGateError.OutOfMemory;
        tenant.next_rule_seq += 1;
        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .PolicyAdded,
            0,
            "policy_admin",
            input.rule_id,
            policyDecisionLabel(input.decision),
        )?;
    }

    /// Inserts or replaces an existing policy rule by `rule_id`.
    pub fn upsertPolicyRule(*_, tenant_id: []const u8, input: PolicyRuleInput): void! {
        _.validateRuleInput(input)?;
        const t_idx = _.getOrCreateTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        if (r_idx := tenant.findRuleIndex(input.rule_id)) {
            const old_seq = tenant.rules.items[r_idx].order_seq;
            const replacement = _.buildRuleState(input, old_seq)?;
            tenant.rules.items[r_idx].deinit(_.alloc);
            tenant.rules.items[r_idx] = replacement;
            return;
        }
        if (tenant.rules.items.len >= _.config.max_rules_per_tenant) {
            return ApprovalGateError.RuleCapacityExceeded;
        }
        const seq = tenant.next_rule_seq;
        let rule = _.buildRuleState(input, seq)?;
        errdefer rule.deinit(_.alloc);
        tenant.rules.push(rule) catch return ApprovalGateError.OutOfMemory;
        tenant.next_rule_seq += 1;
    }

    /// Enables or disables a policy rule without deleting it.
    pub fn setPolicyRuleEnabled(*_, tenant_id: []const u8, rule_id: []const u8, enabled: bool): void! {
        if (tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        if (rule_id.len == 0) return ApprovalGateError.EmptyRuleId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ApprovalGateError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const r_idx = tenant.findRuleIndex(rule_id) orelse return ApprovalGateError.RuleNotFound;
        tenant.rules.items[r_idx].enabled = enabled;
    }

    /// Removes a policy rule from a tenant.
    pub fn removePolicyRule(*_, tenant_id: []const u8, rule_id: []const u8): void! {
        if (tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        if (rule_id.len == 0) return ApprovalGateError.EmptyRuleId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ApprovalGateError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const r_idx = tenant.findRuleIndex(rule_id) orelse return ApprovalGateError.RuleNotFound;
        if (removed := tenant.rules.orderedRemove(r_idx)) {
            let mut_removed = removed;
            mut_removed.deinit(_.alloc);
        }
        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .PolicyRemoved,
            0,
            "policy_admin",
            rule_id,
            "removed",
        )?;
    }

    /// Lists all configured policy rules for a tenant.
    pub fn listPolicyRules(out_alloc: std.mem.Allocator, tenant_id: []const u8): PolicyRuleList! {
        if (tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ApprovalGateError.TenantNotFound;
        const tenant = &_.tenants.items[t_idx];
        let items = unsafe { out_alloc.alloc(PolicyRuleView, tenant.rules.items.len) } catch return ApprovalGateError.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < built) {
                items[j].deinit(out_alloc);
                j += 1;
            }
            unsafe {
                out_alloc.free(items);
            }
        }
        while (built < tenant.rules.items.len) {
            items[built] = tenant.rules.items[built].toView(out_alloc)?;
            built += 1;
        }
        return PolicyRuleList {
            alloc: out_alloc,
            items: items,
            freed: false,
        };
    }

    fn ruleBeats(candidate: *const PolicyRuleState, best: *const PolicyRuleState): bool {
        if (candidate.priority != best.priority) {
            return candidate.priority > best.priority;
        }
        const cand_prec = decisionPrecedence(candidate.decision);
        const best_prec = decisionPrecedence(best.decision);
        if (cand_prec != best_prec) {
            return cand_prec > best_prec;
        }
        const cand_spec = patternSpecificity(candidate.action_kind_pattern) +
            patternSpecificity(candidate.resource_pattern);
        const best_spec = patternSpecificity(best.action_kind_pattern) +
            patternSpecificity(best.resource_pattern);
        if (cand_spec != best_spec) {
            return cand_spec > best_spec;
        }
        return candidate.order_seq < best.order_seq;
    }

    fn findBestMatchingRule(
        tenant: *const TenantApprovalState,
        action_kind: []const u8,
        resource_target: []const u8,
    ): usize? {
        let best_idx: usize? = null;
        let i: usize = 0;
        while (i < tenant.rules.items.len) {
            const r = &tenant.rules.items[i];
            if (r.enabled and
                wildcardMatch(r.action_kind_pattern, action_kind) and
                wildcardMatch(r.resource_pattern, resource_target))
            {
                if (b_idx := best_idx) {
                    if (_.ruleBeats(r, &tenant.rules.items[b_idx])) {
                        best_idx = i;
                    }
                } else {
                    best_idx = i;
                }
            }
            i += 1;
        }
        return best_idx;
    }

    /// Evaluates an action against a tenant's policy table without mutating state.
    pub fn evaluateAction(
        out_alloc: std.mem.Allocator,
        input: ActionEvaluationInput,
    ): PolicyEvaluationResult! {
        if (input.tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        if (input.action_kind.len == 0) return ApprovalGateError.EmptyActionKind;
        if (input.resource_target.len == 0) return ApprovalGateError.EmptyResourceTarget;

        if (t_idx := _.findTenantIndex(input.tenant_id)) {
            const tenant = &_.tenants.items[t_idx];
            if (r_idx := _.findBestMatchingRule(tenant, input.action_kind, input.resource_target)) {
                const rule = &tenant.rules.items[r_idx];
                const mrid = dupeBytes(out_alloc, rule.rule_id)?;
                errdefer freeBytes(out_alloc, mrid);
                const rsn = dupeBytes(out_alloc, rule.reason)?;
                errdefer freeBytes(out_alloc, rsn);
                const roles = dupeOwnedStringSlice(out_alloc, rule.allowed_roles)?;
                return PolicyEvaluationResult {
                    alloc: out_alloc,
                    decision: rule.decision,
                    risk_tier: rule.risk_tier,
                    required_approvals: rule.required_approvals,
                    ttl_ms: if (rule.ttl_ms > 0) rule.ttl_ms else _.config.default_ticket_ttl_ms,
                    grant_ttl_ms: if (rule.grant_ttl_ms > 0) rule.grant_ttl_ms else _.config.default_grant_ttl_ms,
                    allow_self_approval: rule.allow_self_approval or _.config.allow_self_approval,
                    matched_rule_id: mrid,
                    reason: rsn,
                    allowed_roles: roles,
                    freed: false,
                };
            }
        }

        // Default fallback policy when no tenant rule matches
        const mrid = dupeBytes(out_alloc, "")?;
        errdefer freeBytes(out_alloc, mrid);
        const rsn = dupeBytes(out_alloc, "default_policy")?;
        errdefer freeBytes(out_alloc, rsn);
        const roles = unsafe { out_alloc.alloc([]u8, 0) } catch return ApprovalGateError.OutOfMemory;
        return PolicyEvaluationResult {
            alloc: out_alloc,
            decision: _.config.default_decision,
            risk_tier: _.config.default_risk_tier,
            required_approvals: if (_.config.default_decision == .RequireApproval) _.config.default_required_approvals else 0,
            ttl_ms: _.config.default_ticket_ttl_ms,
            grant_ttl_ms: _.config.default_grant_ttl_ms,
            allow_self_approval: _.config.allow_self_approval,
            matched_rule_id: mrid,
            reason: rsn,
            allowed_roles: roles,
            freed: false,
        };
    }

    // ------------------------------------------------------------------------
    // 6.2 Approval Submission, Idempotency & Multi-Approver Quorum Voting
    // ------------------------------------------------------------------------

    static fn formatAutoTicketId(alloc: std.mem.Allocator, seq: u64): []u8! {
        let tmp: [40]u8 = undefined;
        const text = std.fmt.bufPrint(&tmp, "apg-{d}", .{seq}) catch return ApprovalGateError.OutOfMemory;
        return dupeBytes(alloc, text);
    }

    /// Evaluates policy and submits an approval ticket (or returns an existing
    /// idempotent ticket if `idempotency_key` matches with identical payload).
    ///
    /// - `AutoAllow`: creates an `Approved` ticket and immediately issues a
    ///   one-time `grant_token` so downstream execution uses one unified flow.
    /// - `AutoDeny`: creates a `Rejected` audit ticket with no grant token.
    /// - `RequireApproval`: creates a `Pending` ticket awaiting human Quorum.
    pub fn submitApproval(
        *_,
        out_alloc: std.mem.Allocator,
        input: ApprovalRequestInput,
    ): SubmitApprovalResult! {
        if (input.tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        if (input.agent_id.len == 0) return ApprovalGateError.EmptyAgentId;
        if (input.requester_id.len == 0) return ApprovalGateError.EmptyRequesterId;
        if (input.action_kind.len == 0) return ApprovalGateError.EmptyActionKind;
        if (input.resource_target.len == 0) return ApprovalGateError.EmptyResourceTarget;
        if (input.ttl_override_ms < 0) return ApprovalGateError.InvalidTtl;

        const payload_hash = computePayloadHash(input.payload_bytes);
        const t_idx = _.getOrCreateTenantIndex(input.tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        // 1. Idempotency key deduplication check
        if (input.idempotency_key.len > 0) {
            if (existing_idx := tenant.findTicketByIdempotencyKey(input.idempotency_key)) {
                const ex = &tenant.tickets.items[existing_idx];
                if (ex.payload_hash != payload_hash or
                    !std.mem.eql(u8, ex.action_kind, input.action_kind) or
                    !std.mem.eql(u8, ex.resource_target, input.resource_target))
                {
                    return ApprovalGateError.IdempotencyPayloadConflict;
                }
                const tkid = dupeBytes(out_alloc, ex.ticket_id)?;
                errdefer freeBytes(out_alloc, tkid);
                const mrid = dupeBytes(out_alloc, ex.matched_rule_id)?;
                errdefer freeBytes(out_alloc, mrid);
                const rsn = dupeBytes(out_alloc, ex.policy_reason)?;
                errdefer freeBytes(out_alloc, rsn);
                const gtok = dupeBytes(out_alloc, if (ex.grant_issued and !ex.grant_consumed) ex.grant_token else "")?;
                return SubmitApprovalResult {
                    alloc: out_alloc,
                    decision: ex.decision,
                    deduplicated: true,
                    ticket_id: tkid,
                    status: ex.status,
                    risk_tier: ex.risk_tier,
                    required_approvals: ex.required_approvals,
                    expires_at_ms: ex.expires_at_ms,
                    payload_hash: ex.payload_hash,
                    payload_hash_hex: formatHex64(ex.payload_hash),
                    matched_rule_id: mrid,
                    reason: rsn,
                    grant_token: gtok,
                    grant_expires_at_ms: ex.grant_expires_at_ms,
                    freed: false,
                };
            }
        }

        if (tenant.tickets.items.len >= _.config.max_tickets_per_tenant) {
            return ApprovalGateError.TicketCapacityExceeded;
        }

        if (input.ticket_id.len > 0 and tenant.findTicketIndex(input.ticket_id) != null) {
            return ApprovalGateError.TicketAlreadyExists;
        }

        // 2. Policy evaluation
        let eval = _.evaluateAction(_.alloc, ActionEvaluationInput {
            tenant_id: input.tenant_id,
            action_kind: input.action_kind,
            resource_target: input.resource_target,
        })?;
        defer eval.deinit();

        const effective_ttl = if (input.ttl_override_ms > 0) input.ttl_override_ms else eval.ttl_ms;
        const effective_req_approvals: u16 = if (eval.decision == .RequireApproval)
            (if (input.required_approvals_override > 0) input.required_approvals_override else eval.required_approvals)
        else
            0;

        if (eval.decision == .RequireApproval and effective_req_approvals == 0) {
            return ApprovalGateError.InvalidQuorum;
        }

        const seq = tenant.next_ticket_seq;
        const owned_ticket_id = if (input.ticket_id.len > 0)
            dupeBytes(_.alloc, input.ticket_id)?
        else
            ApprovalGateHub.formatAutoTicketId(_.alloc, seq)?;
        errdefer freeBytes(_.alloc, owned_ticket_id);

        const owned_idem = dupeBytes(_.alloc, input.idempotency_key)?;
        errdefer freeBytes(_.alloc, owned_idem);
        const owned_agent = dupeBytes(_.alloc, input.agent_id)?;
        errdefer freeBytes(_.alloc, owned_agent);
        const owned_req = dupeBytes(_.alloc, input.requester_id)?;
        errdefer freeBytes(_.alloc, owned_req);
        const owned_sess = dupeBytes(_.alloc, input.session_id)?;
        errdefer freeBytes(_.alloc, owned_sess);
        const owned_ch = dupeBytes(_.alloc, input.channel_hint)?;
        errdefer freeBytes(_.alloc, owned_ch);
        const owned_ak = dupeBytes(_.alloc, input.action_kind)?;
        errdefer freeBytes(_.alloc, owned_ak);
        const owned_rt = dupeBytes(_.alloc, input.resource_target)?;
        errdefer freeBytes(_.alloc, owned_rt);
        const owned_prev = dupeBytes(_.alloc, input.action_preview)?;
        errdefer freeBytes(_.alloc, owned_prev);
        const owned_just = dupeBytes(_.alloc, input.justification)?;
        errdefer freeBytes(_.alloc, owned_just);
        const owned_mrid = dupeBytes(_.alloc, eval.matched_rule_id)?;
        errdefer freeBytes(_.alloc, owned_mrid);
        const owned_prsn = dupeBytes(_.alloc, eval.reason)?;
        errdefer freeBytes(_.alloc, owned_prsn);
        const owned_roles = dupeOwnedStringSlice(_.alloc, eval.allowed_roles)?;
        errdefer freeStringSlice(_.alloc, owned_roles);
        const owned_exec = dupeBytes(_.alloc, "")?;
        errdefer freeBytes(_.alloc, owned_exec);

        let init_status: TicketStatus = .Pending;
        let grant_issued: bool = false;
        let grant_expires_at: i64 = 0;
        let owned_grant: []u8 = undefined;

        if (eval.decision == .AutoAllow) {
            init_status = .Approved;
            grant_issued = true;
            grant_expires_at = input.now_ms + eval.grant_ttl_ms;
            const nonce = tenant.next_grant_nonce;
            tenant.next_grant_nonce += 1;
            owned_grant = mintGrantToken(_.alloc, input.tenant_id, owned_ticket_id, payload_hash, nonce, input.now_ms)?;
        } else if (eval.decision == .AutoDeny) {
            init_status = .Rejected;
            owned_grant = dupeBytes(_.alloc, "")?;
        } else {
            init_status = .Pending;
            owned_grant = dupeBytes(_.alloc, "")?;
        }
        errdefer freeBytes(_.alloc, owned_grant);

        const expires_at = input.now_ms + effective_ttl;

        // Prepare caller return values before committing to tenant list so OOM
        // cannot leave partial state.
        const ret_tkid = dupeBytes(out_alloc, owned_ticket_id)?;
        errdefer freeBytes(out_alloc, ret_tkid);
        const ret_mrid = dupeBytes(out_alloc, owned_mrid)?;
        errdefer freeBytes(out_alloc, ret_mrid);
        const ret_rsn = dupeBytes(out_alloc, owned_prsn)?;
        errdefer freeBytes(out_alloc, ret_rsn);
        const ret_grant = dupeBytes(out_alloc, owned_grant)?;
        errdefer freeBytes(out_alloc, ret_grant);

        tenant.tickets.push(ApprovalTicketState {
            ticket_id: owned_ticket_id,
            idempotency_key: owned_idem,
            agent_id: owned_agent,
            requester_id: owned_req,
            session_id: owned_sess,
            channel_hint: owned_ch,
            action_kind: owned_ak,
            resource_target: owned_rt,
            action_preview: owned_prev,
            justification: owned_just,
            matched_rule_id: owned_mrid,
            policy_reason: owned_prsn,
            decision: eval.decision,
            risk_tier: eval.risk_tier,
            status: init_status,
            required_approvals: effective_req_approvals,
            approvals_count: 0,
            rejections_count: 0,
            allow_self_approval: eval.allow_self_approval,
            allowed_roles: owned_roles,
            payload_hash: payload_hash,
            created_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
            expires_at_ms: expires_at,
            grant_ttl_ms: eval.grant_ttl_ms,
            grant_token: owned_grant,
            grant_issued: grant_issued,
            grant_consumed: false,
            grant_expires_at_ms: grant_expires_at,
            executed_at_ms: 0,
            executor_id: owned_exec,
            votes: ManagedVec<VoteRecordState>.init(_.alloc),
        }) catch return ApprovalGateError.OutOfMemory;

        tenant.next_ticket_seq += 1;

        const stored_id = tenant.tickets.items[tenant.tickets.items.len - 1].ticket_id;
        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .TicketSubmitted,
            input.now_ms,
            input.requester_id,
            stored_id,
            policyDecisionLabel(eval.decision),
        )?;

        return SubmitApprovalResult {
            alloc: out_alloc,
            decision: eval.decision,
            deduplicated: false,
            ticket_id: ret_tkid,
            status: init_status,
            risk_tier: eval.risk_tier,
            required_approvals: effective_req_approvals,
            expires_at_ms: expires_at,
            payload_hash: payload_hash,
            payload_hash_hex: formatHex64(payload_hash),
            matched_rule_id: ret_mrid,
            reason: ret_rsn,
            grant_token: ret_grant,
            grant_expires_at_ms: grant_expires_at,
            freed: false,
        };
    }

    /// Convenience wrapper to cast an `Approve` vote on a pending ticket.
    pub fn approve(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        ticket_id: []const u8,
        approver_id: []const u8,
        approver_role: []const u8,
        comment: []const u8,
        now_ms: i64,
    ): VoteOutcome! {
        return _.castVote(out_alloc, VoteInput {
            tenant_id: tenant_id,
            ticket_id: ticket_id,
            approver_id: approver_id,
            approver_role: approver_role,
            decision: .Approve,
            comment: comment,
            now_ms: now_ms,
        });
    }

    /// Convenience wrapper to cast a `Reject` (veto) vote on a pending ticket.
    pub fn reject(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        ticket_id: []const u8,
        approver_id: []const u8,
        approver_role: []const u8,
        comment: []const u8,
        now_ms: i64,
    ): VoteOutcome! {
        return _.castVote(out_alloc, VoteInput {
            tenant_id: tenant_id,
            ticket_id: ticket_id,
            approver_id: approver_id,
            approver_role: approver_role,
            decision: .Reject,
            comment: comment,
            now_ms: now_ms,
        });
    }

    /// Casts a vote on a pending approval ticket with full safety checks:
    /// - Expiration check (`TicketExpired`)
    /// - Anti-self-approval (`SelfApprovalForbidden`)
    /// - Role authorization (`ApproverNotAuthorized`)
    /// - Anti-duplicate voting (`DuplicateVote`)
    /// - Quorum transition -> `Approved` + one-time `grant_token` minting
    /// - Single-veto transition -> `Rejected`
    pub fn castVote(
        *_,
        out_alloc: std.mem.Allocator,
        input: VoteInput,
    ): VoteOutcome! {
        if (input.tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        if (input.ticket_id.len == 0) return ApprovalGateError.EmptyTicketId;
        if (input.approver_id.len == 0) return ApprovalGateError.EmptyApproverId;

        const t_idx = _.findTenantIndex(input.tenant_id) orelse return ApprovalGateError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const tk_idx = tenant.findTicketIndex(input.ticket_id) orelse return ApprovalGateError.TicketNotFound;
        let ticket = &tenant.tickets.items[tk_idx];

        if (ticket.status != .Pending) {
            if (ticket.status == .Expired) return ApprovalGateError.TicketExpired;
            return ApprovalGateError.TicketNotPending;
        }

        if (input.now_ms > ticket.expires_at_ms) {
            ticket.status = .Expired;
            ticket.updated_at_ms = input.now_ms;
            tenant.appendAudit(
                _.alloc,
                _.config.max_audit_events_per_tenant,
                .TicketExpired,
                input.now_ms,
                "system",
                ticket.ticket_id,
                "expired_on_vote",
            )?;
            return ApprovalGateError.TicketExpired;
        }

        if (!ticket.allow_self_approval and std.mem.eql(u8, input.approver_id, ticket.requester_id)) {
            return ApprovalGateError.SelfApprovalForbidden;
        }

        if (!roleIsAllowed(ticket.allowed_roles, input.approver_role)) {
            return ApprovalGateError.ApproverNotAuthorized;
        }

        if (ticket.hasVoted(input.approver_id)) {
            return ApprovalGateError.DuplicateVote;
        }

        if (ticket.votes.items.len >= DEFAULT_MAX_VOTES_PER_TICKET) {
            return ApprovalGateError.VoteCapacityExceeded;
        }

        const aid = dupeBytes(_.alloc, input.approver_id)?;
        errdefer freeBytes(_.alloc, aid);
        const arole = dupeBytes(_.alloc, input.approver_role)?;
        errdefer freeBytes(_.alloc, arole);
        const cmt = dupeBytes(_.alloc, input.comment)?;
        errdefer freeBytes(_.alloc, cmt);

        ticket.votes.push(VoteRecordState {
            approver_id: aid,
            approver_role: arole,
            decision: input.decision,
            comment: cmt,
            voted_at_ms: input.now_ms,
        }) catch return ApprovalGateError.OutOfMemory;

        ticket.updated_at_ms = input.now_ms;

        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .VoteCast,
            input.now_ms,
            input.approver_id,
            ticket.ticket_id,
            if (input.decision == .Approve) "approve" else "reject",
        )?;

        let quorum_reached: bool = false;
        if (input.decision == .Approve) {
            ticket.approvals_count += 1;
            if (ticket.approvals_count >= ticket.required_approvals) {
                quorum_reached = true;
                ticket.status = .Approved;
                const nonce = tenant.next_grant_nonce;
                tenant.next_grant_nonce += 1;
                const new_token = mintGrantToken(
                    _.alloc,
                    tenant.tenant_id,
                    ticket.ticket_id,
                    ticket.payload_hash,
                    nonce,
                    input.now_ms,
                )?;
                freeBytes(_.alloc, ticket.grant_token);
                ticket.grant_token = new_token;
                ticket.grant_issued = true;
                ticket.grant_consumed = false;
                ticket.grant_expires_at_ms = input.now_ms + ticket.grant_ttl_ms;

                tenant.appendAudit(
                    _.alloc,
                    _.config.max_audit_events_per_tenant,
                    .TicketApproved,
                    input.now_ms,
                    input.approver_id,
                    ticket.ticket_id,
                    "quorum_reached",
                )?;
            }
        } else {
            ticket.rejections_count += 1;
            ticket.status = .Rejected;
            tenant.appendAudit(
                _.alloc,
                _.config.max_audit_events_per_tenant,
                .TicketRejected,
                input.now_ms,
                input.approver_id,
                ticket.ticket_id,
                if (input.comment.len > 0) input.comment else "vetoed",
            )?;
        }

        const ret_tkid = dupeBytes(out_alloc, ticket.ticket_id)?;
        errdefer freeBytes(out_alloc, ret_tkid);
        const ret_grant = dupeBytes(out_alloc, if (quorum_reached) ticket.grant_token else "")?;

        return VoteOutcome {
            alloc: out_alloc,
            ticket_id: ret_tkid,
            status: ticket.status,
            approvals_count: ticket.approvals_count,
            rejections_count: ticket.rejections_count,
            required_approvals: ticket.required_approvals,
            quorum_reached: quorum_reached,
            grant_token: ret_grant,
            grant_expires_at_ms: ticket.grant_expires_at_ms,
            freed: false,
        };
    }

    // ------------------------------------------------------------------------
    // 6.3 Timeout Sweeping, Cancellation & One-Time Grant Consumption
    // ------------------------------------------------------------------------

    /// Sweeps all pending tickets across every tenant and marks those past
    /// `expires_at_ms` as `Expired`.
    pub fn expireDueTickets(*_, now_ms: i64): ExpireSweepReport! {
        let report = ExpireSweepReport {
            scanned_tickets: 0,
            expired_tickets: 0,
        };
        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            let tenant = &_.tenants.items[ti];
            let i: usize = 0;
            while (i < tenant.tickets.items.len) {
                let tk = &tenant.tickets.items[i];
                if (tk.status == .Pending) {
                    report.scanned_tickets += 1;
                    if (now_ms > tk.expires_at_ms) {
                        tk.status = .Expired;
                        tk.updated_at_ms = now_ms;
                        report.expired_tickets += 1;
                        tenant.appendAudit(
                            _.alloc,
                            _.config.max_audit_events_per_tenant,
                            .TicketExpired,
                            now_ms,
                            "sweeper",
                            tk.ticket_id,
                            "ttl_elapsed",
                        )?;
                    }
                }
                i += 1;
            }
            ti += 1;
        }
        return report;
    }

    /// Sweeps pending tickets for a single tenant and marks expired ones.
    pub fn expireTenantDueTickets(*_, tenant_id: []const u8, now_ms: i64): ExpireSweepReport! {
        if (tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ApprovalGateError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        let report = ExpireSweepReport {
            scanned_tickets: 0,
            expired_tickets: 0,
        };
        let i: usize = 0;
        while (i < tenant.tickets.items.len) {
            let tk = &tenant.tickets.items[i];
            if (tk.status == .Pending) {
                report.scanned_tickets += 1;
                if (now_ms > tk.expires_at_ms) {
                    tk.status = .Expired;
                    tk.updated_at_ms = now_ms;
                    report.expired_tickets += 1;
                    tenant.appendAudit(
                        _.alloc,
                        _.config.max_audit_events_per_tenant,
                        .TicketExpired,
                        now_ms,
                        "sweeper",
                        tk.ticket_id,
                        "ttl_elapsed",
                    )?;
                }
            }
            i += 1;
        }
        return report;
    }

    /// Cancels a pending approval ticket (e.g. when the user aborts the Agent task).
    pub fn cancelTicket(
        *_,
        tenant_id: []const u8,
        ticket_id: []const u8,
        actor_id: []const u8,
        reason: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        if (ticket_id.len == 0) return ApprovalGateError.EmptyTicketId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ApprovalGateError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const tk_idx = tenant.findTicketIndex(ticket_id) orelse return ApprovalGateError.TicketNotFound;
        let tk = &tenant.tickets.items[tk_idx];

        if (tk.status != .Pending) {
            return ApprovalGateError.TicketNotPending;
        }
        tk.status = .Cancelled;
        tk.updated_at_ms = now_ms;
        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .TicketCancelled,
            now_ms,
            if (actor_id.len > 0) actor_id else "system",
            tk.ticket_id,
            if (reason.len > 0) reason else "cancelled",
        )?;
    }

    /// Verifies and atomically consumes a one-time execution grant token.
    ///
    /// Security guarantees:
    ///   1. Rejects replay attempts (`GrantAlreadyConsumed`).
    ///   2. Constant-time token comparison (`GrantInvalid`).
    ///   3. Enforces grant TTL (`GrantExpired`).
    ///   4. Verifies `fnv1a64(payload_bytes) == ticket.payload_hash` to block
    ///      post-approval payload substitution (`PayloadHashMismatch`).
    pub fn consumeExecutionGrant(
        *_,
        out_alloc: std.mem.Allocator,
        input: ConsumeGrantInput,
    ): ExecutionGrantReceipt! {
        if (input.tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        if (input.ticket_id.len == 0) return ApprovalGateError.EmptyTicketId;
        if (input.grant_token.len == 0) return ApprovalGateError.EmptyGrantToken;

        const t_idx = _.findTenantIndex(input.tenant_id) orelse return ApprovalGateError.TenantNotFound;
        let tenant = &_.tenants.items[t_idx];
        const tk_idx = tenant.findTicketIndex(input.ticket_id) orelse return ApprovalGateError.TicketNotFound;
        let tk = &tenant.tickets.items[tk_idx];

        if (tk.grant_consumed or tk.status == .Executed) {
            return ApprovalGateError.GrantAlreadyConsumed;
        }
        if (tk.status != .Approved or !tk.grant_issued or tk.grant_token.len == 0) {
            return ApprovalGateError.TicketNotApproved;
        }
        if (!constantTimeEql(tk.grant_token, input.grant_token)) {
            return ApprovalGateError.GrantInvalid;
        }
        if (input.now_ms > tk.grant_expires_at_ms) {
            return ApprovalGateError.GrantExpired;
        }
        const actual_hash = computePayloadHash(input.payload_bytes);
        if (actual_hash != tk.payload_hash) {
            return ApprovalGateError.PayloadHashMismatch;
        }

        const exec_label = if (input.executor_id.len > 0) input.executor_id else tk.agent_id;
        const owned_exec = dupeBytes(_.alloc, exec_label)?;
        errdefer freeBytes(_.alloc, owned_exec);

        const ret_tid = dupeBytes(out_alloc, tenant.tenant_id)?;
        errdefer freeBytes(out_alloc, ret_tid);
        const ret_tkid = dupeBytes(out_alloc, tk.ticket_id)?;
        errdefer freeBytes(out_alloc, ret_tkid);
        const ret_ak = dupeBytes(out_alloc, tk.action_kind)?;
        errdefer freeBytes(out_alloc, ret_ak);
        const ret_rt = dupeBytes(out_alloc, tk.resource_target)?;
        errdefer freeBytes(out_alloc, ret_rt);
        const ret_exec = dupeBytes(out_alloc, exec_label)?;
        errdefer freeBytes(out_alloc, ret_exec);

        freeBytes(_.alloc, tk.executor_id);
        tk.executor_id = owned_exec;
        tk.grant_consumed = true;
        tk.status = .Executed;
        tk.executed_at_ms = input.now_ms;
        tk.updated_at_ms = input.now_ms;

        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .GrantConsumed,
            input.now_ms,
            exec_label,
            tk.ticket_id,
            "executed",
        )?;

        return ExecutionGrantReceipt {
            alloc: out_alloc,
            tenant_id: ret_tid,
            ticket_id: ret_tkid,
            action_kind: ret_ak,
            resource_target: ret_rt,
            executor_id: ret_exec,
            payload_hash: tk.payload_hash,
            executed_at_ms: input.now_ms,
            approvals_count: tk.approvals_count,
            freed: false,
        };
    }

    // ------------------------------------------------------------------------
    // 6.4 Queries, Card Rendering & Telemetry
    // ------------------------------------------------------------------------

    /// Returns a full deep-copied snapshot of a single approval ticket.
    pub fn getTicket(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        ticket_id: []const u8,
    ): ApprovalTicketView! {
        if (tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        if (ticket_id.len == 0) return ApprovalGateError.EmptyTicketId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ApprovalGateError.TenantNotFound;
        const tenant = &_.tenants.items[t_idx];
        const tk_idx = tenant.findTicketIndex(ticket_id) orelse return ApprovalGateError.TicketNotFound;
        return tenant.tickets.items[tk_idx].toView(out_alloc, tenant.tenant_id);
    }

    /// Convenience method rendering a Markdown approval card directly from hub state.
    pub fn renderTicketCardMarkdown(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        ticket_id: []const u8,
        options: ApprovalCardOptions,
    ): []u8! {
        let view = _.getTicket(out_alloc, tenant_id, ticket_id)?;
        defer view.deinit();
        return renderApprovalCardMarkdown(out_alloc, &view, options);
    }

    /// Lists all `Pending` tickets for a given tenant.
    pub fn listPendingTickets(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): TicketSummaryList! {
        return _.listTenantTicketsByFilter(out_alloc, tenant_id, true, .Pending);
    }

    /// Lists all tickets (any status) for a given tenant.
    pub fn listTenantTickets(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): TicketSummaryList! {
        return _.listTenantTicketsByFilter(out_alloc, tenant_id, false, .Pending);
    }

    fn listTenantTicketsByFilter(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        filter_status: bool,
        status: TicketStatus,
    ): TicketSummaryList! {
        if (tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ApprovalGateError.TenantNotFound;
        const tenant = &_.tenants.items[t_idx];

        let count: usize = 0;
        let i: usize = 0;
        while (i < tenant.tickets.items.len) {
            if (!filter_status or tenant.tickets.items[i].status == status) {
                count += 1;
            }
            i += 1;
        }

        let out = unsafe { out_alloc.alloc(TicketSummaryView, count) } catch return ApprovalGateError.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < built) {
                out[j].deinit(out_alloc);
                j += 1;
            }
            unsafe {
                out_alloc.free(out);
            }
        }

        let k: usize = 0;
        while (k < tenant.tickets.items.len) {
            const tk = &tenant.tickets.items[k];
            if (!filter_status or tk.status == status) {
                const tid = dupeBytes(out_alloc, tenant.tenant_id)?;
                errdefer freeBytes(out_alloc, tid);
                const tkid = dupeBytes(out_alloc, tk.ticket_id)?;
                errdefer freeBytes(out_alloc, tkid);
                const ag = dupeBytes(out_alloc, tk.agent_id)?;
                errdefer freeBytes(out_alloc, ag);
                const req = dupeBytes(out_alloc, tk.requester_id)?;
                errdefer freeBytes(out_alloc, req);
                const ak = dupeBytes(out_alloc, tk.action_kind)?;
                errdefer freeBytes(out_alloc, ak);
                const rt = dupeBytes(out_alloc, tk.resource_target)?;
                out[built] = TicketSummaryView {
                    tenant_id: tid,
                    ticket_id: tkid,
                    agent_id: ag,
                    requester_id: req,
                    action_kind: ak,
                    resource_target: rt,
                    risk_tier: tk.risk_tier,
                    status: tk.status,
                    approvals_count: tk.approvals_count,
                    required_approvals: tk.required_approvals,
                    expires_at_ms: tk.expires_at_ms,
                };
                built += 1;
            }
            k += 1;
        }

        return TicketSummaryList {
            alloc: out_alloc,
            items: out,
            freed: false,
        };
    }

    /// Lists recorded audit events for a tenant.
    pub fn listAuditEvents(out_alloc: std.mem.Allocator, tenant_id: []const u8): AuditEventList! {
        if (tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ApprovalGateError.TenantNotFound;
        const tenant = &_.tenants.items[t_idx];

        let out = unsafe { out_alloc.alloc(AuditEventView, tenant.audit_events.items.len) } catch return ApprovalGateError.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < built) {
                out[j].deinit(out_alloc);
                j += 1;
            }
            unsafe {
                out_alloc.free(out);
            }
        }
        while (built < tenant.audit_events.items.len) {
            out[built] = tenant.audit_events.items[built].toView(out_alloc)?;
            built += 1;
        }
        return AuditEventList {
            alloc: out_alloc,
            items: out,
            freed: false,
        };
    }

    /// Removes an entire tenant and frees all of its rules, tickets, votes, and audit logs.
    pub fn removeTenant(*_, tenant_id: []const u8): void! {
        if (tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ApprovalGateError.TenantNotFound;
        if (removed := _.tenants.orderedRemove(t_idx)) {
            let mut_removed = removed;
            mut_removed.deinit(_.alloc);
        }
    }

    /// Aggregates global telemetry counters across all tenants.
    pub fn stats(): HubStats {
        let st = HubStats {
            tenant_count: _.tenants.items.len,
            rule_count: 0,
            ticket_count: 0,
            pending_tickets: 0,
            approved_tickets: 0,
            rejected_tickets: 0,
            expired_tickets: 0,
            cancelled_tickets: 0,
            executed_tickets: 0,
            total_votes: 0,
            audit_event_count: 0,
        };
        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            const tenant = &_.tenants.items[ti];
            st.rule_count += tenant.rules.items.len;
            st.ticket_count += tenant.tickets.items.len;
            st.audit_event_count += tenant.audit_events.items.len;
            let k: usize = 0;
            while (k < tenant.tickets.items.len) {
                const tk = &tenant.tickets.items[k];
                st.total_votes += tk.votes.items.len;
                switch (tk.status) {
                    .Pending => { st.pending_tickets += 1; },
                    .Approved => { st.approved_tickets += 1; },
                    .Rejected => { st.rejected_tickets += 1; },
                    .Expired => { st.expired_tickets += 1; },
                    .Cancelled => { st.cancelled_tickets += 1; },
                    .Executed => { st.executed_tickets += 1; },
                }
                k += 1;
            }
            ti += 1;
        }
        return st;
    }

    /// Aggregates telemetry counters for a single tenant.
    pub fn tenantStats(tenant_id: []const u8): HubStats! {
        if (tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ApprovalGateError.TenantNotFound;
        const tenant = &_.tenants.items[t_idx];
        let st = HubStats {
            tenant_count: 1,
            rule_count: tenant.rules.items.len,
            ticket_count: tenant.tickets.items.len,
            pending_tickets: 0,
            approved_tickets: 0,
            rejected_tickets: 0,
            expired_tickets: 0,
            cancelled_tickets: 0,
            executed_tickets: 0,
            total_votes: 0,
            audit_event_count: tenant.audit_events.items.len,
        };
        let k: usize = 0;
        while (k < tenant.tickets.items.len) {
            const tk = &tenant.tickets.items[k];
            st.total_votes += tk.votes.items.len;
            switch (tk.status) {
                .Pending => { st.pending_tickets += 1; },
                .Approved => { st.approved_tickets += 1; },
                .Rejected => { st.rejected_tickets += 1; },
                .Expired => { st.expired_tickets += 1; },
                .Cancelled => { st.cancelled_tickets += 1; },
                .Executed => { st.executed_tickets += 1; },
            }
            k += 1;
        }
        return st;
    }

    // ------------------------------------------------------------------------
    // 6.5 RFC 8878 Zstd ("APG1") Hibernation Archive & Cold Restore
    // ------------------------------------------------------------------------

    static fn encodeTenant(w: *BinWriter, tenant: *const TenantApprovalState): void! {
        w.writeStr(tenant.tenant_id)?;
        w.writeU64LE(tenant.next_rule_seq)?;
        w.writeU64LE(tenant.next_ticket_seq)?;
        w.writeU64LE(tenant.next_grant_nonce)?;
        w.writeU64LE(tenant.next_audit_seq)?;

        // Policy rules
        if (tenant.rules.items.len > std.math.maxInt(u32)) return ApprovalGateError.InvalidArchive;
        w.writeU32LE(@intCast(tenant.rules.items.len))?;
        let ri: usize = 0;
        while (ri < tenant.rules.items.len) {
            const r = &tenant.rules.items[ri];
            w.writeStr(r.rule_id)?;
            w.writeI32LE(r.priority)?;
            w.writeStr(r.action_kind_pattern)?;
            w.writeStr(r.resource_pattern)?;
            w.writeU8(@intFromEnum(r.decision))?;
            w.writeU8(@intFromEnum(r.risk_tier))?;
            w.writeU16LE(r.required_approvals)?;
            w.writeStringSlice(r.allowed_roles)?;
            w.writeI64LE(r.ttl_ms)?;
            w.writeI64LE(r.grant_ttl_ms)?;
            w.writeBool(r.allow_self_approval)?;
            w.writeStr(r.reason)?;
            w.writeBool(r.enabled)?;
            w.writeU64LE(r.order_seq)?;
            ri += 1;
        }

        // Approval tickets + votes
        if (tenant.tickets.items.len > std.math.maxInt(u32)) return ApprovalGateError.InvalidArchive;
        w.writeU32LE(@intCast(tenant.tickets.items.len))?;
        let ki: usize = 0;
        while (ki < tenant.tickets.items.len) {
            const tk = &tenant.tickets.items[ki];
            w.writeStr(tk.ticket_id)?;
            w.writeStr(tk.idempotency_key)?;
            w.writeStr(tk.agent_id)?;
            w.writeStr(tk.requester_id)?;
            w.writeStr(tk.session_id)?;
            w.writeStr(tk.channel_hint)?;
            w.writeStr(tk.action_kind)?;
            w.writeStr(tk.resource_target)?;
            w.writeStr(tk.action_preview)?;
            w.writeStr(tk.justification)?;
            w.writeStr(tk.matched_rule_id)?;
            w.writeStr(tk.policy_reason)?;
            w.writeU8(@intFromEnum(tk.decision))?;
            w.writeU8(@intFromEnum(tk.risk_tier))?;
            w.writeU8(@intFromEnum(tk.status))?;
            w.writeU16LE(tk.required_approvals)?;
            w.writeU16LE(tk.approvals_count)?;
            w.writeU16LE(tk.rejections_count)?;
            w.writeBool(tk.allow_self_approval)?;
            w.writeStringSlice(tk.allowed_roles)?;
            w.writeU64LE(tk.payload_hash)?;
            w.writeI64LE(tk.created_at_ms)?;
            w.writeI64LE(tk.updated_at_ms)?;
            w.writeI64LE(tk.expires_at_ms)?;
            w.writeI64LE(tk.grant_ttl_ms)?;
            w.writeStr(tk.grant_token)?;
            w.writeBool(tk.grant_issued)?;
            w.writeBool(tk.grant_consumed)?;
            w.writeI64LE(tk.grant_expires_at_ms)?;
            w.writeI64LE(tk.executed_at_ms)?;
            w.writeStr(tk.executor_id)?;

            if (tk.votes.items.len > std.math.maxInt(u16)) return ApprovalGateError.InvalidArchive;
            w.writeU16LE(@intCast(tk.votes.items.len))?;
            let vi: usize = 0;
            while (vi < tk.votes.items.len) {
                const v = &tk.votes.items[vi];
                w.writeStr(v.approver_id)?;
                w.writeStr(v.approver_role)?;
                w.writeU8(@intFromEnum(v.decision))?;
                w.writeStr(v.comment)?;
                w.writeI64LE(v.voted_at_ms)?;
                vi += 1;
            }
            ki += 1;
        }

        // Audit events
        if (tenant.audit_events.items.len > std.math.maxInt(u32)) return ApprovalGateError.InvalidArchive;
        w.writeU32LE(@intCast(tenant.audit_events.items.len))?;
        let ai: usize = 0;
        while (ai < tenant.audit_events.items.len) {
            const ev = &tenant.audit_events.items[ai];
            w.writeU64LE(ev.seq)?;
            w.writeU8(@intFromEnum(ev.kind))?;
            w.writeI64LE(ev.timestamp_ms)?;
            w.writeStr(ev.actor_id)?;
            w.writeStr(ev.target_id)?;
            w.writeStr(ev.detail)?;
            ai += 1;
        }
    }

    fn encodeRawPayload(out_alloc: std.mem.Allocator, filter_tenant: []const u8): OwnedBytes! {
        let w = BinWriter.init(out_alloc);
        errdefer w.deinit();

        if (filter_tenant.len > 0) {
            const t_idx = _.findTenantIndex(filter_tenant) orelse return ApprovalGateError.TenantNotFound;
            w.writeU16LE(1)?;
            ApprovalGateHub.encodeTenant(&w, &_.tenants.items[t_idx])?;
        } else {
            if (_.tenants.items.len > std.math.maxInt(u16)) return ApprovalGateError.InvalidArchive;
            w.writeU16LE(@intCast(_.tenants.items.len))?;
            let ti: usize = 0;
            while (ti < _.tenants.items.len) {
                ApprovalGateHub.encodeTenant(&w, &_.tenants.items[ti])?;
                ti += 1;
            }
        }

        return w.buf;
    }

    fn buildArchiveFrame(
        out_alloc: std.mem.Allocator,
        raw: []const u8,
        tenant_count: u16,
        ticket_count: u16,
        zstd_level: i32,
    ): []u8! {
        if (raw.len > _.config.max_archive_bytes or raw.len > std.math.maxInt(u32)) {
            return ApprovalGateError.InvalidArchive;
        }
        const compressed = zstdCompressWithLevel(out_alloc, raw, zstd_level, true) catch {
            return ApprovalGateError.CompressionFailed;
        };
        defer freeBytes(out_alloc, compressed);

        if (compressed.len > std.math.maxInt(u32)) {
            return ApprovalGateError.CompressionFailed;
        }

        const raw_hash = fnv1a64(raw);
        const comp_hash = fnv1a64(compressed);

        let hdr_buf: [APG_HEADER_SIZE]u8 = undefined;
        @memcpy(hdr_buf[0..4], APG_MAGIC);
        hdr_buf[4] = APG_VERSION;
        hdr_buf[5] = APG_FLAG_ZSTD;
        hdr_buf[6] = 0;
        hdr_buf[7] = 0;
        std.mem.writeInt(u32, hdr_buf[8..12], @intCast(raw.len), .little);
        std.mem.writeInt(u32, hdr_buf[12..16], @intCast(compressed.len), .little);
        std.mem.writeInt(u16, hdr_buf[16..18], tenant_count, .little);
        std.mem.writeInt(u16, hdr_buf[18..20], ticket_count, .little);
        std.mem.writeInt(u64, hdr_buf[20..28], raw_hash, .little);
        std.mem.writeInt(u64, hdr_buf[28..36], comp_hash, .little);

        let frame_buf = OwnedBytes.init(out_alloc);
        errdefer frame_buf.deinit();
        frame_buf.reserve(APG_HEADER_SIZE + compressed.len) catch return ApprovalGateError.OutOfMemory;
        frame_buf.appendSlice(&hdr_buf) catch return ApprovalGateError.OutOfMemory;
        if (compressed.len > 0) {
            frame_buf.appendSlice(compressed) catch return ApprovalGateError.OutOfMemory;
        }
        return frame_buf.toOwnedSlice() catch return ApprovalGateError.OutOfMemory;
    }

    /// Exports all tenants, rules, tickets, votes, grant states, and audit logs
    /// as a self-verifying RFC 8878 Zstd `"APG1"` archive.
    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        return _.exportArchiveWithLevel(out_alloc, _.config.zstd_level);
    }

    pub fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, zstd_level: i32): []u8! {
        let raw_buf = _.encodeRawPayload(out_alloc, "")?;
        defer raw_buf.deinit();
        const st = _.stats();
        const tickets_u16: u16 = if (st.ticket_count > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(st.ticket_count);
        return _.buildArchiveFrame(out_alloc, raw_buf.asSlice(), @intCast(_.tenants.items.len), tickets_u16, zstd_level);
    }

    /// Exports a single tenant's complete approval state as an `"APG1"` archive.
    pub fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        return _.exportTenantArchiveWithLevel(out_alloc, tenant_id, _.config.zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        zstd_level: i32,
    ): []u8! {
        if (tenant_id.len == 0) return ApprovalGateError.EmptyTenantId;
        const t_idx = _.findTenantIndex(tenant_id) orelse return ApprovalGateError.TenantNotFound;
        let raw_buf = _.encodeRawPayload(out_alloc, tenant_id)?;
        defer raw_buf.deinit();
        const tk_cnt = _.tenants.items[t_idx].tickets.items.len;
        const tickets_u16: u16 = if (tk_cnt > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(tk_cnt);
        return _.buildArchiveFrame(out_alloc, raw_buf.asSlice(), 1, tickets_u16, zstd_level);
    }

    /// Atomically imports an `"APG1"` Zstd archive into this hub. Matching
    /// tenants are replaced cleanly while other tenants remain untouched. Any
    /// corruption or tamper error leaves live hub state completely unmodified.
    pub fn importArchive(*_, archive: []const u8): RestoreReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.config.max_archive_bytes) {
            return ApprovalGateError.InvalidArchive;
        }

        const comp_payload = archive[APG_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch {
            return ApprovalGateError.DecompressionFailed;
        };
        defer freeBytes(_.alloc, raw);

        if (raw.len != (hdr.raw_size as usize)) {
            return ApprovalGateError.InvalidArchive;
        }
        if (fnv1a64(raw) != hdr.raw_fnv1a64) {
            return ApprovalGateError.ChecksumMismatch;
        }

        let staged_tenants = ManagedVec<TenantApprovalState>.init(_.alloc);
        errdefer {
            let si: usize = 0;
            while (si < staged_tenants.items.len) {
                staged_tenants.items[si].deinit(_.alloc);
                si += 1;
            }
            staged_tenants.deinit();
        }

        let report = RestoreReport {
            tenants_restored: 0,
            rules_restored: 0,
            tickets_restored: 0,
            votes_restored: 0,
            audit_events_restored: 0,
            raw_bytes: raw.len,
            compressed_bytes: comp_payload.len,
        };

        let r = BinReader { data: raw, pos: 0 };
        const t_count = (r.readU16LE()?) as usize;

        let ti: usize = 0;
        while (ti < t_count) {
            const tid = r.readStrOwned(_.alloc)?;
            errdefer freeBytes(_.alloc, tid);
            if (tid.len == 0) return ApprovalGateError.InvalidArchive;

            const next_rule_seq = r.readU64LE()?;
            const next_ticket_seq = r.readU64LE()?;
            const next_grant_nonce = r.readU64LE()?;
            const next_audit_seq = r.readU64LE()?;

            let tenant_state = TenantApprovalState {
                tenant_id: tid,
                next_rule_seq: next_rule_seq,
                next_ticket_seq: next_ticket_seq,
                next_grant_nonce: next_grant_nonce,
                next_audit_seq: next_audit_seq,
                rules: ManagedVec<PolicyRuleState>.init(_.alloc),
                tickets: ManagedVec<ApprovalTicketState>.init(_.alloc),
                audit_events: ManagedVec<AuditEventState>.init(_.alloc),
            };
            // Once tenant_state owns `tid`, avoid double-free by transferring
            // cleanup to tenant_state's errdefer.
            errdefer {
                // Free rules, tickets, audit_events (tid is freed by outer errdefer)
                let fi: usize = 0;
                while (fi < tenant_state.rules.items.len) {
                    tenant_state.rules.items[fi].deinit(_.alloc);
                    fi += 1;
                }
                tenant_state.rules.deinit();
                let fj: usize = 0;
                while (fj < tenant_state.tickets.items.len) {
                    tenant_state.tickets.items[fj].deinit(_.alloc);
                    fj += 1;
                }
                tenant_state.tickets.deinit();
                let fk: usize = 0;
                while (fk < tenant_state.audit_events.items.len) {
                    tenant_state.audit_events.items[fk].deinit(_.alloc);
                    fk += 1;
                }
                tenant_state.audit_events.deinit();
            }

            // Decode policy rules
            const r_count = (r.readU32LE()?) as usize;
            if (r_count > _.config.max_rules_per_tenant) return ApprovalGateError.RuleCapacityExceeded;
            let ri: usize = 0;
            while (ri < r_count) {
                const rule_id = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, rule_id);
                const priority = r.readI32LE()?;
                const action_kind_pattern = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, action_kind_pattern);
                const resource_pattern = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, resource_pattern);
                const decision = decodePolicyDecision(r.readU8()?)?;
                const risk_tier = decodeRiskTier(r.readU8()?)?;
                const required_approvals = r.readU16LE()?;
                const allowed_roles = r.readStringSliceOwned(_.alloc)?;
                errdefer freeStringSlice(_.alloc, allowed_roles);
                const ttl_ms = r.readI64LE()?;
                const grant_ttl_ms = r.readI64LE()?;
                const allow_self_approval = r.readBool()?;
                const reason = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, reason);
                const enabled = r.readBool()?;
                const order_seq = r.readU64LE()?;

                tenant_state.rules.push(PolicyRuleState {
                    rule_id: rule_id,
                    priority: priority,
                    action_kind_pattern: action_kind_pattern,
                    resource_pattern: resource_pattern,
                    decision: decision,
                    risk_tier: risk_tier,
                    required_approvals: required_approvals,
                    allowed_roles: allowed_roles,
                    ttl_ms: ttl_ms,
                    grant_ttl_ms: grant_ttl_ms,
                    allow_self_approval: allow_self_approval,
                    reason: reason,
                    enabled: enabled,
                    order_seq: order_seq,
                }) catch return ApprovalGateError.OutOfMemory;
                report.rules_restored += 1;
                ri += 1;
            }

            // Decode approval tickets & votes
            const tk_count = (r.readU32LE()?) as usize;
            if (tk_count > _.config.max_tickets_per_tenant) return ApprovalGateError.TicketCapacityExceeded;
            let ki: usize = 0;
            while (ki < tk_count) {
                const ticket_id = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, ticket_id);
                const idempotency_key = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, idempotency_key);
                const agent_id = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, agent_id);
                const requester_id = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, requester_id);
                const session_id = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, session_id);
                const channel_hint = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, channel_hint);
                const action_kind = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, action_kind);
                const resource_target = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, resource_target);
                const action_preview = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, action_preview);
                const justification = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, justification);
                const matched_rule_id = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, matched_rule_id);
                const policy_reason = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, policy_reason);
                const decision = decodePolicyDecision(r.readU8()?)?;
                const risk_tier = decodeRiskTier(r.readU8()?)?;
                const status = decodeTicketStatus(r.readU8()?)?;
                const required_approvals = r.readU16LE()?;
                const approvals_count = r.readU16LE()?;
                const rejections_count = r.readU16LE()?;
                const allow_self_approval = r.readBool()?;
                const allowed_roles = r.readStringSliceOwned(_.alloc)?;
                errdefer freeStringSlice(_.alloc, allowed_roles);
                const payload_hash = r.readU64LE()?;
                const created_at_ms = r.readI64LE()?;
                const updated_at_ms = r.readI64LE()?;
                const expires_at_ms = r.readI64LE()?;
                const grant_ttl_ms = r.readI64LE()?;
                const grant_token = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, grant_token);
                const grant_issued = r.readBool()?;
                const grant_consumed = r.readBool()?;
                const grant_expires_at_ms = r.readI64LE()?;
                const executed_at_ms = r.readI64LE()?;
                const executor_id = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, executor_id);

                let votes = ManagedVec<VoteRecordState>.init(_.alloc);
                errdefer {
                    let fvi: usize = 0;
                    while (fvi < votes.items.len) {
                        votes.items[fvi].deinit(_.alloc);
                        fvi += 1;
                    }
                    votes.deinit();
                }
                const v_count = (r.readU16LE()?) as usize;
                if (v_count > DEFAULT_MAX_VOTES_PER_TICKET) return ApprovalGateError.VoteCapacityExceeded;
                let vi: usize = 0;
                while (vi < v_count) {
                    const approver_id = r.readStrOwned(_.alloc)?;
                    errdefer freeBytes(_.alloc, approver_id);
                    const approver_role = r.readStrOwned(_.alloc)?;
                    errdefer freeBytes(_.alloc, approver_role);
                    const v_dec = decodeVoteDecision(r.readU8()?)?;
                    const comment = r.readStrOwned(_.alloc)?;
                    errdefer freeBytes(_.alloc, comment);
                    const voted_at_ms = r.readI64LE()?;
                    votes.push(VoteRecordState {
                        approver_id: approver_id,
                        approver_role: approver_role,
                        decision: v_dec,
                        comment: comment,
                        voted_at_ms: voted_at_ms,
                    }) catch return ApprovalGateError.OutOfMemory;
                    report.votes_restored += 1;
                    vi += 1;
                }

                tenant_state.tickets.push(ApprovalTicketState {
                    ticket_id: ticket_id,
                    idempotency_key: idempotency_key,
                    agent_id: agent_id,
                    requester_id: requester_id,
                    session_id: session_id,
                    channel_hint: channel_hint,
                    action_kind: action_kind,
                    resource_target: resource_target,
                    action_preview: action_preview,
                    justification: justification,
                    matched_rule_id: matched_rule_id,
                    policy_reason: policy_reason,
                    decision: decision,
                    risk_tier: risk_tier,
                    status: status,
                    required_approvals: required_approvals,
                    approvals_count: approvals_count,
                    rejections_count: rejections_count,
                    allow_self_approval: allow_self_approval,
                    allowed_roles: allowed_roles,
                    payload_hash: payload_hash,
                    created_at_ms: created_at_ms,
                    updated_at_ms: updated_at_ms,
                    expires_at_ms: expires_at_ms,
                    grant_ttl_ms: grant_ttl_ms,
                    grant_token: grant_token,
                    grant_issued: grant_issued,
                    grant_consumed: grant_consumed,
                    grant_expires_at_ms: grant_expires_at_ms,
                    executed_at_ms: executed_at_ms,
                    executor_id: executor_id,
                    votes: votes,
                }) catch return ApprovalGateError.OutOfMemory;
                report.tickets_restored += 1;
                ki += 1;
            }

            // Decode audit events
            const a_count = (r.readU32LE()?) as usize;
            let ai: usize = 0;
            while (ai < a_count) {
                const seq = r.readU64LE()?;
                const kind = decodeAuditEventKind(r.readU8()?)?;
                const timestamp_ms = r.readI64LE()?;
                const actor_id = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, actor_id);
                const target_id = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, target_id);
                const detail = r.readStrOwned(_.alloc)?;
                errdefer freeBytes(_.alloc, detail);

                tenant_state.audit_events.push(AuditEventState {
                    seq: seq,
                    kind: kind,
                    timestamp_ms: timestamp_ms,
                    actor_id: actor_id,
                    target_id: target_id,
                    detail: detail,
                }) catch return ApprovalGateError.OutOfMemory;
                report.audit_events_restored += 1;
                ai += 1;
            }

            staged_tenants.push(tenant_state) catch return ApprovalGateError.OutOfMemory;
            report.tenants_restored += 1;
            ti += 1;
        }

        if (r.pos != raw.len) {
            return ApprovalGateError.InvalidArchive;
        }

        // Verify tenant capacity before mutating live state
        let new_tenants_needed: usize = 0;
        let ci: usize = 0;
        while (ci < staged_tenants.items.len) {
            if (_.findTenantIndex(staged_tenants.items[ci].tenant_id) == null) {
                new_tenants_needed += 1;
            }
            ci += 1;
        }
        if (_.tenants.items.len + new_tenants_needed > _.config.max_tenants) {
            return ApprovalGateError.TenantCapacityExceeded;
        }

        // Pre-reserve capacity so the commit loop below cannot fail with OOM
        _.tenants.reserve(new_tenants_needed) catch {
            return ApprovalGateError.OutOfMemory;
        };

        // Atomic commit: replace matching tenants or append new ones
        let mi: usize = 0;
        while (mi < staged_tenants.items.len) {
            const incoming = staged_tenants.items[mi];
            if (existing_idx := _.findTenantIndex(incoming.tenant_id)) {
                _.tenants.items[existing_idx].deinit(_.alloc);
                _.tenants.items[existing_idx] = incoming;
            } else {
                _.tenants.appendAssumeCapacity(incoming);
            }
            mi += 1;
        }
        staged_tenants.deinit();

        return report;
    }
}
