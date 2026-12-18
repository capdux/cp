// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error HandoffBusError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptyAgentId, EmptyHandoffId, EmptyCapability, EmptyNamespace, EmptyKey, EmptyRoundId, EmptyOptionId, InvalidWeight, InvalidCapacity, InvalidMaxHops, InvalidTtl, InvalidOptions, InvalidQuorum, TenantNotFound, TenantCapacityExceeded, AgentAlreadyExists, AgentNotFound, AgentNotActive, AgentCapacityExceeded, AgentOverloaded, AgentHasInflightHandoffs, CapabilityCapacityExceeded, NoEligibleAgent, HandoffAlreadyExists, HandoffNotFound, HandoffCapacityExceeded, HandoffCycleDetected, MaxHopsExceeded, HandoffNotPending, HandoffNotAccepted, HandoffAlreadyTerminal, HandoffAssigneeMismatch, HandoffLeaseExpired, BlackboardEntryNotFound, BlackboardCapacityExceeded, BlackboardEntryExpired, VersionConflict, ConsensusRoundAlreadyExists, ConsensusRoundNotFound, ConsensusRoundCapacityExceeded, ConsensusRoundNotOpen, ConsensusRoundExpired, OptionNotFound, VoterNotRegistered, VoterNotEligible, DuplicateVote, VoteCapacityExceeded, NoEligibleVoters, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch, CompressionFailed, DecompressionFailed }

export enum AgentStatus {
    Online = 0,
    Draining = 1,
    Offline = 2
}

export enum HandoffStatus {
    Pending = 0,
    Accepted = 1,
    Completed = 2,
    Escalated = 3,
    Reclaimed = 4,
    Cancelled = 5
}

export enum HandoffPriority {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3
}

export enum BlackboardOp {
    Put = 0,
    Delete = 1,
    Expired = 2
}

export enum ConsensusPolicy {
    Majority = 0,
    SuperMajority = 1,
    Unanimous = 2,
    WeightedQuorum = 3
}

export enum ConsensusStatus {
    Open = 0,
    Decided = 1,
    Deadlocked = 2,
    Expired = 3,
    Cancelled = 4
}

export enum AuditEventKind {
    AgentRegistered = 0,
    AgentStatusUpdated = 1,
    AgentUnregistered = 2,
    HandoffCreated = 3,
    HandoffAccepted = 4,
    HandoffCompleted = 5,
    HandoffEscalated = 6,
    HandoffReclaimed = 7,
    HandoffCancelled = 8,
    BlackboardWritten = 9,
    BlackboardDeleted = 10,
    BlackboardExpired = 11,
    ConsensusOpened = 12,
    ConsensusVoted = 13,
    ConsensusDecided = 14,
    ConsensusDeadlocked = 15,
    ConsensusExpired = 16
}

export class HandoffBusConfig {
    max_tenants: usize,
    max_agents_per_tenant: usize,
    max_capabilities_per_agent: usize,
    max_handoffs_per_tenant: usize,
    default_max_hops: u16,
    default_lease_ttl_ms: i64,
    max_blackboard_entries_per_tenant: usize,
    max_blackboard_history_per_tenant: usize,
    max_consensus_rounds_per_tenant: usize,
    max_options_per_round: usize,
    max_votes_per_round: usize,
    default_consensus_ttl_ms: i64,
    max_audit_events_per_tenant: usize,
    max_archive_bytes: usize,
    zstd_level: i32,
    fn validate(): !void;
}

export class AgentRegistrationInput {
    agent_id: &[]u8,
    role: &[]u8,
    capabilities: &[]&[]u8,
    weight: u32,
    max_inflight: u32,
    status: AgentStatus,
    metadata: &[]u8,
    now_ms: i64,
}

export class HandoffRequestInput {
    handoff_id: &[]u8,
    correlation_id: &[]u8,
    parent_handoff_id: &[]u8,
    from_agent_id: &[]u8,
    to_agent_id: &[]u8,
    target_capability: &[]u8,
    priority: HandoffPriority,
    max_hops: u16,
    lease_ttl_ms: i64,
    context_summary: &[]u8,
    payload_json: &[]u8,
    now_ms: i64,
}

export class EscalateHandoffInput {
    next_handoff_id: &[]u8,
    to_agent_id: &[]u8,
    target_capability: &[]u8,
    reason: &[]u8,
    context_summary: &[]u8,
    payload_json: &[]u8,
    lease_ttl_ms: i64,
    now_ms: i64,
}

export class BlackboardPutInput {
    namespace: &[]u8,
    key: &[]u8,
    value: &[]u8,
    author_agent_id: &[]u8,
    expected_version: u64?,
    ttl_ms: i64,
    metadata: &[]u8,
    now_ms: i64,
}

export class BlackboardWriteResult {
    version: u64,
    value_hash: u64,
    history_seq: u64,
    expires_at_ms: i64,
}

export class ConsensusRoundInput {
    round_id: &[]u8,
    topic: &[]u8,
    policy: ConsensusPolicy,
    options: &[]&[]u8,
    required_capability: &[]u8,
    eligible_voters: &[]&[]u8,
    quorum_weight: u64,
    ttl_ms: i64,
    created_by_agent_id: &[]u8,
    now_ms: i64,
}

export class ConsensusVoteInput {
    round_id: &[]u8,
    voter_agent_id: &[]u8,
    option_id: &[]u8,
    rationale: &[]u8,
    now_ms: i64,
}

export class AgentView {
    alloc: std.mem.Allocator,
    agent_id: []u8,
    role: []u8,
    capabilities: [][]u8,
    weight: u32,
    max_inflight: u32,
    inflight_count: u32,
    total_completed: u64,
    total_reclaimed: u64,
    status: AgentStatus,
    metadata: []u8,
    registered_at_ms: i64,
    updated_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut AgentView);
}

export class AgentList {
    alloc: std.mem.Allocator,
    items: []AgentView,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut AgentList);
}

export class HandoffReceipt {
    alloc: std.mem.Allocator,
    handoff_id: []u8,
    correlation_id: []u8,
    from_agent_id: []u8,
    to_agent_id: []u8,
    target_capability: []u8,
    hop_count: u16,
    max_hops: u16,
    status: HandoffStatus,
    lease_expires_at_ms: i64,
    payload_hash: u64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut HandoffReceipt);
}

export class HandoffView {
    alloc: std.mem.Allocator,
    handoff_id: []u8,
    correlation_id: []u8,
    parent_handoff_id: []u8,
    from_agent_id: []u8,
    to_agent_id: []u8,
    target_capability: []u8,
    priority: HandoffPriority,
    status: HandoffStatus,
    hop_count: u16,
    max_hops: u16,
    hop_chain: [][]u8,
    context_summary: []u8,
    payload_json: []u8,
    payload_hash: u64,
    result_summary: []u8,
    result_payload: []u8,
    created_at_ms: i64,
    accepted_at_ms: i64,
    lease_expires_at_ms: i64,
    completed_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut HandoffView);
}

export class HandoffList {
    alloc: std.mem.Allocator,
    items: []HandoffView,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut HandoffList);
}

export class ReclaimReport {
    alloc: std.mem.Allocator,
    reclaimed_count: usize,
    reclaimed_ids: [][]u8,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ReclaimReport);
}

export class BlackboardEntryView {
    alloc: std.mem.Allocator,
    namespace: []u8,
    key: []u8,
    value: []u8,
    value_hash: u64,
    version: u64,
    author_agent_id: []u8,
    metadata: []u8,
    created_at_ms: i64,
    updated_at_ms: i64,
    expires_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BlackboardEntryView);
}

export class BlackboardEntryList {
    alloc: std.mem.Allocator,
    items: []BlackboardEntryView,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BlackboardEntryList);
}

export class BlackboardHistoryView {
    alloc: std.mem.Allocator,
    seq: u64,
    namespace: []u8,
    key: []u8,
    op: BlackboardOp,
    version: u64,
    author_agent_id: []u8,
    value: []u8,
    value_hash: u64,
    timestamp_ms: i64,
    expires_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BlackboardHistoryView);
}

export class BlackboardHistoryList {
    alloc: std.mem.Allocator,
    items: []BlackboardHistoryView,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BlackboardHistoryList);
}

export class OptionTallyView {
    alloc: std.mem.Allocator,
    option_id: []u8,
    vote_count: usize,
    total_weight: u64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut OptionTallyView);
}

export class ConsensusVoteView {
    alloc: std.mem.Allocator,
    voter_agent_id: []u8,
    option_id: []u8,
    weight: u32,
    rationale: []u8,
    voted_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ConsensusVoteView);
}

export class ConsensusRoundView {
    alloc: std.mem.Allocator,
    round_id: []u8,
    topic: []u8,
    policy: ConsensusPolicy,
    status: ConsensusStatus,
    required_capability: []u8,
    created_by_agent_id: []u8,
    winning_option_id: []u8,
    quorum_weight: u64,
    total_eligible_weight: u64,
    eligible_voter_count: usize,
    cast_weight: u64,
    vote_count: usize,
    tallies: []OptionTallyView,
    votes: []ConsensusVoteView,
    created_at_ms: i64,
    expires_at_ms: i64,
    decided_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ConsensusRoundView);
}

export class AuditEventView {
    alloc: std.mem.Allocator,
    seq: u64,
    kind: AuditEventKind,
    subject_id: []u8,
    actor_id: []u8,
    detail: []u8,
    timestamp_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut AuditEventView);
}

export class AuditEventList {
    alloc: std.mem.Allocator,
    items: []AuditEventView,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut AuditEventList);
}

export class TenantStats {
    agent_count: usize,
    online_agent_count: usize,
    handoff_count: usize,
    active_handoff_count: usize,
    blackboard_entry_count: usize,
    blackboard_history_count: usize,
    consensus_round_count: usize,
    open_consensus_count: usize,
    audit_event_count: usize,
}

export class HubStats {
    tenant_count: usize,
    agent_count: usize,
    handoff_count: usize,
    active_handoff_count: usize,
    blackboard_entry_count: usize,
    blackboard_history_count: usize,
    consensus_round_count: usize,
    audit_event_count: usize,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    tenant_count: u16,
    handoff_count: u16,
    round_count: u16,
    raw_size: u32,
    compressed_size: u32,
    raw_fnv1a64: u64,
    compressed_fnv1a64: u64,
}

export class RestoreReport {
    tenants_restored: usize,
    agents_restored: usize,
    handoffs_restored: usize,
    blackboard_entries_restored: usize,
    blackboard_history_restored: usize,
    consensus_rounds_restored: usize,
    votes_restored: usize,
    audit_events_restored: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

export fn fnv1a64(data: &[]u8): u64;
export fn computePayloadHash(data: &[]u8): u64;
export fn dupStr(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn dupStrSlice(alloc: std.mem.Allocator, src: &[]&[]u8): ![][]u8;
export fn dupOwnedStrSlice(alloc: std.mem.Allocator, src: &[][]u8): ![][]u8;
export fn appendFormatId(alloc: std.mem.Allocator, prefix: &[]u8, seq: u64): ![]u8;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeU16LE(_: auto, v: u16): !void;
    fn writeU32LE(_: auto, v: u32): !void;
    fn writeU64LE(_: auto, v: u64): !void;
    fn writeI64LE(_: auto, v: i64): !void;
    fn writeStr(_: auto, s: &[]u8): !void;
    fn toOwnedSlice(_: auto): ![]u8;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU16LE(_: auto): !u16;
    fn readU32LE(_: auto): !u32;
    fn readU64LE(_: auto): !u64;
    fn readI64LE(_: auto): !i64;
    fn readStrOwned(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class AgentRecord {
    agent_id: []u8,
    role: []u8,
    capabilities: std.ArrayListUnmanaged([]u8),
    weight: u32,
    max_inflight: u32,
    inflight_count: u32,
    total_completed: u64,
    total_reclaimed: u64,
    status: AgentStatus,
    metadata: []u8,
    registered_at_ms: i64,
    updated_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasCapability(cap_name: &[]u8): bool;
    fn toView(out_alloc: std.mem.Allocator): !AgentView;
}

export class HandoffRecord {
    handoff_id: []u8,
    correlation_id: []u8,
    parent_handoff_id: []u8,
    from_agent_id: []u8,
    to_agent_id: []u8,
    target_capability: []u8,
    priority: HandoffPriority,
    status: HandoffStatus,
    hop_count: u16,
    max_hops: u16,
    hop_chain: std.ArrayListUnmanaged([]u8),
    context_summary: []u8,
    payload_json: []u8,
    payload_hash: u64,
    result_summary: []u8,
    result_payload: []u8,
    created_at_ms: i64,
    accepted_at_ms: i64,
    lease_expires_at_ms: i64,
    completed_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn containsInHopChain(agent_id: &[]u8): bool;
    fn toReceipt(out_alloc: std.mem.Allocator): !HandoffReceipt;
    fn toView(out_alloc: std.mem.Allocator): !HandoffView;
}

export class BlackboardEntryRecord {
    namespace: []u8,
    key: []u8,
    value: []u8,
    value_hash: u64,
    version: u64,
    author_agent_id: []u8,
    metadata: []u8,
    created_at_ms: i64,
    updated_at_ms: i64,
    expires_at_ms: i64,
    deleted: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isExpiredAt(now_ms: i64): bool;
    fn toView(out_alloc: std.mem.Allocator): !BlackboardEntryView;
}

export class BlackboardHistoryRecord {
    seq: u64,
    namespace: []u8,
    key: []u8,
    op: BlackboardOp,
    version: u64,
    author_agent_id: []u8,
    value: []u8,
    value_hash: u64,
    timestamp_ms: i64,
    expires_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toView(out_alloc: std.mem.Allocator): !BlackboardHistoryView;
}

export class ConsensusVoteRecord {
    voter_agent_id: []u8,
    option_id: []u8,
    weight: u32,
    rationale: []u8,
    voted_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toView(out_alloc: std.mem.Allocator): !ConsensusVoteView;
}

export class ConsensusRoundRecord {
    round_id: []u8,
    topic: []u8,
    policy: ConsensusPolicy,
    status: ConsensusStatus,
    options: std.ArrayListUnmanaged([]u8),
    required_capability: []u8,
    eligible_voters: std.ArrayListUnmanaged([]u8),
    created_by_agent_id: []u8,
    winning_option_id: []u8,
    quorum_weight: u64,
    total_eligible_weight: u64,
    eligible_voter_count: usize,
    votes: std.ArrayListUnmanaged(ConsensusVoteRecord),
    created_at_ms: i64,
    expires_at_ms: i64,
    decided_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasOption(option_id: &[]u8): bool;
    fn hasVoted(voter_agent_id: &[]u8): bool;
    fn isInExplicitVoters(voter_agent_id: &[]u8): bool;
    fn totalCastWeight(): u64;
    fn optionWeight(option_id: &[]u8): u64;
    fn optionVoteCount(option_id: &[]u8): usize;
    fn toView(out_alloc: std.mem.Allocator): !ConsensusRoundView;
}

export class AuditEventRecord {
    seq: u64,
    kind: AuditEventKind,
    subject_id: []u8,
    actor_id: []u8,
    detail: []u8,
    timestamp_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toView(out_alloc: std.mem.Allocator): !AuditEventView;
}

export class TenantSwarmState {
    tenant_id: []u8,
    next_handoff_seq: u64,
    next_correlation_seq: u64,
    next_blackboard_seq: u64,
    next_round_seq: u64,
    next_audit_seq: u64,
    agents: std.ArrayListUnmanaged(AgentRecord),
    handoffs: std.ArrayListUnmanaged(HandoffRecord),
    blackboard: std.ArrayListUnmanaged(BlackboardEntryRecord),
    blackboard_history: std.ArrayListUnmanaged(BlackboardHistoryRecord),
    consensus_rounds: std.ArrayListUnmanaged(ConsensusRoundRecord),
    audit_events: std.ArrayListUnmanaged(AuditEventRecord),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findAgentIndex(agent_id: &[]u8): usize?;
    fn findHandoffIndex(handoff_id: &[]u8): usize?;
    fn findBlackboardIndex(namespace: &[]u8, key: &[]u8): usize?;
    fn findRoundIndex(round_id: &[]u8): usize?;
    fn appendAudit(_: auto, alloc: std.mem.Allocator, max_events: usize, kind: AuditEventKind, subject_id: &[]u8, actor_id: &[]u8, detail: &[]u8, timestamp_ms: i64): !void;
    fn appendBlackboardHistory(_: auto, alloc: std.mem.Allocator, max_history: usize, namespace: &[]u8, key: &[]u8, op: BlackboardOp, version: u64, author_agent_id: &[]u8, value: &[]u8, value_hash: u64, timestamp_ms: i64, expires_at_ms: i64): !u64;
}

export fn containsSliceStr(list: &[][]u8, needle: &[]u8): bool;
export fn containsConstSliceStr(list: &[]&[]u8, needle: &[]u8): bool;
export fn statusLabel(s: HandoffStatus): &[]u8;
export fn consensusStatusLabel(s: ConsensusStatus): &[]u8;
export fn consensusPolicyLabel(p: ConsensusPolicy): &[]u8;
export fn agentStatusLabel(s: AgentStatus): &[]u8;
export class HandoffBusHub {
    alloc: std.mem.Allocator,
    config: HandoffBusConfig,
    tenants: std.ArrayListUnmanaged(TenantSwarmState),
    freed: bool,
    fn init(alloc: std.mem.Allocator): HandoffBusHub;
    fn initWithConfig(alloc: std.mem.Allocator, config: HandoffBusConfig): !HandoffBusHub;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut HandoffBusHub);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn ensureTenantIndex(_: auto, tenant_id: &[]u8): !usize;
    fn requireTenantIndex(tenant_id: &[]u8): !usize;
    fn registerAgent(_: auto, tenant_id: &[]u8, input: AgentRegistrationInput): !void;
    fn updateAgentStatus(_: auto, tenant_id: &[]u8, agent_id: &[]u8, status: AgentStatus, now_ms: i64): !void;
    fn unregisterAgent(_: auto, tenant_id: &[]u8, agent_id: &[]u8, now_ms: i64): !void;
    fn getAgent(tenant_id: &[]u8, agent_id: &[]u8, out_alloc: std.mem.Allocator): !AgentView;
    fn listAgentsByCapability(tenant_id: &[]u8, capability: &[]u8, only_available: bool, out_alloc: std.mem.Allocator): !AgentList;
    fn selectBestAgentIndex(tenant: &TenantSwarmState, target_capability: &[]u8, excluded_chain: &[][]u8): usize?;
    fn handoff(_: auto, tenant_id: &[]u8, input: HandoffRequestInput, out_alloc: std.mem.Allocator): !HandoffReceipt;
    fn acceptHandoff(_: auto, tenant_id: &[]u8, handoff_id: &[]u8, agent_id: &[]u8, now_ms: i64, lease_extend_ms: i64): !void;
    fn completeHandoff(_: auto, tenant_id: &[]u8, handoff_id: &[]u8, agent_id: &[]u8, result_summary: &[]u8, result_payload: &[]u8, now_ms: i64): !void;
    fn escalateHandoff(_: auto, tenant_id: &[]u8, handoff_id: &[]u8, from_agent_id: &[]u8, input: EscalateHandoffInput, out_alloc: std.mem.Allocator): !HandoffReceipt;
    fn cancelHandoff(_: auto, tenant_id: &[]u8, handoff_id: &[]u8, reason: &[]u8, now_ms: i64): !void;
    fn reclaimExpiredHandoffs(_: auto, tenant_id: &[]u8, now_ms: i64, out_alloc: std.mem.Allocator): !ReclaimReport;
    fn getHandoff(tenant_id: &[]u8, handoff_id: &[]u8, out_alloc: std.mem.Allocator): !HandoffView;
    fn listHandoffs(tenant_id: &[]u8, filter_status: HandoffStatus?, out_alloc: std.mem.Allocator): !HandoffList;
    fn putBlackboard(_: auto, tenant_id: &[]u8, input: BlackboardPutInput): !BlackboardWriteResult;
    fn getBlackboard(tenant_id: &[]u8, namespace: &[]u8, key: &[]u8, now_ms: i64, out_alloc: std.mem.Allocator): !BlackboardEntryView;
    fn deleteBlackboard(_: auto, tenant_id: &[]u8, namespace: &[]u8, key: &[]u8, author_agent_id: &[]u8, expected_version: u64?, now_ms: i64): !u64;
    fn sweepExpiredBlackboard(_: auto, tenant_id: &[]u8, now_ms: i64): !usize;
    fn listBlackboardNamespace(tenant_id: &[]u8, namespace: &[]u8, now_ms: i64, out_alloc: std.mem.Allocator): !BlackboardEntryList;
    fn listBlackboardHistory(tenant_id: &[]u8, namespace_filter: &[]u8, key_filter: &[]u8, since_seq: u64, out_alloc: std.mem.Allocator): !BlackboardHistoryList;
    fn openConsensusRound(_: auto, tenant_id: &[]u8, input: ConsensusRoundInput, out_alloc: std.mem.Allocator): !ConsensusRoundView;
    fn optionMeetsPolicy(round: &ConsensusRoundRecord, opt_weight: u64, cast_weight: u64): bool;
    fn canAnyOptionStillWin(round: &ConsensusRoundRecord, remaining_weight: u64): bool;
    fn castConsensusVote(_: auto, tenant_id: &[]u8, input: ConsensusVoteInput, out_alloc: std.mem.Allocator): !ConsensusRoundView;
    fn getConsensusRound(tenant_id: &[]u8, round_id: &[]u8, out_alloc: std.mem.Allocator): !ConsensusRoundView;
    fn expireDueConsensusRounds(_: auto, tenant_id: &[]u8, now_ms: i64): !usize;
    fn listAuditEvents(tenant_id: &[]u8, since_seq: u64, out_alloc: std.mem.Allocator): !AuditEventList;
    fn tenantStats(tenant_id: &[]u8): !TenantStats;
    fn stats(): HubStats;
    fn renderSwarmSummaryMarkdown(tenant_id: &[]u8, now_ms: i64, out_alloc: std.mem.Allocator): ![]u8;
    fn encodeTenant(w: &mut BinWriter, t: &TenantSwarmState): !void;
    fn encodeRawPayload(out_alloc: std.mem.Allocator, filter_tenant: &[]u8): ![]u8;
    fn buildArchiveFrame(out_alloc: std.mem.Allocator, raw: &[]u8, tenant_count: u16, handoff_count: u16, round_count: u16, zstd_level: i32): ![]u8;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, zstd_level: i32): ![]u8;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(out_alloc: std.mem.Allocator, tenant_id: &[]u8, zstd_level: i32): ![]u8;
    fn decodeTenantState(alloc: std.mem.Allocator, r: &mut BinReader, report: &mut RestoreReport): !TenantSwarmState;
    fn importArchive(_: auto, archive: &[]u8): !RestoreReport;
}

export enum FanOutTaskState {
    Pending,
    Succeeded,
    Failed
}

export enum FanOutStatus {
    InProgress,
    QuorumReached,
    QuorumFailed
}

export class FanOutSlot {
    occupied: bool,
    task_id: u32,
    worker_agent_id: u32,
    state: FanOutTaskState,
    score: f32,
    result_summary: string,
    completed_ms: i64,
}

export class FanOutSummary {
    submitted: usize,
    pending: usize,
    succeeded: usize,
    failed: usize,
    quorum: usize,
    status: FanOutStatus,
}

export class FanOutAggregator {
    slots: []FanOutSlot,
    submitted_count: usize,
    succeeded_count: usize,
    failed_count: usize,
    quorum: usize,
    fn init(slots: &mut []FanOutSlot, quorum: usize): FanOutAggregator?;
    fn submit(_: auto, task_id: u32, worker_agent_id: u32): bool;
    fn recordSuccess(_: auto, task_id: u32, score: f32, result_summary: string, completed_ms: i64): bool;
    fn recordFailure(_: auto, task_id: u32, reason: string, completed_ms: i64): bool;
    fn isQuorumReady(): bool;
    fn status(): FanOutStatus;
    fn summary(): FanOutSummary;
    fn collectSucceeded(out_slots: &mut []FanOutSlot): usize;
}

export class AgentVote {
    answer_hash: u64,
    answer_index: usize,
    confidence: f64,
    agent_weight: f64,
}

export enum VoteConsensusStatus {
    Reached,
    NoQuorum,
    TieUnresolved,
    Empty
}

export class ConsensusResult {
    status: VoteConsensusStatus,
    winner_hash: u64,
    winner_index: usize,
    winner_weight: f64,
    total_weight: f64,
    agreement_ratio: f64,
    disagreement_entropy: f64,
    unique_answers: usize,
}

export class BordaResult {
    winner_candidate: usize,
    winner_points: f64,
    is_tie: bool,
}

export fn resolveConsensus(votes: &[]AgentVote, quorum_ratio: f64, use_confidence_weight: bool, unique_hashes_s: &mut []u64, unique_weights_s: &mut []f64, unique_first_idx_s: &mut []usize): ConsensusResult?;
export fn resolveBordaRanking(rankings_flat: &[]usize, n_voters: usize, n_candidates: usize, voter_weights: &[]f64, points_out: &mut []f64): BordaResult?;
