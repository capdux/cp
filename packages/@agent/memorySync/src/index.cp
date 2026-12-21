// @agent/memorySync — Pure-CP, zero-FFI cross-platform multi-tenant Hot/Warm/Cold
// tiered agent memory compressor and archive manager for ultra-low-RAM Capdux hosting.
//
// Architecture:
//   1. Three-Tier Memory Lifecycle (`MemoryTier`: `Hot` / `Warm` / `Cold`):
//      - `Hot`: Plaintext raw bytes (active conversation context, tool working sets) resident
//        in RAM for zero-latency reads and writes.
//      - `Warm`: Cross-platform application-layer RFC 8878 Zstd compressed memory pool via
//        `cap:pack` (100% portable across Linux/macOS/Windows without OS zswap). Idle tenant
//        entries are compressed in-place and original plaintext heap buffers are immediately freed.
//      - `Cold`: Self-verifying `"AMS1"` binary archive frames (containing `tenant_id`,
//        `entry_key`, version, raw & full-frame FNV-1a checksums, and Zstd payload) ready for
//        batch export to SQLite / object storage and complete heap eviction, with transparent
//        on-demand wake-up via `hydrateColdFrame`.
//   2. Watermark & Idle-TTL Tiering Scheduler (`TieredMemoryPool`):
//      - Configurable `hot_budget_bytes`, `warm_budget_bytes`, `hot_idle_ttl_ms`,
//        `warm_idle_ttl_ms`, and per-tenant Zstd compression levels (default Warm=3, Cold=6).
//      - `put` / `get` (transparent Warm -> Hot promotion on read with LRU refresh) / `tick`
//        (priority-aware LRU demotion `Hot -> Warm` and `Warm -> Cold` eviction).
//      - Strict `tenant_id` isolation (`deleteTenant`, `tenantStats`, `exportColdFrames`).
//   3. Real-Time RAM Savings Observability (`PoolMetrics` / `TenantTierStats`):
//      - Tracks `hot_entries`, `warm_entries`, `cold_evicted_entries`, `hot_bytes`,
//        `warm_raw_bytes`, `warm_compressed_bytes`, `ram_saved_bytes`, and
//        `effective_compression_ratio`.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { ManagedVec, ManagedStringMap } from "cap:col";

pub const AMS_MAGIC: []const u8 = "AMS1";
pub const AMS_VERSION: u8 = 1;
pub const AMS_HEADER_SIZE: usize = 68;
pub const AMS_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_HOT_BUDGET_BYTES: usize = 64 * 1024 * 1024;
pub const DEFAULT_WARM_BUDGET_BYTES: usize = 256 * 1024 * 1024;
pub const DEFAULT_HOT_IDLE_TTL_MS: i64 = 30_000;
pub const DEFAULT_WARM_IDLE_TTL_MS: i64 = 300_000;
pub const DEFAULT_WARM_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_COLD_ZSTD_LEVEL: i32 = 6;
pub const DEFAULT_MAX_PAYLOAD_BYTES: usize = 64 * 1024 * 1024;

pub err MemorySyncError {
    OutOfMemory,
    EmptyTenantId,
    EmptyKey,
    PayloadTooLarge,
    EntryNotFound,
    TenantNotFound,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidColdFrame,
    UnsupportedFrameVersion,
    ChecksumMismatch,
    TenantMismatch,
}

// ============================================================================
// 1. Enums & Configuration Models
// ============================================================================

pub enum MemoryTier: u8 {
    Hot = 0,
    Warm = 1,
    Cold = 2,

    pub static fn fromU8(v: u8): MemoryTier! {
        return switch (v) {
            0 => .Hot,
            1 => .Warm,
            2 => .Cold,
            else => MemorySyncError.InvalidColdFrame,
        };
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Hot => "hot",
            .Warm => "warm",
            .Cold => "cold",
        };
    }
}

pub enum EntryPriority: u8 {
    Low = 0,
    Normal = 1,
    High = 2,
    Pinned = 3,

    pub static fn fromU8(v: u8): EntryPriority! {
        return switch (v) {
            0 => .Low,
            1 => .Normal,
            2 => .High,
            3 => .Pinned,
            else => MemorySyncError.InvalidColdFrame,
        };
    }

    pub fn rank(): u8 {
        return @intFromEnum(_);
    }

    pub fn asLabel(): []const u8 {
        return switch (_) {
            .Low => "low",
            .Normal => "normal",
            .High => "high",
            .Pinned => "pinned",
        };
    }
}

pub struct PoolConfig {
    pub hot_budget_bytes: usize = DEFAULT_HOT_BUDGET_BYTES,
    pub warm_budget_bytes: usize = DEFAULT_WARM_BUDGET_BYTES,
    pub hot_idle_ttl_ms: i64 = DEFAULT_HOT_IDLE_TTL_MS,
    pub warm_idle_ttl_ms: i64 = DEFAULT_WARM_IDLE_TTL_MS,
    pub zstd_level: i32 = DEFAULT_WARM_ZSTD_LEVEL,
    pub cold_zstd_level: i32 = DEFAULT_COLD_ZSTD_LEVEL,
    pub max_payload_bytes: usize = DEFAULT_MAX_PAYLOAD_BYTES,
    pub auto_enforce_budgets_on_put: bool = true,
}

pub struct TenantPolicy {
    pub warm_zstd_level: i32 = DEFAULT_WARM_ZSTD_LEVEL,
    pub cold_zstd_level: i32 = DEFAULT_COLD_ZSTD_LEVEL,
    pub hot_idle_ttl_ms: i64 = -1,
    pub warm_idle_ttl_ms: i64 = -1,
}

// ============================================================================
// 2. Internal Byte, Hashing & Serialization Helpers
// ============================================================================

const FNV_OFFSET_BASIS: u64 = 14695981039346656037;
const FNV_PRIME: u64 = 1099511628211;

pub fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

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

fn dupeOrEmpty(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) return &.{};
    return unsafe { alloc.dupe(u8, src) } catch return MemorySyncError.OutOfMemory;
}

fn freeIfNonEmpty(alloc: std.mem.Allocator, slice: []u8) {
    if (slice.len > 0) {
        unsafe {
            alloc.free(slice);
        }
    }
}

fn validateZstdLevel(level: i32): void! {
    if (level < 1 || level > 22) {
        return MemorySyncError.InvalidZstdLevel;
    }
}

fn buildCompositeKey(alloc: std.mem.Allocator, tenant_id: []const u8, entry_key: []const u8): []u8! {
    const total = tenant_id.len + 1 + entry_key.len;
    let buf = unsafe { alloc.alloc(u8, total) } catch return MemorySyncError.OutOfMemory;
    @memcpy(buf[0..tenant_id.len], tenant_id);
    buf[tenant_id.len] = 0;
    @memcpy(buf[(tenant_id.len + 1)..total], entry_key);
    return buf;
}

fn writeU32LeAt(dst: []u8, offset: usize, v: u32) {
    let tmp: [4]u8 = undefined;
    std.mem.writeInt(u32, &tmp, v, .little);
    @memcpy(dst[offset..(offset + 4)], &tmp);
}

fn writeU64LeAt(dst: []u8, offset: usize, v: u64) {
    let tmp: [8]u8 = undefined;
    std.mem.writeInt(u64, &tmp, v, .little);
    @memcpy(dst[offset..(offset + 8)], &tmp);
}

fn writeI64LeAt(dst: []u8, offset: usize, v: i64) {
    let tmp: [8]u8 = undefined;
    std.mem.writeInt(i64, &tmp, v, .little);
    @memcpy(dst[offset..(offset + 8)], &tmp);
}

fn readU32LeAt(src: []const u8, offset: usize): u32 {
    return std.mem.readInt(u32, src[offset..(offset + 4)][0..4], .little);
}

fn readU64LeAt(src: []const u8, offset: usize): u64 {
    return std.mem.readInt(u64, src[offset..(offset + 8)][0..8], .little);
}

fn readI64LeAt(src: []const u8, offset: usize): i64 {
    return std.mem.readInt(i64, src[offset..(offset + 8)][0..8], .little);
}

// ============================================================================
// 3. Cold Archive Frame ("AMS1") Wire Format & Self-Verification
// ============================================================================

/// Parsed metadata view of an `"AMS1"` Cold Archive Frame.
pub struct ColdFrameHeader {
    pub version: u8,
    pub priority: EntryPriority,
    pub zstd_level: i32,
    pub flags: u8,
    pub entry_version: u64,
    pub created_at_ms: i64,
    pub last_access_ms: i64,
    pub raw_len: usize,
    pub raw_checksum: u64,
    pub tenant_id: []const u8,
    pub entry_key: []const u8,
    pub compressed_payload: []const u8,
    pub frame_checksum: u64,
}

/// Owned `"AMS1"` Cold Archive Frame exported for SQLite / object storage persistence.
pub struct ColdArchiveFrame {
    pub tenant_id: []u8,
    pub entry_key: []u8,
    pub version: u64,
    pub raw_bytes: usize,
    pub compressed_bytes: usize,
    pub frame_bytes: []u8,

    pub fn compressionRatio(): f64 {
        if (_.compressed_bytes == 0) return 1.0;
        return (_.raw_bytes as f64) / (_.compressed_bytes as f64);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.tenant_id);
        freeIfNonEmpty(alloc, _.entry_key);
        freeIfNonEmpty(alloc, _.frame_bytes);
        _.tenant_id = &.{};
        _.entry_key = &.{};
        _.frame_bytes = &.{};
    }
}

/// Batch of exported `"AMS1"` Cold Archive Frames.
pub struct ColdFrameBatch {
    pub frames: ManagedVec<ColdArchiveFrame>,

    pub static fn init(alloc: std.mem.Allocator): ColdFrameBatch {
        return ColdFrameBatch { frames: ManagedVec<ColdArchiveFrame>.init(alloc) };
    }

    pub static fn empty(): ColdFrameBatch {
        return ColdFrameBatch { frames: ManagedVec<ColdArchiveFrame>.init(std.heap.page_allocator) };
    }

    pub fn len(): usize {
        return _.frames.items.len;
    }

    pub fn totalRawBytes(): usize {
        let sum: usize = 0;
        let i: usize = 0;
        while (i < _.frames.items.len) {
            sum += _.frames.items[i].raw_bytes;
            i += 1;
        }
        return sum;
    }

    pub fn totalFrameBytes(): usize {
        let sum: usize = 0;
        let i: usize = 0;
        while (i < _.frames.items.len) {
            sum += _.frames.items[i].frame_bytes.len;
            i += 1;
        }
        return sum;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.frames.items.len) {
            _.frames.items[i].deinit(alloc);
            i += 1;
        }
        _.frames.deinit();
    }
}

/// Decoded payload returned by `decodeColdFramePayload`.
pub struct DecodedColdFrame {
    pub tenant_id: []u8,
    pub entry_key: []u8,
    pub payload: []u8,
    pub entry_version: u64,
    pub priority: EntryPriority,
    pub created_at_ms: i64,
    pub last_access_ms: i64,
    pub raw_checksum: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.tenant_id);
        freeIfNonEmpty(alloc, _.entry_key);
        freeIfNonEmpty(alloc, _.payload);
        _.tenant_id = &.{};
        _.entry_key = &.{};
        _.payload = &.{};
    }
}

/// Encodes raw metadata + already-Zstd-compressed payload into a self-verifying `"AMS1"` frame.
fn buildAms1FrameBytes(
    alloc: std.mem.Allocator,
    tenant_id: []const u8,
    entry_key: []const u8,
    entry_version: u64,
    priority: EntryPriority,
    zstd_level: i32,
    created_at_ms: i64,
    last_access_ms: i64,
    raw_len: usize,
    raw_checksum: u64,
    compressed_payload: []const u8,
): []u8! {
    const total_len = AMS_HEADER_SIZE + tenant_id.len + entry_key.len + compressed_payload.len;
    let buf = unsafe { alloc.alloc(u8, total_len) } catch return MemorySyncError.OutOfMemory;

    // [0..4] magic, [4] version, [5] priority, [6] zstd_level, [7] flags
    @memcpy(buf[0..4], AMS_MAGIC);
    buf[4] = AMS_VERSION;
    buf[5] = @intFromEnum(priority);
    buf[6] = zstd_level as u8;
    buf[7] = AMS_FLAG_ZSTD;

    // [8..60] numeric metadata
    writeU64LeAt(buf, 8, entry_version);
    writeI64LeAt(buf, 16, created_at_ms);
    writeI64LeAt(buf, 24, last_access_ms);
    writeU64LeAt(buf, 32, raw_len as u64);
    writeU64LeAt(buf, 40, raw_checksum);
    writeU32LeAt(buf, 48, tenant_id.len as u32);
    writeU32LeAt(buf, 52, entry_key.len as u32);
    writeU32LeAt(buf, 56, compressed_payload.len as u32);

    // [68..] body: tenant_id + entry_key + compressed_payload
    let pos: usize = AMS_HEADER_SIZE;
    @memcpy(buf[pos..(pos + tenant_id.len)], tenant_id);
    pos += tenant_id.len;
    @memcpy(buf[pos..(pos + entry_key.len)], entry_key);
    pos += entry_key.len;
    if (compressed_payload.len > 0) {
        @memcpy(buf[pos..(pos + compressed_payload.len)], compressed_payload);
    }

    // [60..68] full-frame FNV-1a checksum over header[0..60] + body[68..]
    let frame_hash = fnv1a64Update(FNV_OFFSET_BASIS, buf[0..60]);
    frame_hash = fnv1a64Update(frame_hash, buf[AMS_HEADER_SIZE..total_len]);
    writeU64LeAt(buf, 60, frame_hash);

    return buf;
}

/// Encodes plaintext payload directly into an `"AMS1"` Cold Archive Frame using RFC 8878 Zstd.
pub fn encodeColdFrame(
    alloc: std.mem.Allocator,
    tenant_id: []const u8,
    entry_key: []const u8,
    payload: []const u8,
    entry_version: u64,
    priority: EntryPriority,
    created_at_ms: i64,
    last_access_ms: i64,
    zstd_level: i32,
): ColdArchiveFrame! {
    if (tenant_id.len == 0) return MemorySyncError.EmptyTenantId;
    if (entry_key.len == 0) return MemorySyncError.EmptyKey;
    validateZstdLevel(zstd_level)?;

    const raw_checksum = fnv1a64(payload);
    const compressed = zstdCompressWithLevel(alloc, payload, zstd_level, true) catch {
        return MemorySyncError.CompressionFailed;
    };
    defer {
        unsafe {
            alloc.free(compressed);
        }
    }

    const frame_bytes = buildAms1FrameBytes(
        alloc,
        tenant_id,
        entry_key,
        entry_version,
        priority,
        zstd_level,
        created_at_ms,
        last_access_ms,
        payload.len,
        raw_checksum,
        compressed,
    )?;
    errdefer {
        unsafe {
            alloc.free(frame_bytes);
        }
    }

    const tenant_copy = dupeOrEmpty(alloc, tenant_id)?;
    errdefer freeIfNonEmpty(alloc, tenant_copy);
    const key_copy = dupeOrEmpty(alloc, entry_key)?;

    return ColdArchiveFrame {
        tenant_id: tenant_copy,
        entry_key: key_copy,
        version: entry_version,
        raw_bytes: payload.len,
        compressed_bytes: compressed.len,
        frame_bytes: frame_bytes,
    };
}

/// Validates `"AMS1"` magic, version, structural bounds, and full-frame FNV-1a checksum
/// without decompressing the payload.
pub fn inspectColdFrameHeader(frame_bytes: []const u8): ColdFrameHeader! {
    if (frame_bytes.len < AMS_HEADER_SIZE) {
        return MemorySyncError.InvalidColdFrame;
    }
    if (!std.mem.eql(u8, frame_bytes[0..4], AMS_MAGIC)) {
        return MemorySyncError.InvalidColdFrame;
    }
    const ver = frame_bytes[4];
    if (ver != AMS_VERSION) {
        return MemorySyncError.UnsupportedFrameVersion;
    }

    const priority = EntryPriority.fromU8(frame_bytes[5])?;
    const zstd_level = frame_bytes[6] as i32;
    const flags = frame_bytes[7];
    if ((flags & AMS_FLAG_ZSTD) == 0) {
        return MemorySyncError.InvalidColdFrame;
    }

    const entry_version = readU64LeAt(frame_bytes, 8);
    const created_at_ms = readI64LeAt(frame_bytes, 16);
    const last_access_ms = readI64LeAt(frame_bytes, 24);
    const raw_len_u64 = readU64LeAt(frame_bytes, 32);
    const raw_checksum = readU64LeAt(frame_bytes, 40);
    const tenant_len = readU32LeAt(frame_bytes, 48) as usize;
    const key_len = readU32LeAt(frame_bytes, 52) as usize;
    const comp_len = readU32LeAt(frame_bytes, 56) as usize;
    const stored_frame_checksum = readU64LeAt(frame_bytes, 60);

    if (tenant_len == 0 || key_len == 0) {
        return MemorySyncError.InvalidColdFrame;
    }

    // Overflow-safe exact length check
    const expected_body = tenant_len + key_len + comp_len;
    if (frame_bytes.len != AMS_HEADER_SIZE + expected_body) {
        return MemorySyncError.InvalidColdFrame;
    }

    // Verify full-frame checksum before trusting any slices or decompressing
    let computed_hash = fnv1a64Update(FNV_OFFSET_BASIS, frame_bytes[0..60]);
    computed_hash = fnv1a64Update(computed_hash, frame_bytes[AMS_HEADER_SIZE..frame_bytes.len]);
    if (computed_hash != stored_frame_checksum) {
        return MemorySyncError.ChecksumMismatch;
    }

    const tenant_start = AMS_HEADER_SIZE;
    const key_start = tenant_start + tenant_len;
    const comp_start = key_start + key_len;

    return ColdFrameHeader {
        version: ver,
        priority: priority,
        zstd_level: zstd_level,
        flags: flags,
        entry_version: entry_version,
        created_at_ms: created_at_ms,
        last_access_ms: last_access_ms,
        raw_len: raw_len_u64 as usize,
        raw_checksum: raw_checksum,
        tenant_id: frame_bytes[tenant_start..key_start],
        entry_key: frame_bytes[key_start..comp_start],
        compressed_payload: frame_bytes[comp_start..frame_bytes.len],
        frame_checksum: stored_frame_checksum,
    };
}

/// Validates and decompresses an `"AMS1"` Cold Archive Frame, verifying both full-frame
/// integrity and post-decompression plaintext length + FNV-1a checksum.
pub fn decodeColdFramePayload(
    alloc: std.mem.Allocator,
    frame_bytes: []const u8,
    max_payload_bytes: usize,
): DecodedColdFrame! {
    const hdr = inspectColdFrameHeader(frame_bytes)?;
    if (hdr.raw_len > max_payload_bytes) {
        return MemorySyncError.PayloadTooLarge;
    }

    const plain = zstdDecompress(alloc, hdr.compressed_payload, max_payload_bytes) catch {
        return MemorySyncError.DecompressionFailed;
    };
    errdefer {
        unsafe {
            alloc.free(plain);
        }
    }

    if (plain.len != hdr.raw_len) {
        return MemorySyncError.ChecksumMismatch;
    }
    if (fnv1a64(plain) != hdr.raw_checksum) {
        return MemorySyncError.ChecksumMismatch;
    }

    const tenant_copy = dupeOrEmpty(alloc, hdr.tenant_id)?;
    errdefer freeIfNonEmpty(alloc, tenant_copy);
    const key_copy = dupeOrEmpty(alloc, hdr.entry_key)?;

    return DecodedColdFrame {
        tenant_id: tenant_copy,
        entry_key: key_copy,
        payload: plain,
        entry_version: hdr.entry_version,
        priority: hdr.priority,
        created_at_ms: hdr.created_at_ms,
        last_access_ms: hdr.last_access_ms,
        raw_checksum: hdr.raw_checksum,
    };
}

// ============================================================================
// 4. Operation Results & Real-Time Observability Structs
// ============================================================================

pub struct GetResult {
    pub payload: []u8,
    pub version: u64,
    pub previous_tier: MemoryTier,
    pub promoted_from_warm: bool,
    pub priority: EntryPriority,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.payload);
        _.payload = &.{};
    }
}

pub struct HydrateSummary {
    pub tenant_id: []u8,
    pub entry_key: []u8,
    pub version: u64,
    pub raw_bytes: usize,
    pub frame_bytes: usize,
    pub priority: EntryPriority,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.tenant_id);
        freeIfNonEmpty(alloc, _.entry_key);
        _.tenant_id = &.{};
        _.entry_key = &.{};
    }
}

pub struct TickReport {
    pub demoted_hot_to_warm: usize = 0,
    pub evicted_warm_to_cold: usize = 0,
    pub bytes_compressed_from_hot: usize = 0,
    pub bytes_saved_in_warm: usize = 0,
    pub bytes_freed_to_cold: usize = 0,
}

pub struct PoolMetrics {
    pub hot_entries: usize = 0,
    pub warm_entries: usize = 0,
    pub cold_evicted_entries: usize = 0,
    pub pending_cold_frames: usize = 0,
    pub total_tenants: usize = 0,
    pub hot_bytes: usize = 0,
    pub warm_raw_bytes: usize = 0,
    pub warm_compressed_bytes: usize = 0,
    pub cold_raw_bytes: usize = 0,
    pub cold_archived_bytes: usize = 0,
    pub ram_saved_bytes: usize = 0,
    pub effective_compression_ratio: f64 = 1.0,
    pub ram_savings_percent: f64 = 0.0,
    pub total_puts: u64 = 0,
    pub total_hot_hits: u64 = 0,
    pub total_warm_hits: u64 = 0,
    pub total_warm_promotions: u64 = 0,
    pub total_hot_to_warm: u64 = 0,
    pub total_warm_to_cold: u64 = 0,
    pub total_cold_hydrations: u64 = 0,
}

pub struct TenantTierStats {
    pub hot_entries: usize = 0,
    pub warm_entries: usize = 0,
    pub cold_evicted_entries: usize = 0,
    pub pending_cold_frames: usize = 0,
    pub hot_bytes: usize = 0,
    pub warm_raw_bytes: usize = 0,
    pub warm_compressed_bytes: usize = 0,
    pub cold_raw_bytes: usize = 0,
    pub ram_saved_bytes: usize = 0,
    pub effective_compression_ratio: f64 = 1.0,
}

pub struct KeyList {
    pub keys: ManagedVec<[]u8>,

    pub static fn empty(): KeyList {
        return KeyList { keys: ManagedVec<[]u8>.init(std.heap.page_allocator) };
    }

    pub fn len(): usize {
        return _.keys.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.keys.items.len) {
            freeIfNonEmpty(alloc, _.keys.items[i]);
            i += 1;
        }
        _.keys.deinit();
    }
}

// ============================================================================
// 5. Internal Entry & Accounting Structures
// ============================================================================

struct MemoryEntry {
    composite_key: []u8,
    tenant_id: []u8,
    entry_key: []u8,
    tier: MemoryTier,
    priority: EntryPriority,
    version: u64,
    created_at_ms: i64,
    last_access_ms: i64,
    raw_len: usize,
    raw_checksum: u64,
    hot_data: []u8,
    warm_data: []u8,
    warm_zstd_level: i32,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.composite_key);
        freeIfNonEmpty(alloc, _.tenant_id);
        freeIfNonEmpty(alloc, _.entry_key);
        freeIfNonEmpty(alloc, _.hot_data);
        freeIfNonEmpty(alloc, _.warm_data);
        _.composite_key = &.{};
        _.tenant_id = &.{};
        _.entry_key = &.{};
        _.hot_data = &.{};
        _.warm_data = &.{};
    }
}

struct TenantColdCounter {
    tenant_id: []u8,
    cold_evicted_entries: usize = 0,
    cold_raw_bytes: usize = 0,
    cold_archived_bytes: usize = 0,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.tenant_id);
        _.tenant_id = &.{};
    }
}

struct TenantPolicyEntry {
    tenant_id: []u8,
    policy: TenantPolicy,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeIfNonEmpty(alloc, _.tenant_id);
        _.tenant_id = &.{};
    }
}

struct DemoteCandidate {
    idx: usize,
    priority_rank: u8,
    last_access_ms: i64,
}

fn candidateLessThan(_ctx: void, a: DemoteCandidate, b: DemoteCandidate): bool {
    * = _ctx;
    if (a.priority_rank != b.priority_rank) {
        return a.priority_rank < b.priority_rank;
    }
    if (a.last_access_ms != b.last_access_ms) {
        return a.last_access_ms < b.last_access_ms;
    }
    return a.idx < b.idx;
}

// ============================================================================
// 6. TieredMemoryPool — Multi-Tenant Hot / Warm / Cold Manager
// ============================================================================

pub struct TieredMemoryPool {
    alloc: std.mem.Allocator,
    config: PoolConfig,
    entries: ManagedVec<MemoryEntry>,
    index_map: ManagedStringMap<usize>,
    pending_cold: ManagedVec<ColdArchiveFrame>,
    cold_counters: ManagedVec<TenantColdCounter>,
    cold_counter_map: ManagedStringMap<usize>,
    tenant_policies: ManagedVec<TenantPolicyEntry>,
    policy_map: ManagedStringMap<usize>,

    // Real-time O(1) global byte & entry counters
    hot_entries: usize,
    warm_entries: usize,
    cold_evicted_entries: usize,
    hot_bytes: usize,
    warm_raw_bytes: usize,
    warm_compressed_bytes: usize,
    cold_raw_bytes: usize,
    cold_archived_bytes: usize,

    // Lifetime telemetry counters
    total_puts: u64,
    total_hot_hits: u64,
    total_warm_hits: u64,
    total_warm_promotions: u64,
    total_hot_to_warm: u64,
    total_warm_to_cold: u64,
    total_cold_hydrations: u64,

    active: bool,

    pub static fn init(alloc: std.mem.Allocator): TieredMemoryPool {
        return TieredMemoryPool {
            alloc: alloc,
            config: PoolConfig {},
            entries: ManagedVec<MemoryEntry>.init(alloc),
            index_map: ManagedStringMap<usize>.init(alloc),
            pending_cold: ManagedVec<ColdArchiveFrame>.init(alloc),
            cold_counters: ManagedVec<TenantColdCounter>.init(alloc),
            cold_counter_map: ManagedStringMap<usize>.init(alloc),
            tenant_policies: ManagedVec<TenantPolicyEntry>.init(alloc),
            policy_map: ManagedStringMap<usize>.init(alloc),
            hot_entries: 0,
            warm_entries: 0,
            cold_evicted_entries: 0,
            hot_bytes: 0,
            warm_raw_bytes: 0,
            warm_compressed_bytes: 0,
            cold_raw_bytes: 0,
            cold_archived_bytes: 0,
            total_puts: 0,
            total_hot_hits: 0,
            total_warm_hits: 0,
            total_warm_promotions: 0,
            total_hot_to_warm: 0,
            total_warm_to_cold: 0,
            total_cold_hydrations: 0,
            active: true,
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: PoolConfig): TieredMemoryPool! {
        validateZstdLevel(config.zstd_level)?;
        validateZstdLevel(config.cold_zstd_level)?;
        let pool = TieredMemoryPool.init(alloc);
        pool.config = config;
        return pool;
    }

    ~init() {
        if (_.active) {
            _.index_map.deinit();
            let i: usize = 0;
            while (i < _.entries.items.len) {
                _.entries.items[i].deinit(_.alloc);
                i += 1;
            }
            _.entries.deinit();

            let j: usize = 0;
            while (j < _.pending_cold.items.len) {
                _.pending_cold.items[j].deinit(_.alloc);
                j += 1;
            }
            _.pending_cold.deinit();

            _.cold_counter_map.deinit();
            let k: usize = 0;
            while (k < _.cold_counters.items.len) {
                _.cold_counters.items[k].deinit(_.alloc);
                k += 1;
            }
            _.cold_counters.deinit();

            _.policy_map.deinit();
            let p: usize = 0;
            while (p < _.tenant_policies.items.len) {
                _.tenant_policies.items[p].deinit(_.alloc);
                p += 1;
            }
            _.tenant_policies.deinit();

            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    // ------------------------------------------------------------------------
    // Per-Tenant Policy Management
    // ------------------------------------------------------------------------

    pub fn setTenantPolicy(*_, tenant_id: []const u8, policy: TenantPolicy): void! {
        if (tenant_id.len == 0) return MemorySyncError.EmptyTenantId;
        validateZstdLevel(policy.warm_zstd_level)?;
        validateZstdLevel(policy.cold_zstd_level)?;

        if (idx := _.policy_map.get(tenant_id)) {
            _.tenant_policies.items[idx].policy = policy;
            return;
        }

        const owned_tid = dupeOrEmpty(_.alloc, tenant_id)?;
        errdefer freeIfNonEmpty(_.alloc, owned_tid);

        const idx = _.tenant_policies.items.len;
        _.tenant_policies.push(TenantPolicyEntry {
            tenant_id: owned_tid,
            policy: policy,
        }) catch return MemorySyncError.OutOfMemory;

        _.policy_map.put(_.tenant_policies.items[idx].tenant_id, idx) catch {
            let popped = _.tenant_policies.pop();
            if (*item := popped) { item.deinit(_.alloc); }
            return MemorySyncError.OutOfMemory;
        };
    }

    pub fn getTenantPolicy(tenant_id: []const u8): TenantPolicy {
        if (idx := _.policy_map.get(tenant_id)) {
            return _.tenant_policies.items[idx].policy;
        }
        return TenantPolicy {
            warm_zstd_level: _.config.zstd_level,
            cold_zstd_level: _.config.cold_zstd_level,
            hot_idle_ttl_ms: _.config.hot_idle_ttl_ms,
            warm_idle_ttl_ms: _.config.warm_idle_ttl_ms,
        };
    }

    fn effectiveWarmLevel(tenant_id: []const u8): i32 {
        if (idx := _.policy_map.get(tenant_id)) {
            return _.tenant_policies.items[idx].policy.warm_zstd_level;
        }
        return _.config.zstd_level;
    }

    fn effectiveColdLevel(tenant_id: []const u8): i32 {
        if (idx := _.policy_map.get(tenant_id)) {
            return _.tenant_policies.items[idx].policy.cold_zstd_level;
        }
        return _.config.cold_zstd_level;
    }

    fn effectiveHotTtlMs(tenant_id: []const u8): i64 {
        if (idx := _.policy_map.get(tenant_id)) {
            const ttl = _.tenant_policies.items[idx].policy.hot_idle_ttl_ms;
            if (ttl >= 0) return ttl;
        }
        return _.config.hot_idle_ttl_ms;
    }

    fn effectiveWarmTtlMs(tenant_id: []const u8): i64 {
        if (idx := _.policy_map.get(tenant_id)) {
            const ttl = _.tenant_policies.items[idx].policy.warm_idle_ttl_ms;
            if (ttl >= 0) return ttl;
        }
        return _.config.warm_idle_ttl_ms;
    }

    // ------------------------------------------------------------------------
    // Internal Index & Cold Counter Helpers
    // ------------------------------------------------------------------------

    fn findEntryIndex(tenant_id: []const u8, entry_key: []const u8): usize? {
        const total = tenant_id.len + 1 + entry_key.len;
        if (total <= 256) {
            let stack_buf: [256]u8 = undefined;
            @memcpy(stack_buf[0..tenant_id.len], tenant_id);
            stack_buf[tenant_id.len] = 0;
            @memcpy(stack_buf[(tenant_id.len + 1)..total], entry_key);
            return _.index_map.get(stack_buf[0..total]);
        }
        const heap_key = buildCompositeKey(_.alloc, tenant_id, entry_key) catch return null;
        defer freeIfNonEmpty(_.alloc, heap_key);
        return _.index_map.get(heap_key);
    }

    fn getOrCreateColdCounter(*_, tenant_id: []const u8): usize! {
        if (idx := _.cold_counter_map.get(tenant_id)) {
            return idx;
        }
        const owned_tid = dupeOrEmpty(_.alloc, tenant_id)?;
        errdefer freeIfNonEmpty(_.alloc, owned_tid);

        const idx = _.cold_counters.items.len;
        _.cold_counters.push(TenantColdCounter {
            tenant_id: owned_tid,
        }) catch return MemorySyncError.OutOfMemory;

        _.cold_counter_map.put(_.cold_counters.items[idx].tenant_id, idx) catch {
            let popped = _.cold_counters.pop();
            if (*item := popped) { item.deinit(_.alloc); }
            return MemorySyncError.OutOfMemory;
        };
        return idx;
    }

    fn removeEntryAt(*_, idx: usize) {
        const last_idx = _.entries.items.len - 1;
        // Decrement tier accounting before removal
        let target = &_.entries.items[idx];
        if (target.tier == .Hot) {
            _.hot_entries -= 1;
            _.hot_bytes -= target.hot_data.len;
        } else if (target.tier == .Warm) {
            _.warm_entries -= 1;
            _.warm_raw_bytes -= target.raw_len;
            _.warm_compressed_bytes -= target.warm_data.len;
        }

        * = _.index_map.remove(target.composite_key);
        target.deinit(_.alloc);

        if (idx != last_idx) {
            const moved = _.entries.items[last_idx];
            _.entries.items[idx] = moved;
            _.index_map.put(moved.composite_key, idx) catch {};
        }
        * = _.entries.pop();
    }

    // ------------------------------------------------------------------------
    // Core Tier Transitions: Hot -> Warm -> Cold
    // ------------------------------------------------------------------------

    fn demoteIndexToWarm(*_, idx: usize): usize! {
        let entry = &_.entries.items[idx];
        if (entry.tier != .Hot) return 0;

        const level = _.effectiveWarmLevel(entry.tenant_id);
        const compressed = zstdCompressWithLevel(_.alloc, entry.hot_data, level, true) catch {
            return MemorySyncError.CompressionFailed;
        };

        const raw_bytes = entry.hot_data.len;
        const comp_bytes = compressed.len;

        // Immediately release plaintext heap memory
        freeIfNonEmpty(_.alloc, entry.hot_data);
        entry.hot_data = &.{};
        entry.warm_data = compressed;
        entry.warm_zstd_level = level;
        entry.tier = .Warm;

        // Update accounting
        _.hot_entries -= 1;
        _.hot_bytes -= raw_bytes;
        _.warm_entries += 1;
        _.warm_raw_bytes += raw_bytes;
        _.warm_compressed_bytes += comp_bytes;
        _.total_hot_to_warm += 1;

        return if (raw_bytes > comp_bytes) (raw_bytes - comp_bytes) else 0;
    }

    fn evictIndexToCold(*_, idx: usize): usize! {
        const entry = &_.entries.items[idx];
        const cold_level = _.effectiveColdLevel(entry.tenant_id);

        let frame_bytes: []u8 = undefined;
        let compressed_len: usize = 0;
        let freed_ram_bytes: usize = 0;

        if (entry.tier == .Hot) {
            const comp = zstdCompressWithLevel(_.alloc, entry.hot_data, cold_level, true) catch {
                return MemorySyncError.CompressionFailed;
            };
            defer freeIfNonEmpty(_.alloc, comp);
            compressed_len = comp.len;
            freed_ram_bytes = entry.hot_data.len;
            frame_bytes = buildAms1FrameBytes(
                _.alloc,
                entry.tenant_id,
                entry.entry_key,
                entry.version,
                entry.priority,
                cold_level,
                entry.created_at_ms,
                entry.last_access_ms,
                entry.raw_len,
                entry.raw_checksum,
                comp,
            )?;
        } else if (entry.tier == .Warm) {
            freed_ram_bytes = entry.warm_data.len;
            if (entry.warm_zstd_level == cold_level) {
                // Zero-recompression fast path when Warm level matches Cold level
                compressed_len = entry.warm_data.len;
                frame_bytes = buildAms1FrameBytes(
                    _.alloc,
                    entry.tenant_id,
                    entry.entry_key,
                    entry.version,
                    entry.priority,
                    cold_level,
                    entry.created_at_ms,
                    entry.last_access_ms,
                    entry.raw_len,
                    entry.raw_checksum,
                    entry.warm_data,
                )?;
            } else {
                // Recompress at stronger Cold level for archival density
                const plain = zstdDecompress(_.alloc, entry.warm_data, _.config.max_payload_bytes) catch {
                    return MemorySyncError.DecompressionFailed;
                };
                defer freeIfNonEmpty(_.alloc, plain);
                const comp = zstdCompressWithLevel(_.alloc, plain, cold_level, true) catch {
                    return MemorySyncError.CompressionFailed;
                };
                defer freeIfNonEmpty(_.alloc, comp);
                compressed_len = comp.len;
                frame_bytes = buildAms1FrameBytes(
                    _.alloc,
                    entry.tenant_id,
                    entry.entry_key,
                    entry.version,
                    entry.priority,
                    cold_level,
                    entry.created_at_ms,
                    entry.last_access_ms,
                    entry.raw_len,
                    entry.raw_checksum,
                    comp,
                )?;
            }
        } else {
            return 0;
        }
        errdefer freeIfNonEmpty(_.alloc, frame_bytes);

        const tenant_copy = dupeOrEmpty(_.alloc, entry.tenant_id)?;
        errdefer freeIfNonEmpty(_.alloc, tenant_copy);
        const key_copy = dupeOrEmpty(_.alloc, entry.entry_key)?;
        errdefer freeIfNonEmpty(_.alloc, key_copy);

        const counter_idx = _.getOrCreateColdCounter(entry.tenant_id)?;
        const raw_len = entry.raw_len;
        const frame_len = frame_bytes.len;

        _.pending_cold.push(ColdArchiveFrame {
            tenant_id: tenant_copy,
            entry_key: key_copy,
            version: entry.version,
            raw_bytes: raw_len,
            compressed_bytes: compressed_len,
            frame_bytes: frame_bytes,
        }) catch return MemorySyncError.OutOfMemory;

        // Update Cold counters and remove entry from Hot/Warm memory pool
        _.cold_counters.items[counter_idx].cold_evicted_entries += 1;
        _.cold_counters.items[counter_idx].cold_raw_bytes += raw_len;
        _.cold_counters.items[counter_idx].cold_archived_bytes += frame_len;
        _.cold_evicted_entries += 1;
        _.cold_raw_bytes += raw_len;
        _.cold_archived_bytes += frame_len;
        _.total_warm_to_cold += 1;

        _.removeEntryAt(idx);
        return freed_ram_bytes;
    }

    // ------------------------------------------------------------------------
    // Public CRUD & Promotion APIs
    // ------------------------------------------------------------------------

    /// Inserts or updates a tenant entry in the `Hot` tier, returning its monotonically
    /// increasing entry version. When `config.auto_enforce_budgets_on_put` is enabled,
    /// watermark pressure is automatically relieved by demoting older entries.
    pub fn put(
        *_,
        tenant_id: []const u8,
        key: []const u8,
        payload: []const u8,
        now_ms: i64,
        priority: EntryPriority,
    ): u64! {
        if (tenant_id.len == 0) return MemorySyncError.EmptyTenantId;
        if (key.len == 0) return MemorySyncError.EmptyKey;
        if (payload.len > _.config.max_payload_bytes) return MemorySyncError.PayloadTooLarge;

        const payload_copy = dupeOrEmpty(_.alloc, payload)?;
        errdefer freeIfNonEmpty(_.alloc, payload_copy);
        const checksum = fnv1a64(payload);

        let version: u64 = 1;

        if (idx := _.findEntryIndex(tenant_id, key)) {
            let entry = &_.entries.items[idx];
            if (entry.tier == .Hot) {
                _.hot_bytes -= entry.hot_data.len;
                freeIfNonEmpty(_.alloc, entry.hot_data);
            } else if (entry.tier == .Warm) {
                _.warm_entries -= 1;
                _.warm_raw_bytes -= entry.raw_len;
                _.warm_compressed_bytes -= entry.warm_data.len;
                freeIfNonEmpty(_.alloc, entry.warm_data);
                entry.warm_data = &.{};
                _.hot_entries += 1;
            }
            entry.tier = .Hot;
            entry.priority = priority;
            entry.version += 1;
            entry.last_access_ms = now_ms;
            entry.raw_len = payload.len;
            entry.raw_checksum = checksum;
            entry.hot_data = payload_copy;
            _.hot_bytes += payload_copy.len;
            version = entry.version;
        } else {
            const comp_key = buildCompositeKey(_.alloc, tenant_id, key)?;
            errdefer freeIfNonEmpty(_.alloc, comp_key);
            const tid_copy = dupeOrEmpty(_.alloc, tenant_id)?;
            errdefer freeIfNonEmpty(_.alloc, tid_copy);
            const key_copy = dupeOrEmpty(_.alloc, key)?;
            errdefer freeIfNonEmpty(_.alloc, key_copy);

            const new_idx = _.entries.items.len;
            _.entries.push(MemoryEntry {
                composite_key: comp_key,
                tenant_id: tid_copy,
                entry_key: key_copy,
                tier: .Hot,
                priority: priority,
                version: 1,
                created_at_ms: now_ms,
                last_access_ms: now_ms,
                raw_len: payload.len,
                raw_checksum: checksum,
                hot_data: payload_copy,
                warm_data: &.{},
                warm_zstd_level: _.effectiveWarmLevel(tenant_id),
            }) catch return MemorySyncError.OutOfMemory;

            _.index_map.put(_.entries.items[new_idx].composite_key, new_idx) catch {
                let popped = _.entries.pop();
                if (*item := popped) { item.deinit(_.alloc); }
                return MemorySyncError.OutOfMemory;
            };

            _.hot_entries += 1;
            _.hot_bytes += payload_copy.len;
            version = 1;
        }

        _.total_puts += 1;

        if (_.config.auto_enforce_budgets_on_put &&
            (_.hot_bytes > _.config.hot_budget_bytes || _.warm_compressed_bytes > _.config.warm_budget_bytes))
        {
            * = _.enforceBudgets(now_ms, tenant_id, key)?;
        }

        return version;
    }

    /// Reads an entry for `(tenant_id, key)`.
    /// - If in `Hot`: returns a freshly allocated copy and updates LRU timestamp.
    /// - If in `Warm`: transparently decompresses via Zstd, promotes back to `Hot`,
    ///   releases the Warm compressed buffer, updates LRU timestamp, and returns plaintext.
    pub fn get(
        *_,
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
        key: []const u8,
        now_ms: i64,
    ): GetResult! {
        if (tenant_id.len == 0) return MemorySyncError.EmptyTenantId;
        if (key.len == 0) return MemorySyncError.EmptyKey;

        const idx = _.findEntryIndex(tenant_id, key) orelse return MemorySyncError.EntryNotFound;
        let entry = &_.entries.items[idx];
        const prev_tier = entry.tier;

        if (entry.tier == .Hot) {
            const out = dupeOrEmpty(alloc, entry.hot_data)?;
            entry.last_access_ms = now_ms;
            _.total_hot_hits += 1;
            return GetResult {
                payload: out,
                version: entry.version,
                previous_tier: prev_tier,
                promoted_from_warm: false,
                priority: entry.priority,
            };
        }

        // Warm -> Hot transparent promotion
        const plain_internal = zstdDecompress(_.alloc, entry.warm_data, _.config.max_payload_bytes) catch {
            return MemorySyncError.DecompressionFailed;
        };
        errdefer freeIfNonEmpty(_.alloc, plain_internal);

        if (plain_internal.len != entry.raw_len || fnv1a64(plain_internal) != entry.raw_checksum) {
            return MemorySyncError.ChecksumMismatch;
        }

        const out = dupeOrEmpty(alloc, plain_internal)?;
        errdefer freeIfNonEmpty(alloc, out);

        // Swap Warm buffer for Hot buffer
        const old_warm_len = entry.warm_data.len;
        freeIfNonEmpty(_.alloc, entry.warm_data);
        entry.warm_data = &.{};
        entry.hot_data = plain_internal;
        entry.tier = .Hot;
        entry.last_access_ms = now_ms;

        _.warm_entries -= 1;
        _.warm_raw_bytes -= entry.raw_len;
        _.warm_compressed_bytes -= old_warm_len;
        _.hot_entries += 1;
        _.hot_bytes += entry.hot_data.len;
        _.total_warm_hits += 1;
        _.total_warm_promotions += 1;

        const version = entry.version;
        const prio = entry.priority;

        if (_.config.auto_enforce_budgets_on_put && _.hot_bytes > _.config.hot_budget_bytes) {
            * = _.enforceBudgets(now_ms, tenant_id, key)?;
        }

        return GetResult {
            payload: out,
            version: version,
            previous_tier: prev_tier,
            promoted_from_warm: true,
            priority: prio,
        };
    }

    pub fn peekTier(tenant_id: []const u8, key: []const u8): MemoryTier? {
        const idx = _.findEntryIndex(tenant_id, key) orelse return null;
        return _.entries.items[idx].tier;
    }

    pub fn exists(tenant_id: []const u8, key: []const u8): bool {
        return _.findEntryIndex(tenant_id, key) != null;
    }

    /// Explicitly demotes a single `Hot` entry to `Warm` (including `Pinned` entries).
    pub fn demoteEntryToWarm(*_, tenant_id: []const u8, key: []const u8): bool! {
        const idx = _.findEntryIndex(tenant_id, key) orelse return false;
        if (_.entries.items[idx].tier != .Hot) return false;
        * = _.demoteIndexToWarm(idx)?;
        return true;
    }

    /// Explicitly archives and evicts a single `Hot` or `Warm` entry into a `"AMS1"` Cold frame.
    pub fn evictEntryToCold(*_, tenant_id: []const u8, key: []const u8): bool! {
        const idx = _.findEntryIndex(tenant_id, key) orelse return false;
        * = _.evictIndexToCold(idx)?;
        return true;
    }

    /// Deletes a single entry for `(tenant_id, key)` from Hot/Warm memory.
    pub fn delete(*_, tenant_id: []const u8, key: []const u8): bool {
        const idx = _.findEntryIndex(tenant_id, key) orelse return false;
        _.removeEntryAt(idx);
        return true;
    }

    /// Completely purges all `Hot` / `Warm` entries, pending Cold frames, cold counters,
    /// and custom policies belonging to `tenant_id`. Zero cross-tenant impact.
    pub fn deleteTenant(*_, tenant_id: []const u8): usize {
        if (tenant_id.len == 0) return 0;

        let removed: usize = 0;

        // 1. Remove all Hot / Warm entries for tenant_id (iterate backward for swapRemove safety)
        let i: usize = _.entries.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.entries.items[i].tenant_id, tenant_id)) {
                _.removeEntryAt(i);
                removed += 1;
            }
        }

        // 2. Remove pending Cold frames for tenant_id
        let j: usize = _.pending_cold.items.len;
        while (j > 0) {
            j -= 1;
            if (std.mem.eql(u8, _.pending_cold.items[j].tenant_id, tenant_id)) {
                if (frame := _.pending_cold.swapRemove(j)) {
                    let mut_frame = frame;
                    mut_frame.deinit(_.alloc);
                }
                removed += 1;
            }
        }

        // 3. Remove tenant cold counters
        if (cidx := _.cold_counter_map.get(tenant_id)) {
            const last_cidx = _.cold_counters.items.len - 1;
            let c = &_.cold_counters.items[cidx];
            _.cold_evicted_entries -= c.cold_evicted_entries;
            _.cold_raw_bytes -= c.cold_raw_bytes;
            _.cold_archived_bytes -= c.cold_archived_bytes;

            * = _.cold_counter_map.remove(c.tenant_id);
            c.deinit(_.alloc);
            if (cidx != last_cidx) {
                const moved = _.cold_counters.items[last_cidx];
                _.cold_counters.items[cidx] = moved;
                _.cold_counter_map.put(moved.tenant_id, cidx) catch {};
            }
            * = _.cold_counters.pop();
        }

        // 4. Remove tenant policy if configured
        if (pidx := _.policy_map.get(tenant_id)) {
            const last_pidx = _.tenant_policies.items.len - 1;
            let p = &_.tenant_policies.items[pidx];
            * = _.policy_map.remove(p.tenant_id);
            p.deinit(_.alloc);
            if (pidx != last_pidx) {
                const moved = _.tenant_policies.items[last_pidx];
                _.tenant_policies.items[pidx] = moved;
                _.policy_map.put(moved.tenant_id, pidx) catch {};
            }
            * = _.tenant_policies.pop();
        }

        return removed;
    }

    // ------------------------------------------------------------------------
    // Watermark & Idle-TTL Scheduler (`tick`)
    // ------------------------------------------------------------------------

    fn enforceBudgets(
        *_,
        now_ms: i64,
        protect_tenant: []const u8,
        protect_key: []const u8,
    ): TickReport! {
        * = now_ms;
        let report = TickReport {};

        // Stage A: Enforce Hot budget by priority-aware LRU demotion (Hot -> Warm)
        if (_.hot_bytes > _.config.hot_budget_bytes) {
            let candidates = ManagedVec<DemoteCandidate>.init(_.alloc);

            let i: usize = 0;
            while (i < _.entries.items.len) {
                const e = &_.entries.items[i];
                const is_protected = protect_tenant.len > 0 &&
                    std.mem.eql(u8, e.tenant_id, protect_tenant) &&
                    std.mem.eql(u8, e.entry_key, protect_key);
                if (e.tier == .Hot && e.priority != .Pinned && !is_protected) {
                    candidates.push(DemoteCandidate {
                        idx: i,
                        priority_rank: e.priority.rank(),
                        last_access_ms: e.last_access_ms,
                    }) catch return MemorySyncError.OutOfMemory;
                }
                i += 1;
            }

            std.mem.sort(DemoteCandidate, candidates.items, {}, candidateLessThan);

            let c: usize = 0;
            while (c < candidates.items.len && _.hot_bytes > _.config.hot_budget_bytes) {
                const idx = candidates.items[c].idx;
                const raw_before = _.entries.items[idx].hot_data.len;
                const saved = _.demoteIndexToWarm(idx)?;
                report.demoted_hot_to_warm += 1;
                report.bytes_compressed_from_hot += raw_before;
                report.bytes_saved_in_warm += saved;
                c += 1;
            }
        }

        // Stage B: Enforce Warm budget by priority-aware LRU eviction (Warm -> Cold)
        if (_.warm_compressed_bytes > _.config.warm_budget_bytes) {
            // Collect composite keys of Warm candidates because swapRemove mutates indices
            let cand_indices = ManagedVec<DemoteCandidate>.init(_.alloc);

            let i: usize = 0;
            while (i < _.entries.items.len) {
                const e = &_.entries.items[i];
                if (e.tier == .Warm && e.priority != .Pinned) {
                    cand_indices.push(DemoteCandidate {
                        idx: i,
                        priority_rank: e.priority.rank(),
                        last_access_ms: e.last_access_ms,
                    }) catch return MemorySyncError.OutOfMemory;
                }
                i += 1;
            }

            std.mem.sort(DemoteCandidate, cand_indices.items, {}, candidateLessThan);

            // Snapshot composite keys in eviction order so swapRemove never invalidates targets
            let target_keys = ManagedVec<[]u8>.init(_.alloc);
            defer {
                let k: usize = 0;
                while (k < target_keys.items.len) {
                    freeIfNonEmpty(_.alloc, target_keys.items[k]);
                    k += 1;
                }
                target_keys.deinit();
            }

            let c: usize = 0;
            while (c < cand_indices.items.len) {
                const key_copy = dupeOrEmpty(_.alloc, _.entries.items[cand_indices.items[c].idx].composite_key)?;
                target_keys.push(key_copy) catch {
                    freeIfNonEmpty(_.alloc, key_copy);
                    return MemorySyncError.OutOfMemory;
                };
                c += 1;
            }

            let t: usize = 0;
            while (t < target_keys.items.len && _.warm_compressed_bytes > _.config.warm_budget_bytes) {
                if (cur_idx := _.index_map.get(target_keys.items[t])) {
                    const freed = _.evictIndexToCold(cur_idx)?;
                    report.evicted_warm_to_cold += 1;
                    report.bytes_freed_to_cold += freed;
                }
                t += 1;
            }
        }

        return report;
    }

    /// Periodic tiering sweep at timestamp `now_ms`:
    ///   1. Demotes `Hot` entries idle longer than `hot_idle_ttl_ms` to `Warm`.
    ///   2. Evicts `Warm` entries idle longer than `warm_idle_ttl_ms` to `Cold`.
    ///   3. Enforces `hot_budget_bytes` and `warm_budget_bytes` via priority-aware LRU.
    pub fn tick(*_, now_ms: i64): TickReport! {
        let report = TickReport {};

        // 1. Idle TTL: Warm -> Cold (snapshot keys first because eviction removes from `entries`)
        let expired_warm_keys = ManagedVec<[]u8>.init(_.alloc);
        defer {
            let k: usize = 0;
            while (k < expired_warm_keys.items.len) {
                freeIfNonEmpty(_.alloc, expired_warm_keys.items[k]);
                k += 1;
            }
            expired_warm_keys.deinit();
        }

        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = &_.entries.items[i];
            if (e.tier == .Warm && e.priority != .Pinned) {
                const warm_ttl = _.effectiveWarmTtlMs(e.tenant_id);
                if (warm_ttl > 0 && now_ms - e.last_access_ms >= warm_ttl) {
                    const ck = dupeOrEmpty(_.alloc, e.composite_key)?;
                    expired_warm_keys.push(ck) catch {
                        freeIfNonEmpty(_.alloc, ck);
                        return MemorySyncError.OutOfMemory;
                    };
                }
            }
            i += 1;
        }

        let w: usize = 0;
        while (w < expired_warm_keys.items.len) {
            if (cur_idx := _.index_map.get(expired_warm_keys.items[w])) {
                const freed = _.evictIndexToCold(cur_idx)?;
                report.evicted_warm_to_cold += 1;
                report.bytes_freed_to_cold += freed;
            }
            w += 1;
        }

        // 2. Idle TTL: Hot -> Warm (in-place compression, indices do not shift)
        let h: usize = 0;
        while (h < _.entries.items.len) {
            const e = &_.entries.items[h];
            if (e.tier == .Hot && e.priority != .Pinned) {
                const hot_ttl = _.effectiveHotTtlMs(e.tenant_id);
                if (hot_ttl > 0 && now_ms - e.last_access_ms >= hot_ttl) {
                    const raw_before = e.hot_data.len;
                    const saved = _.demoteIndexToWarm(h)?;
                    report.demoted_hot_to_warm += 1;
                    report.bytes_compressed_from_hot += raw_before;
                    report.bytes_saved_in_warm += saved;
                }
            }
            h += 1;
        }

        // 3. Watermark budget enforcement
        const budget_rep = _.enforceBudgets(now_ms, "", "")?;
        report.demoted_hot_to_warm += budget_rep.demoted_hot_to_warm;
        report.evicted_warm_to_cold += budget_rep.evicted_warm_to_cold;
        report.bytes_compressed_from_hot += budget_rep.bytes_compressed_from_hot;
        report.bytes_saved_in_warm += budget_rep.bytes_saved_in_warm;
        report.bytes_freed_to_cold += budget_rep.bytes_freed_to_cold;

        return report;
    }

    // ------------------------------------------------------------------------
    // Cold Frame Export & Transparent Hydration ("AMS1")
    // ------------------------------------------------------------------------

    /// Exports all pending `"AMS1"` Cold Archive Frames for `tenant_id` (copying into caller's
    /// `alloc`) and completely evicts them from the pool's internal pending queue.
    pub fn exportColdFrames(
        *_,
        alloc: std.mem.Allocator,
        tenant_id: []const u8,
    ): ColdFrameBatch! {
        if (tenant_id.len == 0) return MemorySyncError.EmptyTenantId;

        let batch = ColdFrameBatch { frames: ManagedVec<ColdArchiveFrame>.init(alloc) };
        errdefer batch.deinit(alloc);

        let i: usize = 0;
        while (i < _.pending_cold.items.len) {
            if (std.mem.eql(u8, _.pending_cold.items[i].tenant_id, tenant_id)) {
                const src = &_.pending_cold.items[i];
                const tid_copy = dupeOrEmpty(alloc, src.tenant_id)?;
                errdefer freeIfNonEmpty(alloc, tid_copy);
                const key_copy = dupeOrEmpty(alloc, src.entry_key)?;
                errdefer freeIfNonEmpty(alloc, key_copy);
                const frame_copy = dupeOrEmpty(alloc, src.frame_bytes)?;
                errdefer freeIfNonEmpty(alloc, frame_copy);

                batch.frames.push(ColdArchiveFrame {
                    tenant_id: tid_copy,
                    entry_key: key_copy,
                    version: src.version,
                    raw_bytes: src.raw_bytes,
                    compressed_bytes: src.compressed_bytes,
                    frame_bytes: frame_copy,
                }) catch return MemorySyncError.OutOfMemory;

                if (removed := _.pending_cold.swapRemove(i)) {
                    let mut_removed = removed;
                    mut_removed.deinit(_.alloc);
                }
            } else {
                i += 1;
            }
        }

        return batch;
    }

    /// Exports all pending `"AMS1"` Cold Archive Frames across all tenants and clears
    /// the pool's internal pending queue.
    pub fn exportAllColdFrames(*_, alloc: std.mem.Allocator): ColdFrameBatch! {
        let batch = ColdFrameBatch { frames: ManagedVec<ColdArchiveFrame>.init(alloc) };
        errdefer batch.deinit(alloc);

        while (_.pending_cold.items.len > 0) {
            let src = _.pending_cold.pop().?;
            defer src.deinit(_.alloc);

            const tid_copy = dupeOrEmpty(alloc, src.tenant_id)?;
            errdefer freeIfNonEmpty(alloc, tid_copy);
            const key_copy = dupeOrEmpty(alloc, src.entry_key)?;
            errdefer freeIfNonEmpty(alloc, key_copy);
            const frame_copy = dupeOrEmpty(alloc, src.frame_bytes)?;
            errdefer freeIfNonEmpty(alloc, frame_copy);

            batch.frames.push(ColdArchiveFrame {
                tenant_id: tid_copy,
                entry_key: key_copy,
                version: src.version,
                raw_bytes: src.raw_bytes,
                compressed_bytes: src.compressed_bytes,
                frame_bytes: frame_copy,
            }) catch return MemorySyncError.OutOfMemory;
        }

        return batch;
    }

    pub fn pendingColdFrameCount(tenant_id: []const u8): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.pending_cold.items.len) {
            if (tenant_id.len == 0 || std.mem.eql(u8, _.pending_cold.items[i].tenant_id, tenant_id)) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    /// Verifies and decompresses an `"AMS1"` Cold Archive Frame and transparently wakes it
    /// into the `Hot` tier of this `TieredMemoryPool` instance (works across fresh instances).
    pub fn hydrateColdFrame(
        *_,
        alloc: std.mem.Allocator,
        frame_bytes: []const u8,
        now_ms: i64,
    ): HydrateSummary! {
        let decoded = decodeColdFramePayload(_.alloc, frame_bytes, _.config.max_payload_bytes)?;
        defer decoded.deinit(_.alloc);

        // Insert or replace entry in Hot tier while preserving original entry_version & created_at_ms
        if (idx := _.findEntryIndex(decoded.tenant_id, decoded.entry_key)) {
            let entry = &_.entries.items[idx];
            const payload_copy = dupeOrEmpty(_.alloc, decoded.payload)?;
            if (entry.tier == .Hot) {
                _.hot_bytes -= entry.hot_data.len;
                freeIfNonEmpty(_.alloc, entry.hot_data);
            } else if (entry.tier == .Warm) {
                _.warm_entries -= 1;
                _.warm_raw_bytes -= entry.raw_len;
                _.warm_compressed_bytes -= entry.warm_data.len;
                freeIfNonEmpty(_.alloc, entry.warm_data);
                entry.warm_data = &.{};
                _.hot_entries += 1;
            }
            entry.tier = .Hot;
            entry.priority = decoded.priority;
            entry.version = decoded.entry_version;
            entry.created_at_ms = decoded.created_at_ms;
            entry.last_access_ms = now_ms;
            entry.raw_len = decoded.payload.len;
            entry.raw_checksum = decoded.raw_checksum;
            entry.hot_data = payload_copy;
            _.hot_bytes += payload_copy.len;
        } else {
            const comp_key = buildCompositeKey(_.alloc, decoded.tenant_id, decoded.entry_key)?;
            errdefer freeIfNonEmpty(_.alloc, comp_key);
            const tid_copy = dupeOrEmpty(_.alloc, decoded.tenant_id)?;
            errdefer freeIfNonEmpty(_.alloc, tid_copy);
            const key_copy = dupeOrEmpty(_.alloc, decoded.entry_key)?;
            errdefer freeIfNonEmpty(_.alloc, key_copy);
            const payload_copy = dupeOrEmpty(_.alloc, decoded.payload)?;
            errdefer freeIfNonEmpty(_.alloc, payload_copy);

            const new_idx = _.entries.items.len;
            _.entries.push(MemoryEntry {
                composite_key: comp_key,
                tenant_id: tid_copy,
                entry_key: key_copy,
                tier: .Hot,
                priority: decoded.priority,
                version: decoded.entry_version,
                created_at_ms: decoded.created_at_ms,
                last_access_ms: now_ms,
                raw_len: decoded.payload.len,
                raw_checksum: decoded.raw_checksum,
                hot_data: payload_copy,
                warm_data: &.{},
                warm_zstd_level: _.effectiveWarmLevel(decoded.tenant_id),
            }) catch return MemorySyncError.OutOfMemory;

            _.index_map.put(_.entries.items[new_idx].composite_key, new_idx) catch {
                let popped = _.entries.pop();
                if (*item := popped) { item.deinit(_.alloc); }
                return MemorySyncError.OutOfMemory;
            };

            _.hot_entries += 1;
            _.hot_bytes += payload_copy.len;
        }

        // Decrement cold accounting if this pool previously evicted entries for this tenant
        if (cidx := _.cold_counter_map.get(decoded.tenant_id)) {
            let c = &_.cold_counters.items[cidx];
            if (c.cold_evicted_entries > 0) {
                c.cold_evicted_entries -= 1;
                const sub_raw = if (c.cold_raw_bytes >= decoded.payload.len) decoded.payload.len else c.cold_raw_bytes;
                c.cold_raw_bytes -= sub_raw;
                const sub_arch = if (c.cold_archived_bytes >= frame_bytes.len) frame_bytes.len else c.cold_archived_bytes;
                c.cold_archived_bytes -= sub_arch;

                if (_.cold_evicted_entries > 0) _.cold_evicted_entries -= 1;
                _.cold_raw_bytes = if (_.cold_raw_bytes >= sub_raw) (_.cold_raw_bytes - sub_raw) else 0;
                _.cold_archived_bytes = if (_.cold_archived_bytes >= sub_arch) (_.cold_archived_bytes - sub_arch) else 0;
            }
        }

        _.total_cold_hydrations += 1;

        if (_.config.auto_enforce_budgets_on_put && _.hot_bytes > _.config.hot_budget_bytes) {
            * = _.enforceBudgets(now_ms, decoded.tenant_id, decoded.entry_key)?;
        }

        const out_tid = dupeOrEmpty(alloc, decoded.tenant_id)?;
        errdefer freeIfNonEmpty(alloc, out_tid);
        const out_key = dupeOrEmpty(alloc, decoded.entry_key)?;

        return HydrateSummary {
            tenant_id: out_tid,
            entry_key: out_key,
            version: decoded.entry_version,
            raw_bytes: decoded.payload.len,
            frame_bytes: frame_bytes.len,
            priority: decoded.priority,
        };
    }

    /// Strict tenant-checked hydration: rejects frames whose embedded `tenant_id` does not
    /// match `expected_tenant_id` before touching pool state.
    pub fn hydrateColdFrameForTenant(
        *_,
        alloc: std.mem.Allocator,
        expected_tenant_id: []const u8,
        frame_bytes: []const u8,
        now_ms: i64,
    ): HydrateSummary! {
        if (expected_tenant_id.len == 0) return MemorySyncError.EmptyTenantId;
        const hdr = inspectColdFrameHeader(frame_bytes)?;
        if (!std.mem.eql(u8, hdr.tenant_id, expected_tenant_id)) {
            return MemorySyncError.TenantMismatch;
        }
        return _.hydrateColdFrame(alloc, frame_bytes, now_ms);
    }

    // ------------------------------------------------------------------------
    // Real-Time Observability & Tenant Inspection
    // ------------------------------------------------------------------------

    /// Computes global pool metrics including exact RAM saved and effective compression ratio.
    pub fn metrics(): PoolMetrics {
        let seen_tenants = ManagedStringMap<u8>.init(_.alloc);

        let i: usize = 0;
        while (i < _.entries.items.len) {
            seen_tenants.put(_.entries.items[i].tenant_id, 1) catch {};
            i += 1;
        }
        let j: usize = 0;
        while (j < _.cold_counters.items.len) {
            if (_.cold_counters.items[j].cold_evicted_entries > 0) {
                seen_tenants.put(_.cold_counters.items[j].tenant_id, 1) catch {};
            }
            j += 1;
        }

        const warm_saved = if (_.warm_raw_bytes > _.warm_compressed_bytes)
            (_.warm_raw_bytes - _.warm_compressed_bytes)
        else
            0;

        // Pending cold frames still occupy RAM until exported; exported cold entries occupy 0 RAM
        let pending_cold_bytes: usize = 0;
        let p: usize = 0;
        while (p < _.pending_cold.items.len) {
            pending_cold_bytes += _.pending_cold.items[p].frame_bytes.len;
            p += 1;
        }
        const cold_saved = if (_.cold_raw_bytes > pending_cold_bytes)
            (_.cold_raw_bytes - pending_cold_bytes)
        else
            0;

        const total_logical = _.hot_bytes + _.warm_raw_bytes + _.cold_raw_bytes;
        const total_resident = _.hot_bytes + _.warm_compressed_bytes + pending_cold_bytes;
        const ram_saved = warm_saved + cold_saved;

        // Effective compression ratio across compressed tiers (Warm + Cold)
        const total_comp_raw = _.warm_raw_bytes + _.cold_raw_bytes;
        const total_comp_stored = _.warm_compressed_bytes + _.cold_archived_bytes;
        let comp_ratio: f64 = 1.0;
        if (total_comp_stored > 0 && total_comp_raw > 0) {
            comp_ratio = (total_comp_raw as f64) / (total_comp_stored as f64);
        }

        let savings_pct: f64 = 0.0;
        if (total_logical > 0 && total_logical > total_resident) {
            savings_pct = (((total_logical - total_resident) as f64) / (total_logical as f64)) * 100.0;
        }

        return PoolMetrics {
            hot_entries: _.hot_entries,
            warm_entries: _.warm_entries,
            cold_evicted_entries: _.cold_evicted_entries,
            pending_cold_frames: _.pending_cold.items.len,
            total_tenants: seen_tenants.count(),
            hot_bytes: _.hot_bytes,
            warm_raw_bytes: _.warm_raw_bytes,
            warm_compressed_bytes: _.warm_compressed_bytes,
            cold_raw_bytes: _.cold_raw_bytes,
            cold_archived_bytes: _.cold_archived_bytes,
            ram_saved_bytes: ram_saved,
            effective_compression_ratio: comp_ratio,
            ram_savings_percent: savings_pct,
            total_puts: _.total_puts,
            total_hot_hits: _.total_hot_hits,
            total_warm_hits: _.total_warm_hits,
            total_warm_promotions: _.total_warm_promotions,
            total_hot_to_warm: _.total_hot_to_warm,
            total_warm_to_cold: _.total_warm_to_cold,
            total_cold_hydrations: _.total_cold_hydrations,
        };
    }

    /// Computes isolated tiering statistics for a single `tenant_id`.
    pub fn tenantStats(tenant_id: []const u8): TenantTierStats {
        let stats = TenantTierStats {};

        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = &_.entries.items[i];
            if (std.mem.eql(u8, e.tenant_id, tenant_id)) {
                if (e.tier == .Hot) {
                    stats.hot_entries += 1;
                    stats.hot_bytes += e.hot_data.len;
                } else if (e.tier == .Warm) {
                    stats.warm_entries += 1;
                    stats.warm_raw_bytes += e.raw_len;
                    stats.warm_compressed_bytes += e.warm_data.len;
                }
            }
            i += 1;
        }

        let pending_bytes: usize = 0;
        let p: usize = 0;
        while (p < _.pending_cold.items.len) {
            if (std.mem.eql(u8, _.pending_cold.items[p].tenant_id, tenant_id)) {
                stats.pending_cold_frames += 1;
                pending_bytes += _.pending_cold.items[p].frame_bytes.len;
            }
            p += 1;
        }

        let cold_archived: usize = 0;
        if (cidx := _.cold_counter_map.get(tenant_id)) {
            const c = &_.cold_counters.items[cidx];
            stats.cold_evicted_entries = c.cold_evicted_entries;
            stats.cold_raw_bytes = c.cold_raw_bytes;
            cold_archived = c.cold_archived_bytes;
        }

        const warm_saved = if (stats.warm_raw_bytes > stats.warm_compressed_bytes)
            (stats.warm_raw_bytes - stats.warm_compressed_bytes)
        else
            0;
        const cold_saved = if (stats.cold_raw_bytes > pending_bytes)
            (stats.cold_raw_bytes - pending_bytes)
        else
            0;
        stats.ram_saved_bytes = warm_saved + cold_saved;

        const comp_raw = stats.warm_raw_bytes + stats.cold_raw_bytes;
        const comp_stored = stats.warm_compressed_bytes + cold_archived;
        if (comp_stored > 0 && comp_raw > 0) {
            stats.effective_compression_ratio = (comp_raw as f64) / (comp_stored as f64);
        }

        return stats;
    }

    /// Lists all active (`Hot` + `Warm`) entry keys belonging to `tenant_id`.
    pub fn listTenantKeys(alloc: std.mem.Allocator, tenant_id: []const u8): KeyList! {
        let list = KeyList { keys: ManagedVec<[]u8>.init(alloc) };
        errdefer list.deinit(alloc);

        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = &_.entries.items[i];
            if (std.mem.eql(u8, e.tenant_id, tenant_id)) {
                const k = dupeOrEmpty(alloc, e.entry_key)?;
                list.keys.push(k) catch {
                    freeIfNonEmpty(alloc, k);
                    return MemorySyncError.OutOfMemory;
                };
            }
            i += 1;
        }
        return list;
    }
}
