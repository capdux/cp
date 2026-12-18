// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error ApprovalGateError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptyRuleId, EmptyTicketId, EmptyAgentId, EmptyRequesterId, EmptyApproverId, EmptyActionKind, EmptyResourceTarget, EmptyActionPattern, EmptyGrantToken, InvalidQuorum, InvalidTtl, TenantNotFound, TenantCapacityExceeded, RuleAlreadyExists, RuleNotFound, RuleCapacityExceeded, RoleCapacityExceeded, TicketAlreadyExists, TicketNotFound, TicketCapacityExceeded, TicketNotPending, TicketExpired, TicketNotApproved, DuplicateVote, ApproverNotAuthorized, SelfApprovalForbidden, VoteCapacityExceeded, GrantInvalid, GrantAlreadyConsumed, GrantExpired, PayloadHashMismatch, IdempotencyPayloadConflict, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch, CompressionFailed, DecompressionFailed }

export enum PolicyDecision {
    AutoAllow = 0,
    AutoDeny = 1,
    RequireApproval = 2
}

export enum RiskTier {
    Low = 0,
    Medium = 1,
    High = 2,
    Critical = 3
}

export enum TicketStatus {
    Pending = 0,
    Approved = 1,
    Rejected = 2,
    Expired = 3,
    Cancelled = 4,
    Executed = 5
}

export enum VoteDecision {
    Approve = 0,
    Reject = 1
}

export enum AuditEventKind {
    PolicyAdded = 0,
    PolicyRemoved = 1,
    TicketSubmitted = 2,
    VoteCast = 3,
    TicketApproved = 4,
    TicketRejected = 5,
    TicketExpired = 6,
    TicketCancelled = 7,
    GrantConsumed = 8
}

export class ApprovalGateConfig {
    max_tenants: usize,
    max_rules_per_tenant: usize,
    max_tickets_per_tenant: usize,
    max_audit_events_per_tenant: usize,
    default_ticket_ttl_ms: i64,
    default_grant_ttl_ms: i64,
    allow_self_approval: bool,
    default_decision: PolicyDecision,
    default_risk_tier: RiskTier,
    default_required_approvals: u16,
    zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class PolicyRuleInput {
    rule_id: &[]u8,
    priority: i32,
    action_kind_pattern: &[]u8,
    resource_pattern: &[]u8,
    decision: PolicyDecision,
    risk_tier: RiskTier,
    required_approvals: u16,
    allowed_roles: &[]&[]u8,
    ttl_ms: i64,
    grant_ttl_ms: i64,
    allow_self_approval: bool,
    reason: &[]u8,
    enabled: bool,
}

export class ActionEvaluationInput {
    tenant_id: &[]u8,
    action_kind: &[]u8,
    resource_target: &[]u8,
}

export class PolicyEvaluationResult {
    alloc: std.mem.Allocator,
    decision: PolicyDecision,
    risk_tier: RiskTier,
    required_approvals: u16,
    ttl_ms: i64,
    grant_ttl_ms: i64,
    allow_self_approval: bool,
    matched_rule_id: []u8,
    reason: []u8,
    allowed_roles: [][]u8,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut PolicyEvaluationResult);
}

export class ApprovalRequestInput {
    tenant_id: &[]u8,
    ticket_id: &[]u8,
    idempotency_key: &[]u8,
    agent_id: &[]u8,
    requester_id: &[]u8,
    session_id: &[]u8,
    channel_hint: &[]u8,
    action_kind: &[]u8,
    resource_target: &[]u8,
    action_preview: &[]u8,
    payload_bytes: &[]u8,
    justification: &[]u8,
    now_ms: i64,
    ttl_override_ms: i64,
    required_approvals_override: u16,
}

export class SubmitApprovalResult {
    alloc: std.mem.Allocator,
    decision: PolicyDecision,
    deduplicated: bool,
    ticket_id: []u8,
    status: TicketStatus,
    risk_tier: RiskTier,
    required_approvals: u16,
    expires_at_ms: i64,
    payload_hash: u64,
    payload_hash_hex: [16]u8,
    matched_rule_id: []u8,
    reason: []u8,
    grant_token: []u8,
    grant_expires_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut SubmitApprovalResult);
}

export class VoteInput {
    tenant_id: &[]u8,
    ticket_id: &[]u8,
    approver_id: &[]u8,
    approver_role: &[]u8,
    decision: VoteDecision,
    comment: &[]u8,
    now_ms: i64,
}

export class VoteOutcome {
    alloc: std.mem.Allocator,
    ticket_id: []u8,
    status: TicketStatus,
    approvals_count: u16,
    rejections_count: u16,
    required_approvals: u16,
    quorum_reached: bool,
    grant_token: []u8,
    grant_expires_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut VoteOutcome);
}

export class ConsumeGrantInput {
    tenant_id: &[]u8,
    ticket_id: &[]u8,
    grant_token: &[]u8,
    payload_bytes: &[]u8,
    executor_id: &[]u8,
    now_ms: i64,
}

export class ExecutionGrantReceipt {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    ticket_id: []u8,
    action_kind: []u8,
    resource_target: []u8,
    executor_id: []u8,
    payload_hash: u64,
    executed_at_ms: i64,
    approvals_count: u16,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ExecutionGrantReceipt);
}

export class VoteRecordView {
    approver_id: []u8,
    approver_role: []u8,
    decision: VoteDecision,
    comment: []u8,
    voted_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ApprovalTicketView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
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
    payload_hash_hex: [16]u8,
    created_at_ms: i64,
    updated_at_ms: i64,
    expires_at_ms: i64,
    grant_issued: bool,
    grant_consumed: bool,
    grant_expires_at_ms: i64,
    executed_at_ms: i64,
    executor_id: []u8,
    votes: []VoteRecordView,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ApprovalTicketView);
}

export class PolicyRuleView {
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PolicyRuleList {
    alloc: std.mem.Allocator,
    items: []PolicyRuleView,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut PolicyRuleList);
}

export class TicketSummaryView {
    tenant_id: []u8,
    ticket_id: []u8,
    agent_id: []u8,
    requester_id: []u8,
    action_kind: []u8,
    resource_target: []u8,
    risk_tier: RiskTier,
    status: TicketStatus,
    approvals_count: u16,
    required_approvals: u16,
    expires_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TicketSummaryList {
    alloc: std.mem.Allocator,
    items: []TicketSummaryView,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut TicketSummaryList);
}

export class AuditEventView {
    seq: u64,
    kind: AuditEventKind,
    timestamp_ms: i64,
    actor_id: []u8,
    target_id: []u8,
    detail: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AuditEventList {
    alloc: std.mem.Allocator,
    items: []AuditEventView,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut AuditEventList);
}

export class ApprovalCardOptions {
    now_ms: i64,
    include_command_hints: bool,
    include_payload_hash: bool,
    include_votes: bool,
    max_preview_chars: usize,
}

export class ExpireSweepReport {
    scanned_tickets: usize,
    expired_tickets: usize,
}

export class HubStats {
    tenant_count: usize,
    rule_count: usize,
    ticket_count: usize,
    pending_tickets: usize,
    approved_tickets: usize,
    rejected_tickets: usize,
    expired_tickets: usize,
    cancelled_tickets: usize,
    executed_tickets: usize,
    total_votes: usize,
    audit_event_count: usize,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    tenant_count: u16,
    ticket_count: u16,
    raw_fnv1a64: u64,
    compressed_fnv1a64: u64,
}

export class RestoreReport {
    tenants_restored: usize,
    rules_restored: usize,
    tickets_restored: usize,
    votes_restored: usize,
    audit_events_restored: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

export fn fnv1a64(data: &[]u8): u64;
export fn fnv1a64Feed(seed: u64, data: &[]u8): u64;
export fn splitmix64(x_in: u64): u64;
export fn formatHex64(val: u64): [16]u8;
export fn computePayloadHash(payload_bytes: &[]u8): u64;
export fn constantTimeEql(a: &[]u8, b: &[]u8): bool;
export fn wildcardMatch(pattern: &[]u8, text: &[]u8): bool;
export fn patternSpecificity(pattern: &[]u8): usize;
export fn decisionPrecedence(d: PolicyDecision): u8;
export fn riskTierLabel(tier: RiskTier): &[]u8;
export fn ticketStatusLabel(status: TicketStatus): &[]u8;
export fn policyDecisionLabel(decision: PolicyDecision): &[]u8;
export fn dupeBytes(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn dupeStringSlice(alloc: std.mem.Allocator, src: &[]&[]u8): ![][]u8;
export fn dupeOwnedStringSlice(alloc: std.mem.Allocator, src: &[][]u8): ![][]u8;
export fn freeStringSlice(alloc: std.mem.Allocator, items: [][]u8);
export fn roleIsAllowed(allowed_roles: &[][]u8, approver_role: &[]u8): bool;
export fn mintGrantToken(alloc: std.mem.Allocator, tenant_id: &[]u8, ticket_id: &[]u8, payload_hash: u64, nonce: u64, now_ms: i64): ![]u8;
export class BinWriter {
    buf: std.ArrayListUnmanaged(u8),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeU8(_: auto, alloc: std.mem.Allocator, v: u8): !void;
    fn writeBool(_: auto, alloc: std.mem.Allocator, v: bool): !void;
    fn writeU16LE(_: auto, alloc: std.mem.Allocator, v: u16): !void;
    fn writeU32LE(_: auto, alloc: std.mem.Allocator, v: u32): !void;
    fn writeI32LE(_: auto, alloc: std.mem.Allocator, v: i32): !void;
    fn writeU64LE(_: auto, alloc: std.mem.Allocator, v: u64): !void;
    fn writeI64LE(_: auto, alloc: std.mem.Allocator, v: i64): !void;
    fn writeStr(_: auto, alloc: std.mem.Allocator, s: &[]u8): !void;
    fn writeStringSlice(_: auto, alloc: std.mem.Allocator, items: &[][]u8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readBool(_: auto): !bool;
    fn readU16LE(_: auto): !u16;
    fn readU32LE(_: auto): !u32;
    fn readI32LE(_: auto): !i32;
    fn readU64LE(_: auto): !u64;
    fn readI64LE(_: auto): !i64;
    fn readStrOwned(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn readStringSliceOwned(_: auto, alloc: std.mem.Allocator): ![][]u8;
}

export fn decodePolicyDecision(raw: u8): !PolicyDecision;
export fn decodeRiskTier(raw: u8): !RiskTier;
export fn decodeTicketStatus(raw: u8): !TicketStatus;
export fn decodeVoteDecision(raw: u8): !VoteDecision;
export fn decodeAuditEventKind(raw: u8): !AuditEventKind;
export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class PolicyRuleState {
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toView(alloc: std.mem.Allocator): !PolicyRuleView;
}

export class VoteRecordState {
    approver_id: []u8,
    approver_role: []u8,
    decision: VoteDecision,
    comment: []u8,
    voted_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toView(alloc: std.mem.Allocator): !VoteRecordView;
}

export class ApprovalTicketState {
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
    votes: std.ArrayListUnmanaged(VoteRecordState),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasVoted(approver_id: &[]u8): bool;
    fn toView(alloc: std.mem.Allocator, tenant_id: &[]u8): !ApprovalTicketView;
}

export class AuditEventState {
    seq: u64,
    kind: AuditEventKind,
    timestamp_ms: i64,
    actor_id: []u8,
    target_id: []u8,
    detail: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toView(alloc: std.mem.Allocator): !AuditEventView;
}

export class TenantApprovalState {
    tenant_id: []u8,
    next_rule_seq: u64,
    next_ticket_seq: u64,
    next_grant_nonce: u64,
    next_audit_seq: u64,
    rules: std.ArrayListUnmanaged(PolicyRuleState),
    tickets: std.ArrayListUnmanaged(ApprovalTicketState),
    audit_events: std.ArrayListUnmanaged(AuditEventState),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findRuleIndex(rule_id: &[]u8): usize?;
    fn findTicketIndex(ticket_id: &[]u8): usize?;
    fn findTicketByIdempotencyKey(key: &[]u8): usize?;
    fn appendAudit(_: auto, alloc: std.mem.Allocator, max_events: usize, kind: AuditEventKind, timestamp_ms: i64, actor_id: &[]u8, target_id: &[]u8, detail: &[]u8): !void;
}

export fn appendBuf(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export fn appendInt(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: i64): !void;
export fn appendUsize(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: usize): !void;
export fn renderApprovalCardMarkdown(alloc: std.mem.Allocator, ticket: &ApprovalTicketView, options: ApprovalCardOptions): ![]u8;
export class ApprovalGateHub {
    alloc: std.mem.Allocator,
    config: ApprovalGateConfig,
    tenants: std.ArrayListUnmanaged(TenantApprovalState),
    freed: bool,
    fn init(alloc: std.mem.Allocator): ApprovalGateHub;
    fn initWithConfig(alloc: std.mem.Allocator, config: ApprovalGateConfig): !ApprovalGateHub;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ApprovalGateHub);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn getOrCreateTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn validateRuleInput(input: PolicyRuleInput): !void;
    fn buildRuleState(input: PolicyRuleInput, seq: u64): !PolicyRuleState;
    fn addPolicyRule(_: auto, tenant_id: &[]u8, input: PolicyRuleInput): !void;
    fn upsertPolicyRule(_: auto, tenant_id: &[]u8, input: PolicyRuleInput): !void;
    fn setPolicyRuleEnabled(_: auto, tenant_id: &[]u8, rule_id: &[]u8, enabled: bool): !void;
    fn removePolicyRule(_: auto, tenant_id: &[]u8, rule_id: &[]u8): !void;
    fn listPolicyRules(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !PolicyRuleList;
    fn ruleBeats(candidate: &PolicyRuleState, best: &PolicyRuleState): bool;
    fn findBestMatchingRule(tenant: &TenantApprovalState, action_kind: &[]u8, resource_target: &[]u8): usize?;
    fn evaluateAction(out_alloc: std.mem.Allocator, input: ActionEvaluationInput): !PolicyEvaluationResult;
    fn formatAutoTicketId(alloc: std.mem.Allocator, seq: u64): ![]u8;
    fn submitApproval(_: auto, out_alloc: std.mem.Allocator, input: ApprovalRequestInput): !SubmitApprovalResult;
    fn approve(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, ticket_id: &[]u8, approver_id: &[]u8, approver_role: &[]u8, comment: &[]u8, now_ms: i64): !VoteOutcome;
    fn reject(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, ticket_id: &[]u8, approver_id: &[]u8, approver_role: &[]u8, comment: &[]u8, now_ms: i64): !VoteOutcome;
    fn castVote(_: auto, out_alloc: std.mem.Allocator, input: VoteInput): !VoteOutcome;
    fn expireDueTickets(_: auto, now_ms: i64): !ExpireSweepReport;
    fn expireTenantDueTickets(_: auto, tenant_id: &[]u8, now_ms: i64): !ExpireSweepReport;
    fn cancelTicket(_: auto, tenant_id: &[]u8, ticket_id: &[]u8, actor_id: &[]u8, reason: &[]u8, now_ms: i64): !void;
    fn consumeExecutionGrant(_: auto, out_alloc: std.mem.Allocator, input: ConsumeGrantInput): !ExecutionGrantReceipt;
    fn getTicket(out_alloc: std.mem.Allocator, tenant_id: &[]u8, ticket_id: &[]u8): !ApprovalTicketView;
    fn renderTicketCardMarkdown(out_alloc: std.mem.Allocator, tenant_id: &[]u8, ticket_id: &[]u8, options: ApprovalCardOptions): ![]u8;
    fn listPendingTickets(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !TicketSummaryList;
    fn listTenantTickets(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !TicketSummaryList;
    fn listTenantTicketsByFilter(out_alloc: std.mem.Allocator, tenant_id: &[]u8, filter_status: bool, status: TicketStatus): !TicketSummaryList;
    fn listAuditEvents(out_alloc: std.mem.Allocator, tenant_id: &[]u8): !AuditEventList;
    fn removeTenant(_: auto, tenant_id: &[]u8): !void;
    fn stats(): HubStats;
    fn tenantStats(tenant_id: &[]u8): !HubStats;
    fn encodeTenant(w: &mut BinWriter, alloc: std.mem.Allocator, tenant: &TenantApprovalState): !void;
    fn encodeRawPayload(out_alloc: std.mem.Allocator, filter_tenant: &[]u8): ![]u8;
    fn buildArchiveFrame(out_alloc: std.mem.Allocator, raw: &[]u8, tenant_count: u16, ticket_count: u16, zstd_level: i32): ![]u8;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, zstd_level: i32): ![]u8;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(out_alloc: std.mem.Allocator, tenant_id: &[]u8, zstd_level: i32): ![]u8;
    fn importArchive(_: auto, archive: &[]u8): !RestoreReport;
}

