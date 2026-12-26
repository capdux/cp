// @agent/handoff — Pure-CP, zero-FFI multi-tenant AI Agent swarm
// handoff bus, cycle-safe capability router, optimistic-CAS shared blackboard,
// weighted consensus voting engine, and RFC 8878 Zstd ("HNB1") hibernation archive.
//
// Architecture:
//   1. Multi-Tenant Agent Capability Directory & Load-Aware Router (`HandoffBusHub`):
//      - Registers per-tenant Agents with capability tags, expert voting weights,
//        inflight concurrency limits, and online/draining/offline status.
//      - Deterministic best-candidate selection by capability: filters `Online`
//        agents not already present in the current handoff hop chain, preferring
//        higher headroom ratio, lower inflight load, higher expert weight, and
//        lexicographical `agent_id` tie-breaking.
//   2. Cycle-Safe Swarm Handoff Bus & Lease Reclamation:
//      - Supports explicit target routing or automatic capability routing.
//      - Preserves full `hop_chain` across parent/escalated handoffs, rejecting
//        cycles (`HandoffCycleDetected`) and hop limit violations
//        (`MaxHopsExceeded`) before mutating capacity counters.
//      - Lease-governed lifecycle: `Pending` -> `Accepted` -> `Completed` /
//        `Escalated` / `Cancelled` / `Reclaimed`, with deterministic timeout
//        reclamation (`reclaimExpiredHandoffs`) releasing stuck capacity.
//   3. Optimistic-CAS Shared Blackboard (`Blackboard`):
//      - Keyed by `(tenant_id, namespace, key)` with strict monotonic version
//        numbers (`expected_version` mismatch returns `VersionConflict`).
//      - Supports TTL expiration, active expiration sweeping
//        (`sweepExpiredBlackboard`), and an append-only monotonic change log
//        (`listBlackboardHistory`) with FNV-1a64 value digests.
//   4. Weighted Multi-Agent Consensus Engine (`ConsensusRound`):
//      - Supports `Majority` (> 50%), `SuperMajority` (>= 2/3), `Unanimous`
//        (100%), and `WeightedQuorum` (custom weight threshold) policies.
//      - Enforces registered voter checks (`VoterNotRegistered`), eligibility
//        filters (`VoterNotEligible`), anti-duplicate voting (`DuplicateVote`),
//        expert weight tallying, and early deadlock detection (`Deadlocked`).
//   5. RFC 8878 Zstd ("HNB1") Hibernation Archive & Atomic Cold Restore:
//      - 36-byte dual FNV-1a64 self-verifying `"HNB1"` frame compressed via
//        `cap:pack`, enabling 0-byte swarm hibernation and atomic cross-instance
//        lossless restore with single-bit tamper detection (`ChecksumMismatch`).
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const HNB_MAGIC: []const u8 = "HNB1";
pub const HNB_VERSION: u8 = 1;
pub const HNB_HEADER_SIZE: usize = 36;
pub const HNB_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_MAX_TENANTS: usize = 4_096;
pub const DEFAULT_MAX_AGENTS_PER_TENANT: usize = 1_024;
pub const DEFAULT_MAX_CAPABILITIES_PER_AGENT: usize = 32;
pub const DEFAULT_MAX_HANDOFFS_PER_TENANT: usize = 8_192;
pub const DEFAULT_MAX_HOPS_PER_HANDOFF: u16 = 8;
pub const DEFAULT_HANDOFF_LEASE_TTL_MS: i64 = 5 * 60 * 1000;
pub const DEFAULT_MAX_BLACKBOARD_ENTRIES_PER_TENANT: usize = 8_192;
pub const DEFAULT_MAX_BLACKBOARD_HISTORY_PER_TENANT: usize = 16_384;
pub const DEFAULT_MAX_CONSENSUS_ROUNDS_PER_TENANT: usize = 2_048;
pub const DEFAULT_MAX_OPTIONS_PER_ROUND: usize = 32;
pub const DEFAULT_MAX_VOTES_PER_ROUND: usize = 128;
pub const DEFAULT_MAX_AUDIT_EVENTS_PER_TENANT: usize = 4_096;
pub const DEFAULT_CONSENSUS_TTL_MS: i64 = 15 * 60 * 1000;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// 1. Errors, Enums & Public Data Structures
// ============================================================================

pub err HandoffBusError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyAgentId,
    EmptyHandoffId,
    EmptyCapability,
    EmptyNamespace,
    EmptyKey,
    EmptyRoundId,
    EmptyOptionId,
    InvalidWeight,
    InvalidCapacity,
    InvalidMaxHops,
    InvalidTtl,
    InvalidOptions,
    InvalidQuorum,
    TenantNotFound,
    TenantCapacityExceeded,
    AgentAlreadyExists,
    AgentNotFound,
    AgentNotActive,
    AgentCapacityExceeded,
    AgentOverloaded,
    AgentHasInflightHandoffs,
    CapabilityCapacityExceeded,
    NoEligibleAgent,
    HandoffAlreadyExists,
    HandoffNotFound,
    HandoffCapacityExceeded,
    HandoffCycleDetected,
    MaxHopsExceeded,
    HandoffNotPending,
    HandoffNotAccepted,
    HandoffAlreadyTerminal,
    HandoffAssigneeMismatch,
    HandoffLeaseExpired,
    BlackboardEntryNotFound,
    BlackboardCapacityExceeded,
    BlackboardEntryExpired,
    VersionConflict,
    ConsensusRoundAlreadyExists,
    ConsensusRoundNotFound,
    ConsensusRoundCapacityExceeded,
    ConsensusRoundNotOpen,
    ConsensusRoundExpired,
    OptionNotFound,
    VoterNotRegistered,
    VoterNotEligible,
    DuplicateVote,
    VoteCapacityExceeded,
    NoEligibleVoters,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
    CompressionFailed,
    DecompressionFailed,
}

pub enum AgentStatus: u8 {
    Online = 0,
    Draining = 1,
    Offline = 2,
}

pub enum HandoffStatus: u8 {
    Pending = 0,
    Accepted = 1,
    Completed = 2,
    Escalated = 3,
    Reclaimed = 4,
    Cancelled = 5,
}

pub enum HandoffPriority: u8 {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3,
}

pub enum BlackboardOp: u8 {
    Put = 0,
    Delete = 1,
    Expired = 2,
}

pub enum ConsensusPolicy: u8 {
    Majority = 0,
    SuperMajority = 1,
    Unanimous = 2,
    WeightedQuorum = 3,
}

pub enum ConsensusStatus: u8 {
    Open = 0,
    Decided = 1,
    Deadlocked = 2,
    Expired = 3,
    Cancelled = 4,
}

pub enum AuditEventKind: u8 {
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
    ConsensusExpired = 16,
}

pub struct HandoffBusConfig {
    pub max_tenants: usize = DEFAULT_MAX_TENANTS,
    pub max_agents_per_tenant: usize = DEFAULT_MAX_AGENTS_PER_TENANT,
    pub max_capabilities_per_agent: usize = DEFAULT_MAX_CAPABILITIES_PER_AGENT,
    pub max_handoffs_per_tenant: usize = DEFAULT_MAX_HANDOFFS_PER_TENANT,
    pub default_max_hops: u16 = DEFAULT_MAX_HOPS_PER_HANDOFF,
    pub default_lease_ttl_ms: i64 = DEFAULT_HANDOFF_LEASE_TTL_MS,
    pub max_blackboard_entries_per_tenant: usize = DEFAULT_MAX_BLACKBOARD_ENTRIES_PER_TENANT,
    pub max_blackboard_history_per_tenant: usize = DEFAULT_MAX_BLACKBOARD_HISTORY_PER_TENANT,
    pub max_consensus_rounds_per_tenant: usize = DEFAULT_MAX_CONSENSUS_ROUNDS_PER_TENANT,
    pub max_options_per_round: usize = DEFAULT_MAX_OPTIONS_PER_ROUND,
    pub max_votes_per_round: usize = DEFAULT_MAX_VOTES_PER_ROUND,
    pub default_consensus_ttl_ms: i64 = DEFAULT_CONSENSUS_TTL_MS,
    pub max_audit_events_per_tenant: usize = DEFAULT_MAX_AUDIT_EVENTS_PER_TENANT,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,

    pub fn validate(): void! {
        if (_.max_tenants == 0 ||
            _.max_agents_per_tenant == 0 ||
            _.max_capabilities_per_agent == 0 ||
            _.max_handoffs_per_tenant == 0 ||
            _.default_max_hops == 0 ||
            _.default_lease_ttl_ms <= 0 ||
            _.max_blackboard_entries_per_tenant == 0 ||
            _.max_blackboard_history_per_tenant == 0 ||
            _.max_consensus_rounds_per_tenant == 0 ||
            _.max_options_per_round < 2 ||
            _.max_votes_per_round == 0 ||
            _.default_consensus_ttl_ms <= 0 ||
            _.max_audit_events_per_tenant == 0 ||
            _.max_archive_bytes < HNB_HEADER_SIZE)
        {
            return HandoffBusError.InvalidConfig;
        }
    }
}

pub struct AgentRegistrationInput {
    pub agent_id: []const u8,
    pub role: []const u8 = "",
    pub capabilities: []const []const u8 = &.{},
    pub weight: u32 = 1,
    pub max_inflight: u32 = 4,
    pub status: AgentStatus = .Online,
    pub metadata: []const u8 = "",
    pub now_ms: i64 = 0,
}

pub struct HandoffRequestInput {
    pub handoff_id: []const u8 = "",
    pub correlation_id: []const u8 = "",
    pub parent_handoff_id: []const u8 = "",
    pub from_agent_id: []const u8,
    pub to_agent_id: []const u8 = "",
    pub target_capability: []const u8 = "",
    pub priority: HandoffPriority = .Normal,
    pub max_hops: u16 = 0,
    pub lease_ttl_ms: i64 = 0,
    pub context_summary: []const u8 = "",
    pub payload_json: []const u8 = "",
    pub now_ms: i64 = 0,
}

pub struct EscalateHandoffInput {
    pub next_handoff_id: []const u8 = "",
    pub to_agent_id: []const u8 = "",
    pub target_capability: []const u8 = "",
    pub reason: []const u8 = "",
    pub context_summary: []const u8 = "",
    pub payload_json: []const u8 = "",
    pub lease_ttl_ms: i64 = 0,
    pub now_ms: i64 = 0,
}

pub struct BlackboardPutInput {
    pub namespace: []const u8,
    pub key: []const u8,
    pub value: []const u8,
    pub author_agent_id: []const u8,
    pub expected_version: u64? = null,
    pub ttl_ms: i64 = 0,
    pub metadata: []const u8 = "",
    pub now_ms: i64 = 0,
}

pub struct BlackboardWriteResult {
    pub version: u64,
    pub value_hash: u64,
    pub history_seq: u64,
    pub expires_at_ms: i64,
}

pub struct ConsensusRoundInput {
    pub round_id: []const u8 = "",
    pub topic: []const u8,
    pub policy: ConsensusPolicy = .Majority,
    pub options: []const []const u8,
    pub required_capability: []const u8 = "",
    pub eligible_voters: []const []const u8 = &.{},
    pub quorum_weight: u64 = 0,
    pub ttl_ms: i64 = 0,
    pub created_by_agent_id: []const u8 = "",
    pub now_ms: i64 = 0,
}

pub struct ConsensusVoteInput {
    pub round_id: []const u8,
    pub voter_agent_id: []const u8,
    pub option_id: []const u8,
    pub rationale: []const u8 = "",
    pub now_ms: i64 = 0,
}

// ---- Owned RAII View Structs ----

pub struct AgentView {
    pub alloc: std.mem.Allocator,
    pub agent_id: []u8,
    pub role: []u8,
    pub capabilities: [][]u8,
    pub weight: u32,
    pub max_inflight: u32,
    pub inflight_count: u32,
    pub total_completed: u64,
    pub total_reclaimed: u64,
    pub status: AgentStatus,
    pub metadata: []u8,
    pub registered_at_ms: i64,
    pub updated_at_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.agent_id); }
        unsafe { _.alloc.free(_.role); }
        let i: usize = 0;
        while (i < _.capabilities.len) {
            unsafe { _.alloc.free(_.capabilities[i]); }
            i += 1;
        }
        unsafe { _.alloc.free(_.capabilities); }
        unsafe { _.alloc.free(_.metadata); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct AgentList {
    pub alloc: std.mem.Allocator,
    pub items: []AgentView,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct HandoffReceipt {
    pub alloc: std.mem.Allocator,
    pub handoff_id: []u8,
    pub correlation_id: []u8,
    pub from_agent_id: []u8,
    pub to_agent_id: []u8,
    pub target_capability: []u8,
    pub hop_count: u16,
    pub max_hops: u16,
    pub status: HandoffStatus,
    pub lease_expires_at_ms: i64,
    pub payload_hash: u64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.handoff_id); }
        unsafe { _.alloc.free(_.correlation_id); }
        unsafe { _.alloc.free(_.from_agent_id); }
        unsafe { _.alloc.free(_.to_agent_id); }
        unsafe { _.alloc.free(_.target_capability); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct HandoffView {
    pub alloc: std.mem.Allocator,
    pub handoff_id: []u8,
    pub correlation_id: []u8,
    pub parent_handoff_id: []u8,
    pub from_agent_id: []u8,
    pub to_agent_id: []u8,
    pub target_capability: []u8,
    pub priority: HandoffPriority,
    pub status: HandoffStatus,
    pub hop_count: u16,
    pub max_hops: u16,
    pub hop_chain: [][]u8,
    pub context_summary: []u8,
    pub payload_json: []u8,
    pub payload_hash: u64,
    pub result_summary: []u8,
    pub result_payload: []u8,
    pub created_at_ms: i64,
    pub accepted_at_ms: i64,
    pub lease_expires_at_ms: i64,
    pub completed_at_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.handoff_id); }
        unsafe { _.alloc.free(_.correlation_id); }
        unsafe { _.alloc.free(_.parent_handoff_id); }
        unsafe { _.alloc.free(_.from_agent_id); }
        unsafe { _.alloc.free(_.to_agent_id); }
        unsafe { _.alloc.free(_.target_capability); }
        let i: usize = 0;
        while (i < _.hop_chain.len) {
            unsafe { _.alloc.free(_.hop_chain[i]); }
            i += 1;
        }
        unsafe { _.alloc.free(_.hop_chain); }
        unsafe { _.alloc.free(_.context_summary); }
        unsafe { _.alloc.free(_.payload_json); }
        unsafe { _.alloc.free(_.result_summary); }
        unsafe { _.alloc.free(_.result_payload); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct HandoffList {
    pub alloc: std.mem.Allocator,
    pub items: []HandoffView,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct ReclaimReport {
    pub alloc: std.mem.Allocator,
    pub reclaimed_count: usize,
    pub reclaimed_ids: [][]u8,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.reclaimed_ids.len) {
            unsafe { _.alloc.free(_.reclaimed_ids[i]); }
            i += 1;
        }
        unsafe { _.alloc.free(_.reclaimed_ids); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct BlackboardEntryView {
    pub alloc: std.mem.Allocator,
    pub namespace: []u8,
    pub key: []u8,
    pub value: []u8,
    pub value_hash: u64,
    pub version: u64,
    pub author_agent_id: []u8,
    pub metadata: []u8,
    pub created_at_ms: i64,
    pub updated_at_ms: i64,
    pub expires_at_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.namespace); }
        unsafe { _.alloc.free(_.key); }
        unsafe { _.alloc.free(_.value); }
        unsafe { _.alloc.free(_.author_agent_id); }
        unsafe { _.alloc.free(_.metadata); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct BlackboardEntryList {
    pub alloc: std.mem.Allocator,
    pub items: []BlackboardEntryView,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct BlackboardHistoryView {
    pub alloc: std.mem.Allocator,
    pub seq: u64,
    pub namespace: []u8,
    pub key: []u8,
    pub op: BlackboardOp,
    pub version: u64,
    pub author_agent_id: []u8,
    pub value: []u8,
    pub value_hash: u64,
    pub timestamp_ms: i64,
    pub expires_at_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.namespace); }
        unsafe { _.alloc.free(_.key); }
        unsafe { _.alloc.free(_.author_agent_id); }
        unsafe { _.alloc.free(_.value); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct BlackboardHistoryList {
    pub alloc: std.mem.Allocator,
    pub items: []BlackboardHistoryView,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct OptionTallyView {
    pub alloc: std.mem.Allocator,
    pub option_id: []u8,
    pub vote_count: usize,
    pub total_weight: u64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.option_id); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct ConsensusVoteView {
    pub alloc: std.mem.Allocator,
    pub voter_agent_id: []u8,
    pub option_id: []u8,
    pub weight: u32,
    pub rationale: []u8,
    pub voted_at_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.voter_agent_id); }
        unsafe { _.alloc.free(_.option_id); }
        unsafe { _.alloc.free(_.rationale); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct ConsensusRoundView {
    pub alloc: std.mem.Allocator,
    pub round_id: []u8,
    pub topic: []u8,
    pub policy: ConsensusPolicy,
    pub status: ConsensusStatus,
    pub required_capability: []u8,
    pub created_by_agent_id: []u8,
    pub winning_option_id: []u8,
    pub quorum_weight: u64,
    pub total_eligible_weight: u64,
    pub eligible_voter_count: usize,
    pub cast_weight: u64,
    pub vote_count: usize,
    pub tallies: []OptionTallyView,
    pub votes: []ConsensusVoteView,
    pub created_at_ms: i64,
    pub expires_at_ms: i64,
    pub decided_at_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.round_id); }
        unsafe { _.alloc.free(_.topic); }
        unsafe { _.alloc.free(_.required_capability); }
        unsafe { _.alloc.free(_.created_by_agent_id); }
        unsafe { _.alloc.free(_.winning_option_id); }
        let i: usize = 0;
        while (i < _.tallies.len) {
            _.tallies[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.tallies); }
        let j: usize = 0;
        while (j < _.votes.len) {
            _.votes[j].deinit();
            j += 1;
        }
        unsafe { _.alloc.free(_.votes); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct AuditEventView {
    pub alloc: std.mem.Allocator,
    pub seq: u64,
    pub kind: AuditEventKind,
    pub subject_id: []u8,
    pub actor_id: []u8,
    pub detail: []u8,
    pub timestamp_ms: i64,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        unsafe { _.alloc.free(_.subject_id); }
        unsafe { _.alloc.free(_.actor_id); }
        unsafe { _.alloc.free(_.detail); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct AuditEventList {
    pub alloc: std.mem.Allocator,
    pub items: []AuditEventView,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        unsafe { _.alloc.free(_.items); }
    }

    ~init() {
        _.deinit();
    }
}

pub struct TenantStats {
    pub agent_count: usize,
    pub online_agent_count: usize,
    pub handoff_count: usize,
    pub active_handoff_count: usize,
    pub blackboard_entry_count: usize,
    pub blackboard_history_count: usize,
    pub consensus_round_count: usize,
    pub open_consensus_count: usize,
    pub audit_event_count: usize,
}

pub struct HubStats {
    pub tenant_count: usize,
    pub agent_count: usize,
    pub handoff_count: usize,
    pub active_handoff_count: usize,
    pub blackboard_entry_count: usize,
    pub blackboard_history_count: usize,
    pub consensus_round_count: usize,
    pub audit_event_count: usize,
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub tenant_count: u16,
    pub handoff_count: u16,
    pub round_count: u16,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub raw_fnv1a64: u64,
    pub compressed_fnv1a64: u64,
}

pub struct RestoreReport {
    pub tenants_restored: usize,
    pub agents_restored: usize,
    pub handoffs_restored: usize,
    pub blackboard_entries_restored: usize,
    pub blackboard_history_restored: usize,
    pub consensus_rounds_restored: usize,
    pub votes_restored: usize,
    pub audit_events_restored: usize,
    pub raw_bytes: usize,
    pub compressed_bytes: usize,
}

// ============================================================================
// 2. Hashing, Binary Encoding/Decoding & Archive Frame Inspection
// ============================================================================

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= (data[i] as u64);
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

/// Computes a deterministic FNV-1a64 digest for handoff payloads or blackboard values.
pub fn computePayloadHash(data: []const u8): u64 {
    return fnv1a64(data);
}

fn dupStr(alloc: std.mem.Allocator, s: []const u8): []u8! {
    return unsafe { alloc.dupe(u8, s) } catch return HandoffBusError.OutOfMemory;
}

fn dupStrSlice(alloc: std.mem.Allocator, src: []const []const u8): [][]u8! {
    let out = unsafe { alloc.alloc([]u8, src.len) } catch return HandoffBusError.OutOfMemory;
    let i: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < i) {
            unsafe { alloc.free(out[j]); }
            j += 1;
        }
        unsafe { alloc.free(out); }
    }
    while (i < src.len) {
        out[i] = dupStr(alloc, src[i])?;
        i += 1;
    }
    return out;
}

fn dupOwnedStrSlice(alloc: std.mem.Allocator, src: []const []u8): [][]u8! {
    let out = unsafe { alloc.alloc([]u8, src.len) } catch return HandoffBusError.OutOfMemory;
    let i: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < i) {
            unsafe { alloc.free(out[j]); }
            j += 1;
        }
        unsafe { alloc.free(out); }
    }
    while (i < src.len) {
        out[i] = dupStr(alloc, src[i])?;
        i += 1;
    }
    return out;
}

fn appendFormatId(alloc: std.mem.Allocator, prefix: []const u8, seq: u64): []u8! {
    return std.fmt.allocPrint(alloc, "{s}-{d}", .{ prefix, seq }) catch return HandoffBusError.OutOfMemory;
}

struct BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter { alloc: alloc, buf: OwnedBytes.init(alloc) };
    }

    fn deinit(*_) {
        _.buf.deinit();
    }

    fn writeU8(*_, v: u8): void! {
        _.buf.appendByte(v) catch return HandoffBusError.OutOfMemory;
    }

    fn writeU16LE(*_, v: u16): void! {
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(u16, tmp[0..2], v, .little);
        _.buf.appendSlice(tmp[0..2]) catch return HandoffBusError.OutOfMemory;
    }

    fn writeU32LE(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, tmp[0..4], v, .little);
        _.buf.appendSlice(tmp[0..4]) catch return HandoffBusError.OutOfMemory;
    }

    fn writeU64LE(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, tmp[0..8], v, .little);
        _.buf.appendSlice(tmp[0..8]) catch return HandoffBusError.OutOfMemory;
    }

    fn writeI64LE(*_, v: i64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(i64, tmp[0..8], v, .little);
        _.buf.appendSlice(tmp[0..8]) catch return HandoffBusError.OutOfMemory;
    }

    fn writeStr(*_, s: []const u8): void! {
        if (s.len > std.math.maxInt(u32)) return HandoffBusError.InvalidArchive;
        _.writeU32LE(@intCast(s.len))?;
        _.buf.appendSlice(s) catch return HandoffBusError.OutOfMemory;
    }

    fn toOwnedSlice(*_): []u8! {
        return _.buf.toOwnedSlice() catch return HandoffBusError.OutOfMemory;
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return HandoffBusError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU16LE(*_): u16! {
        if (_.pos + 2 > _.data.len) return HandoffBusError.InvalidArchive;
        const v = std.mem.readInt(u16, _.data[_.pos .. _.pos + 2][0..2], .little);
        _.pos += 2;
        return v;
    }

    fn readU32LE(*_): u32! {
        if (_.pos + 4 > _.data.len) return HandoffBusError.InvalidArchive;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64LE(*_): u64! {
        if (_.pos + 8 > _.data.len) return HandoffBusError.InvalidArchive;
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readI64LE(*_): i64! {
        if (_.pos + 8 > _.data.len) return HandoffBusError.InvalidArchive;
        const v = std.mem.readInt(i64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readStrOwned(*_, alloc: std.mem.Allocator): []u8! {
        const len = (_.readU32LE()?) as usize;
        if (_.pos + len > _.data.len) return HandoffBusError.InvalidArchive;
        const s = dupStr(alloc, _.data[_.pos .. _.pos + len])?;
        _.pos += len;
        return s;
    }
}

/// Validates and parses the 36-byte `"HNB1"` Zstd archive header, verifying
/// magic bytes, version, payload length, and compressed FNV-1a64 checksum.
pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < HNB_HEADER_SIZE) {
        return HandoffBusError.InvalidArchive;
    }
    if (!std.mem.eql(u8, archive[0..4], HNB_MAGIC)) {
        return HandoffBusError.InvalidArchive;
    }
    const version = archive[4];
    if (version != HNB_VERSION) {
        return HandoffBusError.UnsupportedArchiveVersion;
    }
    const flags = archive[5];
    if ((flags & HNB_FLAG_ZSTD) == 0) {
        return HandoffBusError.InvalidArchive;
    }
    const tenant_count = std.mem.readInt(u16, archive[6..8], .little);
    const handoff_count = std.mem.readInt(u16, archive[8..10], .little);
    const round_count = std.mem.readInt(u16, archive[10..12], .little);
    const raw_size = std.mem.readInt(u32, archive[12..16], .little);
    const compressed_size = std.mem.readInt(u32, archive[16..20], .little);
    const raw_fnv1a64 = std.mem.readInt(u64, archive[20..28], .little);
    const compressed_fnv1a64 = std.mem.readInt(u64, archive[28..36], .little);

    if (archive.len != HNB_HEADER_SIZE + (compressed_size as usize)) {
        return HandoffBusError.InvalidArchive;
    }
    const comp_payload = archive[HNB_HEADER_SIZE..];
    if (fnv1a64(comp_payload) != compressed_fnv1a64) {
        return HandoffBusError.ChecksumMismatch;
    }
    return ArchiveHeader {
        version: version,
        flags: flags,
        tenant_count: tenant_count,
        handoff_count: handoff_count,
        round_count: round_count,
        raw_size: raw_size,
        compressed_size: compressed_size,
        raw_fnv1a64: raw_fnv1a64,
        compressed_fnv1a64: compressed_fnv1a64,
    };
}

// ============================================================================
// 3. Internal Owned Storage Records
// ============================================================================

struct AgentRecord {
    agent_id: []u8,
    role: []u8,
    capabilities: ManagedVec<[]u8>,
    weight: u32,
    max_inflight: u32,
    inflight_count: u32,
    total_completed: u64,
    total_reclaimed: u64,
    status: AgentStatus,
    metadata: []u8,
    registered_at_ms: i64,
    updated_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.agent_id); }
        unsafe { alloc.free(_.role); }
        let i: usize = 0;
        while (i < _.capabilities.items.len) {
            unsafe { alloc.free(_.capabilities.items[i]); }
            i += 1;
        }
        _.capabilities.deinit();
        unsafe { alloc.free(_.metadata); }
    }

    fn hasCapability(cap_name: []const u8): bool {
        let i: usize = 0;
        while (i < _.capabilities.items.len) {
            if (std.mem.eql(u8, _.capabilities.items[i], cap_name)) return true;
            i += 1;
        }
        return false;
    }

    fn toView(out_alloc: std.mem.Allocator): AgentView! {
        const aid = dupStr(out_alloc, _.agent_id)?;
        errdefer unsafe { out_alloc.free(aid); }
        const role = dupStr(out_alloc, _.role)?;
        errdefer unsafe { out_alloc.free(role); }
        const caps = dupOwnedStrSlice(out_alloc, _.capabilities.items)?;
        errdefer {
            let i: usize = 0;
            while (i < caps.len) {
                unsafe { out_alloc.free(caps[i]); }
                i += 1;
            }
            unsafe { out_alloc.free(caps); }
        }
        const meta = dupStr(out_alloc, _.metadata)?;
        return AgentView {
            alloc: out_alloc,
            agent_id: aid,
            role: role,
            capabilities: caps,
            weight: _.weight,
            max_inflight: _.max_inflight,
            inflight_count: _.inflight_count,
            total_completed: _.total_completed,
            total_reclaimed: _.total_reclaimed,
            status: _.status,
            metadata: meta,
            registered_at_ms: _.registered_at_ms,
            updated_at_ms: _.updated_at_ms,
            freed: false,
        };
    }
}

struct HandoffRecord {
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
    hop_chain: ManagedVec<[]u8>,
    context_summary: []u8,
    payload_json: []u8,
    payload_hash: u64,
    result_summary: []u8,
    result_payload: []u8,
    created_at_ms: i64,
    accepted_at_ms: i64,
    lease_expires_at_ms: i64,
    completed_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.handoff_id); }
        unsafe { alloc.free(_.correlation_id); }
        unsafe { alloc.free(_.parent_handoff_id); }
        unsafe { alloc.free(_.from_agent_id); }
        unsafe { alloc.free(_.to_agent_id); }
        unsafe { alloc.free(_.target_capability); }
        let i: usize = 0;
        while (i < _.hop_chain.items.len) {
            unsafe { alloc.free(_.hop_chain.items[i]); }
            i += 1;
        }
        _.hop_chain.deinit();
        unsafe { alloc.free(_.context_summary); }
        unsafe { alloc.free(_.payload_json); }
        unsafe { alloc.free(_.result_summary); }
        unsafe { alloc.free(_.result_payload); }
    }

    fn containsInHopChain(agent_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.hop_chain.items.len) {
            if (std.mem.eql(u8, _.hop_chain.items[i], agent_id)) return true;
            i += 1;
        }
        return false;
    }

    fn toReceipt(out_alloc: std.mem.Allocator): HandoffReceipt! {
        const hid = dupStr(out_alloc, _.handoff_id)?;
        errdefer unsafe { out_alloc.free(hid); }
        const cid = dupStr(out_alloc, _.correlation_id)?;
        errdefer unsafe { out_alloc.free(cid); }
        const from_id = dupStr(out_alloc, _.from_agent_id)?;
        errdefer unsafe { out_alloc.free(from_id); }
        const to_id = dupStr(out_alloc, _.to_agent_id)?;
        errdefer unsafe { out_alloc.free(to_id); }
        const tcap = dupStr(out_alloc, _.target_capability)?;
        return HandoffReceipt {
            alloc: out_alloc,
            handoff_id: hid,
            correlation_id: cid,
            from_agent_id: from_id,
            to_agent_id: to_id,
            target_capability: tcap,
            hop_count: _.hop_count,
            max_hops: _.max_hops,
            status: _.status,
            lease_expires_at_ms: _.lease_expires_at_ms,
            payload_hash: _.payload_hash,
            freed: false,
        };
    }

    fn toView(out_alloc: std.mem.Allocator): HandoffView! {
        const hid = dupStr(out_alloc, _.handoff_id)?;
        errdefer unsafe { out_alloc.free(hid); }
        const cid = dupStr(out_alloc, _.correlation_id)?;
        errdefer unsafe { out_alloc.free(cid); }
        const pid = dupStr(out_alloc, _.parent_handoff_id)?;
        errdefer unsafe { out_alloc.free(pid); }
        const from_id = dupStr(out_alloc, _.from_agent_id)?;
        errdefer unsafe { out_alloc.free(from_id); }
        const to_id = dupStr(out_alloc, _.to_agent_id)?;
        errdefer unsafe { out_alloc.free(to_id); }
        const tcap = dupStr(out_alloc, _.target_capability)?;
        errdefer unsafe { out_alloc.free(tcap); }
        const chain = dupOwnedStrSlice(out_alloc, _.hop_chain.items)?;
        errdefer {
            let i: usize = 0;
            while (i < chain.len) {
                unsafe { out_alloc.free(chain[i]); }
                i += 1;
            }
            unsafe { out_alloc.free(chain); }
        }
        const ctx = dupStr(out_alloc, _.context_summary)?;
        errdefer unsafe { out_alloc.free(ctx); }
        const payload = dupStr(out_alloc, _.payload_json)?;
        errdefer unsafe { out_alloc.free(payload); }
        const res_sum = dupStr(out_alloc, _.result_summary)?;
        errdefer unsafe { out_alloc.free(res_sum); }
        const res_pay = dupStr(out_alloc, _.result_payload)?;
        return HandoffView {
            alloc: out_alloc,
            handoff_id: hid,
            correlation_id: cid,
            parent_handoff_id: pid,
            from_agent_id: from_id,
            to_agent_id: to_id,
            target_capability: tcap,
            priority: _.priority,
            status: _.status,
            hop_count: _.hop_count,
            max_hops: _.max_hops,
            hop_chain: chain,
            context_summary: ctx,
            payload_json: payload,
            payload_hash: _.payload_hash,
            result_summary: res_sum,
            result_payload: res_pay,
            created_at_ms: _.created_at_ms,
            accepted_at_ms: _.accepted_at_ms,
            lease_expires_at_ms: _.lease_expires_at_ms,
            completed_at_ms: _.completed_at_ms,
            freed: false,
        };
    }
}

struct BlackboardEntryRecord {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.namespace); }
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
        unsafe { alloc.free(_.author_agent_id); }
        unsafe { alloc.free(_.metadata); }
    }

    fn isExpiredAt(now_ms: i64): bool {
        return _.expires_at_ms > 0 && now_ms >= _.expires_at_ms;
    }

    fn toView(out_alloc: std.mem.Allocator): BlackboardEntryView! {
        const ns = dupStr(out_alloc, _.namespace)?;
        errdefer unsafe { out_alloc.free(ns); }
        const k = dupStr(out_alloc, _.key)?;
        errdefer unsafe { out_alloc.free(k); }
        const v = dupStr(out_alloc, _.value)?;
        errdefer unsafe { out_alloc.free(v); }
        const auth = dupStr(out_alloc, _.author_agent_id)?;
        errdefer unsafe { out_alloc.free(auth); }
        const meta = dupStr(out_alloc, _.metadata)?;
        return BlackboardEntryView {
            alloc: out_alloc,
            namespace: ns,
            key: k,
            value: v,
            value_hash: _.value_hash,
            version: _.version,
            author_agent_id: auth,
            metadata: meta,
            created_at_ms: _.created_at_ms,
            updated_at_ms: _.updated_at_ms,
            expires_at_ms: _.expires_at_ms,
            freed: false,
        };
    }
}

struct BlackboardHistoryRecord {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.namespace); }
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.author_agent_id); }
        unsafe { alloc.free(_.value); }
    }

    fn toView(out_alloc: std.mem.Allocator): BlackboardHistoryView! {
        const ns = dupStr(out_alloc, _.namespace)?;
        errdefer unsafe { out_alloc.free(ns); }
        const k = dupStr(out_alloc, _.key)?;
        errdefer unsafe { out_alloc.free(k); }
        const auth = dupStr(out_alloc, _.author_agent_id)?;
        errdefer unsafe { out_alloc.free(auth); }
        const v = dupStr(out_alloc, _.value)?;
        return BlackboardHistoryView {
            alloc: out_alloc,
            seq: _.seq,
            namespace: ns,
            key: k,
            op: _.op,
            version: _.version,
            author_agent_id: auth,
            value: v,
            value_hash: _.value_hash,
            timestamp_ms: _.timestamp_ms,
            expires_at_ms: _.expires_at_ms,
            freed: false,
        };
    }
}

struct ConsensusVoteRecord {
    voter_agent_id: []u8,
    option_id: []u8,
    weight: u32,
    rationale: []u8,
    voted_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.voter_agent_id); }
        unsafe { alloc.free(_.option_id); }
        unsafe { alloc.free(_.rationale); }
    }

    fn toView(out_alloc: std.mem.Allocator): ConsensusVoteView! {
        const vid = dupStr(out_alloc, _.voter_agent_id)?;
        errdefer unsafe { out_alloc.free(vid); }
        const oid = dupStr(out_alloc, _.option_id)?;
        errdefer unsafe { out_alloc.free(oid); }
        const rat = dupStr(out_alloc, _.rationale)?;
        return ConsensusVoteView {
            alloc: out_alloc,
            voter_agent_id: vid,
            option_id: oid,
            weight: _.weight,
            rationale: rat,
            voted_at_ms: _.voted_at_ms,
            freed: false,
        };
    }
}

struct ConsensusRoundRecord {
    round_id: []u8,
    topic: []u8,
    policy: ConsensusPolicy,
    status: ConsensusStatus,
    options: ManagedVec<[]u8>,
    required_capability: []u8,
    eligible_voters: ManagedVec<[]u8>,
    created_by_agent_id: []u8,
    winning_option_id: []u8,
    quorum_weight: u64,
    total_eligible_weight: u64,
    eligible_voter_count: usize,
    votes: ManagedVec<ConsensusVoteRecord>,
    created_at_ms: i64,
    expires_at_ms: i64,
    decided_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.round_id); }
        unsafe { alloc.free(_.topic); }
        let i: usize = 0;
        while (i < _.options.items.len) {
            unsafe { alloc.free(_.options.items[i]); }
            i += 1;
        }
        _.options.deinit();
        unsafe { alloc.free(_.required_capability); }
        let j: usize = 0;
        while (j < _.eligible_voters.items.len) {
            unsafe { alloc.free(_.eligible_voters.items[j]); }
            j += 1;
        }
        _.eligible_voters.deinit();
        unsafe { alloc.free(_.created_by_agent_id); }
        unsafe { alloc.free(_.winning_option_id); }
        let k: usize = 0;
        while (k < _.votes.items.len) {
            _.votes.items[k].deinit(alloc);
            k += 1;
        }
        _.votes.deinit();
    }

    fn hasOption(option_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.options.items.len) {
            if (std.mem.eql(u8, _.options.items[i], option_id)) return true;
            i += 1;
        }
        return false;
    }

    fn hasVoted(voter_agent_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.votes.items.len) {
            if (std.mem.eql(u8, _.votes.items[i].voter_agent_id, voter_agent_id)) return true;
            i += 1;
        }
        return false;
    }

    fn isInExplicitVoters(voter_agent_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.eligible_voters.items.len) {
            if (std.mem.eql(u8, _.eligible_voters.items[i], voter_agent_id)) return true;
            i += 1;
        }
        return false;
    }

    fn totalCastWeight(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.votes.items.len) {
            sum += (_.votes.items[i].weight as u64);
            i += 1;
        }
        return sum;
    }

    fn optionWeight(option_id: []const u8): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.votes.items.len) {
            if (std.mem.eql(u8, _.votes.items[i].option_id, option_id)) {
                sum += (_.votes.items[i].weight as u64);
            }
            i += 1;
        }
        return sum;
    }

    fn optionVoteCount(option_id: []const u8): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.votes.items.len) {
            if (std.mem.eql(u8, _.votes.items[i].option_id, option_id)) {
                cnt += 1;
            }
            i += 1;
        }
        return cnt;
    }

    fn toView(out_alloc: std.mem.Allocator): ConsensusRoundView! {
        const rid = dupStr(out_alloc, _.round_id)?;
        errdefer unsafe { out_alloc.free(rid); }
        const topic = dupStr(out_alloc, _.topic)?;
        errdefer unsafe { out_alloc.free(topic); }
        const req_cap = dupStr(out_alloc, _.required_capability)?;
        errdefer unsafe { out_alloc.free(req_cap); }
        const creator = dupStr(out_alloc, _.created_by_agent_id)?;
        errdefer unsafe { out_alloc.free(creator); }
        const winner = dupStr(out_alloc, _.winning_option_id)?;
        errdefer unsafe { out_alloc.free(winner); }

        let tallies = unsafe { out_alloc.alloc(OptionTallyView, _.options.items.len) } catch return HandoffBusError.OutOfMemory;
        let ti: usize = 0;
        errdefer {
            let x: usize = 0;
            while (x < ti) {
                tallies[x].deinit();
                x += 1;
            }
            unsafe { out_alloc.free(tallies); }
        }
        while (ti < _.options.items.len) {
            const oid = dupStr(out_alloc, _.options.items[ti])?;
            tallies[ti] = OptionTallyView {
                alloc: out_alloc,
                option_id: oid,
                vote_count: _.optionVoteCount(_.options.items[ti]),
                total_weight: _.optionWeight(_.options.items[ti]),
                freed: false,
            };
            ti += 1;
        }

        let votes_out = unsafe { out_alloc.alloc(ConsensusVoteView, _.votes.items.len) } catch return HandoffBusError.OutOfMemory;
        let vi: usize = 0;
        errdefer {
            let y: usize = 0;
            while (y < vi) {
                votes_out[y].deinit();
                y += 1;
            }
            unsafe { out_alloc.free(votes_out); }
        }
        while (vi < _.votes.items.len) {
            votes_out[vi] = _.votes.items[vi].toView(out_alloc)?;
            vi += 1;
        }

        return ConsensusRoundView {
            alloc: out_alloc,
            round_id: rid,
            topic: topic,
            policy: _.policy,
            status: _.status,
            required_capability: req_cap,
            created_by_agent_id: creator,
            winning_option_id: winner,
            quorum_weight: _.quorum_weight,
            total_eligible_weight: _.total_eligible_weight,
            eligible_voter_count: _.eligible_voter_count,
            cast_weight: _.totalCastWeight(),
            vote_count: _.votes.items.len,
            tallies: tallies,
            votes: votes_out,
            created_at_ms: _.created_at_ms,
            expires_at_ms: _.expires_at_ms,
            decided_at_ms: _.decided_at_ms,
            freed: false,
        };
    }
}

struct AuditEventRecord {
    seq: u64,
    kind: AuditEventKind,
    subject_id: []u8,
    actor_id: []u8,
    detail: []u8,
    timestamp_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.subject_id); }
        unsafe { alloc.free(_.actor_id); }
        unsafe { alloc.free(_.detail); }
    }

    fn toView(out_alloc: std.mem.Allocator): AuditEventView! {
        const sub = dupStr(out_alloc, _.subject_id)?;
        errdefer unsafe { out_alloc.free(sub); }
        const act = dupStr(out_alloc, _.actor_id)?;
        errdefer unsafe { out_alloc.free(act); }
        const det = dupStr(out_alloc, _.detail)?;
        return AuditEventView {
            alloc: out_alloc,
            seq: _.seq,
            kind: _.kind,
            subject_id: sub,
            actor_id: act,
            detail: det,
            timestamp_ms: _.timestamp_ms,
            freed: false,
        };
    }
}

struct TenantSwarmState {
    tenant_id: []u8,
    next_handoff_seq: u64,
    next_correlation_seq: u64,
    next_blackboard_seq: u64,
    next_round_seq: u64,
    next_audit_seq: u64,
    agents: ManagedVec<AgentRecord>,
    handoffs: ManagedVec<HandoffRecord>,
    blackboard: ManagedVec<BlackboardEntryRecord>,
    blackboard_history: ManagedVec<BlackboardHistoryRecord>,
    consensus_rounds: ManagedVec<ConsensusRoundRecord>,
    audit_events: ManagedVec<AuditEventRecord>,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tenant_id); }
        let i: usize = 0;
        while (i < _.agents.items.len) {
            _.agents.items[i].deinit(alloc);
            i += 1;
        }
        _.agents.deinit();

        let j: usize = 0;
        while (j < _.handoffs.items.len) {
            _.handoffs.items[j].deinit(alloc);
            j += 1;
        }
        _.handoffs.deinit();

        let k: usize = 0;
        while (k < _.blackboard.items.len) {
            _.blackboard.items[k].deinit(alloc);
            k += 1;
        }
        _.blackboard.deinit();

        let m: usize = 0;
        while (m < _.blackboard_history.items.len) {
            _.blackboard_history.items[m].deinit(alloc);
            m += 1;
        }
        _.blackboard_history.deinit();

        let n: usize = 0;
        while (n < _.consensus_rounds.items.len) {
            _.consensus_rounds.items[n].deinit(alloc);
            n += 1;
        }
        _.consensus_rounds.deinit();

        let p: usize = 0;
        while (p < _.audit_events.items.len) {
            _.audit_events.items[p].deinit(alloc);
            p += 1;
        }
        _.audit_events.deinit();
    }

    fn findAgentIndex(agent_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.agents.items.len) {
            if (std.mem.eql(u8, _.agents.items[i].agent_id, agent_id)) return i;
            i += 1;
        }
        return null;
    }

    fn findHandoffIndex(handoff_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.handoffs.items.len) {
            if (std.mem.eql(u8, _.handoffs.items[i].handoff_id, handoff_id)) return i;
            i += 1;
        }
        return null;
    }

    fn findBlackboardIndex(namespace: []const u8, key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.blackboard.items.len) {
            if (std.mem.eql(u8, _.blackboard.items[i].namespace, namespace) &&
                std.mem.eql(u8, _.blackboard.items[i].key, key))
            {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findRoundIndex(round_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.consensus_rounds.items.len) {
            if (std.mem.eql(u8, _.consensus_rounds.items[i].round_id, round_id)) return i;
            i += 1;
        }
        return null;
    }

    fn appendAudit(
        *_,
        alloc: std.mem.Allocator,
        max_events: usize,
        kind: AuditEventKind,
        subject_id: []const u8,
        actor_id: []const u8,
        detail: []const u8,
        timestamp_ms: i64,
    ): void! {
        const seq = _.next_audit_seq;
        _.next_audit_seq += 1;
        const sub = dupStr(alloc, subject_id)?;
        errdefer unsafe { alloc.free(sub); }
        const act = dupStr(alloc, actor_id)?;
        errdefer unsafe { alloc.free(act); }
        const det = dupStr(alloc, detail)?;
        errdefer unsafe { alloc.free(det); }

        if (_.audit_events.items.len >= max_events) {
            _.audit_events.items[0].deinit(alloc);
            * = _.audit_events.orderedRemove(0);
        }

        _.audit_events.push(AuditEventRecord {
            seq: seq,
            kind: kind,
            subject_id: sub,
            actor_id: act,
            detail: det,
            timestamp_ms: timestamp_ms,
        }) catch return HandoffBusError.OutOfMemory;
    }

    fn appendBlackboardHistory(
        *_,
        alloc: std.mem.Allocator,
        max_history: usize,
        namespace: []const u8,
        key: []const u8,
        op: BlackboardOp,
        version: u64,
        author_agent_id: []const u8,
        value: []const u8,
        value_hash: u64,
        timestamp_ms: i64,
        expires_at_ms: i64,
    ): u64! {
        const seq = _.next_blackboard_seq;
        _.next_blackboard_seq += 1;

        const ns = dupStr(alloc, namespace)?;
        errdefer unsafe { alloc.free(ns); }
        const k = dupStr(alloc, key)?;
        errdefer unsafe { alloc.free(k); }
        const auth = dupStr(alloc, author_agent_id)?;
        errdefer unsafe { alloc.free(auth); }
        const val = dupStr(alloc, value)?;
        errdefer unsafe { alloc.free(val); }

        if (_.blackboard_history.items.len >= max_history) {
            _.blackboard_history.items[0].deinit(alloc);
            * = _.blackboard_history.orderedRemove(0);
        }

        _.blackboard_history.push(BlackboardHistoryRecord {
            seq: seq,
            namespace: ns,
            key: k,
            op: op,
            version: version,
            author_agent_id: auth,
            value: val,
            value_hash: value_hash,
            timestamp_ms: timestamp_ms,
            expires_at_ms: expires_at_ms,
        }) catch return HandoffBusError.OutOfMemory;

        return seq;
    }
}

fn containsSliceStr(list: []const []u8, needle: []const u8): bool {
    let i: usize = 0;
    while (i < list.len) {
        if (std.mem.eql(u8, list[i], needle)) return true;
        i += 1;
    }
    return false;
}

fn containsConstSliceStr(list: []const []const u8, needle: []const u8): bool {
    let i: usize = 0;
    while (i < list.len) {
        if (std.mem.eql(u8, list[i], needle)) return true;
        i += 1;
    }
    return false;
}

fn statusLabel(s: HandoffStatus): []const u8 {
    return switch (s) {
        .Pending => "Pending",
        .Accepted => "Accepted",
        .Completed => "Completed",
        .Escalated => "Escalated",
        .Reclaimed => "Reclaimed",
        .Cancelled => "Cancelled",
    };
}

fn consensusStatusLabel(s: ConsensusStatus): []const u8 {
    return switch (s) {
        .Open => "Open",
        .Decided => "Decided",
        .Deadlocked => "Deadlocked",
        .Expired => "Expired",
        .Cancelled => "Cancelled",
    };
}

fn consensusPolicyLabel(p: ConsensusPolicy): []const u8 {
    return switch (p) {
        .Majority => "Majority",
        .SuperMajority => "SuperMajority",
        .Unanimous => "Unanimous",
        .WeightedQuorum => "WeightedQuorum",
    };
}

fn agentStatusLabel(s: AgentStatus): []const u8 {
    return switch (s) {
        .Online => "Online",
        .Draining => "Draining",
        .Offline => "Offline",
    };
}

// ============================================================================
// 4. Core Multi-Tenant Engine: HandoffBusHub
// ============================================================================

pub struct HandoffBusHub {
    alloc: std.mem.Allocator,
    config: HandoffBusConfig,
    tenants: ManagedVec<TenantSwarmState>,
    freed: bool = false,

    pub static fn init(alloc: std.mem.Allocator): HandoffBusHub {
        return HandoffBusHub {
            alloc: alloc,
            config: HandoffBusConfig {},
            tenants: ManagedVec<TenantSwarmState>.init(alloc),
            freed: false,
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: HandoffBusConfig): HandoffBusHub! {
        config.validate()?;
        return HandoffBusHub {
            alloc: alloc,
            config: config,
            tenants: ManagedVec<TenantSwarmState>.init(alloc),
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
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) return i;
            i += 1;
        }
        return null;
    }

    fn ensureTenantIndex(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return HandoffBusError.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return idx;
        }
        if (_.tenants.items.len >= _.config.max_tenants) {
            return HandoffBusError.TenantCapacityExceeded;
        }
        const tid = dupStr(_.alloc, tenant_id)?;
        errdefer unsafe { _.alloc.free(tid); }
        _.tenants.push(TenantSwarmState {
            tenant_id: tid,
            next_handoff_seq: 1,
            next_correlation_seq: 1,
            next_blackboard_seq: 1,
            next_round_seq: 1,
            next_audit_seq: 1,
            agents: ManagedVec<AgentRecord>.init(_.alloc),
            handoffs: ManagedVec<HandoffRecord>.init(_.alloc),
            blackboard: ManagedVec<BlackboardEntryRecord>.init(_.alloc),
            blackboard_history: ManagedVec<BlackboardHistoryRecord>.init(_.alloc),
            consensus_rounds: ManagedVec<ConsensusRoundRecord>.init(_.alloc),
            audit_events: ManagedVec<AuditEventRecord>.init(_.alloc),
        }) catch return HandoffBusError.OutOfMemory;
        return _.tenants.items.len - 1;
    }

    fn requireTenantIndex(tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return HandoffBusError.EmptyTenantId;
        return _.findTenantIndex(tenant_id) orelse return HandoffBusError.TenantNotFound;
    }

    // ------------------------------------------------------------------------
    // 4.1 Agent Capability Directory & Load-Aware Selection
    // ------------------------------------------------------------------------

    /// Registers a new Agent in the tenant's swarm capability directory.
    pub fn registerAgent(*_, tenant_id: []const u8, input: AgentRegistrationInput): void! {
        if (input.agent_id.len == 0) return HandoffBusError.EmptyAgentId;
        if (input.weight == 0) return HandoffBusError.InvalidWeight;
        if (input.max_inflight == 0) return HandoffBusError.InvalidCapacity;
        if (input.capabilities.len > _.config.max_capabilities_per_agent) {
            return HandoffBusError.CapabilityCapacityExceeded;
        }

        const t_idx = _.ensureTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        if (tenant.findAgentIndex(input.agent_id) != null) {
            return HandoffBusError.AgentAlreadyExists;
        }
        if (tenant.agents.items.len >= _.config.max_agents_per_tenant) {
            return HandoffBusError.AgentCapacityExceeded;
        }

        let caps = ManagedVec<[]u8>.init(_.alloc);
        errdefer {
            let ci: usize = 0;
            while (ci < caps.items.len) {
                unsafe { _.alloc.free(caps.items[ci]); }
                ci += 1;
            }
            caps.deinit();
        }
        let i: usize = 0;
        while (i < input.capabilities.len) {
            const cap_name = input.capabilities[i];
            if (cap_name.len == 0) return HandoffBusError.EmptyCapability;
            if (!containsSliceStr(caps.items, cap_name)) {
                const c = dupStr(_.alloc, cap_name)?;
                errdefer unsafe { _.alloc.free(c); }
                caps.push(c) catch return HandoffBusError.OutOfMemory;
            }
            i += 1;
        }

        const aid = dupStr(_.alloc, input.agent_id)?;
        errdefer unsafe { _.alloc.free(aid); }
        const role = dupStr(_.alloc, input.role)?;
        errdefer unsafe { _.alloc.free(role); }
        const meta = dupStr(_.alloc, input.metadata)?;
        errdefer unsafe { _.alloc.free(meta); }

        tenant.agents.push(AgentRecord {
            agent_id: aid,
            role: role,
            capabilities: caps,
            weight: input.weight,
            max_inflight: input.max_inflight,
            inflight_count: 0,
            total_completed: 0,
            total_reclaimed: 0,
            status: input.status,
            metadata: meta,
            registered_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
        }) catch return HandoffBusError.OutOfMemory;

        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .AgentRegistered,
            input.agent_id,
            input.agent_id,
            input.role,
            input.now_ms,
        )?;
    }

    /// Updates an Agent's availability status (`Online` / `Draining` / `Offline`).
    pub fn updateAgentStatus(
        *_,
        tenant_id: []const u8,
        agent_id: []const u8,
        status: AgentStatus,
        now_ms: i64,
    ): void! {
        if (agent_id.len == 0) return HandoffBusError.EmptyAgentId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const a_idx = tenant.findAgentIndex(agent_id) orelse return HandoffBusError.AgentNotFound;
        tenant.agents.items[a_idx].status = status;
        tenant.agents.items[a_idx].updated_at_ms = now_ms;
        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .AgentStatusUpdated,
            agent_id,
            agent_id,
            agentStatusLabel(status),
            now_ms,
        )?;
    }

    /// Removes an idle Agent from the tenant's directory. Rejects if inflight > 0.
    pub fn unregisterAgent(*_, tenant_id: []const u8, agent_id: []const u8, now_ms: i64): void! {
        if (agent_id.len == 0) return HandoffBusError.EmptyAgentId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const a_idx = tenant.findAgentIndex(agent_id) orelse return HandoffBusError.AgentNotFound;
        if (tenant.agents.items[a_idx].inflight_count > 0) {
            return HandoffBusError.AgentHasInflightHandoffs;
        }
        tenant.agents.items[a_idx].deinit(_.alloc);
        * = tenant.agents.orderedRemove(a_idx);
        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .AgentUnregistered,
            agent_id,
            agent_id,
            "unregistered",
            now_ms,
        )?;
    }

    pub fn getAgent(tenant_id: []const u8, agent_id: []const u8, out_alloc: std.mem.Allocator): AgentView! {
        if (agent_id.len == 0) return HandoffBusError.EmptyAgentId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const a_idx = tenant.findAgentIndex(agent_id) orelse return HandoffBusError.AgentNotFound;
        return tenant.agents.items[a_idx].toView(out_alloc);
    }

    pub fn listAgentsByCapability(
        tenant_id: []const u8,
        capability: []const u8,
        only_available: bool,
        out_alloc: std.mem.Allocator,
    ): AgentList! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        let count: usize = 0;
        let i: usize = 0;
        while (i < tenant.agents.items.len) {
            const ag = &tenant.agents.items[i];
            const cap_ok = capability.len == 0 || ag.hasCapability(capability);
            const avail_ok = !only_available || (ag.status == .Online && ag.inflight_count < ag.max_inflight);
            if (cap_ok && avail_ok) count += 1;
            i += 1;
        }

        let out = unsafe { out_alloc.alloc(AgentView, count) } catch return HandoffBusError.OutOfMemory;
        let written: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < written) {
                out[j].deinit();
                j += 1;
            }
            unsafe { out_alloc.free(out); }
        }

        i = 0;
        while (i < tenant.agents.items.len) {
            const ag = &tenant.agents.items[i];
            const cap_ok = capability.len == 0 || ag.hasCapability(capability);
            const avail_ok = !only_available || (ag.status == .Online && ag.inflight_count < ag.max_inflight);
            if (cap_ok && avail_ok) {
                out[written] = ag.toView(out_alloc)?;
                written += 1;
            }
            i += 1;
        }

        return AgentList { alloc: out_alloc, items: out, freed: false };
    }

    /// Deterministically picks the best `Online` agent in `tenant` with
    /// `target_capability`, capacity headroom, and not present in `excluded_chain`.
    /// Ranking:
    ///   1. Higher headroom ratio: `(max - inflight) / max` (cross-multiplied to avoid float)
    ///   2. Lower absolute `inflight_count`
    ///   3. Higher expert `weight`
    ///   4. Lexicographically smaller `agent_id`
    fn selectBestAgentIndex(
        tenant: *const TenantSwarmState,
        target_capability: []const u8,
        excluded_chain: []const []u8,
    ): usize? {
        let best_idx: usize? = null;
        let i: usize = 0;
        while (i < tenant.agents.items.len) {
            const cand = &tenant.agents.items[i];
            if (cand.status == .Online &&
                cand.inflight_count < cand.max_inflight &&
                cand.hasCapability(target_capability) &&
                !containsSliceStr(excluded_chain, cand.agent_id))
            {
                if (bi := best_idx) {
                    const best = &tenant.agents.items[bi];
                    const cand_free: u64 = (cand.max_inflight - cand.inflight_count) as u64;
                    const best_free: u64 = (best.max_inflight - best.inflight_count) as u64;
                    const lhs: u64 = cand_free * (best.max_inflight as u64);
                    const rhs: u64 = best_free * (cand.max_inflight as u64);

                    let better = false;
                    if (lhs != rhs) {
                        better = lhs > rhs;
                    } else if (cand.inflight_count != best.inflight_count) {
                        better = cand.inflight_count < best.inflight_count;
                    } else if (cand.weight != best.weight) {
                        better = cand.weight > best.weight;
                    } else {
                        better = std.mem.order(u8, cand.agent_id, best.agent_id) == .lt;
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
        return best_idx;
    }

    // ------------------------------------------------------------------------
    // 4.2 Cycle-Safe Swarm Handoff Bus & Lease Reclamation
    // ------------------------------------------------------------------------

    /// Dispatches a context handoff from `from_agent_id` to either an explicit
    /// `to_agent_id` or the best available Agent matching `target_capability`.
    /// Enforces cycle detection (`HandoffCycleDetected`) and hop limits
    /// (`MaxHopsExceeded`).
    pub fn handoff(
        *_,
        tenant_id: []const u8,
        input: HandoffRequestInput,
        out_alloc: std.mem.Allocator,
    ): HandoffReceipt! {
        if (input.from_agent_id.len == 0) return HandoffBusError.EmptyAgentId;
        if (input.to_agent_id.len == 0 && input.target_capability.len == 0) {
            return HandoffBusError.EmptyCapability;
        }

        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        if (tenant.findAgentIndex(input.from_agent_id) == null) {
            return HandoffBusError.AgentNotFound;
        }
        if (tenant.handoffs.items.len >= _.config.max_handoffs_per_tenant) {
            return HandoffBusError.HandoffCapacityExceeded;
        }

        // Build provisional hop chain & derive correlation/hop_count/max_hops
        let hop_chain = ManagedVec<[]u8>.init(_.alloc);
        errdefer {
            let hi: usize = 0;
            while (hi < hop_chain.items.len) {
                unsafe { _.alloc.free(hop_chain.items[hi]); }
                hi += 1;
            }
            hop_chain.deinit();
        }

        let hop_count: u16 = 1;
        let max_hops: u16 = if (input.max_hops > 0) input.max_hops else _.config.default_max_hops;
        let inherited_corr: []const u8 = input.correlation_id;

        if (input.parent_handoff_id.len > 0) {
            const p_idx = tenant.findHandoffIndex(input.parent_handoff_id) orelse return HandoffBusError.HandoffNotFound;
            const parent = &tenant.handoffs.items[p_idx];
            if (inherited_corr.len == 0) {
                inherited_corr = parent.correlation_id;
            }
            if (input.max_hops == 0) {
                max_hops = parent.max_hops;
            }
            hop_count = parent.hop_count + 1;
            let pi: usize = 0;
            while (pi < parent.hop_chain.items.len) {
                const elem = dupStr(_.alloc, parent.hop_chain.items[pi])?;
                errdefer unsafe { _.alloc.free(elem); }
                hop_chain.push(elem) catch return HandoffBusError.OutOfMemory;
                pi += 1;
            }
            if (!containsSliceStr(hop_chain.items, input.from_agent_id)) {
                const elem = dupStr(_.alloc, input.from_agent_id)?;
                errdefer unsafe { _.alloc.free(elem); }
                hop_chain.push(elem) catch return HandoffBusError.OutOfMemory;
            }
        } else {
            const origin = dupStr(_.alloc, input.from_agent_id)?;
            errdefer unsafe { _.alloc.free(origin); }
            hop_chain.push(origin) catch return HandoffBusError.OutOfMemory;
        }

        // Resolve target agent
        let target_idx: usize = 0;
        if (input.to_agent_id.len > 0) {
            // Check cycle before anything else so A -> B -> A or A -> A always reports HandoffCycleDetected
            if (containsSliceStr(hop_chain.items, input.to_agent_id)) {
                return HandoffBusError.HandoffCycleDetected;
            }
            if (hop_count > max_hops) {
                return HandoffBusError.MaxHopsExceeded;
            }
            target_idx = tenant.findAgentIndex(input.to_agent_id) orelse return HandoffBusError.AgentNotFound;
            const target = &tenant.agents.items[target_idx];
            if (target.status != .Online) {
                return HandoffBusError.AgentNotActive;
            }
            if (input.target_capability.len > 0 && !target.hasCapability(input.target_capability)) {
                return HandoffBusError.NoEligibleAgent;
            }
            if (target.inflight_count >= target.max_inflight) {
                return HandoffBusError.AgentOverloaded;
            }
        } else {
            if (hop_count > max_hops) {
                return HandoffBusError.MaxHopsExceeded;
            }
            target_idx = selectBestAgentIndex(tenant, input.target_capability, hop_chain.items) orelse {
                // Distinguish cycle exhaustion vs no eligible agent
                let any_cap_in_chain = false;
                let ci: usize = 0;
                while (ci < tenant.agents.items.len) {
                    const ag = &tenant.agents.items[ci];
                    if (ag.status == .Online &&
                        ag.inflight_count < ag.max_inflight &&
                        ag.hasCapability(input.target_capability) &&
                        containsSliceStr(hop_chain.items, ag.agent_id))
                    {
                        any_cap_in_chain = true;
                        break;
                    }
                    ci += 1;
                }
                if (any_cap_in_chain) return HandoffBusError.HandoffCycleDetected;
                return HandoffBusError.NoEligibleAgent;
            };
        }

        const target_agent_id = tenant.agents.items[target_idx].agent_id;
        const target_hop_dup = dupStr(_.alloc, target_agent_id)?;
        errdefer unsafe { _.alloc.free(target_hop_dup); }
        hop_chain.push(target_hop_dup) catch return HandoffBusError.OutOfMemory;

        const lease_ttl_ms = if (input.lease_ttl_ms > 0) input.lease_ttl_ms else _.config.default_lease_ttl_ms;
        if (lease_ttl_ms <= 0) return HandoffBusError.InvalidTtl;

        // Allocate handoff ID & correlation ID
        let hid_owned: []u8 = undefined;
        if (input.handoff_id.len > 0) {
            if (tenant.findHandoffIndex(input.handoff_id) != null) {
                return HandoffBusError.HandoffAlreadyExists;
            }
            hid_owned = dupStr(_.alloc, input.handoff_id)?;
        } else {
            const seq = tenant.next_handoff_seq;
            tenant.next_handoff_seq += 1;
            hid_owned = appendFormatId(_.alloc, "hnd", seq)?;
        }
        errdefer unsafe { _.alloc.free(hid_owned); }

        let corr_owned: []u8 = undefined;
        if (inherited_corr.len > 0) {
            corr_owned = dupStr(_.alloc, inherited_corr)?;
        } else {
            const cseq = tenant.next_correlation_seq;
            tenant.next_correlation_seq += 1;
            corr_owned = appendFormatId(_.alloc, "corr", cseq)?;
        }
        errdefer unsafe { _.alloc.free(corr_owned); }

        const parent_owned = dupStr(_.alloc, input.parent_handoff_id)?;
        errdefer unsafe { _.alloc.free(parent_owned); }
        const from_owned = dupStr(_.alloc, input.from_agent_id)?;
        errdefer unsafe { _.alloc.free(from_owned); }
        const to_owned = dupStr(_.alloc, target_agent_id)?;
        errdefer unsafe { _.alloc.free(to_owned); }
        const tcap_owned = dupStr(_.alloc, input.target_capability)?;
        errdefer unsafe { _.alloc.free(tcap_owned); }
        const ctx_owned = dupStr(_.alloc, input.context_summary)?;
        errdefer unsafe { _.alloc.free(ctx_owned); }
        const payload_owned = dupStr(_.alloc, input.payload_json)?;
        errdefer unsafe { _.alloc.free(payload_owned); }
        const res_sum_owned = dupStr(_.alloc, "")?;
        errdefer unsafe { _.alloc.free(res_sum_owned); }
        const res_pay_owned = dupStr(_.alloc, "")?;
        errdefer unsafe { _.alloc.free(res_pay_owned); }

        const payload_hash = fnv1a64(input.payload_json);
        const lease_expires_at_ms = input.now_ms + lease_ttl_ms;

        tenant.handoffs.push(HandoffRecord {
            handoff_id: hid_owned,
            correlation_id: corr_owned,
            parent_handoff_id: parent_owned,
            from_agent_id: from_owned,
            to_agent_id: to_owned,
            target_capability: tcap_owned,
            priority: input.priority,
            status: .Pending,
            hop_count: hop_count,
            max_hops: max_hops,
            hop_chain: hop_chain,
            context_summary: ctx_owned,
            payload_json: payload_owned,
            payload_hash: payload_hash,
            result_summary: res_sum_owned,
            result_payload: res_pay_owned,
            created_at_ms: input.now_ms,
            accepted_at_ms: 0,
            lease_expires_at_ms: lease_expires_at_ms,
            completed_at_ms: 0,
        }) catch return HandoffBusError.OutOfMemory;

        tenant.agents.items[target_idx].inflight_count += 1;
        tenant.agents.items[target_idx].updated_at_ms = input.now_ms;

        const rec = &tenant.handoffs.items[tenant.handoffs.items.len - 1];
        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .HandoffCreated,
            rec.handoff_id,
            rec.from_agent_id,
            rec.to_agent_id,
            input.now_ms,
        )?;

        return rec.toReceipt(out_alloc);
    }

    /// Accepts a `Pending` handoff lease by the assigned target Agent.
    pub fn acceptHandoff(
        *_,
        tenant_id: []const u8,
        handoff_id: []const u8,
        agent_id: []const u8,
        now_ms: i64,
        lease_extend_ms: i64,
    ): void! {
        if (handoff_id.len == 0) return HandoffBusError.EmptyHandoffId;
        if (agent_id.len == 0) return HandoffBusError.EmptyAgentId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const h_idx = tenant.findHandoffIndex(handoff_id) orelse return HandoffBusError.HandoffNotFound;
        let rec = &tenant.handoffs.items[h_idx];

        if (rec.status != .Pending) return HandoffBusError.HandoffNotPending;
        if (!std.mem.eql(u8, rec.to_agent_id, agent_id)) {
            return HandoffBusError.HandoffAssigneeMismatch;
        }
        if (now_ms >= rec.lease_expires_at_ms) {
            return HandoffBusError.HandoffLeaseExpired;
        }

        rec.status = .Accepted;
        rec.accepted_at_ms = now_ms;
        if (lease_extend_ms > 0) {
            rec.lease_expires_at_ms = now_ms + lease_extend_ms;
        }

        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .HandoffAccepted,
            rec.handoff_id,
            agent_id,
            "accepted",
            now_ms,
        )?;
    }

    /// Completes an `Accepted` handoff, storing the result and releasing
    /// the assignee's inflight capacity.
    pub fn completeHandoff(
        *_,
        tenant_id: []const u8,
        handoff_id: []const u8,
        agent_id: []const u8,
        result_summary: []const u8,
        result_payload: []const u8,
        now_ms: i64,
    ): void! {
        if (handoff_id.len == 0) return HandoffBusError.EmptyHandoffId;
        if (agent_id.len == 0) return HandoffBusError.EmptyAgentId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const h_idx = tenant.findHandoffIndex(handoff_id) orelse return HandoffBusError.HandoffNotFound;
        let rec = &tenant.handoffs.items[h_idx];

        if (rec.status != .Accepted) return HandoffBusError.HandoffNotAccepted;
        if (!std.mem.eql(u8, rec.to_agent_id, agent_id)) {
            return HandoffBusError.HandoffAssigneeMismatch;
        }
        if (now_ms >= rec.lease_expires_at_ms) {
            return HandoffBusError.HandoffLeaseExpired;
        }

        const new_sum = dupStr(_.alloc, result_summary)?;
        errdefer unsafe { _.alloc.free(new_sum); }
        const new_pay = dupStr(_.alloc, result_payload)?;

        unsafe { _.alloc.free(rec.result_summary); }
        unsafe { _.alloc.free(rec.result_payload); }
        rec.result_summary = new_sum;
        rec.result_payload = new_pay;
        rec.status = .Completed;
        rec.completed_at_ms = now_ms;

        if (a_idx := tenant.findAgentIndex(rec.to_agent_id)) {
            if (tenant.agents.items[a_idx].inflight_count > 0) {
                tenant.agents.items[a_idx].inflight_count -= 1;
            }
            tenant.agents.items[a_idx].total_completed += 1;
            tenant.agents.items[a_idx].updated_at_ms = now_ms;
        }

        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .HandoffCompleted,
            rec.handoff_id,
            agent_id,
            result_summary,
            now_ms,
        )?;
    }

    /// Escalates an active (`Pending` or `Accepted`) handoff to another specialist
    /// Agent, inheriting the full `hop_chain` for cycle detection and hop limit
    /// enforcement. Marks the parent handoff `Escalated` and releases the
    /// escalating Agent's inflight slot atomically on success.
    pub fn escalateHandoff(
        *_,
        tenant_id: []const u8,
        handoff_id: []const u8,
        from_agent_id: []const u8,
        input: EscalateHandoffInput,
        out_alloc: std.mem.Allocator,
    ): HandoffReceipt! {
        if (handoff_id.len == 0) return HandoffBusError.EmptyHandoffId;
        if (from_agent_id.len == 0) return HandoffBusError.EmptyAgentId;

        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const h_idx = tenant.findHandoffIndex(handoff_id) orelse return HandoffBusError.HandoffNotFound;

        const parent_status = tenant.handoffs.items[h_idx].status;
        if (parent_status != .Pending && parent_status != .Accepted) {
            return HandoffBusError.HandoffAlreadyTerminal;
        }
        if (!std.mem.eql(u8, tenant.handoffs.items[h_idx].to_agent_id, from_agent_id)) {
            return HandoffBusError.HandoffAssigneeMismatch;
        }
        if (input.now_ms >= tenant.handoffs.items[h_idx].lease_expires_at_ms) {
            return HandoffBusError.HandoffLeaseExpired;
        }

        const parent_priority = tenant.handoffs.items[h_idx].priority;
        const parent_max_hops = tenant.handoffs.items[h_idx].max_hops;
        const ctx_copy = dupStr(_.alloc, if (input.context_summary.len > 0) input.context_summary else tenant.handoffs.items[h_idx].context_summary)?;
        defer unsafe { _.alloc.free(ctx_copy); }
        const pay_copy = dupStr(_.alloc, if (input.payload_json.len > 0) input.payload_json else tenant.handoffs.items[h_idx].payload_json)?;
        defer unsafe { _.alloc.free(pay_copy); }

        // Dispatch child handoff first; if cycle or max_hops fails, parent remains intact!
        let receipt = _.handoff(tenant_id, HandoffRequestInput {
            handoff_id: input.next_handoff_id,
            correlation_id: "",
            parent_handoff_id: handoff_id,
            from_agent_id: from_agent_id,
            to_agent_id: input.to_agent_id,
            target_capability: input.target_capability,
            priority: parent_priority,
            max_hops: parent_max_hops,
            lease_ttl_ms: input.lease_ttl_ms,
            context_summary: ctx_copy,
            payload_json: pay_copy,
            now_ms: input.now_ms,
        }, out_alloc)?;
        errdefer receipt.deinit();

        // Now mark parent as Escalated and release original assignee's inflight slot
        let t_ref = &_.tenants.items[t_idx];
        const p_idx = t_ref.findHandoffIndex(handoff_id).?;
        const new_sum = dupStr(_.alloc, if (input.reason.len > 0) input.reason else "escalated")?;
        unsafe { _.alloc.free(t_ref.handoffs.items[p_idx].result_summary); }
        t_ref.handoffs.items[p_idx].result_summary = new_sum;
        t_ref.handoffs.items[p_idx].status = .Escalated;
        t_ref.handoffs.items[p_idx].completed_at_ms = input.now_ms;

        if (a_idx := t_ref.findAgentIndex(from_agent_id)) {
            if (t_ref.agents.items[a_idx].inflight_count > 0) {
                t_ref.agents.items[a_idx].inflight_count -= 1;
            }
            t_ref.agents.items[a_idx].updated_at_ms = input.now_ms;
        }

        t_ref.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .HandoffEscalated,
            handoff_id,
            from_agent_id,
            receipt.handoff_id,
            input.now_ms,
        )?;

        return receipt;
    }

    /// Cancels an active (`Pending` or `Accepted`) handoff and releases capacity.
    pub fn cancelHandoff(
        *_,
        tenant_id: []const u8,
        handoff_id: []const u8,
        reason: []const u8,
        now_ms: i64,
    ): void! {
        if (handoff_id.len == 0) return HandoffBusError.EmptyHandoffId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const h_idx = tenant.findHandoffIndex(handoff_id) orelse return HandoffBusError.HandoffNotFound;
        let rec = &tenant.handoffs.items[h_idx];

        if (rec.status != .Pending && rec.status != .Accepted) {
            return HandoffBusError.HandoffAlreadyTerminal;
        }

        const new_sum = dupStr(_.alloc, reason)?;
        unsafe { _.alloc.free(rec.result_summary); }
        rec.result_summary = new_sum;
        rec.status = .Cancelled;
        rec.completed_at_ms = now_ms;

        if (a_idx := tenant.findAgentIndex(rec.to_agent_id)) {
            if (tenant.agents.items[a_idx].inflight_count > 0) {
                tenant.agents.items[a_idx].inflight_count -= 1;
            }
            tenant.agents.items[a_idx].updated_at_ms = now_ms;
        }

        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .HandoffCancelled,
            rec.handoff_id,
            rec.from_agent_id,
            reason,
            now_ms,
        )?;
    }

    /// Reclaims all `Pending` / `Accepted` handoffs in `tenant_id` whose leases
    /// have expired (`now_ms >= lease_expires_at_ms`), releasing assignee inflight
    /// capacity and returning the list of reclaimed handoff IDs.
    pub fn reclaimExpiredHandoffs(
        *_,
        tenant_id: []const u8,
        now_ms: i64,
        out_alloc: std.mem.Allocator,
    ): ReclaimReport! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        let ids = ManagedVec<[]u8>.init(out_alloc);
        errdefer {
            let ri: usize = 0;
            while (ri < ids.items.len) {
                unsafe { out_alloc.free(ids.items[ri]); }
                ri += 1;
            }
            ids.deinit();
        }

        let i: usize = 0;
        while (i < tenant.handoffs.items.len) {
            let rec = &tenant.handoffs.items[i];
            if ((rec.status == .Pending || rec.status == .Accepted) && now_ms >= rec.lease_expires_at_ms) {
                const id_copy = dupStr(out_alloc, rec.handoff_id)?;
                errdefer unsafe { out_alloc.free(id_copy); }
                ids.push(id_copy) catch return HandoffBusError.OutOfMemory;

                const new_sum = dupStr(_.alloc, "lease_expired_reclaimed")?;
                unsafe { _.alloc.free(rec.result_summary); }
                rec.result_summary = new_sum;
                rec.status = .Reclaimed;
                rec.completed_at_ms = now_ms;

                if (a_idx := tenant.findAgentIndex(rec.to_agent_id)) {
                    if (tenant.agents.items[a_idx].inflight_count > 0) {
                        tenant.agents.items[a_idx].inflight_count -= 1;
                    }
                    tenant.agents.items[a_idx].total_reclaimed += 1;
                    tenant.agents.items[a_idx].updated_at_ms = now_ms;
                }

                tenant.appendAudit(
                    _.alloc,
                    _.config.max_audit_events_per_tenant,
                    .HandoffReclaimed,
                    rec.handoff_id,
                    rec.to_agent_id,
                    "lease_expired",
                    now_ms,
                )?;
            }
            i += 1;
        }

        const count = ids.items.len;
        const owned_ids = unsafe { out_alloc.alloc([]u8, ids.len) } catch return HandoffBusError.OutOfMemory;
        if (ids.len > 0) @memcpy(owned_ids, ids.items);
        ids.deinit();
        return ReclaimReport {
            alloc: out_alloc,
            reclaimed_count: count,
            reclaimed_ids: owned_ids,
            freed: false,
        };
    }

    pub fn getHandoff(tenant_id: []const u8, handoff_id: []const u8, out_alloc: std.mem.Allocator): HandoffView! {
        if (handoff_id.len == 0) return HandoffBusError.EmptyHandoffId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const h_idx = tenant.findHandoffIndex(handoff_id) orelse return HandoffBusError.HandoffNotFound;
        return tenant.handoffs.items[h_idx].toView(out_alloc);
    }

    pub fn listHandoffs(
        tenant_id: []const u8,
        filter_status: HandoffStatus?,
        out_alloc: std.mem.Allocator,
    ): HandoffList! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        let count: usize = 0;
        let i: usize = 0;
        while (i < tenant.handoffs.items.len) {
            if (st := filter_status) {
                if (tenant.handoffs.items[i].status == st) count += 1;
            } else {
                count += 1;
            }
            i += 1;
        }

        let out = unsafe { out_alloc.alloc(HandoffView, count) } catch return HandoffBusError.OutOfMemory;
        let written: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < written) {
                out[j].deinit();
                j += 1;
            }
            unsafe { out_alloc.free(out); }
        }

        i = 0;
        while (i < tenant.handoffs.items.len) {
            let is_match = true;
            if (st := filter_status) {
                is_match = tenant.handoffs.items[i].status == st;
            }
            if (is_match) {
                out[written] = tenant.handoffs.items[i].toView(out_alloc)?;
                written += 1;
            }
            i += 1;
        }

        return HandoffList { alloc: out_alloc, items: out, freed: false };
    }

    // ------------------------------------------------------------------------
    // 4.3 Optimistic-CAS Shared Blackboard
    // ------------------------------------------------------------------------

    /// Writes `(namespace, key) -> value` to the tenant's shared blackboard with
    /// optional CAS (`expected_version`) version guard, TTL, and monotonic change log.
    pub fn putBlackboard(*_, tenant_id: []const u8, input: BlackboardPutInput): BlackboardWriteResult! {
        if (input.namespace.len == 0) return HandoffBusError.EmptyNamespace;
        if (input.key.len == 0) return HandoffBusError.EmptyKey;
        if (input.author_agent_id.len == 0) return HandoffBusError.EmptyAgentId;

        const t_idx = _.ensureTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        const value_hash = fnv1a64(input.value);
        const expires_at_ms: i64 = if (input.ttl_ms > 0) (input.now_ms + input.ttl_ms) else 0;

        if (b_idx := tenant.findBlackboardIndex(input.namespace, input.key)) {
            let entry = &tenant.blackboard.items[b_idx];
            const live = !entry.deleted && !entry.isExpiredAt(input.now_ms);
            const effective_ver: u64 = if (live) entry.version else 0;

            if (exp_ver := input.expected_version) {
                if (effective_ver != exp_ver) {
                    return HandoffBusError.VersionConflict;
                }
            }

            const new_val = dupStr(_.alloc, input.value)?;
            errdefer unsafe { _.alloc.free(new_val); }
            const new_auth = dupStr(_.alloc, input.author_agent_id)?;
            errdefer unsafe { _.alloc.free(new_auth); }
            const new_meta = dupStr(_.alloc, input.metadata)?;

            const next_ver = entry.version + 1;
            unsafe { _.alloc.free(entry.value); }
            unsafe { _.alloc.free(entry.author_agent_id); }
            unsafe { _.alloc.free(entry.metadata); }
            entry.value = new_val;
            entry.value_hash = value_hash;
            entry.version = next_ver;
            entry.author_agent_id = new_auth;
            entry.metadata = new_meta;
            if (!live) {
                entry.created_at_ms = input.now_ms;
            }
            entry.updated_at_ms = input.now_ms;
            entry.expires_at_ms = expires_at_ms;
            entry.deleted = false;

            const hseq = tenant.appendBlackboardHistory(
                _.alloc,
                _.config.max_blackboard_history_per_tenant,
                input.namespace,
                input.key,
                .Put,
                next_ver,
                input.author_agent_id,
                input.value,
                value_hash,
                input.now_ms,
                expires_at_ms,
            )?;

            tenant.appendAudit(
                _.alloc,
                _.config.max_audit_events_per_tenant,
                .BlackboardWritten,
                input.key,
                input.author_agent_id,
                input.namespace,
                input.now_ms,
            )?;

            return BlackboardWriteResult {
                version: next_ver,
                value_hash: value_hash,
                history_seq: hseq,
                expires_at_ms: expires_at_ms,
            };
        } else {
            if (exp_ver := input.expected_version) {
                if (exp_ver != 0) {
                    return HandoffBusError.VersionConflict;
                }
            }
            if (tenant.blackboard.items.len >= _.config.max_blackboard_entries_per_tenant) {
                return HandoffBusError.BlackboardCapacityExceeded;
            }

            const ns_owned = dupStr(_.alloc, input.namespace)?;
            errdefer unsafe { _.alloc.free(ns_owned); }
            const k_owned = dupStr(_.alloc, input.key)?;
            errdefer unsafe { _.alloc.free(k_owned); }
            const v_owned = dupStr(_.alloc, input.value)?;
            errdefer unsafe { _.alloc.free(v_owned); }
            const auth_owned = dupStr(_.alloc, input.author_agent_id)?;
            errdefer unsafe { _.alloc.free(auth_owned); }
            const meta_owned = dupStr(_.alloc, input.metadata)?;
            errdefer unsafe { _.alloc.free(meta_owned); }

            tenant.blackboard.push(BlackboardEntryRecord {
                namespace: ns_owned,
                key: k_owned,
                value: v_owned,
                value_hash: value_hash,
                version: 1,
                author_agent_id: auth_owned,
                metadata: meta_owned,
                created_at_ms: input.now_ms,
                updated_at_ms: input.now_ms,
                expires_at_ms: expires_at_ms,
                deleted: false,
            }) catch return HandoffBusError.OutOfMemory;

            const hseq = tenant.appendBlackboardHistory(
                _.alloc,
                _.config.max_blackboard_history_per_tenant,
                input.namespace,
                input.key,
                .Put,
                1,
                input.author_agent_id,
                input.value,
                value_hash,
                input.now_ms,
                expires_at_ms,
            )?;

            tenant.appendAudit(
                _.alloc,
                _.config.max_audit_events_per_tenant,
                .BlackboardWritten,
                input.key,
                input.author_agent_id,
                input.namespace,
                input.now_ms,
            )?;

            return BlackboardWriteResult {
                version: 1,
                value_hash: value_hash,
                history_seq: hseq,
                expires_at_ms: expires_at_ms,
            };
        }
    }

    pub fn getBlackboard(
        tenant_id: []const u8,
        namespace: []const u8,
        key: []const u8,
        now_ms: i64,
        out_alloc: std.mem.Allocator,
    ): BlackboardEntryView! {
        if (namespace.len == 0) return HandoffBusError.EmptyNamespace;
        if (key.len == 0) return HandoffBusError.EmptyKey;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const b_idx = tenant.findBlackboardIndex(namespace, key) orelse return HandoffBusError.BlackboardEntryNotFound;
        let entry = &tenant.blackboard.items[b_idx];
        if (entry.deleted) return HandoffBusError.BlackboardEntryNotFound;
        if (entry.isExpiredAt(now_ms)) return HandoffBusError.BlackboardEntryExpired;
        return entry.toView(out_alloc);
    }

    /// Logically deletes a blackboard key with optional CAS `expected_version`.
    /// Returns the new monotonic tombstone version.
    pub fn deleteBlackboard(
        *_,
        tenant_id: []const u8,
        namespace: []const u8,
        key: []const u8,
        author_agent_id: []const u8,
        expected_version: u64?,
        now_ms: i64,
    ): u64! {
        if (namespace.len == 0) return HandoffBusError.EmptyNamespace;
        if (key.len == 0) return HandoffBusError.EmptyKey;
        if (author_agent_id.len == 0) return HandoffBusError.EmptyAgentId;

        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const b_idx = tenant.findBlackboardIndex(namespace, key) orelse return HandoffBusError.BlackboardEntryNotFound;
        let entry = &tenant.blackboard.items[b_idx];
        if (entry.deleted) return HandoffBusError.BlackboardEntryNotFound;
        if (entry.isExpiredAt(now_ms)) return HandoffBusError.BlackboardEntryExpired;

        if (exp_ver := expected_version) {
            if (entry.version != exp_ver) return HandoffBusError.VersionConflict;
        }

        const new_auth = dupStr(_.alloc, author_agent_id)?;
        errdefer unsafe { _.alloc.free(new_auth); }
        const empty_val = dupStr(_.alloc, "")?;

        entry.version += 1;
        unsafe { _.alloc.free(entry.value); }
        unsafe { _.alloc.free(entry.author_agent_id); }
        entry.value = empty_val;
        entry.value_hash = fnv1a64("");
        entry.author_agent_id = new_auth;
        entry.updated_at_ms = now_ms;
        entry.deleted = true;

        * = tenant.appendBlackboardHistory(
            _.alloc,
            _.config.max_blackboard_history_per_tenant,
            namespace,
            key,
            .Delete,
            entry.version,
            author_agent_id,
            "",
            entry.value_hash,
            now_ms,
            0,
        )?;

        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .BlackboardDeleted,
            key,
            author_agent_id,
            namespace,
            now_ms,
        )?;

        return entry.version;
    }

    /// Sweeps all expired blackboard entries for `tenant_id`, marking them
    /// tombstoned and appending `BlackboardOp.Expired` records to the change log.
    pub fn sweepExpiredBlackboard(*_, tenant_id: []const u8, now_ms: i64): usize! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        let swept: usize = 0;

        let i: usize = 0;
        while (i < tenant.blackboard.items.len) {
            let entry = &tenant.blackboard.items[i];
            if (!entry.deleted && entry.isExpiredAt(now_ms)) {
                const empty_val = dupStr(_.alloc, "")?;
                entry.version += 1;
                unsafe { _.alloc.free(entry.value); }
                entry.value = empty_val;
                entry.value_hash = fnv1a64("");
                entry.updated_at_ms = now_ms;
                entry.deleted = true;

                * = tenant.appendBlackboardHistory(
                    _.alloc,
                    _.config.max_blackboard_history_per_tenant,
                    entry.namespace,
                    entry.key,
                    .Expired,
                    entry.version,
                    "system",
                    "",
                    entry.value_hash,
                    now_ms,
                    entry.expires_at_ms,
                )?;

                tenant.appendAudit(
                    _.alloc,
                    _.config.max_audit_events_per_tenant,
                    .BlackboardExpired,
                    entry.key,
                    "system",
                    entry.namespace,
                    now_ms,
                )?;

                swept += 1;
            }
            i += 1;
        }
        return swept;
    }

    pub fn listBlackboardNamespace(
        tenant_id: []const u8,
        namespace: []const u8,
        now_ms: i64,
        out_alloc: std.mem.Allocator,
    ): BlackboardEntryList! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        let count: usize = 0;
        let i: usize = 0;
        while (i < tenant.blackboard.items.len) {
            const e = &tenant.blackboard.items[i];
            const ns_ok = namespace.len == 0 || std.mem.eql(u8, e.namespace, namespace);
            if (ns_ok && !e.deleted && !e.isExpiredAt(now_ms)) count += 1;
            i += 1;
        }

        let out = unsafe { out_alloc.alloc(BlackboardEntryView, count) } catch return HandoffBusError.OutOfMemory;
        let written: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < written) {
                out[j].deinit();
                j += 1;
            }
            unsafe { out_alloc.free(out); }
        }

        i = 0;
        while (i < tenant.blackboard.items.len) {
            const e = &tenant.blackboard.items[i];
            const ns_ok = namespace.len == 0 || std.mem.eql(u8, e.namespace, namespace);
            if (ns_ok && !e.deleted && !e.isExpiredAt(now_ms)) {
                out[written] = e.toView(out_alloc)?;
                written += 1;
            }
            i += 1;
        }

        return BlackboardEntryList { alloc: out_alloc, items: out, freed: false };
    }

    /// Queries the tenant's monotonic blackboard change log with optional
    /// namespace, key, and `since_seq` filters.
    pub fn listBlackboardHistory(
        tenant_id: []const u8,
        namespace_filter: []const u8,
        key_filter: []const u8,
        since_seq: u64,
        out_alloc: std.mem.Allocator,
    ): BlackboardHistoryList! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        let count: usize = 0;
        let i: usize = 0;
        while (i < tenant.blackboard_history.items.len) {
            const h = &tenant.blackboard_history.items[i];
            const seq_ok = h.seq > since_seq;
            const ns_ok = namespace_filter.len == 0 || std.mem.eql(u8, h.namespace, namespace_filter);
            const key_ok = key_filter.len == 0 || std.mem.eql(u8, h.key, key_filter);
            if (seq_ok && ns_ok && key_ok) count += 1;
            i += 1;
        }

        let out = unsafe { out_alloc.alloc(BlackboardHistoryView, count) } catch return HandoffBusError.OutOfMemory;
        let written: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < written) {
                out[j].deinit();
                j += 1;
            }
            unsafe { out_alloc.free(out); }
        }

        i = 0;
        while (i < tenant.blackboard_history.items.len) {
            const h = &tenant.blackboard_history.items[i];
            const seq_ok = h.seq > since_seq;
            const ns_ok = namespace_filter.len == 0 || std.mem.eql(u8, h.namespace, namespace_filter);
            const key_ok = key_filter.len == 0 || std.mem.eql(u8, h.key, key_filter);
            if (seq_ok && ns_ok && key_ok) {
                out[written] = h.toView(out_alloc)?;
                written += 1;
            }
            i += 1;
        }

        return BlackboardHistoryList { alloc: out_alloc, items: out, freed: false };
    }

    // ------------------------------------------------------------------------
    // 4.4 Weighted Multi-Agent Consensus Engine
    // ------------------------------------------------------------------------

    /// Opens a multi-agent consensus voting round using `Majority`, `SuperMajority`,
    /// `Unanimous`, or `WeightedQuorum` policies. Snapshots total eligible expert
    /// weight across registered voters.
    pub fn openConsensusRound(
        *_,
        tenant_id: []const u8,
        input: ConsensusRoundInput,
        out_alloc: std.mem.Allocator,
    ): ConsensusRoundView! {
        if (input.options.len < 2 || input.options.len > _.config.max_options_per_round) {
            return HandoffBusError.InvalidOptions;
        }
        if (input.policy == .WeightedQuorum && input.quorum_weight == 0) {
            return HandoffBusError.InvalidQuorum;
        }

        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        if (tenant.consensus_rounds.items.len >= _.config.max_consensus_rounds_per_tenant) {
            return HandoffBusError.ConsensusRoundCapacityExceeded;
        }

        // Deduplicate & validate options
        let opts = ManagedVec<[]u8>.init(_.alloc);
        errdefer {
            let oi: usize = 0;
            while (oi < opts.items.len) {
                unsafe { _.alloc.free(opts.items[oi]); }
                oi += 1;
            }
            opts.deinit();
        }
        let i: usize = 0;
        while (i < input.options.len) {
            if (input.options[i].len == 0) return HandoffBusError.EmptyOptionId;
            if (!containsSliceStr(opts.items, input.options[i])) {
                const o = dupStr(_.alloc, input.options[i])?;
                errdefer unsafe { _.alloc.free(o); }
                opts.push(o) catch return HandoffBusError.OutOfMemory;
            }
            i += 1;
        }
        if (opts.items.len < 2) return HandoffBusError.InvalidOptions;

        // Compute eligible voter snapshot & total weight
        let explicit_voters = ManagedVec<[]u8>.init(_.alloc);
        errdefer {
            let vi: usize = 0;
            while (vi < explicit_voters.items.len) {
                unsafe { _.alloc.free(explicit_voters.items[vi]); }
                vi += 1;
            }
            explicit_voters.deinit();
        }

        let total_weight: u64 = 0;
        let eligible_count: usize = 0;

        if (input.eligible_voters.len > 0) {
            let ei: usize = 0;
            while (ei < input.eligible_voters.len) {
                const vid = input.eligible_voters[ei];
                if (vid.len == 0) return HandoffBusError.EmptyAgentId;
                const a_idx = tenant.findAgentIndex(vid) orelse return HandoffBusError.VoterNotRegistered;
                if (!containsSliceStr(explicit_voters.items, vid)) {
                    const vd = dupStr(_.alloc, vid)?;
                    errdefer unsafe { _.alloc.free(vd); }
                    explicit_voters.push(vd) catch return HandoffBusError.OutOfMemory;
                    total_weight += (tenant.agents.items[a_idx].weight as u64);
                    eligible_count += 1;
                }
                ei += 1;
            }
        } else {
            let ai: usize = 0;
            while (ai < tenant.agents.items.len) {
                const ag = &tenant.agents.items[ai];
                const cap_ok = input.required_capability.len == 0 || ag.hasCapability(input.required_capability);
                if (ag.status != .Offline && cap_ok) {
                    const vd = dupStr(_.alloc, ag.agent_id)?;
                    errdefer unsafe { _.alloc.free(vd); }
                    explicit_voters.push(vd) catch return HandoffBusError.OutOfMemory;
                    total_weight += (ag.weight as u64);
                    eligible_count += 1;
                }
                ai += 1;
            }
        }

        if (eligible_count == 0 || total_weight == 0) {
            return HandoffBusError.NoEligibleVoters;
        }
        if (input.policy == .WeightedQuorum && input.quorum_weight > total_weight) {
            return HandoffBusError.InvalidQuorum;
        }

        const ttl_ms = if (input.ttl_ms > 0) input.ttl_ms else _.config.default_consensus_ttl_ms;
        if (ttl_ms <= 0) return HandoffBusError.InvalidTtl;

        let rid_owned: []u8 = undefined;
        if (input.round_id.len > 0) {
            if (tenant.findRoundIndex(input.round_id) != null) {
                return HandoffBusError.ConsensusRoundAlreadyExists;
            }
            rid_owned = dupStr(_.alloc, input.round_id)?;
        } else {
            const seq = tenant.next_round_seq;
            tenant.next_round_seq += 1;
            rid_owned = appendFormatId(_.alloc, "rnd", seq)?;
        }
        errdefer unsafe { _.alloc.free(rid_owned); }

        const topic_owned = dupStr(_.alloc, input.topic)?;
        errdefer unsafe { _.alloc.free(topic_owned); }
        const req_cap_owned = dupStr(_.alloc, input.required_capability)?;
        errdefer unsafe { _.alloc.free(req_cap_owned); }
        const creator_owned = dupStr(_.alloc, input.created_by_agent_id)?;
        errdefer unsafe { _.alloc.free(creator_owned); }
        const winner_owned = dupStr(_.alloc, "")?;
        errdefer unsafe { _.alloc.free(winner_owned); }

        tenant.consensus_rounds.push(ConsensusRoundRecord {
            round_id: rid_owned,
            topic: topic_owned,
            policy: input.policy,
            status: .Open,
            options: opts,
            required_capability: req_cap_owned,
            eligible_voters: explicit_voters,
            created_by_agent_id: creator_owned,
            winning_option_id: winner_owned,
            quorum_weight: input.quorum_weight,
            total_eligible_weight: total_weight,
            eligible_voter_count: eligible_count,
            votes: ManagedVec<ConsensusVoteRecord>.init(_.alloc),
            created_at_ms: input.now_ms,
            expires_at_ms: input.now_ms + ttl_ms,
            decided_at_ms: 0,
        }) catch return HandoffBusError.OutOfMemory;

        const rec = &tenant.consensus_rounds.items[tenant.consensus_rounds.items.len - 1];
        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .ConsensusOpened,
            rec.round_id,
            rec.created_by_agent_id,
            consensusPolicyLabel(rec.policy),
            input.now_ms,
        )?;

        return rec.toView(out_alloc);
    }

    fn optionMeetsPolicy(round: *const ConsensusRoundRecord, opt_weight: u64, cast_weight: u64): bool {
        return switch (round.policy) {
            .Majority => (opt_weight * 2) > round.total_eligible_weight,
            .SuperMajority => (opt_weight * 3) >= (round.total_eligible_weight * 2),
            .Unanimous => opt_weight == round.total_eligible_weight && cast_weight == round.total_eligible_weight,
            .WeightedQuorum => opt_weight >= round.quorum_weight,
        };
    }

    fn canAnyOptionStillWin(round: *const ConsensusRoundRecord, remaining_weight: u64): bool {
        let i: usize = 0;
        while (i < round.options.items.len) {
            const cur_w = round.optionWeight(round.options.items[i]);
            const max_possible = cur_w + remaining_weight;
            const ok = switch (round.policy) {
                .Majority => (max_possible * 2) > round.total_eligible_weight,
                .SuperMajority => (max_possible * 3) >= (round.total_eligible_weight * 2),
                .Unanimous => max_possible == round.total_eligible_weight,
                .WeightedQuorum => max_possible >= round.quorum_weight,
            };
            if (ok) return true;
            i += 1;
        }
        return false;
    }

    /// Casts a weighted vote in an `Open` consensus round. Enforces registered
    /// voter check (`VoterNotRegistered`), eligibility (`VoterNotEligible`), and
    /// duplicate vote prevention (`DuplicateVote`), then evaluates immediate
    /// consensus (`Decided`) or early deadlock (`Deadlocked`).
    pub fn castConsensusVote(
        *_,
        tenant_id: []const u8,
        input: ConsensusVoteInput,
        out_alloc: std.mem.Allocator,
    ): ConsensusRoundView! {
        if (input.round_id.len == 0) return HandoffBusError.EmptyRoundId;
        if (input.voter_agent_id.len == 0) return HandoffBusError.EmptyAgentId;
        if (input.option_id.len == 0) return HandoffBusError.EmptyOptionId;

        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const r_idx = tenant.findRoundIndex(input.round_id) orelse return HandoffBusError.ConsensusRoundNotFound;
        let round = &tenant.consensus_rounds.items[r_idx];

        if (round.status != .Open) return HandoffBusError.ConsensusRoundNotOpen;
        if (input.now_ms >= round.expires_at_ms) {
            round.status = .Expired;
            round.decided_at_ms = input.now_ms;
            return HandoffBusError.ConsensusRoundExpired;
        }

        const a_idx = tenant.findAgentIndex(input.voter_agent_id) orelse return HandoffBusError.VoterNotRegistered;
        const voter_weight = tenant.agents.items[a_idx].weight;

        if (!round.isInExplicitVoters(input.voter_agent_id)) {
            return HandoffBusError.VoterNotEligible;
        }
        if (round.hasVoted(input.voter_agent_id)) {
            return HandoffBusError.DuplicateVote;
        }
        if (!round.hasOption(input.option_id)) {
            return HandoffBusError.OptionNotFound;
        }
        if (round.votes.items.len >= _.config.max_votes_per_round) {
            return HandoffBusError.VoteCapacityExceeded;
        }

        const vid = dupStr(_.alloc, input.voter_agent_id)?;
        errdefer unsafe { _.alloc.free(vid); }
        const oid = dupStr(_.alloc, input.option_id)?;
        errdefer unsafe { _.alloc.free(oid); }
        const rat = dupStr(_.alloc, input.rationale)?;
        errdefer unsafe { _.alloc.free(rat); }

        round.votes.push(ConsensusVoteRecord {
            voter_agent_id: vid,
            option_id: oid,
            weight: voter_weight,
            rationale: rat,
            voted_at_ms: input.now_ms,
        }) catch return HandoffBusError.OutOfMemory;

        tenant.appendAudit(
            _.alloc,
            _.config.max_audit_events_per_tenant,
            .ConsensusVoted,
            round.round_id,
            input.voter_agent_id,
            input.option_id,
            input.now_ms,
        )?;

        const cast_w = round.totalCastWeight();
        const opt_w = round.optionWeight(input.option_id);

        if (_.optionMeetsPolicy(round, opt_w, cast_w)) {
            const win_dup = dupStr(_.alloc, input.option_id)?;
            unsafe { _.alloc.free(round.winning_option_id); }
            round.winning_option_id = win_dup;
            round.status = .Decided;
            round.decided_at_ms = input.now_ms;
            tenant.appendAudit(
                _.alloc,
                _.config.max_audit_events_per_tenant,
                .ConsensusDecided,
                round.round_id,
                input.voter_agent_id,
                input.option_id,
                input.now_ms,
            )?;
        } else {
            const remaining_w: u64 = if (round.total_eligible_weight > cast_w) (round.total_eligible_weight - cast_w) else 0;
            if (!_.canAnyOptionStillWin(round, remaining_w)) {
                round.status = .Deadlocked;
                round.decided_at_ms = input.now_ms;
                tenant.appendAudit(
                    _.alloc,
                    _.config.max_audit_events_per_tenant,
                    .ConsensusDeadlocked,
                    round.round_id,
                    input.voter_agent_id,
                    "deadlocked",
                    input.now_ms,
                )?;
            }
        }

        return round.toView(out_alloc);
    }

    pub fn getConsensusRound(
        tenant_id: []const u8,
        round_id: []const u8,
        out_alloc: std.mem.Allocator,
    ): ConsensusRoundView! {
        if (round_id.len == 0) return HandoffBusError.EmptyRoundId;
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        const r_idx = tenant.findRoundIndex(round_id) orelse return HandoffBusError.ConsensusRoundNotFound;
        return tenant.consensus_rounds.items[r_idx].toView(out_alloc);
    }

    pub fn expireDueConsensusRounds(*_, tenant_id: []const u8, now_ms: i64): usize! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];
        let expired: usize = 0;
        let i: usize = 0;
        while (i < tenant.consensus_rounds.items.len) {
            let round = &tenant.consensus_rounds.items[i];
            if (round.status == .Open && now_ms >= round.expires_at_ms) {
                round.status = .Expired;
                round.decided_at_ms = now_ms;
                tenant.appendAudit(
                    _.alloc,
                    _.config.max_audit_events_per_tenant,
                    .ConsensusExpired,
                    round.round_id,
                    "system",
                    "expired",
                    now_ms,
                )?;
                expired += 1;
            }
            i += 1;
        }
        return expired;
    }

    // ------------------------------------------------------------------------
    // 4.5 Observability, Audit Log & Markdown Swarm Dashboard
    // ------------------------------------------------------------------------

    pub fn listAuditEvents(
        tenant_id: []const u8,
        since_seq: u64,
        out_alloc: std.mem.Allocator,
    ): AuditEventList! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        let tenant = &_.tenants.items[t_idx];

        let count: usize = 0;
        let i: usize = 0;
        while (i < tenant.audit_events.items.len) {
            if (tenant.audit_events.items[i].seq > since_seq) count += 1;
            i += 1;
        }

        let out = unsafe { out_alloc.alloc(AuditEventView, count) } catch return HandoffBusError.OutOfMemory;
        let written: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < written) {
                out[j].deinit();
                j += 1;
            }
            unsafe { out_alloc.free(out); }
        }

        i = 0;
        while (i < tenant.audit_events.items.len) {
            if (tenant.audit_events.items[i].seq > since_seq) {
                out[written] = tenant.audit_events.items[i].toView(out_alloc)?;
                written += 1;
            }
            i += 1;
        }

        return AuditEventList { alloc: out_alloc, items: out, freed: false };
    }

    pub fn tenantStats(tenant_id: []const u8): TenantStats! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const t = &_.tenants.items[t_idx];

        let online_agents: usize = 0;
        let i: usize = 0;
        while (i < t.agents.items.len) {
            if (t.agents.items[i].status == .Online) online_agents += 1;
            i += 1;
        }

        let active_handoffs: usize = 0;
        let j: usize = 0;
        while (j < t.handoffs.items.len) {
            const st = t.handoffs.items[j].status;
            if (st == .Pending || st == .Accepted) active_handoffs += 1;
            j += 1;
        }

        let live_bb: usize = 0;
        let k: usize = 0;
        while (k < t.blackboard.items.len) {
            if (!t.blackboard.items[k].deleted) live_bb += 1;
            k += 1;
        }

        let open_rounds: usize = 0;
        let m: usize = 0;
        while (m < t.consensus_rounds.items.len) {
            if (t.consensus_rounds.items[m].status == .Open) open_rounds += 1;
            m += 1;
        }

        return TenantStats {
            agent_count: t.agents.items.len,
            online_agent_count: online_agents,
            handoff_count: t.handoffs.items.len,
            active_handoff_count: active_handoffs,
            blackboard_entry_count: live_bb,
            blackboard_history_count: t.blackboard_history.items.len,
            consensus_round_count: t.consensus_rounds.items.len,
            open_consensus_count: open_rounds,
            audit_event_count: t.audit_events.items.len,
        };
    }

    pub fn stats(): HubStats {
        let st = HubStats {
            tenant_count: _.tenants.items.len,
            agent_count: 0,
            handoff_count: 0,
            active_handoff_count: 0,
            blackboard_entry_count: 0,
            blackboard_history_count: 0,
            consensus_round_count: 0,
            audit_event_count: 0,
        };
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            const t = &_.tenants.items[i];
            st.agent_count += t.agents.items.len;
            st.handoff_count += t.handoffs.items.len;
            let j: usize = 0;
            while (j < t.handoffs.items.len) {
                const hs = t.handoffs.items[j].status;
                if (hs == .Pending || hs == .Accepted) st.active_handoff_count += 1;
                j += 1;
            }
            let k: usize = 0;
            while (k < t.blackboard.items.len) {
                if (!t.blackboard.items[k].deleted) st.blackboard_entry_count += 1;
                k += 1;
            }
            st.blackboard_history_count += t.blackboard_history.items.len;
            st.consensus_round_count += t.consensus_rounds.items.len;
            st.audit_event_count += t.audit_events.items.len;
            i += 1;
        }
        return st;
    }

    /// Renders a Markdown summary dashboard of a tenant's swarm agents,
    /// active handoffs, blackboard stats, and consensus rounds.
    pub fn renderSwarmSummaryMarkdown(
        tenant_id: []const u8,
        now_ms: i64,
        out_alloc: std.mem.Allocator,
    ): []u8! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const t = &_.tenants.items[t_idx];
        const ts = _.tenantStats(tenant_id)?;

        let buf = OwnedBytes.init(out_alloc);
        errdefer buf.deinit();

        buf.print(out_alloc, "# Swarm Handoff Bus Summary (`{s}`)\n\n", .{ t.tenant_id }) catch return HandoffBusError.OutOfMemory;
        buf.print(out_alloc, "- **Agents**: {d} total ({d} online)\n", .{ ts.agent_count, ts.online_agent_count }) catch return HandoffBusError.OutOfMemory;
        buf.print(out_alloc, "- **Handoffs**: {d} total ({d} active)\n", .{ ts.handoff_count, ts.active_handoff_count }) catch return HandoffBusError.OutOfMemory;
        buf.print(out_alloc, "- **Blackboard**: {d} active entries, {d} history records\n", .{ ts.blackboard_entry_count, ts.blackboard_history_count }) catch return HandoffBusError.OutOfMemory;
        buf.print(out_alloc, "- **Consensus Rounds**: {d} total ({d} open)\n", .{ ts.consensus_round_count, ts.open_consensus_count }) catch return HandoffBusError.OutOfMemory;
        buf.print(out_alloc, "- **Snapshot Timestamp**: {d}\n\n", .{ now_ms }) catch return HandoffBusError.OutOfMemory;

        buf.appendSlice("## Agents\n") catch return HandoffBusError.OutOfMemory;
        let i: usize = 0;
        while (i < t.agents.items.len) {
            const ag = &t.agents.items[i];
            buf.print(out_alloc, "- `{s}` ({s}) | status={s} | weight={d} | load={d}/{d}\n", .{
                ag.agent_id,
                ag.role,
                agentStatusLabel(ag.status),
                ag.weight,
                ag.inflight_count,
                ag.max_inflight,
            }) catch return HandoffBusError.OutOfMemory;
            i += 1;
        }

        buf.appendSlice("\n## Handoffs\n") catch return HandoffBusError.OutOfMemory;
        let j: usize = 0;
        while (j < t.handoffs.items.len) {
            const h = &t.handoffs.items[j];
            buf.print(out_alloc, "- `{s}`: `{s}` -> `{s}` | status={s} | hops={d}/{d}\n", .{
                h.handoff_id,
                h.from_agent_id,
                h.to_agent_id,
                statusLabel(h.status),
                h.hop_count,
                h.max_hops,
            }) catch return HandoffBusError.OutOfMemory;
            j += 1;
        }

        buf.appendSlice("\n## Consensus Rounds\n") catch return HandoffBusError.OutOfMemory;
        let m: usize = 0;
        while (m < t.consensus_rounds.items.len) {
            const r = &t.consensus_rounds.items[m];
            buf.print(out_alloc, "- `{s}` ({s}): policy={s} | status={s} | winner=`{s}` | votes={d}/{d}\n", .{
                r.round_id,
                r.topic,
                consensusPolicyLabel(r.policy),
                consensusStatusLabel(r.status),
                r.winning_option_id,
                r.votes.items.len,
                r.eligible_voter_count,
            }) catch return HandoffBusError.OutOfMemory;
            m += 1;
        }

        return buf.toOwnedSlice() catch return HandoffBusError.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 4.6 RFC 8878 Zstd ("HNB1") Archive Export & Atomic Cold Restore
    // ------------------------------------------------------------------------

    fn encodeTenant(w: *BinWriter, t: *const TenantSwarmState): void! {
        w.writeStr(t.tenant_id)?;
        w.writeU64LE(t.next_handoff_seq)?;
        w.writeU64LE(t.next_correlation_seq)?;
        w.writeU64LE(t.next_blackboard_seq)?;
        w.writeU64LE(t.next_round_seq)?;
        w.writeU64LE(t.next_audit_seq)?;

        // Agents
        w.writeU32LE(@intCast(t.agents.items.len))?;
        let ai: usize = 0;
        while (ai < t.agents.items.len) {
            const ag = &t.agents.items[ai];
            w.writeStr(ag.agent_id)?;
            w.writeStr(ag.role)?;
            w.writeU16LE(@intCast(ag.capabilities.items.len))?;
            let ci: usize = 0;
            while (ci < ag.capabilities.items.len) {
                w.writeStr(ag.capabilities.items[ci])?;
                ci += 1;
            }
            w.writeU32LE(ag.weight)?;
            w.writeU32LE(ag.max_inflight)?;
            w.writeU32LE(ag.inflight_count)?;
            w.writeU64LE(ag.total_completed)?;
            w.writeU64LE(ag.total_reclaimed)?;
            w.writeU8(@intFromEnum(ag.status))?;
            w.writeStr(ag.metadata)?;
            w.writeI64LE(ag.registered_at_ms)?;
            w.writeI64LE(ag.updated_at_ms)?;
            ai += 1;
        }

        // Handoffs
        w.writeU32LE(@intCast(t.handoffs.items.len))?;
        let hi: usize = 0;
        while (hi < t.handoffs.items.len) {
            const h = &t.handoffs.items[hi];
            w.writeStr(h.handoff_id)?;
            w.writeStr(h.correlation_id)?;
            w.writeStr(h.parent_handoff_id)?;
            w.writeStr(h.from_agent_id)?;
            w.writeStr(h.to_agent_id)?;
            w.writeStr(h.target_capability)?;
            w.writeU8(@intFromEnum(h.priority))?;
            w.writeU8(@intFromEnum(h.status))?;
            w.writeU16LE(h.hop_count)?;
            w.writeU16LE(h.max_hops)?;
            w.writeU16LE(@intCast(h.hop_chain.items.len))?;
            let hc: usize = 0;
            while (hc < h.hop_chain.items.len) {
                w.writeStr(h.hop_chain.items[hc])?;
                hc += 1;
            }
            w.writeStr(h.context_summary)?;
            w.writeStr(h.payload_json)?;
            w.writeU64LE(h.payload_hash)?;
            w.writeStr(h.result_summary)?;
            w.writeStr(h.result_payload)?;
            w.writeI64LE(h.created_at_ms)?;
            w.writeI64LE(h.accepted_at_ms)?;
            w.writeI64LE(h.lease_expires_at_ms)?;
            w.writeI64LE(h.completed_at_ms)?;
            hi += 1;
        }

        // Blackboard entries
        w.writeU32LE(@intCast(t.blackboard.items.len))?;
        let bi: usize = 0;
        while (bi < t.blackboard.items.len) {
            const b = &t.blackboard.items[bi];
            w.writeStr(b.namespace)?;
            w.writeStr(b.key)?;
            w.writeStr(b.value)?;
            w.writeU64LE(b.value_hash)?;
            w.writeU64LE(b.version)?;
            w.writeStr(b.author_agent_id)?;
            w.writeStr(b.metadata)?;
            w.writeI64LE(b.created_at_ms)?;
            w.writeI64LE(b.updated_at_ms)?;
            w.writeI64LE(b.expires_at_ms)?;
            w.writeU8(if (b.deleted) 1 else 0)?;
            bi += 1;
        }

        // Blackboard history
        w.writeU32LE(@intCast(t.blackboard_history.items.len))?;
        let bhi: usize = 0;
        while (bhi < t.blackboard_history.items.len) {
            const bh = &t.blackboard_history.items[bhi];
            w.writeU64LE(bh.seq)?;
            w.writeStr(bh.namespace)?;
            w.writeStr(bh.key)?;
            w.writeU8(@intFromEnum(bh.op))?;
            w.writeU64LE(bh.version)?;
            w.writeStr(bh.author_agent_id)?;
            w.writeStr(bh.value)?;
            w.writeU64LE(bh.value_hash)?;
            w.writeI64LE(bh.timestamp_ms)?;
            w.writeI64LE(bh.expires_at_ms)?;
            bhi += 1;
        }

        // Consensus rounds
        w.writeU32LE(@intCast(t.consensus_rounds.items.len))?;
        let ri: usize = 0;
        while (ri < t.consensus_rounds.items.len) {
            const r = &t.consensus_rounds.items[ri];
            w.writeStr(r.round_id)?;
            w.writeStr(r.topic)?;
            w.writeU8(@intFromEnum(r.policy))?;
            w.writeU8(@intFromEnum(r.status))?;
            w.writeU16LE(@intCast(r.options.items.len))?;
            let oi: usize = 0;
            while (oi < r.options.items.len) {
                w.writeStr(r.options.items[oi])?;
                oi += 1;
            }
            w.writeStr(r.required_capability)?;
            w.writeU16LE(@intCast(r.eligible_voters.items.len))?;
            let evi: usize = 0;
            while (evi < r.eligible_voters.items.len) {
                w.writeStr(r.eligible_voters.items[evi])?;
                evi += 1;
            }
            w.writeStr(r.created_by_agent_id)?;
            w.writeStr(r.winning_option_id)?;
            w.writeU64LE(r.quorum_weight)?;
            w.writeU64LE(r.total_eligible_weight)?;
            w.writeU32LE(@intCast(r.eligible_voter_count))?;
            w.writeU16LE(@intCast(r.votes.items.len))?;
            let vi: usize = 0;
            while (vi < r.votes.items.len) {
                const v = &r.votes.items[vi];
                w.writeStr(v.voter_agent_id)?;
                w.writeStr(v.option_id)?;
                w.writeU32LE(v.weight)?;
                w.writeStr(v.rationale)?;
                w.writeI64LE(v.voted_at_ms)?;
                vi += 1;
            }
            w.writeI64LE(r.created_at_ms)?;
            w.writeI64LE(r.expires_at_ms)?;
            w.writeI64LE(r.decided_at_ms)?;
            ri += 1;
        }

        // Audit events
        w.writeU32LE(@intCast(t.audit_events.items.len))?;
        let ei: usize = 0;
        while (ei < t.audit_events.items.len) {
            const ev = &t.audit_events.items[ei];
            w.writeU64LE(ev.seq)?;
            w.writeU8(@intFromEnum(ev.kind))?;
            w.writeStr(ev.subject_id)?;
            w.writeStr(ev.actor_id)?;
            w.writeStr(ev.detail)?;
            w.writeI64LE(ev.timestamp_ms)?;
            ei += 1;
        }
    }

    fn encodeRawPayload(out_alloc: std.mem.Allocator, filter_tenant: []const u8): []u8! {
        let w = BinWriter.init(out_alloc);
        errdefer w.deinit();

        if (filter_tenant.len == 0) {
            w.writeU16LE(@intCast(_.tenants.items.len))?;
            let i: usize = 0;
            while (i < _.tenants.items.len) {
                _.encodeTenant(&w, &_.tenants.items[i])?;
                i += 1;
            }
        } else {
            const t_idx = _.requireTenantIndex(filter_tenant)?;
            w.writeU16LE(1)?;
            _.encodeTenant(&w, &_.tenants.items[t_idx])?;
        }

        return w.toOwnedSlice();
    }

    fn buildArchiveFrame(
        out_alloc: std.mem.Allocator,
        raw: []const u8,
        tenant_count: u16,
        handoff_count: u16,
        round_count: u16,
        zstd_level: i32,
    ): []u8! {
        if (raw.len > _.config.max_archive_bytes || raw.len > std.math.maxInt(u32)) {
            return HandoffBusError.InvalidArchive;
        }
        const comp = zstdCompressWithLevel(out_alloc, raw, zstd_level, true) catch {
            return HandoffBusError.CompressionFailed;
        };
        defer unsafe { out_alloc.free(comp); }

        if (comp.len > std.math.maxInt(u32)) {
            return HandoffBusError.CompressionFailed;
        }

        const raw_hash = fnv1a64(raw);
        const comp_hash = fnv1a64(comp);

        let frame = unsafe { out_alloc.alloc(u8, HNB_HEADER_SIZE + comp.len) } catch return HandoffBusError.OutOfMemory;
        @memcpy(frame[0..4], HNB_MAGIC);
        frame[4] = HNB_VERSION;
        frame[5] = HNB_FLAG_ZSTD;
        std.mem.writeInt(u16, frame[6..8], tenant_count, .little);
        std.mem.writeInt(u16, frame[8..10], handoff_count, .little);
        std.mem.writeInt(u16, frame[10..12], round_count, .little);
        std.mem.writeInt(u32, frame[12..16], @intCast(raw.len), .little);
        std.mem.writeInt(u32, frame[16..20], @intCast(comp.len), .little);
        std.mem.writeInt(u64, frame[20..28], raw_hash, .little);
        std.mem.writeInt(u64, frame[28..36], comp_hash, .little);
        @memcpy(frame[HNB_HEADER_SIZE..], comp);
        return frame;
    }

    /// Exports all tenants' swarm state as a self-verifying RFC 8878 Zstd `"HNB1"` archive.
    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        return _.exportArchiveWithLevel(out_alloc, _.config.zstd_level);
    }

    pub fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, zstd_level: i32): []u8! {
        const raw = _.encodeRawPayload(out_alloc, "")?;
        defer unsafe { out_alloc.free(raw); }
        const st = _.stats();
        const h_u16: u16 = if (st.handoff_count > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(st.handoff_count);
        const r_u16: u16 = if (st.consensus_round_count > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(st.consensus_round_count);
        return _.buildArchiveFrame(out_alloc, raw, @intCast(_.tenants.items.len), h_u16, r_u16, zstd_level);
    }

    /// Exports a single tenant's complete swarm state as an `"HNB1"` archive.
    pub fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        return _.exportTenantArchiveWithLevel(out_alloc, tenant_id, _.config.zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        zstd_level: i32,
    ): []u8! {
        const t_idx = _.requireTenantIndex(tenant_id)?;
        const raw = _.encodeRawPayload(out_alloc, tenant_id)?;
        defer unsafe { out_alloc.free(raw); }
        const t = &_.tenants.items[t_idx];
        const h_u16: u16 = if (t.handoffs.items.len > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(t.handoffs.items.len);
        const r_u16: u16 = if (t.consensus_rounds.items.len > std.math.maxInt(u16)) std.math.maxInt(u16) else @intCast(t.consensus_rounds.items.len);
        return _.buildArchiveFrame(out_alloc, raw, 1, h_u16, r_u16, zstd_level);
    }

    static fn decodeTenantState(alloc: std.mem.Allocator, r: *BinReader, report: *RestoreReport): TenantSwarmState! {
        const tid = r.readStrOwned(alloc)?;
        if (tid.len == 0) {
            unsafe { alloc.free(tid); }
            return HandoffBusError.InvalidArchive;
        }
        const next_handoff_seq = r.readU64LE() catch {
            unsafe { alloc.free(tid); }
            return HandoffBusError.InvalidArchive;
        };
        const next_correlation_seq = r.readU64LE() catch {
            unsafe { alloc.free(tid); }
            return HandoffBusError.InvalidArchive;
        };
        const next_blackboard_seq = r.readU64LE() catch {
            unsafe { alloc.free(tid); }
            return HandoffBusError.InvalidArchive;
        };
        const next_round_seq = r.readU64LE() catch {
            unsafe { alloc.free(tid); }
            return HandoffBusError.InvalidArchive;
        };
        const next_audit_seq = r.readU64LE() catch {
            unsafe { alloc.free(tid); }
            return HandoffBusError.InvalidArchive;
        };

        let tenant = TenantSwarmState {
            tenant_id: tid,
            next_handoff_seq: next_handoff_seq,
            next_correlation_seq: next_correlation_seq,
            next_blackboard_seq: next_blackboard_seq,
            next_round_seq: next_round_seq,
            next_audit_seq: next_audit_seq,
            agents: ManagedVec<AgentRecord>.init(alloc),
            handoffs: ManagedVec<HandoffRecord>.init(alloc),
            blackboard: ManagedVec<BlackboardEntryRecord>.init(alloc),
            blackboard_history: ManagedVec<BlackboardHistoryRecord>.init(alloc),
            consensus_rounds: ManagedVec<ConsensusRoundRecord>.init(alloc),
            audit_events: ManagedVec<AuditEventRecord>.init(alloc),
        };
        errdefer tenant.deinit(alloc);

        // Agents
        const agent_cnt = (r.readU32LE()?) as usize;
        let ai: usize = 0;
        while (ai < agent_cnt) {
            const aid = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(aid); }
            const role = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(role); }

            const cap_cnt = (r.readU16LE()?) as usize;
            let caps = ManagedVec<[]u8>.init(alloc);
            errdefer {
                let ci: usize = 0;
                while (ci < caps.items.len) {
                    unsafe { alloc.free(caps.items[ci]); }
                    ci += 1;
                }
                caps.deinit();
            }
            let ci: usize = 0;
            while (ci < cap_cnt) {
                const c = r.readStrOwned(alloc)?;
                errdefer unsafe { alloc.free(c); }
                caps.push(c) catch return HandoffBusError.OutOfMemory;
                ci += 1;
            }

            const weight = r.readU32LE()?;
            const max_inflight = r.readU32LE()?;
            const inflight_count = r.readU32LE()?;
            const total_completed = r.readU64LE()?;
            const total_reclaimed = r.readU64LE()?;
            const status_raw = r.readU8()?;
            const status: AgentStatus = std.enums.fromInt(AgentStatus, status_raw) orelse return HandoffBusError.InvalidArchive;
            const meta = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(meta); }
            const reg_ms = r.readI64LE()?;
            const upd_ms = r.readI64LE()?;

            tenant.agents.push(AgentRecord {
                agent_id: aid,
                role: role,
                capabilities: caps,
                weight: weight,
                max_inflight: max_inflight,
                inflight_count: inflight_count,
                total_completed: total_completed,
                total_reclaimed: total_reclaimed,
                status: status,
                metadata: meta,
                registered_at_ms: reg_ms,
                updated_at_ms: upd_ms,
            }) catch return HandoffBusError.OutOfMemory;
            report.agents_restored += 1;
            ai += 1;
        }

        // Handoffs
        const handoff_cnt = (r.readU32LE()?) as usize;
        let hi: usize = 0;
        while (hi < handoff_cnt) {
            const hid = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(hid); }
            const cid = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(cid); }
            const pid = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(pid); }
            const from_id = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(from_id); }
            const to_id = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(to_id); }
            const tcap = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(tcap); }
            const prio_raw = r.readU8()?;
            const prio: HandoffPriority = std.enums.fromInt(HandoffPriority, prio_raw) orelse return HandoffBusError.InvalidArchive;
            const st_raw = r.readU8()?;
            const st: HandoffStatus = std.enums.fromInt(HandoffStatus, st_raw) orelse return HandoffBusError.InvalidArchive;
            const hop_count = r.readU16LE()?;
            const max_hops = r.readU16LE()?;

            const chain_cnt = (r.readU16LE()?) as usize;
            let chain = ManagedVec<[]u8>.init(alloc);
            errdefer {
                let hc: usize = 0;
                while (hc < chain.items.len) {
                    unsafe { alloc.free(chain.items[hc]); }
                    hc += 1;
                }
                chain.deinit();
            }
            let hc: usize = 0;
            while (hc < chain_cnt) {
                const node = r.readStrOwned(alloc)?;
                errdefer unsafe { alloc.free(node); }
                chain.push(node) catch return HandoffBusError.OutOfMemory;
                hc += 1;
            }

            const ctx = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(ctx); }
            const pay = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(pay); }
            const pay_hash = r.readU64LE()?;
            const res_sum = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(res_sum); }
            const res_pay = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(res_pay); }
            const created_ms = r.readI64LE()?;
            const accepted_ms = r.readI64LE()?;
            const lease_exp_ms = r.readI64LE()?;
            const comp_ms = r.readI64LE()?;

            tenant.handoffs.push(HandoffRecord {
                handoff_id: hid,
                correlation_id: cid,
                parent_handoff_id: pid,
                from_agent_id: from_id,
                to_agent_id: to_id,
                target_capability: tcap,
                priority: prio,
                status: st,
                hop_count: hop_count,
                max_hops: max_hops,
                hop_chain: chain,
                context_summary: ctx,
                payload_json: pay,
                payload_hash: pay_hash,
                result_summary: res_sum,
                result_payload: res_pay,
                created_at_ms: created_ms,
                accepted_at_ms: accepted_ms,
                lease_expires_at_ms: lease_exp_ms,
                completed_at_ms: comp_ms,
            }) catch return HandoffBusError.OutOfMemory;
            report.handoffs_restored += 1;
            hi += 1;
        }

        // Blackboard entries
        const bb_cnt = (r.readU32LE()?) as usize;
        let bi: usize = 0;
        while (bi < bb_cnt) {
            const ns = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(ns); }
            const key = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(key); }
            const val = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(val); }
            const val_hash = r.readU64LE()?;
            const ver = r.readU64LE()?;
            const auth = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(auth); }
            const meta = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(meta); }
            const created_ms = r.readI64LE()?;
            const updated_ms = r.readI64LE()?;
            const exp_ms = r.readI64LE()?;
            const del_b = r.readU8()?;

            tenant.blackboard.push(BlackboardEntryRecord {
                namespace: ns,
                key: key,
                value: val,
                value_hash: val_hash,
                version: ver,
                author_agent_id: auth,
                metadata: meta,
                created_at_ms: created_ms,
                updated_at_ms: updated_ms,
                expires_at_ms: exp_ms,
                deleted: del_b != 0,
            }) catch return HandoffBusError.OutOfMemory;
            report.blackboard_entries_restored += 1;
            bi += 1;
        }

        // Blackboard history
        const bbh_cnt = (r.readU32LE()?) as usize;
        let bhi: usize = 0;
        while (bhi < bbh_cnt) {
            const seq = r.readU64LE()?;
            const ns = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(ns); }
            const key = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(key); }
            const op_raw = r.readU8()?;
            const op: BlackboardOp = std.enums.fromInt(BlackboardOp, op_raw) orelse return HandoffBusError.InvalidArchive;
            const ver = r.readU64LE()?;
            const auth = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(auth); }
            const val = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(val); }
            const val_hash = r.readU64LE()?;
            const ts_ms = r.readI64LE()?;
            const exp_ms = r.readI64LE()?;

            tenant.blackboard_history.push(BlackboardHistoryRecord {
                seq: seq,
                namespace: ns,
                key: key,
                op: op,
                version: ver,
                author_agent_id: auth,
                value: val,
                value_hash: val_hash,
                timestamp_ms: ts_ms,
                expires_at_ms: exp_ms,
            }) catch return HandoffBusError.OutOfMemory;
            report.blackboard_history_restored += 1;
            bhi += 1;
        }

        // Consensus rounds
        const rnd_cnt = (r.readU32LE()?) as usize;
        let ri: usize = 0;
        while (ri < rnd_cnt) {
            const rid = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(rid); }
            const topic = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(topic); }
            const pol_raw = r.readU8()?;
            const pol: ConsensusPolicy = std.enums.fromInt(ConsensusPolicy, pol_raw) orelse return HandoffBusError.InvalidArchive;
            const st_raw = r.readU8()?;
            const st: ConsensusStatus = std.enums.fromInt(ConsensusStatus, st_raw) orelse return HandoffBusError.InvalidArchive;

            const opt_cnt = (r.readU16LE()?) as usize;
            let opts = ManagedVec<[]u8>.init(alloc);
            errdefer {
                let oi: usize = 0;
                while (oi < opts.items.len) {
                    unsafe { alloc.free(opts.items[oi]); }
                    oi += 1;
                }
                opts.deinit();
            }
            let oi: usize = 0;
            while (oi < opt_cnt) {
                const o = r.readStrOwned(alloc)?;
                errdefer unsafe { alloc.free(o); }
                opts.push(o) catch return HandoffBusError.OutOfMemory;
                oi += 1;
            }

            const req_cap = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(req_cap); }

            const ev_cnt = (r.readU16LE()?) as usize;
            let evs = ManagedVec<[]u8>.init(alloc);
            errdefer {
                let evi: usize = 0;
                while (evi < evs.items.len) {
                    unsafe { alloc.free(evs.items[evi]); }
                    evi += 1;
                }
                evs.deinit();
            }
            let evi: usize = 0;
            while (evi < ev_cnt) {
                const ev_id = r.readStrOwned(alloc)?;
                errdefer unsafe { alloc.free(ev_id); }
                evs.push(ev_id) catch return HandoffBusError.OutOfMemory;
                evi += 1;
            }

            const creator = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(creator); }
            const winner = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(winner); }
            const q_weight = r.readU64LE()?;
            const tot_weight = r.readU64LE()?;
            const elig_cnt = (r.readU32LE()?) as usize;

            const vote_cnt = (r.readU16LE()?) as usize;
            let votes = ManagedVec<ConsensusVoteRecord>.init(alloc);
            errdefer {
                let vi: usize = 0;
                while (vi < votes.items.len) {
                    votes.items[vi].deinit(alloc);
                    vi += 1;
                }
                votes.deinit();
            }
            let vi: usize = 0;
            while (vi < vote_cnt) {
                const vid = r.readStrOwned(alloc)?;
                errdefer unsafe { alloc.free(vid); }
                const oid = r.readStrOwned(alloc)?;
                errdefer unsafe { alloc.free(oid); }
                const weight = r.readU32LE()?;
                const rat = r.readStrOwned(alloc)?;
                errdefer unsafe { alloc.free(rat); }
                const v_ms = r.readI64LE()?;
                votes.push(ConsensusVoteRecord {
                    voter_agent_id: vid,
                    option_id: oid,
                    weight: weight,
                    rationale: rat,
                    voted_at_ms: v_ms,
                }) catch return HandoffBusError.OutOfMemory;
                report.votes_restored += 1;
                vi += 1;
            }

            const created_ms = r.readI64LE()?;
            const exp_ms = r.readI64LE()?;
            const dec_ms = r.readI64LE()?;

            tenant.consensus_rounds.push(ConsensusRoundRecord {
                round_id: rid,
                topic: topic,
                policy: pol,
                status: st,
                options: opts,
                required_capability: req_cap,
                eligible_voters: evs,
                created_by_agent_id: creator,
                winning_option_id: winner,
                quorum_weight: q_weight,
                total_eligible_weight: tot_weight,
                eligible_voter_count: elig_cnt,
                votes: votes,
                created_at_ms: created_ms,
                expires_at_ms: exp_ms,
                decided_at_ms: dec_ms,
            }) catch return HandoffBusError.OutOfMemory;
            report.consensus_rounds_restored += 1;
            ri += 1;
        }

        // Audit events
        const aud_cnt = (r.readU32LE()?) as usize;
        let ei: usize = 0;
        while (ei < aud_cnt) {
            const seq = r.readU64LE()?;
            const kind_raw = r.readU8()?;
            const kind: AuditEventKind = std.enums.fromInt(AuditEventKind, kind_raw) orelse return HandoffBusError.InvalidArchive;
            const sub = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(sub); }
            const act = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(act); }
            const det = r.readStrOwned(alloc)?;
            errdefer unsafe { alloc.free(det); }
            const ts_ms = r.readI64LE()?;

            tenant.audit_events.push(AuditEventRecord {
                seq: seq,
                kind: kind,
                subject_id: sub,
                actor_id: act,
                detail: det,
                timestamp_ms: ts_ms,
            }) catch return HandoffBusError.OutOfMemory;
            report.audit_events_restored += 1;
            ei += 1;
        }

        return tenant;
    }

    /// Atomically imports an `"HNB1"` Zstd archive into this hub. Matching
    /// tenants are replaced cleanly while other tenants remain untouched.
    /// Any corruption or tamper error leaves live hub state completely unmodified.
    pub fn importArchive(*_, archive: []const u8): RestoreReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.config.max_archive_bytes) {
            return HandoffBusError.InvalidArchive;
        }

        const comp_payload = archive[HNB_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch {
            return HandoffBusError.DecompressionFailed;
        };
        defer unsafe { _.alloc.free(raw); }

        if (raw.len != (hdr.raw_size as usize)) {
            return HandoffBusError.InvalidArchive;
        }
        if (fnv1a64(raw) != hdr.raw_fnv1a64) {
            return HandoffBusError.ChecksumMismatch;
        }

        let staged_tenants = ManagedVec<TenantSwarmState>.init(_.alloc);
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
            agents_restored: 0,
            handoffs_restored: 0,
            blackboard_entries_restored: 0,
            blackboard_history_restored: 0,
            consensus_rounds_restored: 0,
            votes_restored: 0,
            audit_events_restored: 0,
            raw_bytes: raw.len,
            compressed_bytes: comp_payload.len,
        };

        let r = BinReader { data: raw, pos: 0 };
        const t_count = (r.readU16LE()?) as usize;

        let ti: usize = 0;
        while (ti < t_count) {
            const tenant = HandoffBusHub.decodeTenantState(_.alloc, &r, &report)?;
            staged_tenants.push(tenant) catch return HandoffBusError.OutOfMemory;
            report.tenants_restored += 1;
            ti += 1;
        }

        if (r.pos != raw.len) {
            return HandoffBusError.InvalidArchive;
        }

        // Atomic commit: pre-reserve capacity before mutating live tenants
        let new_tenants: usize = 0;
        let ci: usize = 0;
        while (ci < staged_tenants.items.len) {
            if (_.findTenantIndex(staged_tenants.items[ci].tenant_id) == null) {
                new_tenants += 1;
            }
            ci += 1;
        }
        if (_.tenants.items.len + new_tenants > _.config.max_tenants) {
            return HandoffBusError.TenantCapacityExceeded;
        }
        _.tenants.ensureUnusedCapacity(new_tenants) catch return HandoffBusError.OutOfMemory;

        while (staged_tenants.items.len > 0) {
            const incoming = staged_tenants.orderedRemove(0).?;
            if (existing_idx := _.findTenantIndex(incoming.tenant_id)) {
                _.tenants.items[existing_idx].deinit(_.alloc);
                _.tenants.items[existing_idx] = incoming;
            } else {
                _.tenants.appendAssumeCapacity(incoming);
            }
        }
        staged_tenants.deinit();

        return report;
    }
}

export {
    FanOutTaskState,
    FanOutStatus,
    FanOutSlot,
    FanOutSummary,
    FanOutAggregator,
} from "./fanOut.cp";

export {
    AgentVote,
    VoteConsensusStatus,
    ConsensusResult,
    BordaResult,
    resolveConsensus,
    resolveBordaRanking,
} from "./borda.cp";

export * from "./a2a.cp";

