// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error WebhookError { OutOfMemory, InvalidUrl, InsecureScheme, CredentialsInUrl, SsrfBlocked, InvalidSecret, InvalidSignatureHeader, TimestampOutOfWindow, SignatureMismatch, EmptyTenantId, EmptyEndpointId, EmptyEventType, DuplicateEndpoint, EndpointNotFound, DeliveryNotFound, DeliveryNotInFlight, InvalidConfig, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch }

export enum EndpointStatus {
    Active,
    Disabled,
    CircuitOpen
}

export enum DeliveryStatus {
    Pending,
    InFlight,
    Succeeded,
    DeadLettered
}

export class UrlValidationOptions {
    allow_insecure_http_for_test: bool,
}

export class ParsedWebhookUrl {
    is_https: bool,
    is_ipv6: bool,
    host_start: usize,
    host_end: usize,
    port: u16,
    path_start: usize,
    fn hostSlice(url: &[]u8): &[]u8;
}

export class RetryPolicy {
    max_attempts: u32,
    base_delay_ms: u64,
    max_delay_ms: u64,
    jitter_bps: u32,
    circuit_breaker_threshold: u32,
    fn validate(): !void;
    fn computeBackoffMs(attempt: u32, delivery_id: u64, endpoint_id: &[]u8): u64;
}

export class WebhookSinkHubConfig {
    allow_insecure_http_for_test: bool,
    default_retry_policy: RetryPolicy,
    zstd_level: i32,
    max_archive_bytes: usize,
}

export class EndpointConfig {
    endpoint_id: &[]u8,
    tenant_id: &[]u8,
    url: &[]u8,
    secret: &[]u8,
    event_filters: &[]&[]u8,
    retry_policy: RetryPolicy?,
}

export class ClaimedDelivery {
    delivery_id: u64,
    tenant_id: []u8,
    endpoint_id: []u8,
    url: []u8,
    event_type: []u8,
    payload: []u8,
    signature_header: []u8,
    attempt: u32,
    max_attempts: u32,
    scheduled_at_ms: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ClaimedDeliveryBatch {
    alloc: std.mem.Allocator,
    items: std.ArrayListUnmanaged(ClaimedDelivery),
    fn init(alloc: std.mem.Allocator): ClaimedDeliveryBatch;
    fn __cp_deinit(_: &mut ClaimedDeliveryBatch);
    fn deinit(_: auto);
    fn len(): usize;
}

export class DeliveryFailureResult {
    delivery_id: u64,
    moved_to_dead_letter: bool,
    dead_letter_id: u64,
    next_retry_at_ms: u64,
    backoff_delay_ms: u64,
    attempts_used: u32,
    endpoint_status: EndpointStatus,
    consecutive_failures: u32,
}

export class EndpointSnapshot {
    status: EndpointStatus,
    consecutive_failures: u32,
    total_enqueued: u64,
    total_succeeded: u64,
    total_failed: u64,
    total_dead_lettered: u64,
    circuit_opened_count: u64,
    retry_policy: RetryPolicy,
}

export class TenantWebhookStats {
    endpoint_count: usize,
    active_endpoint_count: usize,
    disabled_endpoint_count: usize,
    circuit_open_endpoint_count: usize,
    pending_deliveries: usize,
    in_flight_deliveries: usize,
    dead_letter_count: usize,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    endpoint_count: u16,
    dead_letter_count: u16,
    raw_fnv1a64: u64,
    compressed_fnv1a64: u64,
    fn compressionRatioBps(): u32;
    fn spaceSavingsBps(): u32;
}

export class RestoreReport {
    endpoints_restored: usize,
    dead_letters_restored: usize,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio_bps: u32,
}

export fn fnv1a64Update(seed: u64, data: &[]u8): u64;
export fn fnv1a64(data: &[]u8): u64;
export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn freeSlice(alloc: std.mem.Allocator, s: []u8);
export fn toLowerAscii(c: u8): u8;
export fn eqlIgnoreCaseAscii(a: &[]u8, b: &[]u8): bool;
export fn endsWithIgnoreCaseAscii(haystack: &[]u8, suffix: &[]u8): bool;
export fn formatU64Decimal(buf: &mut [24]u8, value: u64): &[]u8;
export fn parseU64Decimal(s: &[]u8): u64?;
export fn constantTimeEql64(a: &[64]u8, b: &[64]u8): bool;
export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeU16(_: auto, v: u16): !void;
    fn writeU32(_: auto, v: u32): !void;
    fn writeU64(_: auto, v: u64): !void;
    fn writeSlice(_: auto, s: &[]u8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinReader;
    fn readU8(_: auto): !u8;
    fn readU16(_: auto): !u16;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readSlice(_: auto): !&[]u8;
}

export fn parseStrictIpv4(host: &[]u8): [4]u8?;
export fn isBlockedIpv4(ip: [4]u8): bool;
export fn looksLikeObfuscatedNumericIp(host: &[]u8): bool;
export fn parseHexGroup(s: &[]u8): u16?;
export fn parseIpv6Literal(raw_inner: &[]u8): [16]u8?;
export fn isBlockedIpv6(ip: [16]u8): bool;
export fn isValidDomainHost(host: &[]u8): bool;
export fn validateWebhookUrl(url: &[]u8, opts: UrlValidationOptions): !ParsedWebhookUrl;
export fn computeWebhookMacHex(secret: &[]u8, timestamp_sec: u64, payload: &[]u8): ![64]u8;
export fn signWebhookPayload(alloc: std.mem.Allocator, secret: &[]u8, timestamp_sec: u64, payload: &[]u8): ![]u8;
export fn verifyWebhookSignature(secret: &[]u8, payload: &[]u8, signature_header: &[]u8, now_sec: u64, max_skew_sec: u64): !void;
export fn matchEventPattern(pattern: &[]u8, event_type: &[]u8): bool;
export class EndpointRecord {
    endpoint_id: []u8,
    tenant_id: []u8,
    url: []u8,
    secret: []u8,
    event_filters: std.ArrayListUnmanaged([]u8),
    retry_policy: RetryPolicy,
    status: EndpointStatus,
    consecutive_failures: u32,
    total_enqueued: u64,
    total_succeeded: u64,
    total_failed: u64,
    total_dead_lettered: u64,
    circuit_opened_count: u64,
    fn init(alloc: std.mem.Allocator, endpoint_id: &[]u8, tenant_id: &[]u8, url: &[]u8, secret: &[]u8, filters: &[]&[]u8, policy: RetryPolicy): !EndpointRecord;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn matchesEvent(event_type: &[]u8): bool;
    fn snapshot(): EndpointSnapshot;
}

export class DeliveryRecord {
    delivery_id: u64,
    tenant_id: []u8,
    endpoint_id: []u8,
    event_type: []u8,
    payload: []u8,
    status: DeliveryStatus,
    attempts: u32,
    next_attempt_at_ms: u64,
    created_at_ms: u64,
    last_http_status: u16,
    last_error: []u8,
    fn init(alloc: std.mem.Allocator, delivery_id: u64, tenant_id: &[]u8, endpoint_id: &[]u8, event_type: &[]u8, payload: &[]u8, now_ms: u64): !DeliveryRecord;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setLastError(_: auto, alloc: std.mem.Allocator, err_msg: &[]u8): !void;
}

export class DeadLetterRecord {
    dead_letter_id: u64,
    original_delivery_id: u64,
    tenant_id: []u8,
    endpoint_id: []u8,
    event_type: []u8,
    payload: []u8,
    attempts: u32,
    last_http_status: u16,
    last_error: []u8,
    failed_at_ms: u64,
    fn init(alloc: std.mem.Allocator, dead_letter_id: u64, original_delivery_id: u64, tenant_id: &[]u8, endpoint_id: &[]u8, event_type: &[]u8, payload: &[]u8, attempts: u32, last_http_status: u16, last_error: &[]u8, failed_at_ms: u64): !DeadLetterRecord;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class WebhookSinkHub {
    alloc: std.mem.Allocator,
    allow_insecure_http_for_test: bool,
    default_retry_policy: RetryPolicy,
    zstd_level: i32,
    max_archive_bytes: usize,
    next_delivery_id: u64,
    next_dead_letter_id: u64,
    endpoints: std.ArrayListUnmanaged(EndpointRecord),
    deliveries: std.ArrayListUnmanaged(DeliveryRecord),
    dead_letters: std.ArrayListUnmanaged(DeadLetterRecord),
    fn init(alloc: std.mem.Allocator): WebhookSinkHub;
    fn initWithConfig(alloc: std.mem.Allocator, cfg: WebhookSinkHubConfig): !WebhookSinkHub;
    fn __cp_deinit(_: &mut WebhookSinkHub);
    fn deinit(_: auto);
    fn findEndpointIndex(tenant_id: &[]u8, endpoint_id: &[]u8): usize?;
    fn findDeliveryIndex(delivery_id: u64): usize?;
    fn registerEndpoint(_: auto, cfg: EndpointConfig): !void;
    fn unregisterEndpoint(_: auto, tenant_id: &[]u8, endpoint_id: &[]u8): !void;
    fn setEndpointStatus(_: auto, tenant_id: &[]u8, endpoint_id: &[]u8, status: EndpointStatus): !void;
    fn resetCircuitBreaker(_: auto, tenant_id: &[]u8, endpoint_id: &[]u8): !void;
    fn getEndpointSnapshot(tenant_id: &[]u8, endpoint_id: &[]u8): !EndpointSnapshot;
    fn endpointCount(): usize;
    fn getTenantStats(tenant_id: &[]u8): TenantWebhookStats;
    fn enqueueEvent(_: auto, tenant_id: &[]u8, event_type: &[]u8, payload: &[]u8, now_ms: u64): !usize;
    fn claimDueDeliveries(_: auto, out_alloc: std.mem.Allocator, now_ms: u64, max_batch: usize): !ClaimedDeliveryBatch;
    fn recordDeliverySuccess(_: auto, delivery_id: u64, now_ms: u64): !void;
    fn recordDeliveryFailure(_: auto, delivery_id: u64, http_status: u16, err_msg: &[]u8, now_ms: u64): !DeliveryFailureResult;
    fn deadLetterCount(tenant_id: &[]u8): usize;
    fn totalDeadLetterCount(): usize;
    fn replayDeadLetters(_: auto, tenant_id: &[]u8, now_ms: u64, max_count: usize): !usize;
    fn exportTenantArchive(tenant_id: &[]u8, out_alloc: std.mem.Allocator): ![]u8;
    fn importTenantArchive(_: auto, archive: &[]u8): !RestoreReport;
}

