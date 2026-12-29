// Origin: Absorbed from CapClaw src/channels/{channelRateLimiter,channelLiveBridge}.cp (MIT)
// Unified IM Live Bridge & Streaming Delivery Coordinator for @agent/channel:
// - Unified `ImInboundEvent` & `ImOutboundRequest` across all 6 IM platforms + webhooks
// - Zero-FFI pluggable `ImTransportFn` callback (works with real `cap:http` or test mocks)
// - Integrated `ImRateLimiter` + LRU `event_id` deduplication + idempotent outbound dispatch
// - Exponential backoff retry honoring HTTP 429 `Retry-After` & Dead-Letter Queue (DLQ)
// - Streaming Card Update Throttler coalescing rapid LLM token deltas into `min_patch_interval_ms`
// - Full delivery metrics & bounded delivery audit log (100% Pure Safe CP, Zero-FFI, Strict-RAII)

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";
import { ImPlatform, ImRateQuota } from "./signature.cp";
import {
    ImRateLimiter,
    ImRateLimiterConfig,
    RateLimitDecision,
    ImRateLimitError,
    DEFAULT_TENANT_ID,
} from "./rateLimiter.cp";

// ============================================================================
// 1. Constants, Safety Bounds & Error Set
// ============================================================================

pub const DEFAULT_DEDUP_MAX_ENTRIES: usize = 512;
pub const MIN_DEDUP_MAX_ENTRIES: usize = 4;
pub const MAX_DEDUP_MAX_ENTRIES: usize = 32_768;
pub const DEFAULT_DEDUP_TTL_MS: i64 = 300_000;

pub const DEFAULT_IDEMPOTENCY_MAX_ENTRIES: usize = 1_024;
pub const DEFAULT_MAX_RETRIES: u32 = 4;
pub const MAX_RETRIES_LIMIT: u32 = 16;
pub const DEFAULT_BASE_BACKOFF_MS: i64 = 250;
pub const DEFAULT_MAX_BACKOFF_MS: i64 = 30_000;

pub const DEFAULT_MAX_RETRY_QUEUE: usize = 512;
pub const DEFAULT_MAX_DEAD_LETTERS: usize = 256;
pub const DEFAULT_MAX_AUDIT_ENTRIES: usize = 512;
pub const DEFAULT_MAX_ACTIVE_STREAMS: usize = 256;
pub const DEFAULT_MAX_STREAM_BUFFER_BYTES: usize = 512 * 1024;
pub const MAX_INBOUND_TEXT_BYTES: usize = 256 * 1024;
pub const MAX_OUTBOUND_BODY_BYTES: usize = 512 * 1024;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err ImLiveBridgeError {
    OutOfMemory,
    InvalidConfig,
    InvalidInput,
    EmptyEventId,
    EmptyChatId,
    EmptyTargetUrl,
    EmptyIdempotencyKey,
    EmptyStreamId,
    PayloadTooLarge,
    StreamAlreadyExists,
    StreamNotFound,
    StreamAlreadyFinalized,
    StreamLimitExceeded,
    StreamBufferExceeded,
    DeliveryNotFound,
    DeadLetterNotFound,
    DeliveryQueueFull,
    DeadLetterQueueFull,
    RateLimitFailed,
    TransportNotConfigured,
}

// ============================================================================
// 2. Unified Inbound/Outbound Types & Pluggable Zero-FFI Transport
// ============================================================================

/// Unified normalized inbound event from any of the 6 IM platforms or generic webhooks.
pub struct ImInboundEvent {
    pub platform: ImPlatform,
    pub event_id: string,
    pub chat_id: string,
    pub thread_id: string = "",
    pub sender_id: string,
    pub sender_name: string = "",
    pub text: string,
    pub is_dm: bool = false,
    pub is_mention: bool = false,
    pub is_card_action: bool = false,
    pub action_payload: string = "",
    pub received_at_ms: i64,
}

/// Unified outbound HTTP delivery request ready for any IM platform transport.
pub struct ImOutboundRequest {
    pub platform: ImPlatform,
    pub target_url: string,
    pub headers_json: string = "{}",
    pub body_json: string,
    pub idempotency_key: string,
    pub chat_id: string,
    pub is_card_patch: bool = false,
    pub message_id: string = "",
}

/// RAII response returned by an `ImTransportFn` callback.
pub struct ImTransportResponse {
    released: bool,
    pub status_code: u16,
    pub body: OwnedStr,
    pub retry_after_ms: i64,
    pub message_id: OwnedStr,

    pub static fn initOk(alloc: std.mem.Allocator, status_code: u16, body: string, message_id: string): ImTransportResponse!ImLiveBridgeError {
        let b = OwnedStr.fromSlice(alloc, body) catch return ImLiveBridgeError.OutOfMemory;
        let m = OwnedStr.fromSlice(alloc, message_id) catch return ImLiveBridgeError.OutOfMemory;
        return ImTransportResponse {
            released: false, status_code: status_code, body: move b,
            retry_after_ms: 0, message_id: move m,
        };
    }

    pub static fn initError(alloc: std.mem.Allocator, status_code: u16, body: string, retry_after_ms: i64): ImTransportResponse!ImLiveBridgeError {
        let b = OwnedStr.fromSlice(alloc, body) catch return ImLiveBridgeError.OutOfMemory;
        let m = OwnedStr.init(alloc);
        return ImTransportResponse {
            released: false, status_code: status_code, body: move b,
            retry_after_ms: retry_after_ms, message_id: move m,
        };
    }

    pub fn isSuccess(): bool { return _.status_code >= 200 && _.status_code < 300; }
    pub fn isRateLimited(): bool { return _.status_code == 429; }
    pub fn isRetryable(): bool { return _.status_code == 429 || _.status_code == 408 || _.status_code >= 500 || _.status_code == 0; }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        _.body.deinit();
        _.message_id.deinit();
    }

    ~init() { _.deinit(); }
}

/// Zero-FFI pluggable outbound transport callback (uses `transport_tag: usize`, zero raw opaque ptrs).
/// Callers plug real `cap:http` pools or deterministic mock transports in tests.
pub type ImTransportFn = fn (transport_tag: usize, req: ImOutboundRequest, alloc: std.mem.Allocator) ImTransportResponse;

// ============================================================================
// 3. Bridge Configuration, Outcomes, Stream Types & Audit Views
// ============================================================================

pub struct ImLiveBridgeConfig {
    pub tenant_id: string = DEFAULT_TENANT_ID,
    pub dedup_max_entries: usize = DEFAULT_DEDUP_MAX_ENTRIES,
    pub dedup_ttl_ms: i64 = DEFAULT_DEDUP_TTL_MS,
    pub idempotency_max_entries: usize = DEFAULT_IDEMPOTENCY_MAX_ENTRIES,
    pub max_retries: u32 = DEFAULT_MAX_RETRIES,
    pub base_backoff_ms: i64 = DEFAULT_BASE_BACKOFF_MS,
    pub max_backoff_ms: i64 = DEFAULT_MAX_BACKOFF_MS,
    /// When true, `dispatchOutbound` executes exponential backoff retries inline (advancing logical clock).
    /// When false, transient failures enqueue into the deferred retry queue for `processDueRetries`.
    pub inline_retry_enabled: bool = true,
    pub max_retry_queue: usize = DEFAULT_MAX_RETRY_QUEUE,
    pub max_dead_letters: usize = DEFAULT_MAX_DEAD_LETTERS,
    pub max_audit_entries: usize = DEFAULT_MAX_AUDIT_ENTRIES,
    pub max_active_streams: usize = DEFAULT_MAX_ACTIVE_STREAMS,
    pub max_stream_buffer_bytes: usize = DEFAULT_MAX_STREAM_BUFFER_BYTES,
    /// Optional global override for streaming card patch interval (0 uses platform default).
    pub default_stream_patch_interval_ms: i64 = 0,
    pub rate_limiter_config: ImRateLimiterConfig = ImRateLimiterConfig {},

    pub static fn defaultConfig(): ImLiveBridgeConfig { return ImLiveBridgeConfig {}; }

    pub fn validate(): void!ImLiveBridgeError {
        if (_.tenant_id.len == 0) return ImLiveBridgeError.InvalidConfig;
        if (_.dedup_max_entries < MIN_DEDUP_MAX_ENTRIES || _.dedup_max_entries > MAX_DEDUP_MAX_ENTRIES) return ImLiveBridgeError.InvalidConfig;
        if (_.dedup_ttl_ms <= 0) return ImLiveBridgeError.InvalidConfig;
        if (_.idempotency_max_entries < 4) return ImLiveBridgeError.InvalidConfig;
        if (_.max_retries == 0 || _.max_retries > MAX_RETRIES_LIMIT) return ImLiveBridgeError.InvalidConfig;
        if (_.base_backoff_ms <= 0 || _.max_backoff_ms < _.base_backoff_ms) return ImLiveBridgeError.InvalidConfig;
        if (_.max_retry_queue == 0 || _.max_dead_letters == 0 || _.max_active_streams == 0) return ImLiveBridgeError.InvalidConfig;
        if (_.max_stream_buffer_bytes < 1024) return ImLiveBridgeError.InvalidConfig;
        if (_.default_stream_patch_interval_ms < 0) return ImLiveBridgeError.InvalidConfig;
        _.rate_limiter_config.validate() catch return ImLiveBridgeError.InvalidConfig;
    }
}

pub enum InboundAcceptVerdict: u8 {
    Accepted = 0,
    DuplicateDropped = 1,
    PayloadTooLarge = 2,

    fn isAccepted(): bool { return _ == .Accepted; }
    fn label(): string {
        return switch (_) {
            .Accepted => "accepted",
            .DuplicateDropped => "duplicate_dropped",
            .PayloadTooLarge => "payload_too_large",
        };
    }
}

pub struct InboundIngestResult {
    pub verdict: InboundAcceptVerdict,
    pub platform: ImPlatform,
    pub dedup_cache_size: usize,
    pub is_dm: bool,
    pub is_mention: bool,
    pub is_card_action: bool,
    pub session_key_hash: u64,

    pub fn isAccepted(): bool { return _.verdict.isAccepted(); }
}

pub enum OutboundDispatchStatus: u8 {
    Delivered = 0,
    Deduplicated = 1,
    RateLimited = 2,
    RetryScheduled = 3,
    DeadLettered = 4,
    FailedPermanent = 5,

    fn isSuccess(): bool { return _ == .Delivered || _ == .Deduplicated; }

    fn label(): string {
        return switch (_) {
            .Delivered => "delivered",
            .Deduplicated => "deduplicated",
            .RateLimited => "rate_limited",
            .RetryScheduled => "retry_scheduled",
            .DeadLettered => "dead_lettered",
            .FailedPermanent => "failed_permanent",
        };
    }
}

/// RAII outcome of an outbound dispatch attempt.
pub struct OutboundDispatchResult {
    released: bool,
    pub status: OutboundDispatchStatus,
    pub delivery_id: u64,
    pub attempts: u32,
    pub last_status_code: u16,
    pub retry_after_ms: i64,
    pub total_backoff_ms: i64,
    pub response_body: OwnedStr,
    pub assigned_message_id: OwnedStr,

    pub fn isSuccess(): bool { return _.status.isSuccess(); }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        _.response_body.deinit();
        _.assigned_message_id.deinit();
    }

    ~init() { _.deinit(); }
}

/// Configuration for starting a throttled streaming card session.
pub struct ImStreamSessionConfig {
    pub stream_id: string,
    pub platform: ImPlatform,
    pub chat_id: string,
    pub target_url: string,
    pub headers_json: string = "{}",
    pub initial_message_id: string = "",
    /// Minimum ms between card patch dispatches (0 uses bridge/platform default).
    pub min_patch_interval_ms: i64 = 0,
    /// Optional minimum accumulated delta bytes required before mid-stream patch.
    pub min_delta_bytes: usize = 0,
}

pub enum StreamChunkOutcome: u8 {
    Buffered = 0,
    Flushed = 1,
    Finalized = 2,
    RateLimitDeferred = 3,
    DeliveryFailed = 4,

    fn label(): string {
        return switch (_) {
            .Buffered => "buffered",
            .Flushed => "flushed",
            .Finalized => "finalized",
            .RateLimitDeferred => "rate_limit_deferred",
            .DeliveryFailed => "delivery_failed",
        };
    }
}

pub struct StreamUpdateResult {
    pub outcome: StreamChunkOutcome,
    pub patch_seq: u32,
    pub buffered_chunks: u32,
    pub accumulated_bytes: usize,
    pub next_eligible_flush_ms: i64,
    pub last_status_code: u16,
    pub coalesced_total: u64,
}

/// Read-only view of a delivery audit log entry.
pub struct ImDeliveryAuditView {
    pub delivery_id: u64,
    pub platform: ImPlatform,
    pub chat_id: string,
    pub idempotency_key: string,
    pub is_card_patch: bool,
    pub status: OutboundDispatchStatus,
    pub status_code: u16,
    pub attempts: u32,
    pub timestamp_ms: i64,
    pub backoff_ms: i64,
    pub note: string,
}

/// Read-only view of a queued retry or dead-letter record.
pub struct ImQueuedDeliveryView {
    pub delivery_id: u64,
    pub platform: ImPlatform,
    pub chat_id: string,
    pub idempotency_key: string,
    pub is_card_patch: bool,
    pub attempts: u32,
    pub max_retries: u32,
    pub next_retry_at_ms: i64,
    pub last_status_code: u16,
    pub last_error: string,
}

/// Full bridge telemetry snapshot.
pub struct ImLiveBridgeStats {
    pub inbound_accepted: u64,
    pub inbound_duplicates_dropped: u64,
    pub inbound_rejected: u64,
    pub dedup_cache_size: usize,
    pub dedup_evictions: u64,
    pub idempotency_cache_size: usize,
    pub outbound_dispatched: u64,
    pub outbound_delivered: u64,
    pub outbound_deduplicated: u64,
    pub outbound_retries: u64,
    pub outbound_rate_limited: u64,
    pub outbound_dead_lettered: u64,
    pub outbound_permanent_failures: u64,
    pub retry_queue_depth: usize,
    pub dead_letter_count: usize,
    pub dlq_replayed: u64,
    pub streams_started: u64,
    pub streams_active: usize,
    pub streams_completed: u64,
    pub stream_chunks_ingested: u64,
    pub stream_patches_sent: u64,
    pub stream_chunks_coalesced: u64,
    pub audit_log_entries: usize,
}

// ============================================================================
// 4. Internal Owned State Structures (Strict-RAII ManagedVec/OwnedStr)
// ============================================================================

struct DedupLruEntry {
    platform: ImPlatform,
    event_id: OwnedStr,
    seen_at_ms: i64,
    lru_seq: u64,

    fn deinit(*_) { _.event_id.deinit(); }
}

struct IdempotencyEntry {
    idempotency_key: OwnedStr,
    delivery_id: u64,
    status_code: u16,
    assigned_message_id: OwnedStr,
    recorded_at_ms: i64,
    lru_seq: u64,

    fn deinit(*_) {
        _.idempotency_key.deinit();
        _.assigned_message_id.deinit();
    }
}

struct OwnedDeliveryRecord {
    delivery_id: u64,
    platform: ImPlatform,
    target_url: OwnedStr,
    headers_json: OwnedStr,
    body_json: OwnedStr,
    idempotency_key: OwnedStr,
    chat_id: OwnedStr,
    is_card_patch: bool,
    message_id: OwnedStr,
    attempts: u32,
    max_retries: u32,
    next_retry_at_ms: i64,
    last_status_code: u16,
    last_error: OwnedStr,

    fn deinit(*_) {
        _.target_url.deinit();
        _.headers_json.deinit();
        _.body_json.deinit();
        _.idempotency_key.deinit();
        _.chat_id.deinit();
        _.message_id.deinit();
        _.last_error.deinit();
    }

    fn asRequest(): ImOutboundRequest {
        return ImOutboundRequest {
            platform: _.platform,
            target_url: _.target_url.asSlice(),
            headers_json: _.headers_json.asSlice(),
            body_json: _.body_json.asSlice(),
            idempotency_key: _.idempotency_key.asSlice(),
            chat_id: _.chat_id.asSlice(),
            is_card_patch: _.is_card_patch,
            message_id: _.message_id.asSlice(),
        };
    }

    fn toView(): ImQueuedDeliveryView {
        return ImQueuedDeliveryView {
            delivery_id: _.delivery_id, platform: _.platform, chat_id: _.chat_id.asSlice(),
            idempotency_key: _.idempotency_key.asSlice(), is_card_patch: _.is_card_patch,
            attempts: _.attempts, max_retries: _.max_retries,
            next_retry_at_ms: _.next_retry_at_ms, last_status_code: _.last_status_code,
            last_error: _.last_error.asSlice(),
        };
    }
}

struct DeliveryAuditRecord {
    delivery_id: u64,
    platform: ImPlatform,
    chat_id: OwnedStr,
    idempotency_key: OwnedStr,
    is_card_patch: bool,
    status: OutboundDispatchStatus,
    status_code: u16,
    attempts: u32,
    timestamp_ms: i64,
    backoff_ms: i64,
    note: OwnedStr,

    fn deinit(*_) {
        _.chat_id.deinit();
        _.idempotency_key.deinit();
        _.note.deinit();
    }

    fn toView(): ImDeliveryAuditView {
        return ImDeliveryAuditView {
            delivery_id: _.delivery_id, platform: _.platform, chat_id: _.chat_id.asSlice(),
            idempotency_key: _.idempotency_key.asSlice(), is_card_patch: _.is_card_patch,
            status: _.status, status_code: _.status_code, attempts: _.attempts,
            timestamp_ms: _.timestamp_ms, backoff_ms: _.backoff_ms, note: _.note.asSlice(),
        };
    }
}

struct StreamSessionState {
    stream_id: OwnedStr,
    platform: ImPlatform,
    chat_id: OwnedStr,
    target_url: OwnedStr,
    headers_json: OwnedStr,
    message_id: OwnedStr,
    buffer: OwnedStr,
    min_patch_interval_ms: i64,
    min_delta_bytes: usize,
    last_flush_ms: i64,
    has_flushed_once: bool,
    pending_chunks: u32,
    pending_bytes: usize,
    patch_seq: u32,
    total_chunks: u64,
    coalesced_chunks: u64,
    finalized: bool,

    fn deinit(*_) {
        _.stream_id.deinit();
        _.chat_id.deinit();
        _.target_url.deinit();
        _.headers_json.deinit();
        _.message_id.deinit();
        _.buffer.deinit();
    }
}

// ============================================================================
// 5. Unified IM Live Bridge & Streaming Delivery Coordinator (`ImLiveBridge`)
// ============================================================================

/// Coordinates inbound event deduplication, outbound rate-limited & idempotent
/// delivery with exponential backoff/429 handling, DLQ management, streaming card
/// update coalescing, and bounded delivery audit telemetry across all IM platforms.
pub struct ImLiveBridge {
    alloc: std.mem.Allocator,
    released: bool,
    config: ImLiveBridgeConfig,
    tenant_id: OwnedStr,
    pub rate_limiter: ImRateLimiter,
    transport: ImTransportFn?,
    transport_tag: usize,
    dedup_entries: ManagedVec<DedupLruEntry>,
    idempotency_entries: ManagedVec<IdempotencyEntry>,
    retry_queue: ManagedVec<OwnedDeliveryRecord>,
    dead_letters: ManagedVec<OwnedDeliveryRecord>,
    streams: ManagedVec<StreamSessionState>,
    audit_log: ManagedVec<DeliveryAuditRecord>,
    next_lru_seq: u64,
    next_delivery_id: u64,
    inbound_accepted: u64,
    inbound_duplicates_dropped: u64,
    inbound_rejected: u64,
    dedup_evictions: u64,
    outbound_dispatched: u64,
    outbound_delivered: u64,
    outbound_deduplicated: u64,
    outbound_retries: u64,
    outbound_rate_limited: u64,
    outbound_dead_lettered: u64,
    outbound_permanent_failures: u64,
    dlq_replayed: u64,
    streams_started: u64,
    streams_completed: u64,
    stream_chunks_ingested: u64,
    stream_patches_sent: u64,
    stream_chunks_coalesced: u64,

    /// Initializes the live bridge with default configuration and an optional transport callback.
    pub static fn init(alloc: std.mem.Allocator, transport: ImTransportFn?, transport_tag: usize): ImLiveBridge!ImLiveBridgeError {
        return try ImLiveBridge.initWithConfig(alloc, ImLiveBridgeConfig.defaultConfig(), transport, transport_tag);
    }

    /// Initializes the live bridge with custom policy, rate limiter config, and transport callback.
    pub static fn initWithConfig(
        alloc: std.mem.Allocator,
        cfg: ImLiveBridgeConfig,
        transport: ImTransportFn?,
        transport_tag: usize,
    ): ImLiveBridge!ImLiveBridgeError {
        try cfg.validate();
        let tid = OwnedStr.fromSlice(alloc, cfg.tenant_id) catch return ImLiveBridgeError.OutOfMemory;
        let rl = ImRateLimiter.initWithConfig(alloc, cfg.rate_limiter_config) catch return ImLiveBridgeError.RateLimitFailed;
        rl.registerTenant(cfg.tenant_id, cfg.rate_limiter_config) catch return ImLiveBridgeError.RateLimitFailed;
        let dedup = ManagedVec<DedupLruEntry>.init(alloc);
        let idem = ManagedVec<IdempotencyEntry>.init(alloc);
        let retry_q = ManagedVec<OwnedDeliveryRecord>.init(alloc);
        let dlq = ManagedVec<OwnedDeliveryRecord>.init(alloc);
        let strms = ManagedVec<StreamSessionState>.init(alloc);
        let audits = ManagedVec<DeliveryAuditRecord>.init(alloc);
        return ImLiveBridge {
            alloc: alloc, released: false, config: cfg, tenant_id: move tid,
            rate_limiter: move rl, transport: transport, transport_tag: transport_tag,
            dedup_entries: move dedup, idempotency_entries: move idem,
            retry_queue: move retry_q, dead_letters: move dlq,
            streams: move strms, audit_log: move audits,
            next_lru_seq: 0, next_delivery_id: 1,
            inbound_accepted: 0, inbound_duplicates_dropped: 0, inbound_rejected: 0,
            dedup_evictions: 0, outbound_dispatched: 0, outbound_delivered: 0,
            outbound_deduplicated: 0, outbound_retries: 0, outbound_rate_limited: 0,
            outbound_dead_lettered: 0, outbound_permanent_failures: 0, dlq_replayed: 0,
            streams_started: 0, streams_completed: 0, stream_chunks_ingested: 0,
            stream_patches_sent: 0, stream_chunks_coalesced: 0,
        };
    }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        let i: usize = 0;
        while (i < _.dedup_entries.items.len) : (i += 1) _.dedup_entries.items[i].deinit();
        _.dedup_entries.deinit();
        i = 0;
        while (i < _.idempotency_entries.items.len) : (i += 1) _.idempotency_entries.items[i].deinit();
        _.idempotency_entries.deinit();
        i = 0;
        while (i < _.retry_queue.items.len) : (i += 1) _.retry_queue.items[i].deinit();
        _.retry_queue.deinit();
        i = 0;
        while (i < _.dead_letters.items.len) : (i += 1) _.dead_letters.items[i].deinit();
        _.dead_letters.deinit();
        i = 0;
        while (i < _.streams.items.len) : (i += 1) _.streams.items[i].deinit();
        _.streams.deinit();
        i = 0;
        while (i < _.audit_log.items.len) : (i += 1) _.audit_log.items[i].deinit();
        _.audit_log.deinit();
        _.rate_limiter.deinit();
        _.tenant_id.deinit();
    }

    ~init() { _.deinit(); }

    /// Replaces or attaches the outbound transport callback and caller context tag.
    pub fn setTransport(*_, transport: ImTransportFn?, transport_tag: usize) {
        _.transport = transport;
        _.transport_tag = transport_tag;
    }

    /// Configures a custom platform rate quota on the integrated `ImRateLimiter`.
    pub fn setPlatformQuota(*_, platform: ImPlatform, quota: ImRateQuota): void!ImLiveBridgeError {
        _.rate_limiter.setTenantPlatformQuota(_.tenant_id.asSlice(), platform, quota) catch return ImLiveBridgeError.RateLimitFailed;
    }

    // ------------------------------------------------------------------------
    // Inbound Event Ingestion & LRU Deduplication
    // ------------------------------------------------------------------------

    /// Ingests an `ImInboundEvent`, enforcing TTL + LRU `(platform, event_id)` deduplication
    /// and computing a deterministic session route hash for `(platform, chat_id, thread_id)`.
    pub fn ingestInbound(*_, ev: ImInboundEvent): InboundIngestResult!ImLiveBridgeError {
        if (ev.event_id.len == 0) return ImLiveBridgeError.EmptyEventId;
        if (ev.chat_id.len == 0) return ImLiveBridgeError.EmptyChatId;

        const sess_hash = computeSessionHash(ev.platform, ev.chat_id, ev.thread_id);
        if (ev.text.len > MAX_INBOUND_TEXT_BYTES || ev.action_payload.len > MAX_INBOUND_TEXT_BYTES) {
            _.inbound_rejected += 1;
            return InboundIngestResult {
                verdict: .PayloadTooLarge, platform: ev.platform,
                dedup_cache_size: _.dedup_entries.items.len,
                is_dm: ev.is_dm, is_mention: ev.is_mention, is_card_action: ev.is_card_action,
                session_key_hash: sess_hash,
            };
        }

        _.pruneExpiredDedup(ev.received_at_ms);

        // Duplicate hit refreshes LRU touch sequence and drops cleanly.
        if (dup_idx := _.findDedupIndex(ev.platform, ev.event_id)) {
            _.next_lru_seq += 1;
            _.dedup_entries.items[dup_idx].lru_seq = _.next_lru_seq;
            _.inbound_duplicates_dropped += 1;
            return InboundIngestResult {
                verdict: .DuplicateDropped, platform: ev.platform,
                dedup_cache_size: _.dedup_entries.items.len,
                is_dm: ev.is_dm, is_mention: ev.is_mention, is_card_action: ev.is_card_action,
                session_key_hash: sess_hash,
            };
        }

        // Evict LRU dedup entry if cache is at capacity.
        while (_.dedup_entries.items.len >= _.config.dedup_max_entries) {
            if (evict_idx := _.pickLruDedupIndex()) {
                if (removed := _.dedup_entries.orderedRemove(evict_idx)) {
                    let item = removed;
                    item.deinit();
                    _.dedup_evictions += 1;
                }
            } else { break; }
        }

        _.dedup_entries.ensureUnusedCapacity(1) catch return ImLiveBridgeError.OutOfMemory;
        let eid = OwnedStr.fromSlice(_.alloc, ev.event_id) catch return ImLiveBridgeError.OutOfMemory;
        _.next_lru_seq += 1;
        _.dedup_entries.appendAssumeCapacity(DedupLruEntry {
            platform: ev.platform, event_id: move eid,
            seen_at_ms: ev.received_at_ms, lru_seq: _.next_lru_seq,
        });
        _.inbound_accepted += 1;

        return InboundIngestResult {
            verdict: .Accepted, platform: ev.platform,
            dedup_cache_size: _.dedup_entries.items.len,
            is_dm: ev.is_dm, is_mention: ev.is_mention, is_card_action: ev.is_card_action,
            session_key_hash: sess_hash,
        };
    }

    pub fn isDuplicateEvent(platform: ImPlatform, event_id: string, now_ms: i64): bool {
        if (idx := _.findDedupIndex(platform, event_id)) {
            return saturatingSubI64(now_ms, _.dedup_entries.items[idx].seen_at_ms) < _.config.dedup_ttl_ms;
        }
        return false;
    }

    // ------------------------------------------------------------------------
    // Idempotent Outbound Dispatch, Rate Limiting, Exponential Backoff & DLQ
    // ------------------------------------------------------------------------

    /// Dispatches an `ImOutboundRequest` with idempotency deduplication, integrated
    /// `ImRateLimiter` enforcement, HTTP 429 `Retry-After` feedback, exponential backoff
    /// retry (inline or deferred per config), DLQ transition, and audit logging.
    pub fn dispatchOutbound(*_, req: ImOutboundRequest, now_ms: i64): OutboundDispatchResult!ImLiveBridgeError {
        if (req.target_url.len == 0) return ImLiveBridgeError.EmptyTargetUrl;
        if (req.chat_id.len == 0) return ImLiveBridgeError.EmptyChatId;
        if (req.idempotency_key.len == 0) return ImLiveBridgeError.EmptyIdempotencyKey;
        if (req.body_json.len > MAX_OUTBOUND_BODY_BYTES) return ImLiveBridgeError.PayloadTooLarge;

        // 1. Idempotency check: never double-send an already delivered request.
        if (idem_idx := _.findIdempotencyIndex(req.idempotency_key)) {
            _.next_lru_seq += 1;
            _.idempotency_entries.items[idem_idx].lru_seq = _.next_lru_seq;
            const entry = _.idempotency_entries.items[idem_idx];
            _.outbound_deduplicated += 1;
            let body_copy = OwnedStr.init(_.alloc);
            let msg_copy = OwnedStr.fromSlice(_.alloc, entry.assigned_message_id.asSlice()) catch return ImLiveBridgeError.OutOfMemory;
            try _.appendAudit(entry.delivery_id, req.platform, req.chat_id, req.idempotency_key, req.is_card_patch, .Deduplicated, entry.status_code, 0, now_ms, 0, "idempotent_hit");
            return OutboundDispatchResult {
                released: false, status: .Deduplicated, delivery_id: entry.delivery_id,
                attempts: 0, last_status_code: entry.status_code, retry_after_ms: 0,
                total_backoff_ms: 0, response_body: move body_copy, assigned_message_id: move msg_copy,
            };
        }

        const transport_fn = _.transport orelse return ImLiveBridgeError.TransportNotConfigured;
        const delivery_id = _.next_delivery_id;
        _.next_delivery_id += 1;
        _.outbound_dispatched += 1;

        let attempt: u32 = 0;
        let sim_now_ms: i64 = now_ms;
        let total_backoff_ms: i64 = 0;
        let last_code: u16 = 0;
        let last_retry_after: i64 = 0;

        while (attempt < _.config.max_retries) {
            // Check rate limiter before calling transport.
            const rl_res = _.rate_limiter.tryAcquireForTenant(_.tenant_id.asSlice(), req.platform, req.chat_id, 1, sim_now_ms) catch return ImLiveBridgeError.RateLimitFailed;
            if (!rl_res.isAllowed()) {
                _.outbound_rate_limited += 1;
                const wait_ms = if (rl_res.retryAfterMs() > 0) rl_res.retryAfterMs() else _.config.base_backoff_ms;
                last_retry_after = wait_ms;
                if (!_.config.inline_retry_enabled) {
                    try _.enqueueRetryRecord(delivery_id, req, attempt, saturatingAddI64(sim_now_ms, wait_ms), 429, "local_rate_limited");
                    try _.appendAudit(delivery_id, req.platform, req.chat_id, req.idempotency_key, req.is_card_patch, .RateLimited, 429, attempt, sim_now_ms, wait_ms, rl_res.decision.label());
                    return makeEmptyDispatchResult(_.alloc, .RateLimited, delivery_id, attempt, 429, wait_ms, total_backoff_ms);
                }
                attempt += 1;
                if (attempt >= _.config.max_retries) {
                    try _.pushDeadLetterRecord(delivery_id, req, attempt, 429, "rate_limit_exhausted");
                    try _.appendAudit(delivery_id, req.platform, req.chat_id, req.idempotency_key, req.is_card_patch, .DeadLettered, 429, attempt, sim_now_ms, total_backoff_ms, "rate_limit_exhausted");
                    return makeEmptyDispatchResult(_.alloc, .DeadLettered, delivery_id, attempt, 429, wait_ms, total_backoff_ms);
                }
                _.outbound_retries += 1;
                total_backoff_ms = saturatingAddI64(total_backoff_ms, wait_ms);
                sim_now_ms = saturatingAddI64(sim_now_ms, wait_ms);
                continue;
            }

            // Invoke pluggable zero-FFI transport.
            attempt += 1;
            let resp = transport_fn(_.transport_tag, req, _.alloc);
            last_code = resp.status_code;

            if (resp.isSuccess()) {
                _.rate_limiter.recordTenantSuccess(_.tenant_id.asSlice(), req.platform, req.chat_id, sim_now_ms);
                try _.recordIdempotency(req.idempotency_key, delivery_id, resp.status_code, resp.message_id.asSlice(), sim_now_ms);
                _.outbound_delivered += 1;
                try _.appendAudit(delivery_id, req.platform, req.chat_id, req.idempotency_key, req.is_card_patch, .Delivered, resp.status_code, attempt, sim_now_ms, total_backoff_ms, "ok");
                let out_body = OwnedStr.fromSlice(_.alloc, resp.body.asSlice()) catch return ImLiveBridgeError.OutOfMemory;
                let out_mid = OwnedStr.fromSlice(_.alloc, resp.message_id.asSlice()) catch return ImLiveBridgeError.OutOfMemory;
                resp.deinit();
                return OutboundDispatchResult {
                    released: false, status: .Delivered, delivery_id: delivery_id,
                    attempts: attempt, last_status_code: last_code, retry_after_ms: 0,
                    total_backoff_ms: total_backoff_ms, response_body: move out_body, assigned_message_id: move out_mid,
                };
            }

            // Permanent client error (4xx except 429/408): do not retry.
            if (!resp.isRetryable()) {
                const err_body = resp.body.asSlice();
                _.outbound_permanent_failures += 1;
                try _.pushDeadLetterRecord(delivery_id, req, attempt, resp.status_code, if (err_body.len > 0) err_body else "permanent_client_error");
                try _.appendAudit(delivery_id, req.platform, req.chat_id, req.idempotency_key, req.is_card_patch, .FailedPermanent, resp.status_code, attempt, sim_now_ms, total_backoff_ms, "permanent_error");
                let out_body = OwnedStr.fromSlice(_.alloc, err_body) catch return ImLiveBridgeError.OutOfMemory;
                let out_mid = OwnedStr.init(_.alloc);
                resp.deinit();
                return OutboundDispatchResult {
                    released: false, status: .FailedPermanent, delivery_id: delivery_id,
                    attempts: attempt, last_status_code: last_code, retry_after_ms: 0,
                    total_backoff_ms: total_backoff_ms, response_body: move out_body, assigned_message_id: move out_mid,
                };
            }

            // Retryable error (429 / 408 / 5xx / network 0).
            const exp_wait = computeExpBackoffMs(_.config.base_backoff_ms, _.config.max_backoff_ms, attempt);
            let wait_ms = exp_wait;
            if (resp.isRateLimited()) {
                const server_wait = if (resp.retry_after_ms > 0) resp.retry_after_ms else exp_wait;
                _.rate_limiter.recordTenantRetryAfterMs(_.tenant_id.asSlice(), req.platform, req.chat_id, server_wait, sim_now_ms) catch return ImLiveBridgeError.RateLimitFailed;
                if (server_wait > wait_ms) wait_ms = server_wait;
                if (wait_ms > _.config.max_backoff_ms && server_wait <= _.config.rate_limiter_config.max_retry_after_ms) {
                    wait_ms = server_wait;
                }
            }
            last_retry_after = wait_ms;
            const note_str: string = if (resp.isRateLimited()) "upstream_429" else "upstream_retryable";

            if (attempt >= _.config.max_retries) {
                const err_txt = if (resp.body.asSlice().len > 0) resp.body.asSlice() else note_str;
                try _.pushDeadLetterRecord(delivery_id, req, attempt, resp.status_code, err_txt);
                try _.appendAudit(delivery_id, req.platform, req.chat_id, req.idempotency_key, req.is_card_patch, .DeadLettered, resp.status_code, attempt, sim_now_ms, total_backoff_ms, note_str);
                let out_body = OwnedStr.fromSlice(_.alloc, resp.body.asSlice()) catch return ImLiveBridgeError.OutOfMemory;
                let out_mid = OwnedStr.init(_.alloc);
                resp.deinit();
                return OutboundDispatchResult {
                    released: false, status: .DeadLettered, delivery_id: delivery_id,
                    attempts: attempt, last_status_code: last_code, retry_after_ms: wait_ms,
                    total_backoff_ms: total_backoff_ms, response_body: move out_body, assigned_message_id: move out_mid,
                };
            }

            if (!_.config.inline_retry_enabled) {
                const err_txt = if (resp.body.asSlice().len > 0) resp.body.asSlice() else note_str;
                _.outbound_retries += 1;
                try _.enqueueRetryRecord(delivery_id, req, attempt, saturatingAddI64(sim_now_ms, wait_ms), resp.status_code, err_txt);
                try _.appendAudit(delivery_id, req.platform, req.chat_id, req.idempotency_key, req.is_card_patch, .RetryScheduled, resp.status_code, attempt, sim_now_ms, wait_ms, note_str);
                let out_body = OwnedStr.fromSlice(_.alloc, resp.body.asSlice()) catch return ImLiveBridgeError.OutOfMemory;
                let out_mid = OwnedStr.init(_.alloc);
                resp.deinit();
                return OutboundDispatchResult {
                    released: false, status: .RetryScheduled, delivery_id: delivery_id,
                    attempts: attempt, last_status_code: last_code, retry_after_ms: wait_ms,
                    total_backoff_ms: wait_ms, response_body: move out_body, assigned_message_id: move out_mid,
                };
            }

            _.outbound_retries += 1;
            total_backoff_ms = saturatingAddI64(total_backoff_ms, wait_ms);
            sim_now_ms = saturatingAddI64(sim_now_ms, wait_ms);
            resp.deinit();
        }

        return makeEmptyDispatchResult(_.alloc, .DeadLettered, delivery_id, attempt, last_code, last_retry_after, total_backoff_ms);
    }

    /// Processes due items in the deferred retry queue at `now_ms` (used when `inline_retry_enabled == false`).
    /// Returns the number of deliveries processed (delivered, rescheduled, or moved to DLQ).
    pub fn processDueRetries(*_, now_ms: i64, max_batch: usize): usize!ImLiveBridgeError {
        const transport_fn = _.transport orelse return ImLiveBridgeError.TransportNotConfigured;
        let processed: usize = 0;
        let i: usize = 0;
        while (i < _.retry_queue.items.len && processed < max_batch) {
            if (_.retry_queue.items[i].next_retry_at_ms > now_ms) {
                i += 1;
                continue;
            }
            const req = _.retry_queue.items[i].asRequest();
            const rl_res = _.rate_limiter.tryAcquireForTenant(_.tenant_id.asSlice(), req.platform, req.chat_id, 1, now_ms) catch return ImLiveBridgeError.RateLimitFailed;
            if (!rl_res.isAllowed()) {
                _.outbound_rate_limited += 1;
                const w = if (rl_res.retryAfterMs() > 0) rl_res.retryAfterMs() else _.config.base_backoff_ms;
                _.retry_queue.items[i].next_retry_at_ms = saturatingAddI64(now_ms, w);
                i += 1;
                continue;
            }

            let resp = transport_fn(_.transport_tag, req, _.alloc);
            processed += 1;
            const d_id = _.retry_queue.items[i].delivery_id;
            const next_attempts = _.retry_queue.items[i].attempts + 1;

            if (resp.isSuccess()) {
                _.rate_limiter.recordTenantSuccess(_.tenant_id.asSlice(), req.platform, req.chat_id, now_ms);
                try _.recordIdempotency(req.idempotency_key, d_id, resp.status_code, resp.message_id.asSlice(), now_ms);
                _.outbound_delivered += 1;
                try _.appendAudit(d_id, req.platform, req.chat_id, req.idempotency_key, req.is_card_patch, .Delivered, resp.status_code, next_attempts, now_ms, 0, "retry_ok");
                resp.deinit();
                if (removed := _.retry_queue.orderedRemove(i)) {
                    let rec = removed;
                    rec.deinit();
                }
                continue;
            }

            const exp_wait = computeExpBackoffMs(_.config.base_backoff_ms, _.config.max_backoff_ms, next_attempts);
            let wait_ms = exp_wait;
            if (resp.isRateLimited()) {
                const sw = if (resp.retry_after_ms > 0) resp.retry_after_ms else exp_wait;
                _.rate_limiter.recordTenantRetryAfterMs(_.tenant_id.asSlice(), req.platform, req.chat_id, sw, now_ms) catch return ImLiveBridgeError.RateLimitFailed;
                if (sw > wait_ms) wait_ms = sw;
            }

            const move_dlq = !resp.isRetryable() || next_attempts >= _.retry_queue.items[i].max_retries;
            if (move_dlq) {
                const st: OutboundDispatchStatus = if (!resp.isRetryable()) .FailedPermanent else .DeadLettered;
                const resp_code = resp.status_code;
                resp.deinit();
                try _.appendAudit(d_id, req.platform, req.chat_id, req.idempotency_key, req.is_card_patch, st, resp_code, next_attempts, now_ms, 0, "retry_exhausted");
                const can_push_dlq = _.dead_letters.items.len < _.config.max_dead_letters;
                if (can_push_dlq) {
                    _.dead_letters.ensureUnusedCapacity(1) catch return ImLiveBridgeError.OutOfMemory;
                }
                if (removed := _.retry_queue.orderedRemove(i)) {
                    let rec = removed;
                    rec.attempts = next_attempts;
                    rec.last_status_code = resp_code;
                    rec.next_retry_at_ms = 0;
                    if (can_push_dlq) {
                        _.dead_letters.appendAssumeCapacity(move rec);
                        _.outbound_dead_lettered += 1;
                    } else {
                        rec.deinit();
                    }
                }
                continue;
            }

            _.retry_queue.items[i].attempts = next_attempts;
            _.retry_queue.items[i].last_status_code = resp.status_code;
            _.retry_queue.items[i].next_retry_at_ms = saturatingAddI64(now_ms, wait_ms);
            _.outbound_retries += 1;
            resp.deinit();
            i += 1;
        }
        return processed;
    }

    /// Replays a dead-lettered delivery back into the retry queue for immediate dispatch.
    pub fn replayDeadLetter(*_, delivery_id: u64, now_ms: i64): bool!ImLiveBridgeError {
        const idx = _.findDeadLetterIndex(delivery_id) orelse return ImLiveBridgeError.DeadLetterNotFound;
        if (_.retry_queue.items.len >= _.config.max_retry_queue) return ImLiveBridgeError.DeliveryQueueFull;
        _.retry_queue.ensureUnusedCapacity(1) catch return ImLiveBridgeError.OutOfMemory;
        if (removed := _.dead_letters.orderedRemove(idx)) {
            let rec = removed;
            rec.attempts = 0;
            rec.next_retry_at_ms = now_ms;
            _.retry_queue.appendAssumeCapacity(move rec);
            _.dlq_replayed += 1;
            return true;
        }
        return false;
    }

    pub fn retryQueueCount(): usize { return _.retry_queue.items.len; }
    pub fn deadLetterCount(): usize { return _.dead_letters.items.len; }

    pub fn getDeadLetterView(idx: usize): ImQueuedDeliveryView? {
        if (idx >= _.dead_letters.items.len) return null;
        return _.dead_letters.items[idx].toView();
    }

    // ------------------------------------------------------------------------
    // Streaming Card Update Throttler (LLM Token Coalescing Coordinator)
    // ------------------------------------------------------------------------

    /// Starts a throttled streaming card session that coalesces rapid LLM token chunks
    /// into periodic card updates spaced by `min_patch_interval_ms`.
    pub fn beginStream(*_, cfg: ImStreamSessionConfig, now_ms: i64): void!ImLiveBridgeError {
        if (cfg.stream_id.len == 0) return ImLiveBridgeError.EmptyStreamId;
        if (cfg.chat_id.len == 0) return ImLiveBridgeError.EmptyChatId;
        if (cfg.target_url.len == 0) return ImLiveBridgeError.EmptyTargetUrl;
        if (cfg.min_patch_interval_ms < 0) return ImLiveBridgeError.InvalidConfig;
        if (_.findStreamIndex(cfg.stream_id) != null) return ImLiveBridgeError.StreamAlreadyExists;
        if (_.streams.items.len >= _.config.max_active_streams) return ImLiveBridgeError.StreamLimitExceeded;

        const eff_interval: i64 = if (cfg.min_patch_interval_ms > 0)
            cfg.min_patch_interval_ms
        else if (_.config.default_stream_patch_interval_ms > 0)
            _.config.default_stream_patch_interval_ms
        else
            cfg.platform.defaultStreamPatchIntervalMs();

        _.streams.ensureUnusedCapacity(1) catch return ImLiveBridgeError.OutOfMemory;
        let sid = OwnedStr.fromSlice(_.alloc, cfg.stream_id) catch return ImLiveBridgeError.OutOfMemory;
        let cid = OwnedStr.fromSlice(_.alloc, cfg.chat_id) catch return ImLiveBridgeError.OutOfMemory;
        let url = OwnedStr.fromSlice(_.alloc, cfg.target_url) catch return ImLiveBridgeError.OutOfMemory;
        let hdr = OwnedStr.fromSlice(_.alloc, cfg.headers_json) catch return ImLiveBridgeError.OutOfMemory;
        let mid = OwnedStr.fromSlice(_.alloc, cfg.initial_message_id) catch return ImLiveBridgeError.OutOfMemory;
        let buf = OwnedStr.init(_.alloc);

        _.streams.appendAssumeCapacity(StreamSessionState {
            stream_id: move sid, platform: cfg.platform, chat_id: move cid,
            target_url: move url, headers_json: move hdr, message_id: move mid,
            buffer: move buf, min_patch_interval_ms: eff_interval,
            min_delta_bytes: cfg.min_delta_bytes, last_flush_ms: now_ms,
            has_flushed_once: false, pending_chunks: 0, pending_bytes: 0,
            patch_seq: 0, total_chunks: 0, coalesced_chunks: 0, finalized: false,
        });
        _.streams_started += 1;
    }

    /// Appends an LLM token delta to an active stream. Coalesces rapid chunks in memory and
    /// only dispatches an outbound card patch once `min_patch_interval_ms` has elapsed (or on
    /// the very first chunk if `min_delta_bytes` is met).
    pub fn pushStreamChunk(*_, stream_id: string, delta_text: string, now_ms: i64): StreamUpdateResult!ImLiveBridgeError {
        const s_idx = _.findStreamIndex(stream_id) orelse return ImLiveBridgeError.StreamNotFound;
        if (_.streams.items[s_idx].finalized) return ImLiveBridgeError.StreamAlreadyFinalized;

        const next_len = _.streams.items[s_idx].buffer.length() + delta_text.len;
        if (next_len > _.config.max_stream_buffer_bytes) return ImLiveBridgeError.StreamBufferExceeded;

        if (delta_text.len > 0) {
            _.streams.items[s_idx].buffer.appendSlice(delta_text) catch return ImLiveBridgeError.OutOfMemory;
        }
        _.streams.items[s_idx].pending_chunks += 1;
        _.streams.items[s_idx].pending_bytes += delta_text.len;
        _.streams.items[s_idx].total_chunks += 1;
        _.stream_chunks_ingested += 1;

        const st = _.streams.items[s_idx];
        const elapsed = saturatingSubI64(now_ms, st.last_flush_ms);
        const interval_ready = (!st.has_flushed_once) || (elapsed >= st.min_patch_interval_ms);
        const bytes_ready = st.pending_bytes >= st.min_delta_bytes;

        if (!interval_ready || !bytes_ready) {
            const next_ms = if (st.has_flushed_once) saturatingAddI64(st.last_flush_ms, st.min_patch_interval_ms) else now_ms;
            return StreamUpdateResult {
                outcome: .Buffered,
                patch_seq: st.patch_seq,
                buffered_chunks: st.pending_chunks,
                accumulated_bytes: st.buffer.length(),
                next_eligible_flush_ms: next_ms,
                last_status_code: 0,
                coalesced_total: st.coalesced_chunks,
            };
        }

        return try _.dispatchStreamPatch(s_idx, false, now_ms);
    }

    /// Forces a flush of any pending buffered chunks on `stream_id` if dirty.
    pub fn flushStream(*_, stream_id: string, now_ms: i64): StreamUpdateResult!ImLiveBridgeError {
        const s_idx = _.findStreamIndex(stream_id) orelse return ImLiveBridgeError.StreamNotFound;
        if (_.streams.items[s_idx].finalized) return ImLiveBridgeError.StreamAlreadyFinalized;
        const st = _.streams.items[s_idx];
        if (st.pending_chunks == 0) {
            return StreamUpdateResult {
                outcome: .Buffered, patch_seq: st.patch_seq, buffered_chunks: 0,
                accumulated_bytes: st.buffer.length(),
                next_eligible_flush_ms: saturatingAddI64(st.last_flush_ms, st.min_patch_interval_ms),
                last_status_code: 0, coalesced_total: st.coalesced_chunks,
            };
        }
        return try _.dispatchStreamPatch(s_idx, false, now_ms);
    }

    /// Finalizes a streaming session: appends optional `final_delta`, bypasses interval
    /// throttling to guarantee final token delivery (`"done":true`), and removes the session.
    pub fn finishStream(*_, stream_id: string, final_delta: string, now_ms: i64): StreamUpdateResult!ImLiveBridgeError {
        const s_idx = _.findStreamIndex(stream_id) orelse return ImLiveBridgeError.StreamNotFound;
        if (_.streams.items[s_idx].finalized) return ImLiveBridgeError.StreamAlreadyFinalized;
        if (final_delta.len > 0) {
            const next_len = _.streams.items[s_idx].buffer.length() + final_delta.len;
            if (next_len > _.config.max_stream_buffer_bytes) return ImLiveBridgeError.StreamBufferExceeded;
            _.streams.items[s_idx].buffer.appendSlice(final_delta) catch return ImLiveBridgeError.OutOfMemory;
            _.streams.items[s_idx].pending_chunks += 1;
            _.streams.items[s_idx].pending_bytes += final_delta.len;
            _.streams.items[s_idx].total_chunks += 1;
            _.stream_chunks_ingested += 1;
        }

        const res = try _.dispatchStreamPatch(s_idx, true, now_ms);
        _.streams.items[s_idx].finalized = true;
        if (removed := _.streams.orderedRemove(s_idx)) {
            let sess = removed;
            sess.deinit();
        }
        _.streams_completed += 1;
        return res;
    }

    /// Aborts and frees an active stream without sending a final patch.
    pub fn abortStream(*_, stream_id: string): bool {
        const s_idx = _.findStreamIndex(stream_id) orelse return false;
        if (removed := _.streams.orderedRemove(s_idx)) {
            let sess = removed;
            sess.deinit();
            return true;
        }
        return false;
    }

    pub fn activeStreamCount(): usize { return _.streams.items.len; }

    // ------------------------------------------------------------------------
    // Metrics & Delivery Audit Log Inspection
    // ------------------------------------------------------------------------

    pub fn stats(): ImLiveBridgeStats {
        return ImLiveBridgeStats {
            inbound_accepted: _.inbound_accepted,
            inbound_duplicates_dropped: _.inbound_duplicates_dropped,
            inbound_rejected: _.inbound_rejected,
            dedup_cache_size: _.dedup_entries.items.len,
            dedup_evictions: _.dedup_evictions,
            idempotency_cache_size: _.idempotency_entries.items.len,
            outbound_dispatched: _.outbound_dispatched,
            outbound_delivered: _.outbound_delivered,
            outbound_deduplicated: _.outbound_deduplicated,
            outbound_retries: _.outbound_retries,
            outbound_rate_limited: _.outbound_rate_limited,
            outbound_dead_lettered: _.outbound_dead_lettered,
            outbound_permanent_failures: _.outbound_permanent_failures,
            retry_queue_depth: _.retry_queue.items.len,
            dead_letter_count: _.dead_letters.items.len,
            dlq_replayed: _.dlq_replayed,
            streams_started: _.streams_started,
            streams_active: _.streams.items.len,
            streams_completed: _.streams_completed,
            stream_chunks_ingested: _.stream_chunks_ingested,
            stream_patches_sent: _.stream_patches_sent,
            stream_chunks_coalesced: _.stream_chunks_coalesced,
            audit_log_entries: _.audit_log.items.len,
        };
    }

    pub fn auditLogCount(): usize { return _.audit_log.items.len; }

    pub fn getAuditEntry(idx: usize): ImDeliveryAuditView? {
        if (idx >= _.audit_log.items.len) return null;
        return _.audit_log.items[idx].toView();
    }

    /// Serializes bridge telemetry & stream coalescing metrics to RFC 8259 JSON.
    pub fn statsJson(alloc: std.mem.Allocator): OwnedStr!ImLiveBridgeError {
        const st = _.stats();
        let out = OwnedStr.init(alloc);
        try lbAppend(&out, "{");
        try lbAppendJsonU64(&out, "\"inbound_accepted\":", st.inbound_accepted);
        try lbAppendJsonU64(&out, ",\"inbound_duplicates_dropped\":", st.inbound_duplicates_dropped);
        try lbAppendJsonU64(&out, ",\"dedup_cache_size\":", st.dedup_cache_size as u64);
        try lbAppendJsonU64(&out, ",\"outbound_dispatched\":", st.outbound_dispatched);
        try lbAppendJsonU64(&out, ",\"outbound_delivered\":", st.outbound_delivered);
        try lbAppendJsonU64(&out, ",\"outbound_deduplicated\":", st.outbound_deduplicated);
        try lbAppendJsonU64(&out, ",\"outbound_retries\":", st.outbound_retries);
        try lbAppendJsonU64(&out, ",\"outbound_rate_limited\":", st.outbound_rate_limited);
        try lbAppendJsonU64(&out, ",\"outbound_dead_lettered\":", st.outbound_dead_lettered);
        try lbAppendJsonU64(&out, ",\"retry_queue_depth\":", st.retry_queue_depth as u64);
        try lbAppendJsonU64(&out, ",\"dead_letter_count\":", st.dead_letter_count as u64);
        try lbAppendJsonU64(&out, ",\"streams_started\":", st.streams_started);
        try lbAppendJsonU64(&out, ",\"streams_active\":", st.streams_active as u64);
        try lbAppendJsonU64(&out, ",\"streams_completed\":", st.streams_completed);
        try lbAppendJsonU64(&out, ",\"stream_chunks_ingested\":", st.stream_chunks_ingested);
        try lbAppendJsonU64(&out, ",\"stream_patches_sent\":", st.stream_patches_sent);
        try lbAppendJsonU64(&out, ",\"stream_chunks_coalesced\":", st.stream_chunks_coalesced);
        try lbAppendJsonU64(&out, ",\"audit_log_entries\":", st.audit_log_entries as u64);
        try lbAppend(&out, "}");
        return out;
    }

    // ------------------------------------------------------------------------
    // Internal Dispatch, Stream Patching, Cache & Audit Helpers
    // ------------------------------------------------------------------------

    fn dispatchStreamPatch(*_, s_idx: usize, is_final: bool, now_ms: i64): StreamUpdateResult!ImLiveBridgeError {
        const next_seq = _.streams.items[s_idx].patch_seq + 1;
        let idem_key = try buildStreamIdempotencyKey(_.alloc, _.streams.items[s_idx].stream_id.asSlice(), next_seq, is_final);
        let body = try buildStreamPatchJson(_.alloc, _.streams.items[s_idx].stream_id.asSlice(), next_seq, is_final, _.streams.items[s_idx].buffer.asSlice());

        const has_msg_id = _.streams.items[s_idx].message_id.length() > 0;
        const req = ImOutboundRequest {
            platform: _.streams.items[s_idx].platform,
            target_url: _.streams.items[s_idx].target_url.asSlice(),
            headers_json: _.streams.items[s_idx].headers_json.asSlice(),
            body_json: body.asSlice(),
            idempotency_key: idem_key.asSlice(),
            chat_id: _.streams.items[s_idx].chat_id.asSlice(),
            is_card_patch: has_msg_id,
            message_id: _.streams.items[s_idx].message_id.asSlice(),
        };

        let d_res = try _.dispatchOutbound(req, now_ms);
        defer d_res.deinit();

        const status_code = d_res.last_status_code;
        if (d_res.status == .RateLimited) {
            const st = _.streams.items[s_idx];
            return StreamUpdateResult {
                outcome: .RateLimitDeferred, patch_seq: st.patch_seq,
                buffered_chunks: st.pending_chunks, accumulated_bytes: st.buffer.length(),
                next_eligible_flush_ms: saturatingAddI64(now_ms, if (d_res.retry_after_ms > 0) d_res.retry_after_ms else st.min_patch_interval_ms),
                last_status_code: status_code, coalesced_total: st.coalesced_chunks,
            };
        }

        if (!d_res.isSuccess()) {
            const st = _.streams.items[s_idx];
            return StreamUpdateResult {
                outcome: .DeliveryFailed, patch_seq: st.patch_seq,
                buffered_chunks: st.pending_chunks, accumulated_bytes: st.buffer.length(),
                next_eligible_flush_ms: saturatingAddI64(now_ms, st.min_patch_interval_ms),
                last_status_code: status_code, coalesced_total: st.coalesced_chunks,
            };
        }

        // Capture server-assigned message_id on initial card creation so subsequent patches update in-place.
        if (!has_msg_id && d_res.assigned_message_id.length() > 0) {
            _.streams.items[s_idx].message_id.clearRetainingCapacity();
            _.streams.items[s_idx].message_id.appendSlice(d_res.assigned_message_id.asSlice()) catch return ImLiveBridgeError.OutOfMemory;
        }

        const coalesced_now: u64 = if (_.streams.items[s_idx].pending_chunks > 1) ((_.streams.items[s_idx].pending_chunks - 1) as u64) else 0;
        _.streams.items[s_idx].patch_seq = next_seq;
        _.streams.items[s_idx].coalesced_chunks += coalesced_now;
        _.streams.items[s_idx].pending_chunks = 0;
        _.streams.items[s_idx].pending_bytes = 0;
        _.streams.items[s_idx].last_flush_ms = now_ms;
        _.streams.items[s_idx].has_flushed_once = true;
        _.stream_patches_sent += 1;
        _.stream_chunks_coalesced += coalesced_now;

        const st = _.streams.items[s_idx];
        return StreamUpdateResult {
            outcome: if (is_final) .Finalized else .Flushed,
            patch_seq: st.patch_seq,
            buffered_chunks: 0,
            accumulated_bytes: st.buffer.length(),
            next_eligible_flush_ms: saturatingAddI64(now_ms, st.min_patch_interval_ms),
            last_status_code: status_code,
            coalesced_total: st.coalesced_chunks,
        };
    }

    fn pruneExpiredDedup(*_, now_ms: i64) {
        let i: usize = 0;
        while (i < _.dedup_entries.items.len) {
            if (saturatingSubI64(now_ms, _.dedup_entries.items[i].seen_at_ms) >= _.config.dedup_ttl_ms) {
                if (removed := _.dedup_entries.orderedRemove(i)) {
                    let item = removed;
                    item.deinit();
                }
            } else { i += 1; }
        }
    }

    fn findDedupIndex(platform: ImPlatform, event_id: string): usize? {
        let i: usize = 0;
        while (i < _.dedup_entries.items.len) : (i += 1) {
            const e = _.dedup_entries.items[i];
            if (e.platform == platform && std.mem.eql(u8, e.event_id.asSlice(), event_id)) return i;
        }
        return null;
    }

    fn pickLruDedupIndex(): usize? {
        if (_.dedup_entries.items.len == 0) return null;
        let best_idx: usize = 0;
        let best_seq: u64 = _.dedup_entries.items[0].lru_seq;
        let i: usize = 1;
        while (i < _.dedup_entries.items.len) : (i += 1) {
            if (_.dedup_entries.items[i].lru_seq < best_seq) {
                best_seq = _.dedup_entries.items[i].lru_seq;
                best_idx = i;
            }
        }
        return best_idx;
    }

    fn findIdempotencyIndex(key: string): usize? {
        let i: usize = 0;
        while (i < _.idempotency_entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.idempotency_entries.items[i].idempotency_key.asSlice(), key)) return i;
        }
        return null;
    }

    fn recordIdempotency(*_, key: string, delivery_id: u64, status_code: u16, msg_id: string, now_ms: i64): void!ImLiveBridgeError {
        while (_.idempotency_entries.items.len >= _.config.idempotency_max_entries) {
            if (removed := _.idempotency_entries.orderedRemove(0)) {
                let old = removed;
                old.deinit();
            }
        }
        _.idempotency_entries.ensureUnusedCapacity(1) catch return ImLiveBridgeError.OutOfMemory;
        let k = OwnedStr.fromSlice(_.alloc, key) catch return ImLiveBridgeError.OutOfMemory;
        let m = OwnedStr.fromSlice(_.alloc, msg_id) catch return ImLiveBridgeError.OutOfMemory;
        _.next_lru_seq += 1;
        _.idempotency_entries.appendAssumeCapacity(IdempotencyEntry {
            idempotency_key: move k, delivery_id: delivery_id, status_code: status_code,
            assigned_message_id: move m, recorded_at_ms: now_ms, lru_seq: _.next_lru_seq,
        });
    }

    fn enqueueRetryRecord(*_, delivery_id: u64, req: ImOutboundRequest, attempts: u32, next_retry_at_ms: i64, status_code: u16, err_text: string): void!ImLiveBridgeError {
        if (_.retry_queue.items.len >= _.config.max_retry_queue) return ImLiveBridgeError.DeliveryQueueFull;
        _.retry_queue.ensureUnusedCapacity(1) catch return ImLiveBridgeError.OutOfMemory;
        let rec = try cloneDeliveryRecord(_.alloc, delivery_id, req, attempts, _.config.max_retries, next_retry_at_ms, status_code, err_text);
        _.retry_queue.appendAssumeCapacity(move rec);
    }

    fn pushDeadLetterRecord(*_, delivery_id: u64, req: ImOutboundRequest, attempts: u32, status_code: u16, err_text: string): void!ImLiveBridgeError {
        while (_.dead_letters.items.len >= _.config.max_dead_letters) {
            if (removed := _.dead_letters.orderedRemove(0)) {
                let old = removed;
                old.deinit();
            }
        }
        _.dead_letters.ensureUnusedCapacity(1) catch return ImLiveBridgeError.OutOfMemory;
        let rec = try cloneDeliveryRecord(_.alloc, delivery_id, req, attempts, _.config.max_retries, 0, status_code, err_text);
        _.dead_letters.appendAssumeCapacity(move rec);
        _.outbound_dead_lettered += 1;
    }

    fn appendAudit(
        *_,
        delivery_id: u64,
        platform: ImPlatform,
        chat_id: string,
        idem_key: string,
        is_card_patch: bool,
        status: OutboundDispatchStatus,
        status_code: u16,
        attempts: u32,
        timestamp_ms: i64,
        backoff_ms: i64,
        note: string,
    ): void!ImLiveBridgeError {
        if (_.config.max_audit_entries == 0) return;
        while (_.audit_log.items.len >= _.config.max_audit_entries) {
            if (removed := _.audit_log.orderedRemove(0)) {
                let old = removed;
                old.deinit();
            }
        }
        _.audit_log.ensureUnusedCapacity(1) catch return ImLiveBridgeError.OutOfMemory;
        let cid = OwnedStr.fromSlice(_.alloc, chat_id) catch return ImLiveBridgeError.OutOfMemory;
        let ik = OwnedStr.fromSlice(_.alloc, idem_key) catch return ImLiveBridgeError.OutOfMemory;
        let nt = OwnedStr.fromSlice(_.alloc, note) catch return ImLiveBridgeError.OutOfMemory;
        _.audit_log.appendAssumeCapacity(DeliveryAuditRecord {
            delivery_id: delivery_id, platform: platform, chat_id: move cid,
            idempotency_key: move ik, is_card_patch: is_card_patch, status: status,
            status_code: status_code, attempts: attempts, timestamp_ms: timestamp_ms,
            backoff_ms: backoff_ms, note: move nt,
        });
    }

    fn findDeadLetterIndex(delivery_id: u64): usize? {
        let i: usize = 0;
        while (i < _.dead_letters.items.len) : (i += 1) {
            if (_.dead_letters.items[i].delivery_id == delivery_id) return i;
        }
        return null;
    }

    fn findStreamIndex(stream_id: string): usize? {
        let i: usize = 0;
        while (i < _.streams.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.streams.items[i].stream_id.asSlice(), stream_id)) return i;
        }
        return null;
    }
}

// ============================================================================
// 6. Pure Helpers (Backoff, Session Hashing, Stream JSON & Cloning)
// ============================================================================

fn cloneDeliveryRecord(
    alloc: std.mem.Allocator,
    delivery_id: u64,
    req: ImOutboundRequest,
    attempts: u32,
    max_retries: u32,
    next_retry_at_ms: i64,
    status_code: u16,
    err_text: string,
): OwnedDeliveryRecord!ImLiveBridgeError {
    let url = OwnedStr.fromSlice(alloc, req.target_url) catch return ImLiveBridgeError.OutOfMemory;
    let hdr = OwnedStr.fromSlice(alloc, req.headers_json) catch return ImLiveBridgeError.OutOfMemory;
    let body = OwnedStr.fromSlice(alloc, req.body_json) catch return ImLiveBridgeError.OutOfMemory;
    let idem = OwnedStr.fromSlice(alloc, req.idempotency_key) catch return ImLiveBridgeError.OutOfMemory;
    let cid = OwnedStr.fromSlice(alloc, req.chat_id) catch return ImLiveBridgeError.OutOfMemory;
    let mid = OwnedStr.fromSlice(alloc, req.message_id) catch return ImLiveBridgeError.OutOfMemory;
    let e_len = if (err_text.len > 256) 256 else err_text.len;
    let err_s = OwnedStr.fromSlice(alloc, err_text[0..e_len]) catch return ImLiveBridgeError.OutOfMemory;
    return OwnedDeliveryRecord {
        delivery_id: delivery_id, platform: req.platform,
        target_url: move url, headers_json: move hdr, body_json: move body,
        idempotency_key: move idem, chat_id: move cid, is_card_patch: req.is_card_patch,
        message_id: move mid, attempts: attempts, max_retries: max_retries,
        next_retry_at_ms: next_retry_at_ms, last_status_code: status_code, last_error: move err_s,
    };
}

fn makeEmptyDispatchResult(
    alloc: std.mem.Allocator,
    status: OutboundDispatchStatus,
    delivery_id: u64,
    attempts: u32,
    status_code: u16,
    retry_after_ms: i64,
    total_backoff_ms: i64,
): OutboundDispatchResult {
    let b = OwnedStr.init(alloc);
    let m = OwnedStr.init(alloc);
    return OutboundDispatchResult {
        released: false, status: status, delivery_id: delivery_id,
        attempts: attempts, last_status_code: status_code,
        retry_after_ms: retry_after_ms, total_backoff_ms: total_backoff_ms,
        response_body: move b, assigned_message_id: move m,
    };
}

fn buildStreamIdempotencyKey(alloc: std.mem.Allocator, stream_id: string, seq: u32, is_final: bool): OwnedStr!ImLiveBridgeError {
    let out = OwnedStr.init(alloc);
    try lbAppend(&out, "stream:");
    try lbAppend(&out, stream_id);
    try lbAppend(&out, if (is_final) ":final:" else ":patch:");
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{seq}) catch return ImLiveBridgeError.OutOfMemory;
    try lbAppend(&out, s);
    return out;
}

fn buildStreamPatchJson(alloc: std.mem.Allocator, stream_id: string, seq: u32, is_final: bool, text: string): OwnedStr!ImLiveBridgeError {
    let out = OwnedStr.init(alloc);
    try lbAppend(&out, "{");
    try lbAppendJsonStr(&out, "\"stream_id\":", stream_id);
    try lbAppendJsonU64(&out, ",\"seq\":", seq as u64);
    try lbAppend(&out, if (is_final) ",\"done\":true" else ",\"done\":false");
    try lbAppendJsonStr(&out, ",\"text\":", text);
    try lbAppend(&out, "}");
    return out;
}

pub fn computeExpBackoffMs(base_ms: i64, max_ms: i64, attempt: u32): i64 {
    let shift: u6 = 0;
    if (attempt > 1) {
        const exp = attempt - 1;
        shift = if (exp > 20) 20 else (exp as u6);
    }
    const raw = base_ms *| ((1 as i64) << shift);
    return if (raw > max_ms || raw < base_ms) max_ms else raw;
}

pub fn computeSessionHash(platform: ImPlatform, chat_id: string, thread_id: string): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    h ^= platform.toU8() as u64;
    h *%= FNV_PRIME;
    h = fnv1aUpdate(h, chat_id);
    h ^= 0x1F;
    h *%= FNV_PRIME;
    h = fnv1aUpdate(h, thread_id);
    return h;
}

fn fnv1aUpdate(seed: u64, bytes: []const u8): u64 {
    let h = seed;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        h ^= bytes[i] as u64;
        h *%= FNV_PRIME;
    }
    return h;
}

fn saturatingAddI64(a: i64, b: i64): i64 {
    if (b > 0 && a > std.math.maxInt(i64) - b) return std.math.maxInt(i64);
    if (b < 0 && a < std.math.minInt(i64) - b) return std.math.minInt(i64);
    return a + b;
}

fn saturatingSubI64(a: i64, b: i64): i64 {
    if (b < 0 && a > std.math.maxInt(i64) + b) return std.math.maxInt(i64);
    if (b > 0 && a < std.math.minInt(i64) + b) return std.math.minInt(i64);
    return a - b;
}

fn lbAppend(out: *OwnedStr, s: []const u8): void!ImLiveBridgeError {
    out.appendSlice(s) catch return ImLiveBridgeError.OutOfMemory;
}

fn lbAppendJsonStr(out: *OwnedStr, prefix: []const u8, val: []const u8): void!ImLiveBridgeError {
    const hex = "0123456789abcdef";
    try lbAppend(out, prefix);
    out.appendByte('"') catch return ImLiveBridgeError.OutOfMemory;
    let i: usize = 0;
    while (i < val.len) : (i += 1) {
        const c = val[i];
        if (c == '"') try lbAppend(out, "\\\"");
        else if (c == '\\') try lbAppend(out, "\\\\");
        else if (c == '\n') try lbAppend(out, "\\n");
        else if (c == '\r') try lbAppend(out, "\\r");
        else if (c == '\t') try lbAppend(out, "\\t");
        else if (c < 0x20 || c == 0x7F) {
            let esc: [6]u8 = ['\\', 'u', '0', '0', hex[(c >> 4) & 0x0F], hex[c & 0x0F]];
            try lbAppend(out, esc[0..6]);
        } else out.appendByte(c) catch return ImLiveBridgeError.OutOfMemory;
    }
    out.appendByte('"') catch return ImLiveBridgeError.OutOfMemory;
}

fn lbAppendJsonU64(out: *OwnedStr, prefix: []const u8, val: u64): void!ImLiveBridgeError {
    try lbAppend(out, prefix);
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return ImLiveBridgeError.OutOfMemory;
    try lbAppend(out, s);
}
