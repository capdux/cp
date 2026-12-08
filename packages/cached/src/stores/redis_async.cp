// Async Redis client-side caching (RESP3 tracking), Lua scripts, pipelining & connection pool config
// Migrated from crates.io/cached@4.2.0 (src/stores/redis/async_redis.rs)

import { Duration } from "../traits.cp";
import { bytesEq } from "../traits.cp";
import { CacheMetrics, CacheVec, cloneKeyBytes, freeKeyBytes, hashWyhash } from "../traits.cp";
import {
    ParsedRedisUrl,
    RedisCacheBuildError,
    RedisCacheError,
    RespCommandBuilder,
    RespParser,
    RespValue,
    RespValueKind,
    generateRedisKey,
    ttlMillis,
} from "./redis.cp";
import { LruCache } from "./lru.cp";

// ============================================================================
// Upstream Self-Heal Conditional Delete Lua Script
// ============================================================================

/// Exact Lua script from upstream `cached::stores::redis::SELF_HEAL_CONDITIONAL_DEL`:
/// deletes `KEYS[1]` only when its stored value still equals `ARGV[1]`, preventing a
/// self-healing decode failure from clobbering a newer valid write.
pub const SELF_HEAL_CONDITIONAL_DEL_LUA: string =
    "if redis.call('GET', KEYS[1]) == ARGV[1] then return redis.call('DEL', KEYS[1]) else return 0 end";

// ============================================================================
// RedisScript — EVALSHA / EVAL Command Builder
// ============================================================================

/// Represents a cached Redis Lua script with a deterministic digest tag and EVAL/EVALSHA builders.
pub struct RedisScript {
    pub source: []const u8,
    pub digest_hex: [16]u8,

    pub static fn new(source: []const u8): RedisScript {
        const h = hashWyhash(source, 0x517c_c1b7_2722_0a95);
        let hex: [16]u8 = [0; 16];
        const digits = "0123456789abcdef";
        let i: usize = 0;
        while (i < 16) {
            const shift: u6 = ((15 - i) * 4) as u6;
            const nib = ((h >> shift) & 0x0f) as usize;
            hex[i] = digits[nib];
            i += 1;
        }
        return RedisScript {
            source: source,
            digest_hex: hex,
        };
    }

    pub static fn selfHealConditionalDel(): RedisScript {
        return RedisScript.new(SELF_HEAL_CONDITIONAL_DEL_LUA);
    }

    /// Builds a RESP `EVAL <script> 1 <key> <expected_val>` command frame.
    pub fn buildEvalSingleKey(key: []const u8, expected_val: []const u8): CacheVec<u8> {
        let args: [5][]const u8 = ["EVAL", _.source, "1", key, expected_val];
        return RespCommandBuilder.encodeCommand(args[0..5]);
    }

    /// Builds a RESP `EVALSHA <sha> 1 <key> <expected_val>` command frame.
    pub fn buildEvalShaSingleKey(key: []const u8, expected_val: []const u8): CacheVec<u8> {
        let args: [5][]const u8 = ["EVALSHA", _.digest_hex[0..16], "1", key, expected_val];
        return RespCommandBuilder.encodeCommand(args[0..5]);
    }
}

// ============================================================================
// RedisPoolConfig — Connection Pool Tuning
// ============================================================================

/// Connection pool configuration mirroring `RedisCacheBuilder` pool options.
pub struct RedisPoolConfig {
    pub max_size: u32,
    pub min_idle: u32,
    pub max_lifetime_ns: i64?,
    pub idle_timeout_ns: i64?,
    pub connection_timeout_ns: i64,

    pub static fn defaultConfig(): RedisPoolConfig {
        return RedisPoolConfig {
            max_size: 16,
            min_idle: 1,
            max_lifetime_ns: null,
            idle_timeout_ns: 300_000_000_000,
            connection_timeout_ns: 5_000_000_000,
        };
    }

    pub fn withMaxSize(*_, n: u32): *RedisPoolConfig {
        _.max_size = if (n > 0) n else 1;
        return _;
    }

    pub fn withMinIdle(*_, n: u32): *RedisPoolConfig {
        _.min_idle = n;
        return _;
    }

    pub fn withConnectionTimeout(*_, dur: Duration): *RedisPoolConfig {
        _.connection_timeout_ns = dur.toNanos();
        return _;
    }

    pub fn withIdleTimeout(*_, dur: Duration): *RedisPoolConfig {
        _.idle_timeout_ns = dur.toNanos();
        return _;
    }

    pub fn withMaxLifetime(*_, dur: Duration): *RedisPoolConfig {
        _.max_lifetime_ns = dur.toNanos();
        return _;
    }

    pub fn isValid(): bool {
        if (_.max_size == 0) return false;
        if (_.min_idle > _.max_size) return false;
        if (_.connection_timeout_ns <= 0) return false;
        return true;
    }
}

// ============================================================================
// RedisPipeline — Batched RESP Command Encoder & Response Splitter
// ============================================================================

/// Accumulates multiple RESP commands into a single contiguous wire buffer for pipelined execution.
pub struct RedisPipeline {
    pub buffer: CacheVec<u8>,
    pub command_count: usize,

    pub static fn new(): RedisPipeline {
        return RedisPipeline {
            buffer: CacheVec<u8>.withCapacity(256),
            command_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit();
        _.command_count = 0;
    }

    pub fn clear(*_) {
        _.buffer.clear();
        _.command_count = 0;
    }

    pub fn pushRawFrame(*_, frame: []const u8) {
        * = _.buffer.pushSlice(frame);
        _.command_count += 1;
    }

    pub fn pushGet(*_, key: []const u8) {
        let cmd = RespCommandBuilder.cmdGet(key);
        defer cmd.deinit();
        _.pushRawFrame(cmd.asSlice());
    }

    pub fn pushSet(*_, key: []const u8, value: []const u8) {
        let cmd = RespCommandBuilder.cmdSet(key, value);
        defer cmd.deinit();
        _.pushRawFrame(cmd.asSlice());
    }

    pub fn pushPsetex(*_, key: []const u8, ttl_ms: u64, value: []const u8) {
        let cmd = RespCommandBuilder.cmdPsetex(key, ttl_ms, value);
        defer cmd.deinit();
        _.pushRawFrame(cmd.asSlice());
    }

    pub fn pushDel(*_, key: []const u8) {
        let cmd = RespCommandBuilder.cmdDel(key);
        defer cmd.deinit();
        _.pushRawFrame(cmd.asSlice());
    }

    pub fn pushPing(*_) {
        let cmd = RespCommandBuilder.cmdPing();
        defer cmd.deinit();
        _.pushRawFrame(cmd.asSlice());
    }

    pub fn asWireBytes(): []const u8 {
        return _.buffer.asSlice();
    }

    pub fn len(): usize {
        return _.command_count;
    }

    /// Parses all sequential RESP responses in `wire_resp` into `out`.
    pub static fn parseResponses(wire_resp: []const u8, out: *CacheVec<RespValue>): usize ! RedisCacheError {
        let offset: usize = 0;
        let parsed: usize = 0;
        while (offset < wire_resp.len) {
            const val = try RespParser.parse(wire_resp[offset..wire_resp.len]);
            * = out.push(val);
            offset += val.consumed_bytes;
            parsed += 1;
        }
        return parsed;
    }
}

// ============================================================================
// RESP3 Client-Side Caching (CSC) Tracking & Invalidation State Machine
// ============================================================================

/// RESP3 `CLIENT TRACKING` mode for client-side caching.
pub enum TrackingMode: u8 {
    /// Default key-based server tracking.
    Default = 0,
    /// Prefix broadcast mode (`BCAST PREFIX ...`).
    Broadcast = 1,
    /// Opt-in caching (`OPTIN` with `CLIENT CACHING YES`).
    OptIn = 2,
}

/// Statistics for client-side L1 cache in `ClientSideCacheTracker`.
pub struct ClientSideCacheStats {
    pub l1_hits: u64,
    pub l1_misses: u64,
    pub invalidations_received: u64,
    pub flush_invalidations: u64,
    pub reconnect_flushes: u64,

    pub static fn new(): ClientSideCacheStats {
        return ClientSideCacheStats {
            l1_hits: 0,
            l1_misses: 0,
            invalidations_received: 0,
            flush_invalidations: 0,
            reconnect_flushes: 0,
        };
    }

    pub fn l1HitRate(): f64 {
        const total = _.l1_hits + _.l1_misses;
        if (total == 0) return 0.0;
        return (_.l1_hits as f64) / (total as f64);
    }
}

/// Manages a local L1 LRU cache synchronized with Redis RESP3 invalidation pushes.
///
/// Mirrors `cached::stores::redis::async_redis` client-side caching behavior:
/// - Rejects `protocol=resp2` URLs at setup time
/// - Generates `HELLO 3` and `CLIENT TRACKING ON` commands
/// - Processes single-key invalidations and `NULL` (flush-all) invalidations
/// - Flushes L1 on connection drop/reconnect to prevent stale reads
pub struct ClientSideCacheTracker {
    pub local: LruCache<[]u8>,
    pub mode: TrackingMode,
    pub enabled: bool,
    pub connected: bool,
    pub stats: ClientSideCacheStats,

    pub static fn new(max_entries: usize, mode: TrackingMode): ClientSideCacheTracker {
        return ClientSideCacheTracker {
            local: LruCache<[]u8>.withSize(if (max_entries > 0) max_entries else 64),
            mode: mode,
            enabled: true,
            connected: false,
            stats: ClientSideCacheStats.new(),
        };
    }

    pub fn deinit(*_) {
        _.clearLocal();
        _.local.deinit();
    }

    fn clearLocal(*_) {
        let entries = CacheVec<[]const u8>.new();
        defer entries.deinit();
        _.local.collectMruKeys(&entries);
        let i: usize = 0;
        while (i < entries.len) {
            if (val := _.local.peek(entries.ptr[i])) {
                freeKeyBytes(val);
            }
            i += 1;
        }
        _.local.clear();
    }

    /// Validates that a parsed Redis URL is compatible with RESP3 client-side caching.
    pub static fn validateUrl(parsed: ParsedRedisUrl): void ! RedisCacheBuildError {
        if (parsed.is_resp2_pinned) {
            return RedisCacheBuildError.Resp2DowngradeWithClientSideCaching;
        }
    }

    /// Builds the RESP3 `HELLO 3` handshake command.
    pub static fn buildHello3Command(): CacheVec<u8> {
        let args: [2][]const u8 = ["HELLO", "3"];
        return RespCommandBuilder.encodeCommand(args[0..2]);
    }

    /// Builds the `CLIENT TRACKING ON` command according to `mode` and optional `prefix`.
    pub fn buildTrackingOnCommand(prefix: []const u8): CacheVec<u8> {
        if (_.mode == TrackingMode.Broadcast && prefix.len > 0) {
            let args: [6][]const u8 = ["CLIENT", "TRACKING", "ON", "BCAST", "PREFIX", prefix];
            return RespCommandBuilder.encodeCommand(args[0..6]);
        }
        if (_.mode == TrackingMode.OptIn) {
            let args: [4][]const u8 = ["CLIENT", "TRACKING", "ON", "OPTIN"];
            return RespCommandBuilder.encodeCommand(args[0..4]);
        }
        let args: [3][]const u8 = ["CLIENT", "TRACKING", "ON"];
        return RespCommandBuilder.encodeCommand(args[0..3]);
    }

    /// Records a value in the L1 client-side cache.
    pub fn putLocal(*_, full_key: []const u8, value: []const u8): bool {
        if (!_.enabled) return false;
        const vcopy = cloneKeyBytes(value) catch return false;
        if (old := _.local.set(full_key, vcopy)) {
            freeKeyBytes(old);
        }
        return true;
    }

    /// Reads from the L1 client-side cache.
    pub fn getLocal(*_, full_key: []const u8): ([]const u8)? {
        if (!_.enabled) {
            _.stats.l1_misses += 1;
            return null;
        }
        if (val := _.local.get(full_key)) {
            _.stats.l1_hits += 1;
            return val;
        }
        _.stats.l1_misses += 1;
        return null;
    }

    /// Handles a RESP3 invalidation push for a specific key.
    pub fn onInvalidateKey(*_, full_key: []const u8): bool {
        _.stats.invalidations_received += 1;
        if (old := _.local.remove(full_key)) {
            freeKeyBytes(old);
            return true;
        }
        return false;
    }

    /// Handles a RESP3 `NULL` flush-all invalidation push (e.g. `FLUSHDB` / `FLUSHALL`).
    pub fn onInvalidateAll(*_) {
        _.clearLocal();
        _.stats.flush_invalidations += 1;
    }

    /// Called when the underlying Redis connection drops/reconnects; flushes L1 to prevent stale data.
    pub fn onReconnect(*_) {
        _.clearLocal();
        _.connected = true;
        _.stats.reconnect_flushes += 1;
    }

    pub fn localLen(): usize {
        return _.local.len();
    }
}

// ============================================================================
// Legacy JSON Version Gate Helper (matches legacy_json_version_gate_tests.rs)
// ============================================================================

/// Validates whether a Redis payload starts with a legacy JSON envelope version tag or raw JSON.
pub enum PayloadFormatTag: u8 {
    RawBytes = 0,
    JsonObject = 1,
    JsonArray = 2,
    CompressedFrame = 3,
}

/// Sniffs the format of a cached Redis value payload.
pub fn detectRedisPayloadFormat(payload: []const u8): PayloadFormatTag {
    if (payload.len >= 4 &&
        payload[0] == 0x43 && payload[1] == 0x50 && payload[2] == 0x43 && payload[3] == 0x31)
    {
        return PayloadFormatTag.CompressedFrame;
    }
    let i: usize = 0;
    while (i < payload.len && (payload[i] == ' ' || payload[i] == '\t' || payload[i] == '\n' || payload[i] == '\r')) {
        i += 1;
    }
    if (i < payload.len) {
        if (payload[i] == '{') return PayloadFormatTag.JsonObject;
        if (payload[i] == '[') return PayloadFormatTag.JsonArray;
    }
    return PayloadFormatTag.RawBytes;
}
