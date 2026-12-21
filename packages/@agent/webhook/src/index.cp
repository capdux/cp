// @agent/webhook — Pure-CP, zero-FFI multi-tenant outbound webhook delivery engine.
//
// Architecture:
//   1. Strict Outbound SSRF Firewall (`validateWebhookUrl` / `UrlValidationOptions`):
//      - Enforces HTTPS-only by default (optional `allow_insecure_http_for_test` flag).
//      - Rejects embedded URL credentials (`user:pass@host`), control/whitespace characters,
//        numeric-integer IP obfuscation, `localhost` / `*.localhost` / `*.local` / `*.internal`,
//        private/reserved IPv4 CIDRs (`0.0.0.0/8`, `10.0.0.0/8`, `100.64.0.0/10`, `127.0.0.0/8`,
//        `169.254.0.0/16` incl. cloud metadata `169.254.169.254`, `172.16.0.0/12`, `192.168.0.0/16`,
//        `224.0.0.0/4`), and private/link-local/loopback/IPv4-mapped IPv6 literals (`[::]`, `[::1]`,
//        `[fe80::/10]`, `[fc00::/7]`, `[ff00::/8]`, `[::ffff:127.0.0.1]`, etc.).
//   2. HMAC-SHA256 Replay-Resistant Signing & Constant-Time Verification:
//      - Uses `std.crypto.auth.hmac.sha2.HmacSha256` to produce `t=<epoch_sec>,v1=<hex_sig>`
//        where `v1 = hex(HMAC-SHA256(secret, "<epoch_sec>.<payload>"))`.
//      - `verifyWebhookSignature` enforces bounded timestamp skew (`max_skew_sec`) and
//        branchless constant-time comparison over the 64-byte hex digest.
//   3. Multi-Tenant Subscription Routing, Exponential Backoff & Circuit Breaker (`WebhookSinkHub`):
//      - Strictly isolates endpoints, pending/in-flight deliveries, and dead letters by `tenant_id`.
//      - Supports exact event matching and trailing-wildcard prefix routing (`"agent.*"`, `"*"`).
//      - `enqueueEvent` fans out to all matching `Active` endpoints; `claimDueDeliveries` claims
//        due deliveries and stamps fresh HMAC-SHA256 signatures; `recordDeliverySuccess` resets
//        consecutive failures; `recordDeliveryFailure` computes capped exponential backoff with
//        deterministic FNV-1a jitter, transitions exhausted deliveries to `DeadLetter`, and opens
//        the circuit breaker (`EndpointStatus.CircuitOpen`) once `circuit_breaker_threshold` hits.
//   4. RFC 8878 Zstd ("WHK1") Tenant Archive & Dead-Letter Replay:
//      - `exportTenantArchive` / `importTenantArchive` / `inspectArchiveHeader` wrap a 36-byte
//        `"WHK1"` dual FNV-1a self-verifying frame compressed via `cap:pack`, losslessly restoring
//        tenant endpoints and dead letters across hub instances with `replayDeadLetters`.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const WHK_MAGIC: []const u8 = "WHK1";
pub const WHK_VERSION: u8 = 1;
pub const WHK_HEADER_SIZE: usize = 36;
pub const WHK_FLAG_ZSTD: u8 = 1;

pub const BPS_SCALE: u32 = 10000;
pub const DEFAULT_MAX_ATTEMPTS: u32 = 5;
pub const DEFAULT_BASE_DELAY_MS: u64 = 1_000;
pub const DEFAULT_MAX_DELAY_MS: u64 = 60_000;
pub const DEFAULT_JITTER_BPS: u32 = 2000;
pub const DEFAULT_CIRCUIT_BREAKER_THRESHOLD: u32 = 5;
pub const DEFAULT_SIGNATURE_MAX_SKEW_SEC: u64 = 300;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;
const HEX_LOWER: []const u8 = "0123456789abcdef";

pub err WebhookError {
    OutOfMemory,
    InvalidUrl,
    InsecureScheme,
    CredentialsInUrl,
    SsrfBlocked,
    InvalidSecret,
    InvalidSignatureHeader,
    TimestampOutOfWindow,
    SignatureMismatch,
    EmptyTenantId,
    EmptyEndpointId,
    EmptyEventType,
    DuplicateEndpoint,
    EndpointNotFound,
    DeliveryNotFound,
    DeliveryNotInFlight,
    InvalidConfig,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
}

// ============================================================================
// 1. Public Enums, Configuration & Result Contracts
// ============================================================================

pub enum EndpointStatus {
    Active,
    Disabled,
    CircuitOpen,

    pub fn toU8(): u8 {
        return switch (_) {
            .Active => 0,
            .Disabled => 1,
            .CircuitOpen => 2,
        };
    }

    pub static fn fromU8(v: u8): EndpointStatus! {
        return switch (v) {
            0 => .Active,
            1 => .Disabled,
            2 => .CircuitOpen,
            else => WebhookError.InvalidArchive,
        };
    }

    pub fn toString(): []const u8 {
        return switch (_) {
            .Active => "active",
            .Disabled => "disabled",
            .CircuitOpen => "circuit_open",
        };
    }
}

pub enum DeliveryStatus {
    Pending,
    InFlight,
    Succeeded,
    DeadLettered,

    pub fn toU8(): u8 {
        return switch (_) {
            .Pending => 0,
            .InFlight => 1,
            .Succeeded => 2,
            .DeadLettered => 3,
        };
    }

    pub static fn fromU8(v: u8): DeliveryStatus! {
        return switch (v) {
            0 => .Pending,
            1 => .InFlight,
            2 => .Succeeded,
            3 => .DeadLettered,
            else => WebhookError.InvalidArchive,
        };
    }

    pub fn toString(): []const u8 {
        return switch (_) {
            .Pending => "pending",
            .InFlight => "in_flight",
            .Succeeded => "succeeded",
            .DeadLettered => "dead_lettered",
        };
    }
}

pub struct UrlValidationOptions {
    pub allow_insecure_http_for_test: bool = false,
}

pub struct ParsedWebhookUrl {
    pub is_https: bool,
    pub is_ipv6: bool,
    pub host_start: usize,
    pub host_end: usize,
    pub port: u16,
    pub path_start: usize,

    pub fn hostSlice(url: []const u8): []const u8 {
        return url[_.host_start.._.host_end];
    }
}

pub struct RetryPolicy {
    pub max_attempts: u32 = DEFAULT_MAX_ATTEMPTS,
    pub base_delay_ms: u64 = DEFAULT_BASE_DELAY_MS,
    pub max_delay_ms: u64 = DEFAULT_MAX_DELAY_MS,
    pub jitter_bps: u32 = DEFAULT_JITTER_BPS,
    pub circuit_breaker_threshold: u32 = DEFAULT_CIRCUIT_BREAKER_THRESHOLD,

    pub fn validate(): void! {
        if (_.max_attempts == 0) return WebhookError.InvalidConfig;
        if (_.base_delay_ms == 0) return WebhookError.InvalidConfig;
        if (_.max_delay_ms < _.base_delay_ms) return WebhookError.InvalidConfig;
        if (_.jitter_bps > 5000) return WebhookError.InvalidConfig;
        if (_.circuit_breaker_threshold == 0) return WebhookError.InvalidConfig;
    }

    // Exponential backoff: base_delay_ms * 2^(attempt - 1), capped at max_delay_ms,
    // plus deterministic FNV-1a jitter in [0, jitter_bps / 10000] of the base backoff.
    pub fn computeBackoffMs(attempt: u32, delivery_id: u64, endpoint_id: []const u8): u64 {
        const exp: u32 = if (attempt > 1) attempt - 1 else 0;
        let delay: u64 = _.base_delay_ms;
        let step: u32 = 0;
        while (step < exp) {
            if (delay >= _.max_delay_ms) {
                delay = _.max_delay_ms;
                break;
            }
            if (delay > (_.max_delay_ms / 2)) {
                delay = _.max_delay_ms;
                break;
            }
            delay = delay * 2;
            step += 1;
        }
        if (delay > _.max_delay_ms) {
            delay = _.max_delay_ms;
        }
        if (_.jitter_bps == 0) {
            return delay;
        }

        let h: u64 = FNV_OFFSET_BASIS;
        let id_bytes: [8]u8 = undefined;
        std.mem.writeInt(u64, &id_bytes, delivery_id, .little);
        h = fnv1a64Update(h, &id_bytes);
        let att_bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &att_bytes, attempt, .little);
        h = fnv1a64Update(h, &att_bytes);
        h = fnv1a64Update(h, endpoint_id);

        const jitter_span: u64 = (delay * (_.jitter_bps as u64)) / (BPS_SCALE as u64);
        if (jitter_span == 0) {
            return delay;
        }
        const jitter_offset: u64 = h % (jitter_span + 1);
        const total = delay +| jitter_offset;
        return if (total > _.max_delay_ms) _.max_delay_ms else total;
    }
}

pub struct WebhookSinkHubConfig {
    pub allow_insecure_http_for_test: bool = false,
    pub default_retry_policy: RetryPolicy = RetryPolicy {},
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,
}

pub struct EndpointConfig {
    pub endpoint_id: []const u8,
    pub tenant_id: []const u8,
    pub url: []const u8,
    pub secret: []const u8,
    pub event_filters: []const []const u8 = &.{},
    pub retry_policy: RetryPolicy? = null,
}

pub struct ClaimedDelivery {
    pub delivery_id: u64,
    pub tenant_id: []u8,
    pub endpoint_id: []u8,
    pub url: []u8,
    pub event_type: []u8,
    pub payload: []u8,
    pub signature_header: []u8,
    pub attempt: u32,
    pub max_attempts: u32,
    pub scheduled_at_ms: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.tenant_id);
        freeSlice(alloc, _.endpoint_id);
        freeSlice(alloc, _.url);
        freeSlice(alloc, _.event_type);
        freeSlice(alloc, _.payload);
        freeSlice(alloc, _.signature_header);
        _.tenant_id = &.{};
        _.endpoint_id = &.{};
        _.url = &.{};
        _.event_type = &.{};
        _.payload = &.{};
        _.signature_header = &.{};
    }
}

pub struct ClaimedDeliveryBatch {
    alloc: std.mem.Allocator,
    pub items: ManagedVec<ClaimedDelivery>,

    pub static fn init(alloc: std.mem.Allocator): ClaimedDeliveryBatch {
        return ClaimedDeliveryBatch {
            alloc: alloc,
            items: ManagedVec<ClaimedDelivery>.init(alloc),
        };
    }

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit(_.alloc);
            i += 1;
        }
        _.items.deinit();
    }

    pub fn len(): usize {
        return _.items.items.len;
    }
}

pub struct DeliveryFailureResult {
    pub delivery_id: u64,
    pub moved_to_dead_letter: bool,
    pub dead_letter_id: u64,
    pub next_retry_at_ms: u64,
    pub backoff_delay_ms: u64,
    pub attempts_used: u32,
    pub endpoint_status: EndpointStatus,
    pub consecutive_failures: u32,
}

pub struct EndpointSnapshot {
    pub status: EndpointStatus,
    pub consecutive_failures: u32,
    pub total_enqueued: u64,
    pub total_succeeded: u64,
    pub total_failed: u64,
    pub total_dead_lettered: u64,
    pub circuit_opened_count: u64,
    pub retry_policy: RetryPolicy,
}

pub struct TenantWebhookStats {
    pub endpoint_count: usize,
    pub active_endpoint_count: usize,
    pub disabled_endpoint_count: usize,
    pub circuit_open_endpoint_count: usize,
    pub pending_deliveries: usize,
    pub in_flight_deliveries: usize,
    pub dead_letter_count: usize,
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub endpoint_count: u16,
    pub dead_letter_count: u16,
    pub raw_fnv1a64: u64,
    pub compressed_fnv1a64: u64,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_size == 0) return BPS_SCALE;
        const num: u64 = (_.compressed_size as u64) * (BPS_SCALE as u64);
        const den: u64 = _.raw_size as u64;
        return (num / den) as u32;
    }

    pub fn spaceSavingsBps(): u32 {
        const ratio = _.compressionRatioBps();
        if (ratio >= BPS_SCALE) return 0;
        return BPS_SCALE - ratio;
    }
}

pub struct RestoreReport {
    pub endpoints_restored: usize,
    pub dead_letters_restored: usize,
    pub raw_size: usize,
    pub compressed_size: usize,
    pub compression_ratio_bps: u32,
}

// ============================================================================
// 2. Internal Utility Primitives (FNV-1a, Memory, Binary Codec)
// ============================================================================

fn fnv1a64Update(seed: u64, data: []const u8): u64 {
    let h: u64 = seed;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

fn fnv1a64(data: []const u8): u64 {
    return fnv1a64Update(FNV_OFFSET_BASIS, data);
}

fn dupSlice(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) return &.{};
    const out = unsafe { alloc.alloc(u8, src.len) } catch return WebhookError.OutOfMemory;
    @memcpy(out, src);
    return out;
}

fn freeSlice(alloc: std.mem.Allocator, s: []u8) {
    if (s.len > 0) {
        unsafe {
            alloc.free(s);
        }
    }
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn eqlIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
        i += 1;
    }
    return true;
}

fn endsWithIgnoreCaseAscii(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) return false;
    const start = haystack.len - suffix.len;
    return eqlIgnoreCaseAscii(haystack[start..], suffix);
}

fn formatU64Decimal(buf: *[24]u8, value: u64): []const u8 {
    if (value == 0) {
        buf[23] = '0';
        return buf[23..24];
    }
    let v: u64 = value;
    let pos: usize = 24;
    while (v > 0) {
        pos -= 1;
        buf[pos] = ('0' as u8) + ((v % 10) as u8);
        v = v / 10;
    }
    return buf[pos..24];
}

fn parseU64Decimal(s: []const u8): u64? {
    if (s.len == 0 || s.len > 20) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        const digit: u64 = (c - '0') as u64;
        if (acc > (std.math.maxInt(u64) - digit) / 10) return null;
        acc = acc * 10 + digit;
        i += 1;
    }
    return acc;
}

fn constantTimeEql64(a: *const [64]u8, b: *const [64]u8): bool {
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < 64) {
        diff |= (a[i] ^ b[i]);
        i += 1;
    }
    return diff == 0;
}

struct BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter {
            alloc: alloc,
            buf: OwnedBytes.init(alloc),
        };
    }

    fn deinit(*_) {
        _.buf.deinit();
    }

    fn writeU8(*_, v: u8): void! {
        _.buf.appendByte(v) catch return WebhookError.OutOfMemory;
    }

    fn writeU16(*_, v: u16): void! {
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(u16, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return WebhookError.OutOfMemory;
    }

    fn writeU32(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return WebhookError.OutOfMemory;
    }

    fn writeU64(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return WebhookError.OutOfMemory;
    }

    fn writeSlice(*_, s: []const u8): void! {
        _.writeU32(s.len as u32)?;
        if (s.len > 0) {
            _.buf.appendSlice(s) catch return WebhookError.OutOfMemory;
        }
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    static fn init(data: []const u8): BinReader {
        return BinReader {
            data: data,
            pos: 0,
        };
    }

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return WebhookError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU16(*_): u16! {
        if (_.pos + 2 > _.data.len) return WebhookError.InvalidArchive;
        const v = std.mem.readInt(u16, _.data[_.pos.._.pos + 2][0..2], .little);
        _.pos += 2;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return WebhookError.InvalidArchive;
        const v = std.mem.readInt(u32, _.data[_.pos.._.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return WebhookError.InvalidArchive;
        const v = std.mem.readInt(u64, _.data[_.pos.._.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readSlice(*_): []const u8! {
        const len = (_.readU32()?) as usize;
        if (_.pos + len > _.data.len) return WebhookError.InvalidArchive;
        const out = _.data[_.pos.._.pos + len];
        _.pos += len;
        return out;
    }
}

// ============================================================================
// 3. Strict SSRF Outbound URL Firewall
// ============================================================================

fn parseStrictIpv4(host: []const u8): ([4]u8)? {
    let octets: [4]u8 = std.mem.zeroes([4]u8);
    let part_idx: usize = 0;
    let i: usize = 0;

    while (part_idx < 4) {
        if (i >= host.len) return null;
        let val: u32 = 0;
        let digits: usize = 0;
        const start = i;
        while (i < host.len && host[i] != '.') {
            const c = host[i];
            if (c < '0' || c > '9') return null;
            val = val * 10 + ((c - '0') as u32);
            if (val > 255) return null;
            digits += 1;
            i += 1;
        }
        if (digits == 0) return null;
        // Reject leading-zero octal ambiguity like 0177.0.0.1
        if (digits > 1 && host[start] == '0') return null;
        octets[part_idx] = val as u8;
        part_idx += 1;

        if (part_idx < 4) {
            if (i >= host.len || host[i] != '.') return null;
            i += 1;
        } else {
            if (i != host.len) return null;
        }
    }
    return octets;
}

fn isBlockedIpv4(ip: [4]u8): bool {
    const a = ip[0];
    const b = ip[1];

    // 0.0.0.0/8 ("this network")
    if (a == 0) return true;
    // 10.0.0.0/8 (RFC 1918 private)
    if (a == 10) return true;
    // 100.64.0.0/10 (RFC 6598 CGNAT)
    if (a == 100 && b >= 64 && b <= 127) return true;
    // 127.0.0.0/8 (loopback)
    if (a == 127) return true;
    // 169.254.0.0/16 (link-local & AWS/GCP/Azure cloud metadata 169.254.169.254)
    if (a == 169 && b == 254) return true;
    // 172.16.0.0/12 (RFC 1918 private)
    if (a == 172 && b >= 16 && b <= 31) return true;
    // 192.168.0.0/16 (RFC 1918 private)
    if (a == 192 && b == 168) return true;
    // 224.0.0.0/4 (multicast) & 240.0.0.0/4 (reserved/broadcast)
    if (a >= 224) return true;

    return false;
}

// Detect obfuscated IPv4 encodings (e.g., decimal 2130706433, hex 0x7f000001, octal 0177.0.0.1)
fn looksLikeObfuscatedNumericIp(host: []const u8): bool {
    if (host.len == 0) return false;
    // Pure decimal integer host (e.g. 2130706433)
    let all_digits = true;
    let i: usize = 0;
    while (i < host.len) {
        if (host[i] < '0' || host[i] > '9') {
            all_digits = false;
            break;
        }
        i += 1;
    }
    if (all_digits) return true;

    // 0x... hex integer host
    if (host.len >= 3 && host[0] == '0' && (host[1] == 'x' || host[1] == 'X')) {
        return true;
    }

    // Dotted numeric labels (e.g. 0177.0.0.1 or 127.1 or 0x7f.0.0.1)
    let has_dot = false;
    let all_num_or_hex_labels = true;
    let seg_start: usize = 0;
    let pos: usize = 0;
    while (pos <= host.len) {
        if (pos == host.len || host[pos] == '.') {
            if (pos < host.len) has_dot = true;
            const seg = host[seg_start..pos];
            if (seg.len == 0) {
                all_num_or_hex_labels = false;
                break;
            }
            let seg_is_num = true;
            if (seg.len >= 3 && seg[0] == '0' && (seg[1] == 'x' || seg[1] == 'X')) {
                let k: usize = 2;
                while (k < seg.len) {
                    const ch = seg[k];
                    const is_hex = (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
                    if (!is_hex) {
                        seg_is_num = false;
                        break;
                    }
                    k += 1;
                }
            } else {
                let k: usize = 0;
                while (k < seg.len) {
                    if (seg[k] < '0' || seg[k] > '9') {
                        seg_is_num = false;
                        break;
                    }
                    k += 1;
                }
            }
            if (!seg_is_num) {
                all_num_or_hex_labels = false;
                break;
            }
            seg_start = pos + 1;
        }
        pos += 1;
    }
    return has_dot && all_num_or_hex_labels;
}

fn parseHexGroup(s: []const u8): u16? {
    if (s.len == 0 || s.len > 4) return null;
    let val: u16 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        let d: u16 = 0;
        if (c >= '0' && c <= '9') {
            d = (c - '0') as u16;
        } else if (c >= 'a' && c <= 'f') {
            d = ((c - 'a') + 10) as u16;
        } else if (c >= 'A' && c <= 'F') {
            d = ((c - 'A') + 10) as u16;
        } else {
            return null;
        }
        val = (val << 4) | d;
        i += 1;
    }
    return val;
}

fn parseIpv6Literal(raw_inner: []const u8): ([16]u8)? {
    // Strip optional zone ID (e.g., fe80::1%eth0)
    let inner = raw_inner;
    let zi: usize = 0;
    while (zi < raw_inner.len) {
        if (raw_inner[zi] == '%') {
            inner = raw_inner[0..zi];
            break;
        }
        zi += 1;
    }
    if (inner.len == 0) return null;

    let head: [8]u16 = std.mem.zeroes([8]u16);
    let tail: [8]u16 = std.mem.zeroes([8]u16);
    let head_len: usize = 0;
    let tail_len: usize = 0;
    let has_compress = false;

    let i: usize = 0;
    if (inner.len >= 2 && inner[0] == ':' && inner[1] == ':') {
        has_compress = true;
        i = 2;
        if (i == inner.len) {
            return std.mem.zeroes([16]u8);
        }
    } else if (inner[0] == ':') {
        return null;
    }

    while (i < inner.len) {
        // Find next ':'
        let next_colon = i;
        while (next_colon < inner.len && inner[next_colon] != ':') {
            next_colon += 1;
        }
        const token = inner[i..next_colon];

        // Check for embedded IPv4 suffix (e.g., ::ffff:127.0.0.1)
        let has_dot = false;
        let ti: usize = 0;
        while (ti < token.len) {
            if (token[ti] == '.') {
                has_dot = true;
                break;
            }
            ti += 1;
        }

        if (has_dot) {
            if (next_colon != inner.len) return null;
            const v4 = parseStrictIpv4(token) orelse return null;
            const hi: u16 = ((v4[0] as u16) << 8) | (v4[1] as u16);
            const lo: u16 = ((v4[2] as u16) << 8) | (v4[3] as u16);
            if (!has_compress) {
                if (head_len + 2 > 8) return null;
                head[head_len] = hi;
                head[head_len + 1] = lo;
                head_len += 2;
            } else {
                if (tail_len + 2 > 8) return null;
                tail[tail_len] = hi;
                tail[tail_len + 1] = lo;
                tail_len += 2;
            }
            break;
        }

        const grp = parseHexGroup(token) orelse return null;
        if (!has_compress) {
            if (head_len >= 8) return null;
            head[head_len] = grp;
            head_len += 1;
        } else {
            if (tail_len >= 8) return null;
            tail[tail_len] = grp;
            tail_len += 1;
        }

        if (next_colon == inner.len) break;

        // Advance past ':'
        if (next_colon + 1 >= inner.len) return null;
        if (inner[next_colon + 1] == ':') {
            if (has_compress) return null;
            has_compress = true;
            i = next_colon + 2;
            if (i == inner.len) break;
        } else {
            i = next_colon + 1;
        }
    }

    let groups: [8]u16 = std.mem.zeroes([8]u16);
    if (!has_compress) {
        if (head_len != 8) return null;
        let k: usize = 0;
        while (k < 8) {
            groups[k] = head[k];
            k += 1;
        }
    } else {
        if (head_len + tail_len > 7) return null;
        let k: usize = 0;
        while (k < head_len) {
            groups[k] = head[k];
            k += 1;
        }
        const tail_start = 8 - tail_len;
        let m: usize = 0;
        while (m < tail_len) {
            groups[tail_start + m] = tail[m];
            m += 1;
        }
    }

    let bytes: [16]u8 = undefined;
    let g: usize = 0;
    while (g < 8) {
        bytes[g * 2] = (groups[g] >> 8) as u8;
        bytes[g * 2 + 1] = (groups[g] & 0xff) as u8;
        g += 1;
    }
    return bytes;
}

fn isBlockedIpv6(ip: [16]u8): bool {
    // :: (unspecified) and ::1 (loopback)
    let prefix_zero = true;
    let i: usize = 0;
    while (i < 15) {
        if (ip[i] != 0) {
            prefix_zero = false;
            break;
        }
        i += 1;
    }
    if (prefix_zero && (ip[15] == 0 || ip[15] == 1)) return true;

    // fe80::/10 (link-local)
    if (ip[0] == 0xfe && (ip[1] & 0xc0) == 0x80) return true;

    // fc00::/7 (ULA: fc00::/8 and fd00::/8)
    if ((ip[0] & 0xfe) == 0xfc) return true;

    // ff00::/8 (multicast)
    if (ip[0] == 0xff) return true;

    // ::ffff:0:0/96 (IPv4-mapped IPv6)
    let is_v4_mapped = true;
    let j: usize = 0;
    while (j < 10) {
        if (ip[j] != 0) {
            is_v4_mapped = false;
            break;
        }
        j += 1;
    }
    if (is_v4_mapped && ip[10] == 0xff && ip[11] == 0xff) {
        let mapped_v4: [4]u8 = std.mem.zeroes([4]u8);
        mapped_v4[0] = ip[12];
        mapped_v4[1] = ip[13];
        mapped_v4[2] = ip[14];
        mapped_v4[3] = ip[15];
        if (isBlockedIpv4(mapped_v4)) return true;
    }

    return false;
}

fn isValidDomainHost(host: []const u8): bool {
    if (host.len == 0 || host.len > 253) return false;
    let label_len: usize = 0;
    let i: usize = 0;
    while (i < host.len) {
        const c = host[i];
        if (c == '.') {
            if (label_len == 0 || label_len > 63) return false;
            label_len = 0;
        } else {
            const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
            if (!ok) return false;
            label_len += 1;
        }
        i += 1;
    }
    if (label_len == 0 || label_len > 63) return false;
    return true;
}

pub fn validateWebhookUrl(url: []const u8, opts: UrlValidationOptions): ParsedWebhookUrl! {
    if (url.len == 0) return WebhookError.InvalidUrl;

    // Reject whitespace and ASCII control chars (prevents CRLF / header injection)
    let ci: usize = 0;
    while (ci < url.len) {
        if (url[ci] <= 0x20 || url[ci] == 0x7f) return WebhookError.InvalidUrl;
        ci += 1;
    }

    let is_https = false;
    let auth_start: usize = 0;
    if (url.len >= 8 && eqlIgnoreCaseAscii(url[0..8], "https://")) {
        is_https = true;
        auth_start = 8;
    } else if (url.len >= 7 && eqlIgnoreCaseAscii(url[0..7], "http://")) {
        if (!opts.allow_insecure_http_for_test) {
            return WebhookError.InsecureScheme;
        }
        is_https = false;
        auth_start = 7;
    } else {
        return WebhookError.InsecureScheme;
    }

    // Extract authority slice up to '/', '?', '#' or end
    let auth_end = auth_start;
    while (auth_end < url.len && url[auth_end] != '/' && url[auth_end] != '?' && url[auth_end] != '#') {
        auth_end += 1;
    }
    if (auth_end == auth_start) return WebhookError.InvalidUrl;

    const authority = url[auth_start..auth_end];

    // Reject embedded credentials (user:pass@host)
    let ai: usize = 0;
    while (ai < authority.len) {
        if (authority[ai] == '@') return WebhookError.CredentialsInUrl;
        ai += 1;
    }

    let is_ipv6 = false;
    let host_start: usize = auth_start;
    let host_end: usize = auth_end;
    let port: u16 = if (is_https) 443 else 80;

    if (authority[0] == '[') {
        is_ipv6 = true;
        let close_idx: usize = 1;
        while (close_idx < authority.len && authority[close_idx] != ']') {
            close_idx += 1;
        }
        if (close_idx >= authority.len) return WebhookError.InvalidUrl;
        host_start = auth_start + 1;
        host_end = auth_start + close_idx;

        if (close_idx + 1 < authority.len) {
            if (authority[close_idx + 1] != ':') return WebhookError.InvalidUrl;
            const port_str = authority[close_idx + 2..];
            const parsed_port = parseU64Decimal(port_str) orelse return WebhookError.InvalidUrl;
            if (parsed_port == 0 || parsed_port > 65535) return WebhookError.InvalidUrl;
            port = parsed_port as u16;
        }

        const v6 = parseIpv6Literal(url[host_start..host_end]) orelse return WebhookError.InvalidUrl;
        if (isBlockedIpv6(v6)) return WebhookError.SsrfBlocked;
    } else {
        // Find optional :port (must be single colon)
        let colon_pos: usize? = null;
        let bi: usize = 0;
        while (bi < authority.len) {
            if (authority[bi] == ':') {
                if (colon_pos != null) return WebhookError.InvalidUrl;
                colon_pos = bi;
            }
            bi += 1;
        }
        if (cp := colon_pos) {
            host_end = auth_start + cp;
            const port_str = authority[cp + 1..];
            const parsed_port = parseU64Decimal(port_str) orelse return WebhookError.InvalidUrl;
            if (parsed_port == 0 || parsed_port > 65535) return WebhookError.InvalidUrl;
            port = parsed_port as u16;
        }

        let raw_host = url[host_start..host_end];
        if (raw_host.len == 0) return WebhookError.InvalidUrl;

        // Normalize trailing FQDN dot (e.g. "localhost." -> "localhost")
        while (raw_host.len > 0 && raw_host[raw_host.len - 1] == '.') {
            raw_host = raw_host[0..raw_host.len - 1];
        }
        if (raw_host.len == 0) return WebhookError.InvalidUrl;

        // Block localhost / *.localhost / *.local / *.internal
        if (eqlIgnoreCaseAscii(raw_host, "localhost") ||
            endsWithIgnoreCaseAscii(raw_host, ".localhost") ||
            eqlIgnoreCaseAscii(raw_host, "local") ||
            endsWithIgnoreCaseAscii(raw_host, ".local") ||
            endsWithIgnoreCaseAscii(raw_host, ".internal"))
        {
            return WebhookError.SsrfBlocked;
        }

        // Strict IPv4 literal check
        if (v4 := parseStrictIpv4(raw_host)) {
            if (isBlockedIpv4(v4)) return WebhookError.SsrfBlocked;
        } else if (looksLikeObfuscatedNumericIp(raw_host)) {
            return WebhookError.SsrfBlocked;
        } else {
            if (!isValidDomainHost(raw_host)) return WebhookError.InvalidUrl;
        }
    }

    return ParsedWebhookUrl {
        is_https: is_https,
        is_ipv6: is_ipv6,
        host_start: host_start,
        host_end: host_end,
        port: port,
        path_start: auth_end,
    };
}

// ============================================================================
// 4. HMAC-SHA256 Replay-Resistant Signing & Constant-Time Verification
// ============================================================================

pub fn computeWebhookMacHex(
    secret: []const u8,
    timestamp_sec: u64,
    payload: []const u8,
): [64]u8! {
    if (secret.len == 0) return WebhookError.InvalidSecret;

    let ts_buf: [24]u8 = undefined;
    const ts_str = formatU64Decimal(&ts_buf, timestamp_sec);

    let mac = std.crypto.auth.hmac.sha2.HmacSha256.init(secret);
    mac.update(ts_str);
    mac.update(".");
    mac.update(payload);

    let digest: [32]u8 = undefined;
    mac.final(&digest);

    let hex_out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        const b = digest[i];
        hex_out[i * 2] = HEX_LOWER[(b >> 4) as usize];
        hex_out[i * 2 + 1] = HEX_LOWER[(b & 0x0f) as usize];
        i += 1;
    }
    return hex_out;
}

pub fn signWebhookPayload(
    alloc: std.mem.Allocator,
    secret: []const u8,
    timestamp_sec: u64,
    payload: []const u8,
): []u8! {
    const hex_sig = computeWebhookMacHex(secret, timestamp_sec, payload)?;

    let ts_buf: [24]u8 = undefined;
    const ts_str = formatU64Decimal(&ts_buf, timestamp_sec);

    // Format: "t=<ts>,v1=<64-hex>"
    const total_len = 2 + ts_str.len + 4 + 64;
    let out = unsafe { alloc.alloc(u8, total_len) } catch return WebhookError.OutOfMemory;
    out[0] = 't';
    out[1] = '=';
    @memcpy(out[2..2 + ts_str.len], ts_str);
    let pos = 2 + ts_str.len;
    out[pos] = ',';
    out[pos + 1] = 'v';
    out[pos + 2] = '1';
    out[pos + 3] = '=';
    pos += 4;
    @memcpy(out[pos..pos + 64], &hex_sig);
    return out;
}

pub fn verifyWebhookSignature(
    secret: []const u8,
    payload: []const u8,
    signature_header: []const u8,
    now_sec: u64,
    max_skew_sec: u64,
): void! {
    if (secret.len == 0) return WebhookError.InvalidSecret;
    if (signature_header.len == 0) return WebhookError.InvalidSignatureHeader;

    let parsed_ts: u64? = null;
    let parsed_v1: ([]const u8)? = null;

    let pos: usize = 0;
    while (pos <= signature_header.len) {
        let end = pos;
        while (end < signature_header.len && signature_header[end] != ',') {
            end += 1;
        }
        let part = signature_header[pos..end];
        // Trim leading/trailing spaces around comma-separated pairs
        while (part.len > 0 && part[0] == ' ') part = part[1..];
        while (part.len > 0 && part[part.len - 1] == ' ') part = part[0..part.len - 1];

        if (part.len >= 3 && part[0] == 't' && part[1] == '=') {
            const ts_val = parseU64Decimal(part[2..]) orelse return WebhookError.InvalidSignatureHeader;
            parsed_ts = ts_val;
        } else if (part.len >= 4 && part[0] == 'v' && part[1] == '1' && part[2] == '=') {
            const sig_val = part[3..];
            if (sig_val.len != 64) return WebhookError.InvalidSignatureHeader;
            parsed_v1 = sig_val;
        }

        if (end == signature_header.len) break;
        pos = end + 1;
    }

    const ts_sec = parsed_ts orelse return WebhookError.InvalidSignatureHeader;
    const v1_slice = parsed_v1 orelse return WebhookError.InvalidSignatureHeader;

    const skew: u64 = if (now_sec >= ts_sec) (now_sec - ts_sec) else (ts_sec - now_sec);
    if (skew > max_skew_sec) {
        return WebhookError.TimestampOutOfWindow;
    }

    let provided_lower: [64]u8 = undefined;
    let k: usize = 0;
    while (k < 64) {
        const c = toLowerAscii(v1_slice[k]);
        const is_hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        if (!is_hex) return WebhookError.InvalidSignatureHeader;
        provided_lower[k] = c;
        k += 1;
    }

    const expected = computeWebhookMacHex(secret, ts_sec, payload)?;
    if (!constantTimeEql64(&expected, &provided_lower)) {
        return WebhookError.SignatureMismatch;
    }
}

// ============================================================================
// 5. Event Subscription Pattern Matcher
// ============================================================================

pub fn matchEventPattern(pattern: []const u8, event_type: []const u8): bool {
    if (pattern.len == 0 || event_type.len == 0) return false;
    if (pattern.len == 1 && pattern[0] == '*') return true;
    if (pattern[pattern.len - 1] == '*') {
        const prefix = pattern[0..pattern.len - 1];
        if (event_type.len < prefix.len) return false;
        return std.mem.eql(u8, event_type[0..prefix.len], prefix);
    }
    return std.mem.eql(u8, pattern, event_type);
}

// ============================================================================
// 6. Internal Owned Records (Endpoints, Deliveries, Dead Letters)
// ============================================================================

struct EndpointRecord {
    endpoint_id: []u8,
    tenant_id: []u8,
    url: []u8,
    secret: []u8,
    event_filters: ManagedVec<[]u8>,
    retry_policy: RetryPolicy,
    status: EndpointStatus,
    consecutive_failures: u32,
    total_enqueued: u64,
    total_succeeded: u64,
    total_failed: u64,
    total_dead_lettered: u64,
    circuit_opened_count: u64,

    static fn init(
        alloc: std.mem.Allocator,
        endpoint_id: []const u8,
        tenant_id: []const u8,
        url: []const u8,
        secret: []const u8,
        filters: []const []const u8,
        policy: RetryPolicy,
    ): EndpointRecord! {
        const eid = dupSlice(alloc, endpoint_id)?;
        errdefer freeSlice(alloc, eid);
        const tid = dupSlice(alloc, tenant_id)?;
        errdefer freeSlice(alloc, tid);
        const u = dupSlice(alloc, url)?;
        errdefer freeSlice(alloc, u);
        const sec = dupSlice(alloc, secret)?;
        errdefer freeSlice(alloc, sec);

        let copied_filters = ManagedVec<[]u8>.init(alloc);
        errdefer {
            let fi: usize = 0;
            while (fi < copied_filters.items.len) {
                freeSlice(alloc, copied_filters.items[fi]);
                fi += 1;
            }
            copied_filters.deinit();
        }

        let i: usize = 0;
        while (i < filters.len) {
            if (filters[i].len > 0) {
                const fc = dupSlice(alloc, filters[i])?;
                copied_filters.push(fc) catch {
                    freeSlice(alloc, fc);
                    return WebhookError.OutOfMemory;
                };
            }
            i += 1;
        }

        return EndpointRecord {
            endpoint_id: eid,
            tenant_id: tid,
            url: u,
            secret: sec,
            event_filters: copied_filters,
            retry_policy: policy,
            status: .Active,
            consecutive_failures: 0,
            total_enqueued: 0,
            total_succeeded: 0,
            total_failed: 0,
            total_dead_lettered: 0,
            circuit_opened_count: 0,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.endpoint_id);
        freeSlice(alloc, _.tenant_id);
        freeSlice(alloc, _.url);
        freeSlice(alloc, _.secret);
        let i: usize = 0;
        while (i < _.event_filters.items.len) {
            freeSlice(alloc, _.event_filters.items[i]);
            i += 1;
        }
        _.event_filters.deinit();
        _.endpoint_id = &.{};
        _.tenant_id = &.{};
        _.url = &.{};
        _.secret = &.{};
    }

    fn matchesEvent(event_type: []const u8): bool {
        if (_.event_filters.items.len == 0) return true;
        let i: usize = 0;
        while (i < _.event_filters.items.len) {
            if (matchEventPattern(_.event_filters.items[i], event_type)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    fn snapshot(): EndpointSnapshot {
        return EndpointSnapshot {
            status: _.status,
            consecutive_failures: _.consecutive_failures,
            total_enqueued: _.total_enqueued,
            total_succeeded: _.total_succeeded,
            total_failed: _.total_failed,
            total_dead_lettered: _.total_dead_lettered,
            circuit_opened_count: _.circuit_opened_count,
            retry_policy: _.retry_policy,
        };
    }
}

struct DeliveryRecord {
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

    static fn init(
        alloc: std.mem.Allocator,
        delivery_id: u64,
        tenant_id: []const u8,
        endpoint_id: []const u8,
        event_type: []const u8,
        payload: []const u8,
        now_ms: u64,
    ): DeliveryRecord! {
        const tid = dupSlice(alloc, tenant_id)?;
        errdefer freeSlice(alloc, tid);
        const eid = dupSlice(alloc, endpoint_id)?;
        errdefer freeSlice(alloc, eid);
        const et = dupSlice(alloc, event_type)?;
        errdefer freeSlice(alloc, et);
        const pl = dupSlice(alloc, payload)?;
        errdefer freeSlice(alloc, pl);

        return DeliveryRecord {
            delivery_id: delivery_id,
            tenant_id: tid,
            endpoint_id: eid,
            event_type: et,
            payload: pl,
            status: .Pending,
            attempts: 0,
            next_attempt_at_ms: now_ms,
            created_at_ms: now_ms,
            last_http_status: 0,
            last_error: &.{},
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.tenant_id);
        freeSlice(alloc, _.endpoint_id);
        freeSlice(alloc, _.event_type);
        freeSlice(alloc, _.payload);
        freeSlice(alloc, _.last_error);
        _.tenant_id = &.{};
        _.endpoint_id = &.{};
        _.event_type = &.{};
        _.payload = &.{};
        _.last_error = &.{};
    }

    fn setLastError(*_, alloc: std.mem.Allocator, err_msg: []const u8): void! {
        const copied = dupSlice(alloc, err_msg)?;
        freeSlice(alloc, _.last_error);
        _.last_error = copied;
    }
}

struct DeadLetterRecord {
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

    static fn init(
        alloc: std.mem.Allocator,
        dead_letter_id: u64,
        original_delivery_id: u64,
        tenant_id: []const u8,
        endpoint_id: []const u8,
        event_type: []const u8,
        payload: []const u8,
        attempts: u32,
        last_http_status: u16,
        last_error: []const u8,
        failed_at_ms: u64,
    ): DeadLetterRecord! {
        const tid = dupSlice(alloc, tenant_id)?;
        errdefer freeSlice(alloc, tid);
        const eid = dupSlice(alloc, endpoint_id)?;
        errdefer freeSlice(alloc, eid);
        const et = dupSlice(alloc, event_type)?;
        errdefer freeSlice(alloc, et);
        const pl = dupSlice(alloc, payload)?;
        errdefer freeSlice(alloc, pl);
        const le = dupSlice(alloc, last_error)?;
        errdefer freeSlice(alloc, le);

        return DeadLetterRecord {
            dead_letter_id: dead_letter_id,
            original_delivery_id: original_delivery_id,
            tenant_id: tid,
            endpoint_id: eid,
            event_type: et,
            payload: pl,
            attempts: attempts,
            last_http_status: last_http_status,
            last_error: le,
            failed_at_ms: failed_at_ms,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.tenant_id);
        freeSlice(alloc, _.endpoint_id);
        freeSlice(alloc, _.event_type);
        freeSlice(alloc, _.payload);
        freeSlice(alloc, _.last_error);
        _.tenant_id = &.{};
        _.endpoint_id = &.{};
        _.event_type = &.{};
        _.payload = &.{};
        _.last_error = &.{};
    }
}

// ============================================================================
// 7. Standalone RFC 8878 Zstd ("WHK1") Archive Header Inspector
// ============================================================================

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < WHK_HEADER_SIZE) return WebhookError.InvalidArchive;
    if (!std.mem.eql(u8, archive[0..4], WHK_MAGIC)) return WebhookError.InvalidArchive;

    const version = archive[4];
    if (version != WHK_VERSION) return WebhookError.UnsupportedArchiveVersion;

    const flags = archive[5];
    if ((flags & WHK_FLAG_ZSTD) == 0) return WebhookError.InvalidArchive;

    const raw_size = std.mem.readInt(u32, archive[8..12][0..4], .little);
    const compressed_size = std.mem.readInt(u32, archive[12..16][0..4], .little);
    const endpoint_count = std.mem.readInt(u16, archive[16..18][0..2], .little);
    const dead_letter_count = std.mem.readInt(u16, archive[18..20][0..2], .little);
    const raw_hash = std.mem.readInt(u64, archive[20..28][0..8], .little);
    const comp_hash = std.mem.readInt(u64, archive[28..36][0..8], .little);

    if (archive.len != WHK_HEADER_SIZE + (compressed_size as usize)) {
        return WebhookError.InvalidArchive;
    }

    const actual_comp_hash = fnv1a64(archive[WHK_HEADER_SIZE..]);
    if (actual_comp_hash != comp_hash) {
        return WebhookError.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: compressed_size,
        endpoint_count: endpoint_count,
        dead_letter_count: dead_letter_count,
        raw_fnv1a64: raw_hash,
        compressed_fnv1a64: comp_hash,
    };
}

// ============================================================================
// 8. Multi-Tenant Outbound Webhook Delivery Engine (`WebhookSinkHub`)
// ============================================================================

pub struct WebhookSinkHub {
    alloc: std.mem.Allocator,
    allow_insecure_http_for_test: bool,
    default_retry_policy: RetryPolicy,
    zstd_level: i32,
    max_archive_bytes: usize,
    next_delivery_id: u64,
    next_dead_letter_id: u64,

    endpoints: ManagedVec<EndpointRecord>,
    deliveries: ManagedVec<DeliveryRecord>,
    dead_letters: ManagedVec<DeadLetterRecord>,

    pub static fn init(alloc: std.mem.Allocator): WebhookSinkHub {
        return WebhookSinkHub {
            alloc: alloc,
            allow_insecure_http_for_test: false,
            default_retry_policy: RetryPolicy {},
            zstd_level: DEFAULT_ZSTD_LEVEL,
            max_archive_bytes: DEFAULT_MAX_ARCHIVE_BYTES,
            next_delivery_id: 1,
            next_dead_letter_id: 1,
            endpoints: ManagedVec<EndpointRecord>.init(alloc),
            deliveries: ManagedVec<DeliveryRecord>.init(alloc),
            dead_letters: ManagedVec<DeadLetterRecord>.init(alloc),
        };
    }

    pub static fn initWithConfig(
        alloc: std.mem.Allocator,
        cfg: WebhookSinkHubConfig,
    ): WebhookSinkHub! {
        cfg.default_retry_policy.validate()?;
        if (cfg.zstd_level < 1 || cfg.zstd_level > 19) return WebhookError.InvalidZstdLevel;
        if (cfg.max_archive_bytes < WHK_HEADER_SIZE) return WebhookError.InvalidArchive;
        return WebhookSinkHub {
            alloc: alloc,
            allow_insecure_http_for_test: cfg.allow_insecure_http_for_test,
            default_retry_policy: cfg.default_retry_policy,
            zstd_level: cfg.zstd_level,
            max_archive_bytes: cfg.max_archive_bytes,
            next_delivery_id: 1,
            next_dead_letter_id: 1,
            endpoints: ManagedVec<EndpointRecord>.init(alloc),
            deliveries: ManagedVec<DeliveryRecord>.init(alloc),
            dead_letters: ManagedVec<DeadLetterRecord>.init(alloc),
        };
    }

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        let ei: usize = 0;
        while (ei < _.endpoints.items.len) {
            _.endpoints.items[ei].deinit(_.alloc);
            ei += 1;
        }
        _.endpoints.deinit();

        let di: usize = 0;
        while (di < _.deliveries.items.len) {
            _.deliveries.items[di].deinit(_.alloc);
            di += 1;
        }
        _.deliveries.deinit();

        let li: usize = 0;
        while (li < _.dead_letters.items.len) {
            _.dead_letters.items[li].deinit(_.alloc);
            li += 1;
        }
        _.dead_letters.deinit();
    }

    // ------------------------------------------------------------------------
    // 8.1 Internal Lookup Helpers
    // ------------------------------------------------------------------------

    fn findEndpointIndex(tenant_id: []const u8, endpoint_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.endpoints.items.len) {
            const ep = &_.endpoints.items[i];
            if (std.mem.eql(u8, ep.tenant_id, tenant_id) && std.mem.eql(u8, ep.endpoint_id, endpoint_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findDeliveryIndex(delivery_id: u64): usize? {
        let i: usize = 0;
        while (i < _.deliveries.items.len) {
            if (_.deliveries.items[i].delivery_id == delivery_id) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    // ------------------------------------------------------------------------
    // 8.2 Endpoint Registration & Circuit Breaker Management
    // ------------------------------------------------------------------------

    pub fn registerEndpoint(*_, cfg: EndpointConfig): void! {
        if (cfg.tenant_id.len == 0) return WebhookError.EmptyTenantId;
        if (cfg.endpoint_id.len == 0) return WebhookError.EmptyEndpointId;
        if (cfg.secret.len == 0) return WebhookError.InvalidSecret;

        * = validateWebhookUrl(cfg.url, UrlValidationOptions {
            allow_insecure_http_for_test: _.allow_insecure_http_for_test,
        })?;

        const policy = cfg.retry_policy orelse _.default_retry_policy;
        policy.validate()?;

        if (_.findEndpointIndex(cfg.tenant_id, cfg.endpoint_id) != null) {
            return WebhookError.DuplicateEndpoint;
        }

        let rec = EndpointRecord.init(
            _.alloc,
            cfg.endpoint_id,
            cfg.tenant_id,
            cfg.url,
            cfg.secret,
            cfg.event_filters,
            policy,
        )?;
        errdefer rec.deinit(_.alloc);

        _.endpoints.push(rec) catch return WebhookError.OutOfMemory;
    }

    pub fn unregisterEndpoint(*_, tenant_id: []const u8, endpoint_id: []const u8): void! {
        const idx = _.findEndpointIndex(tenant_id, endpoint_id) orelse return WebhookError.EndpointNotFound;
        if (removed := _.endpoints.orderedRemove(idx)) {
            let mut_rem = removed;
            mut_rem.deinit(_.alloc);
        }
    }

    pub fn setEndpointStatus(
        *_,
        tenant_id: []const u8,
        endpoint_id: []const u8,
        status: EndpointStatus,
    ): void! {
        const idx = _.findEndpointIndex(tenant_id, endpoint_id) orelse return WebhookError.EndpointNotFound;
        _.endpoints.items[idx].status = status;
        if (status == .Active) {
            _.endpoints.items[idx].consecutive_failures = 0;
        }
    }

    pub fn resetCircuitBreaker(*_, tenant_id: []const u8, endpoint_id: []const u8): void! {
        const idx = _.findEndpointIndex(tenant_id, endpoint_id) orelse return WebhookError.EndpointNotFound;
        let ep = &_.endpoints.items[idx];
        ep.consecutive_failures = 0;
        if (ep.status == .CircuitOpen) {
            ep.status = .Active;
        }
    }

    pub fn getEndpointSnapshot(tenant_id: []const u8, endpoint_id: []const u8): EndpointSnapshot! {
        const idx = _.findEndpointIndex(tenant_id, endpoint_id) orelse return WebhookError.EndpointNotFound;
        return _.endpoints.items[idx].snapshot();
    }

    pub fn endpointCount(): usize {
        return _.endpoints.items.len;
    }

    pub fn getTenantStats(tenant_id: []const u8): TenantWebhookStats {
        let ep_count: usize = 0;
        let active_count: usize = 0;
        let disabled_count: usize = 0;
        let open_count: usize = 0;
        let ei: usize = 0;
        while (ei < _.endpoints.items.len) {
            const ep = &_.endpoints.items[ei];
            if (std.mem.eql(u8, ep.tenant_id, tenant_id)) {
                ep_count += 1;
                switch (ep.status) {
                    .Active => { active_count += 1; },
                    .Disabled => { disabled_count += 1; },
                    .CircuitOpen => { open_count += 1; },
                }
            }
            ei += 1;
        }

        let pending_count: usize = 0;
        let in_flight_count: usize = 0;
        let di: usize = 0;
        while (di < _.deliveries.items.len) {
            const d = &_.deliveries.items[di];
            if (std.mem.eql(u8, d.tenant_id, tenant_id)) {
                if (d.status == .Pending) pending_count += 1;
                if (d.status == .InFlight) in_flight_count += 1;
            }
            di += 1;
        }

        let dl_count: usize = 0;
        let li: usize = 0;
        while (li < _.dead_letters.items.len) {
            if (std.mem.eql(u8, _.dead_letters.items[li].tenant_id, tenant_id)) {
                dl_count += 1;
            }
            li += 1;
        }

        return TenantWebhookStats {
            endpoint_count: ep_count,
            active_endpoint_count: active_count,
            disabled_endpoint_count: disabled_count,
            circuit_open_endpoint_count: open_count,
            pending_deliveries: pending_count,
            in_flight_deliveries: in_flight_count,
            dead_letter_count: dl_count,
        };
    }

    // ------------------------------------------------------------------------
    // 8.3 Event Fan-Out, Claiming & Delivery Outcome State Machine
    // ------------------------------------------------------------------------

    pub fn enqueueEvent(
        *_,
        tenant_id: []const u8,
        event_type: []const u8,
        payload: []const u8,
        now_ms: u64,
    ): usize! {
        if (tenant_id.len == 0) return WebhookError.EmptyTenantId;
        if (event_type.len == 0) return WebhookError.EmptyEventType;

        let fanned_out: usize = 0;
        let i: usize = 0;
        while (i < _.endpoints.items.len) {
            let ep = &_.endpoints.items[i];
            if (std.mem.eql(u8, ep.tenant_id, tenant_id) &&
                ep.status == .Active &&
                ep.matchesEvent(event_type))
            {
                const did = _.next_delivery_id;
                let rec = DeliveryRecord.init(
                    _.alloc,
                    did,
                    tenant_id,
                    ep.endpoint_id,
                    event_type,
                    payload,
                    now_ms,
                )?;
                errdefer rec.deinit(_.alloc);

                _.deliveries.push(rec) catch return WebhookError.OutOfMemory;
                _.next_delivery_id += 1;
                ep.total_enqueued += 1;
                fanned_out += 1;
            }
            i += 1;
        }
        return fanned_out;
    }

    pub fn claimDueDeliveries(
        *_,
        out_alloc: std.mem.Allocator,
        now_ms: u64,
        max_batch: usize,
    ): ClaimedDeliveryBatch! {
        let batch = ClaimedDeliveryBatch.init(out_alloc);
        errdefer batch.deinit();

        if (max_batch == 0) return batch;

        const ts_sec: u64 = now_ms / 1000;
        let i: usize = 0;
        while (i < _.deliveries.items.len && batch.items.items.len < max_batch) {
            let d = &_.deliveries.items[i];
            if (d.status == .Pending && d.next_attempt_at_ms <= now_ms) {
                if (ep_idx := _.findEndpointIndex(d.tenant_id, d.endpoint_id)) {
                    const ep = &_.endpoints.items[ep_idx];
                    if (ep.status == .Active) {
                        const sig_hdr = signWebhookPayload(out_alloc, ep.secret, ts_sec, d.payload)?;
                        errdefer freeSlice(out_alloc, sig_hdr);

                        const tid = dupSlice(out_alloc, d.tenant_id)?;
                        errdefer freeSlice(out_alloc, tid);
                        const eid = dupSlice(out_alloc, d.endpoint_id)?;
                        errdefer freeSlice(out_alloc, eid);
                        const u = dupSlice(out_alloc, ep.url)?;
                        errdefer freeSlice(out_alloc, u);
                        const et = dupSlice(out_alloc, d.event_type)?;
                        errdefer freeSlice(out_alloc, et);
                        const pl = dupSlice(out_alloc, d.payload)?;
                        errdefer freeSlice(out_alloc, pl);

                        const next_attempt = d.attempts + 1;
                        const claimed = ClaimedDelivery {
                            delivery_id: d.delivery_id,
                            tenant_id: tid,
                            endpoint_id: eid,
                            url: u,
                            event_type: et,
                            payload: pl,
                            signature_header: sig_hdr,
                            attempt: next_attempt,
                            max_attempts: ep.retry_policy.max_attempts,
                            scheduled_at_ms: d.next_attempt_at_ms,
                        };
                        batch.items.push(claimed) catch return WebhookError.OutOfMemory;

                        d.status = .InFlight;
                        d.attempts = next_attempt;
                    }
                }
            }
            i += 1;
        }
        return batch;
    }

    pub fn recordDeliverySuccess(*_, delivery_id: u64, now_ms: u64): void! {
        * = now_ms;
        const d_idx = _.findDeliveryIndex(delivery_id) orelse return WebhookError.DeliveryNotFound;
        if (_.deliveries.items[d_idx].status != .InFlight) {
            return WebhookError.DeliveryNotInFlight;
        }

        if (ep_idx := _.findEndpointIndex(_.deliveries.items[d_idx].tenant_id, _.deliveries.items[d_idx].endpoint_id)) {
            let ep = &_.endpoints.items[ep_idx];
            ep.consecutive_failures = 0;
            ep.total_succeeded += 1;
        }

        if (removed := _.deliveries.orderedRemove(d_idx)) {
            let mut_rem = removed;
            mut_rem.deinit(_.alloc);
        }
    }

    pub fn recordDeliveryFailure(
        *_,
        delivery_id: u64,
        http_status: u16,
        err_msg: []const u8,
        now_ms: u64,
    ): DeliveryFailureResult! {
        const d_idx = _.findDeliveryIndex(delivery_id) orelse return WebhookError.DeliveryNotFound;
        if (_.deliveries.items[d_idx].status != .InFlight) {
            return WebhookError.DeliveryNotInFlight;
        }

        let policy = _.default_retry_policy;
        let ep_status: EndpointStatus = .Active;
        let consec_failures: u32 = 0;
        const maybe_ep_idx = _.findEndpointIndex(_.deliveries.items[d_idx].tenant_id, _.deliveries.items[d_idx].endpoint_id);
        if (ep_idx := maybe_ep_idx) {
            let ep = &_.endpoints.items[ep_idx];
            policy = ep.retry_policy;
            ep.total_failed += 1;
            ep.consecutive_failures += 1;
            consec_failures = ep.consecutive_failures;
            if (ep.status == .Active && ep.consecutive_failures >= policy.circuit_breaker_threshold) {
                ep.status = .CircuitOpen;
                ep.circuit_opened_count += 1;
            }
            ep_status = ep.status;
        }

        let d = &_.deliveries.items[d_idx];
        d.last_http_status = http_status;
        d.setLastError(_.alloc, err_msg)?;
        const attempts_used = d.attempts;

        if (attempts_used >= policy.max_attempts) {
            const dl_id = _.next_dead_letter_id;
            let dl = DeadLetterRecord.init(
                _.alloc,
                dl_id,
                d.delivery_id,
                d.tenant_id,
                d.endpoint_id,
                d.event_type,
                d.payload,
                attempts_used,
                http_status,
                err_msg,
                now_ms,
            )?;
            errdefer dl.deinit(_.alloc);

            _.dead_letters.push(dl) catch return WebhookError.OutOfMemory;
            _.next_dead_letter_id += 1;

            if (ep_idx := maybe_ep_idx) {
                _.endpoints.items[ep_idx].total_dead_lettered += 1;
            }

            if (removed := _.deliveries.orderedRemove(d_idx)) {
                let mut_rem = removed;
                mut_rem.deinit(_.alloc);
            }

            return DeliveryFailureResult {
                delivery_id: delivery_id,
                moved_to_dead_letter: true,
                dead_letter_id: dl_id,
                next_retry_at_ms: 0,
                backoff_delay_ms: 0,
                attempts_used: attempts_used,
                endpoint_status: ep_status,
                consecutive_failures: consec_failures,
            };
        }

        const backoff_ms = policy.computeBackoffMs(attempts_used, d.delivery_id, d.endpoint_id);
        const next_retry_at = now_ms +| backoff_ms;
        d.status = .Pending;
        d.next_attempt_at_ms = next_retry_at;

        return DeliveryFailureResult {
            delivery_id: delivery_id,
            moved_to_dead_letter: false,
            dead_letter_id: 0,
            next_retry_at_ms: next_retry_at,
            backoff_delay_ms: backoff_ms,
            attempts_used: attempts_used,
            endpoint_status: ep_status,
            consecutive_failures: consec_failures,
        };
    }

    // ------------------------------------------------------------------------
    // 8.4 Dead-Letter Queue Inspection & Replay
    // ------------------------------------------------------------------------

    pub fn deadLetterCount(tenant_id: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.dead_letters.items.len) {
            if (std.mem.eql(u8, _.dead_letters.items[i].tenant_id, tenant_id)) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn totalDeadLetterCount(): usize {
        return _.dead_letters.items.len;
    }

    // Re-enqueues dead letters belonging to `tenant_id` whose target endpoint exists & is Active.
    // Pass `max_count == 0` to replay all eligible dead letters for that tenant.
    pub fn replayDeadLetters(
        *_,
        tenant_id: []const u8,
        now_ms: u64,
        max_count: usize,
    ): usize! {
        if (tenant_id.len == 0) return WebhookError.EmptyTenantId;

        let replayed: usize = 0;
        let i: usize = 0;
        while (i < _.dead_letters.items.len) {
            if (max_count > 0 && replayed >= max_count) break;

            const dl = &_.dead_letters.items[i];
            if (std.mem.eql(u8, dl.tenant_id, tenant_id)) {
                if (ep_idx := _.findEndpointIndex(dl.tenant_id, dl.endpoint_id)) {
                    if (_.endpoints.items[ep_idx].status == .Active) {
                        const did = _.next_delivery_id;
                        let rec = DeliveryRecord.init(
                            _.alloc,
                            did,
                            dl.tenant_id,
                            dl.endpoint_id,
                            dl.event_type,
                            dl.payload,
                            now_ms,
                        )?;
                        errdefer rec.deinit(_.alloc);

                        _.deliveries.push(rec) catch return WebhookError.OutOfMemory;
                        _.next_delivery_id += 1;
                        _.endpoints.items[ep_idx].total_enqueued += 1;

                        if (removed := _.dead_letters.orderedRemove(i)) {
                            let mut_rem = removed;
                            mut_rem.deinit(_.alloc);
                        }
                        replayed += 1;
                        continue;
                    }
                }
            }
            i += 1;
        }
        return replayed;
    }

    // ------------------------------------------------------------------------
    // 8.5 RFC 8878 Zstd ("WHK1") Tenant Archive & Cross-Instance Restore
    // ------------------------------------------------------------------------

    pub fn exportTenantArchive(
        tenant_id: []const u8,
        out_alloc: std.mem.Allocator,
    ): []u8! {
        if (tenant_id.len == 0) return WebhookError.EmptyTenantId;

        let w = BinWriter.init(_.alloc);
        defer w.deinit();

        w.writeSlice(tenant_id)?;

        // Count endpoints & dead letters for this tenant
        let ep_count: usize = 0;
        let ei: usize = 0;
        while (ei < _.endpoints.items.len) {
            if (std.mem.eql(u8, _.endpoints.items[ei].tenant_id, tenant_id)) {
                ep_count += 1;
            }
            ei += 1;
        }

        let dl_count: usize = 0;
        let li: usize = 0;
        while (li < _.dead_letters.items.len) {
            if (std.mem.eql(u8, _.dead_letters.items[li].tenant_id, tenant_id)) {
                dl_count += 1;
            }
            li += 1;
        }

        if (ep_count > 65535 || dl_count > 65535) return WebhookError.InvalidArchive;

        w.writeU16(ep_count as u16)?;
        w.writeU16(dl_count as u16)?;

        // Serialize endpoints
        let i: usize = 0;
        while (i < _.endpoints.items.len) {
            const ep = &_.endpoints.items[i];
            if (std.mem.eql(u8, ep.tenant_id, tenant_id)) {
                w.writeSlice(ep.endpoint_id)?;
                w.writeSlice(ep.url)?;
                w.writeSlice(ep.secret)?;
                w.writeU8(ep.status.toU8())?;
                w.writeU32(ep.consecutive_failures)?;
                w.writeU64(ep.total_enqueued)?;
                w.writeU64(ep.total_succeeded)?;
                w.writeU64(ep.total_failed)?;
                w.writeU64(ep.total_dead_lettered)?;
                w.writeU64(ep.circuit_opened_count)?;

                // RetryPolicy
                w.writeU32(ep.retry_policy.max_attempts)?;
                w.writeU64(ep.retry_policy.base_delay_ms)?;
                w.writeU64(ep.retry_policy.max_delay_ms)?;
                w.writeU32(ep.retry_policy.jitter_bps)?;
                w.writeU32(ep.retry_policy.circuit_breaker_threshold)?;

                // Event filters
                w.writeU16(ep.event_filters.items.len as u16)?;
                let fi: usize = 0;
                while (fi < ep.event_filters.items.len) {
                    w.writeSlice(ep.event_filters.items[fi])?;
                    fi += 1;
                }
            }
            i += 1;
        }

        // Serialize dead letters
        let j: usize = 0;
        while (j < _.dead_letters.items.len) {
            const dl = &_.dead_letters.items[j];
            if (std.mem.eql(u8, dl.tenant_id, tenant_id)) {
                w.writeU64(dl.dead_letter_id)?;
                w.writeU64(dl.original_delivery_id)?;
                w.writeSlice(dl.endpoint_id)?;
                w.writeSlice(dl.event_type)?;
                w.writeSlice(dl.payload)?;
                w.writeU32(dl.attempts)?;
                w.writeU16(dl.last_http_status)?;
                w.writeSlice(dl.last_error)?;
                w.writeU64(dl.failed_at_ms)?;
            }
            j += 1;
        }

        const raw = w.buf.items;
        const raw_hash = fnv1a64(raw);

        const compressed = zstdCompressWithLevel(_.alloc, raw, _.zstd_level, true) catch {
            return WebhookError.CompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(compressed);
            }
        }

        const comp_hash = fnv1a64(compressed);
        let frame = unsafe { out_alloc.alloc(u8, WHK_HEADER_SIZE + compressed.len) } catch {
            return WebhookError.OutOfMemory;
        };

        @memcpy(frame[0..4], WHK_MAGIC);
        frame[4] = WHK_VERSION;
        frame[5] = WHK_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12], raw.len as u32, .little);
        std.mem.writeInt(u32, frame[12..16], compressed.len as u32, .little);
        std.mem.writeInt(u16, frame[16..18], ep_count as u16, .little);
        std.mem.writeInt(u16, frame[18..20], dl_count as u16, .little);
        std.mem.writeInt(u64, frame[20..28], raw_hash, .little);
        std.mem.writeInt(u64, frame[28..36], comp_hash, .little);
        @memcpy(frame[WHK_HEADER_SIZE..], compressed);

        return frame;
    }

    pub fn importTenantArchive(*_, archive: []const u8): RestoreReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.max_archive_bytes) {
            return WebhookError.InvalidArchive;
        }

        const raw = zstdDecompress(_.alloc, archive[WHK_HEADER_SIZE..], _.max_archive_bytes) catch {
            return WebhookError.DecompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(raw);
            }
        }

        if (raw.len != (hdr.raw_size as usize)) {
            return WebhookError.InvalidArchive;
        }
        if (fnv1a64(raw) != hdr.raw_fnv1a64) {
            return WebhookError.ChecksumMismatch;
        }

        let rd = BinReader.init(raw);
        const tenant_id = rd.readSlice()?;
        if (tenant_id.len == 0) return WebhookError.InvalidArchive;

        const ep_count = (rd.readU16()?) as usize;
        const dl_count = (rd.readU16()?) as usize;
        if (ep_count != (hdr.endpoint_count as usize) || dl_count != (hdr.dead_letter_count as usize)) {
            return WebhookError.InvalidArchive;
        }

        // Stage endpoints and dead letters before mutating hub state
        let staged_eps = ManagedVec<EndpointRecord>.init(_.alloc);
        errdefer {
            let si: usize = 0;
            while (si < staged_eps.items.len) {
                staged_eps.items[si].deinit(_.alloc);
                si += 1;
            }
            staged_eps.deinit();
        }

        let staged_dls = ManagedVec<DeadLetterRecord>.init(_.alloc);
        errdefer {
            let sj: usize = 0;
            while (sj < staged_dls.items.len) {
                staged_dls.items[sj].deinit(_.alloc);
                sj += 1;
            }
            staged_dls.deinit();
        }

        let i: usize = 0;
        while (i < ep_count) {
            const eid = rd.readSlice()?;
            const url = rd.readSlice()?;
            const secret = rd.readSlice()?;
            if (eid.len == 0 || secret.len == 0) return WebhookError.InvalidArchive;

            * = validateWebhookUrl(url, UrlValidationOptions {
                allow_insecure_http_for_test: _.allow_insecure_http_for_test,
            })?;

            const status = EndpointStatus.fromU8(rd.readU8()?)?;
            const consec_fail = rd.readU32()?;
            const tot_enq = rd.readU64()?;
            const tot_ok = rd.readU64()?;
            const tot_fail = rd.readU64()?;
            const tot_dl = rd.readU64()?;
            const cb_open = rd.readU64()?;

            const policy = RetryPolicy {
                max_attempts: rd.readU32()?,
                base_delay_ms: rd.readU64()?,
                max_delay_ms: rd.readU64()?,
                jitter_bps: rd.readU32()?,
                circuit_breaker_threshold: rd.readU32()?,
            };
            policy.validate()?;

            const filter_count = (rd.readU16()?) as usize;
            let rec = EndpointRecord.init(_.alloc, eid, tenant_id, url, secret, &.{}, policy)?;
            errdefer rec.deinit(_.alloc);
            rec.status = status;
            rec.consecutive_failures = consec_fail;
            rec.total_enqueued = tot_enq;
            rec.total_succeeded = tot_ok;
            rec.total_failed = tot_fail;
            rec.total_dead_lettered = tot_dl;
            rec.circuit_opened_count = cb_open;

            let fi: usize = 0;
            while (fi < filter_count) {
                const flt = rd.readSlice()?;
                if (flt.len > 0) {
                    const fc = dupSlice(_.alloc, flt)?;
                    rec.event_filters.push(fc) catch {
                        freeSlice(_.alloc, fc);
                        return WebhookError.OutOfMemory;
                    };
                }
                fi += 1;
            }

            staged_eps.push(rec) catch return WebhookError.OutOfMemory;
            i += 1;
        }

        let max_dl_id: u64 = 0;
        let max_del_id: u64 = 0;
        let j: usize = 0;
        while (j < dl_count) {
            const dl_id = rd.readU64()?;
            const orig_did = rd.readU64()?;
            const eid = rd.readSlice()?;
            const et = rd.readSlice()?;
            const pl = rd.readSlice()?;
            const attempts = rd.readU32()?;
            const http_status = rd.readU16()?;
            const last_err = rd.readSlice()?;
            const failed_at = rd.readU64()?;

            let dl = DeadLetterRecord.init(
                _.alloc,
                dl_id,
                orig_did,
                tenant_id,
                eid,
                et,
                pl,
                attempts,
                http_status,
                last_err,
                failed_at,
            )?;
            errdefer dl.deinit(_.alloc);

            if (dl_id > max_dl_id) max_dl_id = dl_id;
            if (orig_did > max_del_id) max_del_id = orig_did;

            staged_dls.push(dl) catch return WebhookError.OutOfMemory;
            j += 1;
        }

        if (rd.pos != raw.len) return WebhookError.InvalidArchive;

        // Pre-reserve capacity so the commit phase is infallible
        _.endpoints.ensureUnusedCapacity(staged_eps.items.len) catch return WebhookError.OutOfMemory;
        _.dead_letters.ensureUnusedCapacity(staged_dls.items.len) catch return WebhookError.OutOfMemory;

        // Remove existing endpoints & dead letters for this tenant (tenant-scoped atomic replace)
        let rem_e: usize = 0;
        while (rem_e < _.endpoints.items.len) {
            if (std.mem.eql(u8, _.endpoints.items[rem_e].tenant_id, tenant_id)) {
                if (old_ep := _.endpoints.orderedRemove(rem_e)) {
                    let mut_ep = old_ep;
                    mut_ep.deinit(_.alloc);
                }
            } else {
                rem_e += 1;
            }
        }

        let rem_l: usize = 0;
        while (rem_l < _.dead_letters.items.len) {
            if (std.mem.eql(u8, _.dead_letters.items[rem_l].tenant_id, tenant_id)) {
                if (old_dl := _.dead_letters.orderedRemove(rem_l)) {
                    let mut_dl = old_dl;
                    mut_dl.deinit(_.alloc);
                }
            } else {
                rem_l += 1;
            }
        }

        // Move staged items into hub
        let ce: usize = 0;
        while (ce < staged_eps.items.len) {
            _.endpoints.appendAssumeCapacity(staged_eps.items[ce]);
            ce += 1;
        }
        staged_eps.clear();
        staged_eps.deinit();

        let cl: usize = 0;
        while (cl < staged_dls.items.len) {
            _.dead_letters.appendAssumeCapacity(staged_dls.items[cl]);
            cl += 1;
        }
        staged_dls.clear();
        staged_dls.deinit();

        if (max_dl_id >= _.next_dead_letter_id) {
            _.next_dead_letter_id = max_dl_id + 1;
        }
        if (max_del_id >= _.next_delivery_id) {
            _.next_delivery_id = max_del_id + 1;
        }

        return RestoreReport {
            endpoints_restored: ep_count,
            dead_letters_restored: dl_count,
            raw_size: raw.len,
            compressed_size: hdr.compressed_size as usize,
            compression_ratio_bps: hdr.compressionRatioBps(),
        };
    }
}
