// Redis cache store, RESP2/3 command builder & parser, key escaping, and credential sanitization
// Migrated from crates.io/cached@4.2.0 (src/stores/redis/mod.rs & async_redis.rs)

import { Duration } from "../traits.cp";
import { bytesEq, findByteInBytes, startsWithBytes } from "../traits.cp";
import {
    BuildError,
    CacheCapabilities,
    CacheClock,
    CacheMetrics,
    CacheVec,
    KeyHasher,
    NO_EXPIRATION_NS,
    cloneKeyBytes,
    freeKeyBytes,
    keysEqual,
    secsToNanos,
    tableCapacityFor,
} from "../traits.cp";
import { Compression, IoValueCompression } from "./compression.cp";

const std = @import("std");

// ============================================================================
// Constants (exact upstream redis/mod.rs defaults)
// ============================================================================

pub const REDIS_ENV_KEY: string = "CACHED_REDIS_CONNECTION_STRING";
pub const REDIS_DEFAULT_NAMESPACE: string = "cached-redis-store:";
pub const REDIS_KEY_FIELD_SEPARATOR: u8 = ':';
pub const REDIS_KEY_FIELD_ESCAPE: u8 = '%';
pub const REDIS_REDACTED_PLACEHOLDER: string = "[REDACTED connection string]";
pub const REDIS_DEFAULT_PORT: u16 = 6379;

// ============================================================================
// Errors
// ============================================================================

pub err RedisCacheBuildError {
    MissingPrefix,
    MissingConnectionString,
    InvalidConnectionString,
    ZeroTtl,
    Resp2DowngradeWithClientSideCaching,
    ConnectionError,
    PoolError,
    OutOfMemory,
}

pub err RedisCacheError {
    InvalidTtl,
    ConnectionError,
    ProtocolError,
    ServerError,
    SerializationError,
    DeserializationError,
    CompressionError,
    UnexpectedEof,
    OutOfMemory,
}

// ============================================================================
// TTL Milliseconds Conversion (matches upstream ttl_millis & ttl_millis_i64)
// ============================================================================

/// Converts a `Duration` to positive Redis TTL milliseconds clamped to `[1, i64::MAX]`.
/// Rejects zero or negative durations with `RedisCacheError.InvalidTtl`.
pub fn ttlMillis(ttl: Duration): u64 ! RedisCacheError {
    const ns = ttl.toNanos();
    if (ns <= 0) {
        return RedisCacheError.InvalidTtl;
    }
    const ms = @divTrunc(ns, 1_000_000);
    if (ms <= 0) {
        return 1;
    }
    return ms as u64;
}

/// Converts a `Duration` to positive `i64` milliseconds for `PEXPIRE`.
pub fn ttlMillisI64(ttl: Duration): i64 ! RedisCacheError {
    const ms = try ttlMillis(ttl);
    return ms as i64;
}

// ============================================================================
// Key Escaping, Framing & SCAN MATCH Pattern Generation
// ============================================================================

/// Percent-escapes `:` -> `%3A` and `%` -> `%25` so namespace/prefix/key fields are unambiguous.
pub fn escapeKeyField(field: []const u8): CacheVec<u8> {
    let out = CacheVec<u8>.withCapacity(field.len + 4);
    let i: usize = 0;
    while (i < field.len) {
        const c = field[i];
        if (c == REDIS_KEY_FIELD_SEPARATOR) {
            * = out.pushSlice("%3A");
        } else if (c == REDIS_KEY_FIELD_ESCAPE) {
            * = out.pushSlice("%25");
        } else {
            * = out.push(c);
        }
        i += 1;
    }
    return out;
}

/// Strips trailing `:` separators from `namespace` (e.g. `"cached-redis-store:"` -> `"cached-redis-store"`).
pub fn canonicalNamespace(namespace: []const u8): []const u8 {
    let end = namespace.len;
    while (end > 0 && namespace[end - 1] == REDIS_KEY_FIELD_SEPARATOR) {
        end -= 1;
    }
    return namespace[0..end];
}

/// Generates the canonical framed Redis key `{escaped_ns}:{escaped_prefix}:{escaped_key}`.
pub fn generateRedisKey(namespace: []const u8, prefix: []const u8, key: []const u8): CacheVec<u8> {
    const canon_ns = canonicalNamespace(namespace);
    let esc_ns = escapeKeyField(canon_ns);
    defer esc_ns.deinit();
    let esc_pfx = escapeKeyField(prefix);
    defer esc_pfx.deinit();
    let esc_key = escapeKeyField(key);
    defer esc_key.deinit();
    let out = CacheVec<u8>.withCapacity(esc_ns.len + esc_pfx.len + esc_key.len + 2);
    * = out.pushSlice(esc_ns.asSlice());
    * = out.push(REDIS_KEY_FIELD_SEPARATOR);
    * = out.pushSlice(esc_pfx.asSlice());
    * = out.push(REDIS_KEY_FIELD_SEPARATOR);
    * = out.pushSlice(esc_key.asSlice());
    return out;
}

/// Escapes Redis `SCAN MATCH` glob metacharacters (`*`, `?`, `[`, `]`, `\`) and builds
/// `{escaped_ns}:{escaped_prefix}:*` for scoped cache clearing.
pub fn clearMatchPattern(namespace: []const u8, prefix: []const u8): CacheVec<u8> {
    const canon_ns = canonicalNamespace(namespace);
    let esc_ns = escapeKeyField(canon_ns);
    defer esc_ns.deinit();
    let esc_pfx = escapeKeyField(prefix);
    defer esc_pfx.deinit();
    let out = CacheVec<u8>.withCapacity(esc_ns.len + esc_pfx.len + 8);
    let i: usize = 0;
    while (i < esc_ns.len) {
        const c = esc_ns.ptr[i];
        if (c == '*' || c == '?' || c == '[' || c == ']' || c == '\\') {
            * = out.push('\\');
        }
        * = out.push(c);
        i += 1;
    }
    * = out.push(REDIS_KEY_FIELD_SEPARATOR);
    let j: usize = 0;
    while (j < esc_pfx.len) {
        const c = esc_pfx.ptr[j];
        if (c == '*' || c == '?' || c == '[' || c == ']' || c == '\\') {
            * = out.push('\\');
        }
        * = out.push(c);
        j += 1;
    }
    * = out.push(REDIS_KEY_FIELD_SEPARATOR);
    * = out.push('*');
    return out;
}

// ============================================================================
// ConnectionString & Credential Sanitization (matches credential_leak_tests.rs)
// ============================================================================

/// Scheme of a parsed Redis connection URL.
pub enum RedisScheme: u8 {
    Redis = 0,
    Rediss = 1,
    RedisUnix = 2,
}

/// Parsed components of a Redis connection URL (credentials separated for safe inspection).
pub struct ParsedRedisUrl {
    pub scheme: RedisScheme,
    pub has_credentials: bool,
    pub host: []const u8,
    pub port: u16,
    pub db: u32,
    pub is_resp2_pinned: bool,
    pub is_resp3_pinned: bool,

    pub static fn parse(raw: []const u8): ParsedRedisUrl ! RedisCacheBuildError {
        let scheme = RedisScheme.Redis;
        let rest = raw;
        if (startsWithBytes(raw, "rediss://")) {
            scheme = RedisScheme.Rediss;
            rest = raw[9..raw.len];
        } else if (startsWithBytes(raw, "redis://")) {
            scheme = RedisScheme.Redis;
            rest = raw[8..raw.len];
        } else if (startsWithBytes(raw, "redis+unix://")) {
            scheme = RedisScheme.RedisUnix;
            rest = raw[13..raw.len];
        } else {
            return RedisCacheBuildError.InvalidConnectionString;
        }
        if (rest.len == 0) {
            return RedisCacheBuildError.InvalidConnectionString;
        }
        // Split query string if present
        let query: []const u8 = "";
        let authority_and_path = rest;
        if (qpos := findByteInBytes(rest, '?', 0)) {
            authority_and_path = rest[0..qpos];
            query = rest[(qpos + 1)..rest.len];
        }
        // Split path (/db)
        let authority = authority_and_path;
        let path_part: []const u8 = "";
        if (scheme != RedisScheme.RedisUnix) {
            if (spos := findByteInBytes(authority_and_path, '/', 0)) {
                authority = authority_and_path[0..spos];
                path_part = authority_and_path[(spos + 1)..authority_and_path.len];
            }
        }
        // Check userinfo@host
        let has_creds = false;
        let host_port = authority;
        if (at_pos := findByteInBytes(authority, '@', 0)) {
            has_creds = true;
            host_port = authority[(at_pos + 1)..authority.len];
        }
        if (host_port.len == 0) {
            return RedisCacheBuildError.InvalidConnectionString;
        }
        // Parse host:port
        let host = host_port;
        let port: u16 = REDIS_DEFAULT_PORT;
        if (scheme != RedisScheme.RedisUnix) {
            if (cpos := findByteInBytes(host_port, ':', 0)) {
                host = host_port[0..cpos];
                const port_str = host_port[(cpos + 1)..host_port.len];
                let pval: u32 = 0;
                let k: usize = 0;
                while (k < port_str.len) {
                    const ch = port_str[k];
                    if (ch < '0' || ch > '9') {
                        return RedisCacheBuildError.InvalidConnectionString;
                    }
                    pval = pval * 10 + ((ch - '0') as u32);
                    if (pval > 65535) return RedisCacheBuildError.InvalidConnectionString;
                    k += 1;
                }
                if (port_str.len > 0) {
                    port = pval as u16;
                }
            }
        }
        // Parse db number
        let db: u32 = 0;
        if (path_part.len > 0) {
            let k: usize = 0;
            while (k < path_part.len) {
                const ch = path_part[k];
                if (ch < '0' || ch > '9') break;
                db = db * 10 + ((ch - '0') as u32);
                k += 1;
            }
        }
        // Detect protocol=resp2 / protocol=resp3 in query
        let resp2 = false;
        let resp3 = false;
        if (query.len > 0) {
            let qi: usize = 0;
            while (qi + 14 <= query.len) {
                if (bytesEq(query[qi .. qi + 14], "protocol=resp2")) {
                    resp2 = true;
                } else if (bytesEq(query[qi .. qi + 14], "protocol=resp3")) {
                    resp3 = true;
                }
                qi += 1;
            }
        }
        return ParsedRedisUrl {
            scheme: scheme,
            has_credentials: has_creds,
            host: host,
            port: port,
            db: db,
            is_resp2_pinned: resp2,
            is_resp3_pinned: resp3,
        };
    }
}

/// Sanitizes a Redis connection URL by redacting any embedded `user:password@` credentials.
/// Example: `"redis://admin:s3cr3t@127.0.0.1:6379/0"` -> `"redis://[REDACTED]@127.0.0.1:6379/0"`.
pub fn sanitizeConnectionString(raw: []const u8): CacheVec<u8> {
    let out = CacheVec<u8>.withCapacity(raw.len + 16);
    let prefix_len: usize = 0;
    if (startsWithBytes(raw, "rediss://")) {
        prefix_len = 9;
    } else if (startsWithBytes(raw, "redis://")) {
        prefix_len = 8;
    } else if (startsWithBytes(raw, "redis+unix://")) {
        prefix_len = 13;
    } else {
        * = out.pushSlice(REDIS_REDACTED_PLACEHOLDER);
        return out;
    }
    const rest = raw[prefix_len..raw.len];
    if (at_pos := findByteInBytes(rest, '@', 0)) {
        * = out.pushSlice(raw[0..prefix_len]);
        * = out.pushSlice("[REDACTED]@");
        * = out.pushSlice(rest[(at_pos + 1)..rest.len]);
        return out;
    }
    * = out.pushSlice(raw);
    return out;
}

/// Opaque wrapper around a Redis connection URL whose `displayRedacted()` never leaks credentials.
pub struct ConnectionString {
    pub raw: []u8,

    pub static fn new(raw_url: []const u8): ConnectionString ! RedisCacheBuildError {
        const copy = cloneKeyBytes(raw_url) catch return RedisCacheBuildError.OutOfMemory;
        return ConnectionString { raw: copy };
    }

    pub fn deinit(*_) {
        freeKeyBytes(_.raw);
        let e: [0]u8 = [];
        _.raw = e[0..0];
    }

    /// Explicitly reveals the raw connection string including credentials.
    pub fn reveal(): []const u8 {
        return _.raw;
    }

    /// Always returns `"[REDACTED connection string]"` for safe logging/error formatting.
    pub fn displayRedacted(): string {
        return REDIS_REDACTED_PLACEHOLDER;
    }

    /// Returns a sanitized copy with credentials replaced by `[REDACTED]`.
    pub fn sanitized(): CacheVec<u8> {
        return sanitizeConnectionString(_.raw);
    }

    pub fn equals(other: ConnectionString): bool {
        return bytesEq(_.raw, other.raw);
    }
}

// ============================================================================
// RESP2/3 Wire Protocol Builder & Parser
// ============================================================================

/// Kind tag for parsed RESP frames.
pub enum RespValueKind: u8 {
    SimpleString = 0,
    Error = 1,
    Integer = 2,
    BulkString = 3,
    NullBulkString = 4,
    Array = 5,
    NullArray = 6,
}

/// Decoded RESP frame (slice-backed zero-copy view into the input wire buffer).
pub struct RespValue {
    pub kind: RespValueKind,
    pub str_val: []const u8,
    pub int_val: i64,
    pub array_len: usize,
    pub consumed_bytes: usize,

    pub fn isOk(): bool {
        return _.kind == RespValueKind.SimpleString && bytesEq(_.str_val, "OK");
    }

    pub fn isNull(): bool {
        return _.kind == RespValueKind.NullBulkString || _.kind == RespValueKind.NullArray;
    }

    pub fn isError(): bool {
        return _.kind == RespValueKind.Error;
    }
}

fn appendUnsignedDec(out: *CacheVec<u8>, v: u64) {
    if (v == 0) {
        * = out.push('0');
        return;
    }
    let tmp: [24]u8 = [0; 24];
    let n: usize = 0;
    let cur = v;
    while (cur > 0) {
        tmp[n] = ('0' as u8) + ((cur % 10) as u8);
        cur /= 10;
        n += 1;
    }
    while (n > 0) {
        n -= 1;
        * = out.push(tmp[n]);
    }
}

fn appendBulkArg(out: *CacheVec<u8>, arg: []const u8) {
    * = out.push('$');
    appendUnsignedDec(out, arg.len as u64);
    * = out.pushSlice("\r\n");
    * = out.pushSlice(arg);
    * = out.pushSlice("\r\n");
}

/// Encodes standard Redis commands into RESP Array wire frames.
pub struct RespCommandBuilder {
    pub static fn encodeCommand(args: []const []const u8): CacheVec<u8> {
        let out = CacheVec<u8>.withCapacity(64);
        * = out.push('*');
        appendUnsignedDec(&out, args.len as u64);
        * = out.pushSlice("\r\n");
        let i: usize = 0;
        while (i < args.len) {
            appendBulkArg(&out, args[i]);
            i += 1;
        }
        return out;
    }

    pub static fn cmdGet(key: []const u8): CacheVec<u8> {
        let args: [2][]const u8 = ["GET", key];
        return RespCommandBuilder.encodeCommand(args[0..2]);
    }

    pub static fn cmdSet(key: []const u8, value: []const u8): CacheVec<u8> {
        let args: [3][]const u8 = ["SET", key, value];
        return RespCommandBuilder.encodeCommand(args[0..3]);
    }

    pub static fn cmdPsetex(key: []const u8, ttl_ms: u64, value: []const u8): CacheVec<u8> {
        let ms_buf = CacheVec<u8>.withCapacity(24);
        defer ms_buf.deinit();
        appendUnsignedDec(&ms_buf, ttl_ms);
        let args: [4][]const u8 = ["PSETEX", key, ms_buf.asSlice(), value];
        return RespCommandBuilder.encodeCommand(args[0..4]);
    }

    pub static fn cmdPexpire(key: []const u8, ttl_ms: u64): CacheVec<u8> {
        let ms_buf = CacheVec<u8>.withCapacity(24);
        defer ms_buf.deinit();
        appendUnsignedDec(&ms_buf, ttl_ms);
        let args: [3][]const u8 = ["PEXPIRE", key, ms_buf.asSlice()];
        return RespCommandBuilder.encodeCommand(args[0..3]);
    }

    pub static fn cmdDel(key: []const u8): CacheVec<u8> {
        let args: [2][]const u8 = ["DEL", key];
        return RespCommandBuilder.encodeCommand(args[0..2]);
    }

    pub static fn cmdExists(key: []const u8): CacheVec<u8> {
        let args: [2][]const u8 = ["EXISTS", key];
        return RespCommandBuilder.encodeCommand(args[0..2]);
    }

    pub static fn cmdScanMatch(cursor: u64, pattern: []const u8, count: u64): CacheVec<u8> {
        let cur_buf = CacheVec<u8>.withCapacity(24);
        defer cur_buf.deinit();
        appendUnsignedDec(&cur_buf, cursor);
        let cnt_buf = CacheVec<u8>.withCapacity(24);
        defer cnt_buf.deinit();
        appendUnsignedDec(&cnt_buf, count);
        let args: [6][]const u8 = ["SCAN", cur_buf.asSlice(), "MATCH", pattern, "COUNT", cnt_buf.asSlice()];
        return RespCommandBuilder.encodeCommand(args[0..6]);
    }

    pub static fn cmdPing(): CacheVec<u8> {
        let args: [1][]const u8 = ["PING"];
        return RespCommandBuilder.encodeCommand(args[0..1]);
    }
}

/// Zero-copy RESP2/3 response parser.
pub struct RespParser {
    fn findCrlf(data: []const u8, start: usize): usize? {
        let i = start;
        while (i + 1 < data.len) {
            if (data[i] == '\r' && data[i + 1] == '\n') {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn parseSignedInt(slice: []const u8): i64 ! RedisCacheError {
        if (slice.len == 0) return RedisCacheError.ProtocolError;
        let neg = false;
        let idx: usize = 0;
        if (slice[0] == '-') {
            neg = true;
            idx = 1;
        } else if (slice[0] == '+') {
            idx = 1;
        }
        if (idx >= slice.len) return RedisCacheError.ProtocolError;
        let val: i64 = 0;
        while (idx < slice.len) {
            const c = slice[idx];
            if (c < '0' || c > '9') return RedisCacheError.ProtocolError;
            val = val * 10 + ((c - '0') as i64);
            idx += 1;
        }
        return if (neg) (0 - val) else val;
    }

    pub static fn parse(data: []const u8): RespValue ! RedisCacheError {
        if (data.len == 0) return RedisCacheError.UnexpectedEof;
        const p = RespParser {};
        const prefix = data[0];
        const crlf = p.findCrlf(data, 1) ?? return RedisCacheError.UnexpectedEof;
        const line = data[1..crlf];
        if (prefix == '+') {
            return RespValue {
                kind: RespValueKind.SimpleString,
                str_val: line,
                int_val: 0,
                array_len: 0,
                consumed_bytes: crlf + 2,
            };
        }
        if (prefix == '-') {
            return RespValue {
                kind: RespValueKind.Error,
                str_val: line,
                int_val: 0,
                array_len: 0,
                consumed_bytes: crlf + 2,
            };
        }
        if (prefix == ':') {
            const n = try p.parseSignedInt(line);
            return RespValue {
                kind: RespValueKind.Integer,
                str_val: "",
                int_val: n,
                array_len: 0,
                consumed_bytes: crlf + 2,
            };
        }
        if (prefix == '$') {
            const blen = try p.parseSignedInt(line);
            if (blen < 0) {
                return RespValue {
                    kind: RespValueKind.NullBulkString,
                    str_val: "",
                    int_val: 0,
                    array_len: 0,
                    consumed_bytes: crlf + 2,
                };
            }
            const ulen = blen as usize;
            const body_start = crlf + 2;
            const body_end = body_start + ulen;
            if (body_end + 2 > data.len) {
                return RedisCacheError.UnexpectedEof;
            }
            if (data[body_end] != '\r' || data[body_end + 1] != '\n') {
                return RedisCacheError.ProtocolError;
            }
            return RespValue {
                kind: RespValueKind.BulkString,
                str_val: data[body_start..body_end],
                int_val: 0,
                array_len: 0,
                consumed_bytes: body_end + 2,
            };
        }
        if (prefix == '*') {
            const alen = try p.parseSignedInt(line);
            if (alen < 0) {
                return RespValue {
                    kind: RespValueKind.NullArray,
                    str_val: "",
                    int_val: 0,
                    array_len: 0,
                    consumed_bytes: crlf + 2,
                };
            }
            return RespValue {
                kind: RespValueKind.Array,
                str_val: "",
                int_val: 0,
                array_len: alen as usize,
                consumed_bytes: crlf + 2,
            };
        }
        return RedisCacheError.ProtocolError;
    }
}

// ============================================================================
// RedisCache / AsyncRedisCache (with Deterministic Local Loopback Store)
// ============================================================================

enum RedisLocalState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct RedisLocalSlot {
    pub state: RedisLocalState,
    pub hash: u64,
    pub key: []u8,
    pub value: []u8,
    pub expires_at_ns: i64,

    pub static fn empty(): RedisLocalSlot {
        let e1: [0]u8 = [];
        let e2: [0]u8 = [];
        return RedisLocalSlot {
            state: RedisLocalState.Empty,
            hash: 0,
            key: e1[0..0],
            value: e2[0..0],
            expires_at_ns: NO_EXPIRATION_NS,
        };
    }

    pub fn isExpiredAt(now_ns: i64): bool {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) return false;
        return now_ns >= _.expires_at_ns;
    }
}

/// Redis-backed cache client with key prefix/namespace framing, credential sanitization,
/// RESP command generation, optional `IoValueCompression`, and an in-process loopback store
/// for offline/unit-test execution.
pub struct RedisCache {
    pub namespace: []u8,
    pub prefix: []u8,
    pub connection: ConnectionString,
    pub parsed_url: ParsedRedisUrl,
    pub ttl_ns: i64?,
    pub refresh: bool,
    pub strict_deserialization: bool,
    pub client_side_caching: bool,
    pub compression: IoValueCompression,
    pub slots: CacheVec<RedisLocalSlot>,
    pub count: usize,
    pub tombstones: usize,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: CacheMetrics,

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == RedisLocalState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
                freeKeyBytes(_.slots.ptr[i].value);
            }
            i += 1;
        }
        _.slots.deinit();
        freeKeyBytes(_.namespace);
        freeKeyBytes(_.prefix);
        _.connection.deinit();
        _.count = 0;
        _.tombstones = 0;
    }

    pub fn capabilities(): CacheCapabilities {
        return CacheCapabilities.redis();
    }

    pub fn generateKey(key: []const u8): CacheVec<u8> {
        return generateRedisKey(_.namespace, _.prefix, key);
    }

    pub fn clearPattern(): CacheVec<u8> {
        return clearMatchPattern(_.namespace, _.prefix);
    }

    pub fn sanitizedConnection(): CacheVec<u8> {
        return _.connection.sanitized();
    }

    pub fn buildGetCommand(key: []const u8): CacheVec<u8> {
        let full = _.generateKey(key);
        defer full.deinit();
        return RespCommandBuilder.cmdGet(full.asSlice());
    }

    pub fn buildSetCommand(*_, key: []const u8, value: []const u8): CacheVec<u8> ! RedisCacheError {
        let full = _.generateKey(key);
        defer full.deinit();
        let encoded = _.compression.encode(value) catch return RedisCacheError.CompressionError;
        defer encoded.deinit();
        if (ttl := _.ttl_ns) {
            const ms = try ttlMillis(Duration.fromNanos(ttl));
            return RespCommandBuilder.cmdPsetex(full.asSlice(), ms, encoded.asSlice());
        }
        return RespCommandBuilder.cmdSet(full.asSlice(), encoded.asSlice());
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_vec = CacheVec<RedisLocalSlot>.withCapacity(new_cap);
        if (new_vec.cap < new_cap) {
            new_vec.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_vec.push(RedisLocalSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.slots.len) {
            if (_.slots.ptr[j].state == RedisLocalState.Occupied) {
                let idx = (_.slots.ptr[j].hash as usize) & idx_mask;
                while (new_vec.ptr[idx].state == RedisLocalState.Occupied) {
                    idx = (idx + 1) & idx_mask;
                }
                new_vec.ptr[idx] = _.slots.ptr[j];
            }
            j += 1;
        }
        _.slots.deinit();
        _.slots = new_vec;
        _.tombstones = 0;
        return true;
    }

    fn findSlotRaw(full_key: []const u8, hash: u64): usize? {
        if (_.slots.len == 0) return null;
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == RedisLocalState.Empty) return null;
            if (st == RedisLocalState.Occupied &&
                _.slots.ptr[idx].hash == hash &&
                keysEqual(_.slots.ptr[idx].key, full_key))
            {
                return idx;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return null;
    }

    /// Stores `key` -> `value` in the Redis cache (loopback backend + compression framing).
    pub fn set(*_, key: []const u8, value: []const u8): void ! RedisCacheError {
        if (_.slots.len == 0) {
            if (!_.rehash(16)) return RedisCacheError.OutOfMemory;
        } else if ((_.count + _.tombstones + 1) * 4 >= _.slots.len * 3) {
            const next_cap = if (_.count * 2 >= _.slots.len) (_.slots.len * 2) else _.slots.len;
            if (!_.rehash(next_cap)) return RedisCacheError.OutOfMemory;
        }
        let full = _.generateKey(key);
        defer full.deinit();
        let encoded = _.compression.encode(value) catch return RedisCacheError.CompressionError;
        defer encoded.deinit();
        const now_ns = _.clock.nowNs();
        let exp_ns: i64 = NO_EXPIRATION_NS;
        if (ttl := _.ttl_ns) {
            const ms = try ttlMillis(Duration.fromNanos(ttl));
            exp_ns = now_ns + (ms as i64) * 1_000_000;
        }
        const hash = _.hasher.hashBytes(full.asSlice());
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == RedisLocalState.Empty) {
                const target = first_tombstone ?? idx;
                const k_copy = cloneKeyBytes(full.asSlice()) catch return RedisCacheError.OutOfMemory;
                const v_copy = cloneKeyBytes(encoded.asSlice()) catch {
                    freeKeyBytes(k_copy);
                    return RedisCacheError.OutOfMemory;
                };
                if (first_tombstone != null) _.tombstones -= 1;
                _.slots.ptr[target] = RedisLocalSlot {
                    state: RedisLocalState.Occupied,
                    hash: hash,
                    key: k_copy,
                    value: v_copy,
                    expires_at_ns: exp_ns,
                };
                _.count += 1;
                _.stats.recordInsert();
                _.stats.current_len = _.count;
                return;
            }
            if (st == RedisLocalState.Tombstone) {
                if (first_tombstone == null) first_tombstone = idx;
            } else if (_.slots.ptr[idx].hash == hash && keysEqual(_.slots.ptr[idx].key, full.asSlice())) {
                const v_copy = cloneKeyBytes(encoded.asSlice()) catch return RedisCacheError.OutOfMemory;
                freeKeyBytes(_.slots.ptr[idx].value);
                _.slots.ptr[idx].value = v_copy;
                _.slots.ptr[idx].expires_at_ns = exp_ns;
                _.stats.recordUpdate();
                return;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
    }

    /// Retrieves `key` from the Redis cache, decoding any compression frame.
    pub fn get(*_, key: []const u8): CacheVec<u8>? ! RedisCacheError {
        let full = _.generateKey(key);
        defer full.deinit();
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(full.asSlice());
        if (idx := _.findSlotRaw(full.asSlice(), hash)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                freeKeyBytes(_.slots.ptr[idx].key);
                freeKeyBytes(_.slots.ptr[idx].value);
                _.slots.ptr[idx] = RedisLocalSlot.empty();
                _.slots.ptr[idx].state = RedisLocalState.Tombstone;
                _.count -= 1;
                _.tombstones += 1;
                _.stats.recordExpiration();
                _.stats.recordMiss();
                _.stats.current_len = _.count;
                return null;
            }
            if (_.refresh) {
                if (ttl := _.ttl_ns) {
                    const ms = try ttlMillis(Duration.fromNanos(ttl));
                    _.slots.ptr[idx].expires_at_ns = now_ns + (ms as i64) * 1_000_000;
                }
            }
            _.stats.recordHit();
            const decoded = _.compression.decode(_.slots.ptr[idx].value) catch {
                return RedisCacheError.CompressionError;
            };
            return decoded;
        }
        _.stats.recordMiss();
        return null;
    }

    pub fn remove(*_, key: []const u8): bool {
        let full = _.generateKey(key);
        defer full.deinit();
        const hash = _.hasher.hashBytes(full.asSlice());
        if (idx := _.findSlotRaw(full.asSlice(), hash)) {
            freeKeyBytes(_.slots.ptr[idx].key);
            freeKeyBytes(_.slots.ptr[idx].value);
            _.slots.ptr[idx] = RedisLocalSlot.empty();
            _.slots.ptr[idx].state = RedisLocalState.Tombstone;
            _.count -= 1;
            _.tombstones += 1;
            _.stats.recordRemoval();
            _.stats.current_len = _.count;
            return true;
        }
        return false;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == RedisLocalState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
                freeKeyBytes(_.slots.ptr[i].value);
            }
            _.slots.ptr[i] = RedisLocalSlot.empty();
            i += 1;
        }
        _.count = 0;
        _.tombstones = 0;
        _.stats.recordClear();
        _.stats.current_len = 0;
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn metrics(): CacheMetrics {
        let m = _.stats;
        m.current_len = _.count;
        return m;
    }
}

/// Alias matching upstream `AsyncRedisCache`.
pub type AsyncRedisCache = RedisCache;

// ============================================================================
// RedisCacheBuilder / AsyncRedisCacheBuilder
// ============================================================================

/// Fluent builder for `RedisCache` / `AsyncRedisCache`.
pub struct RedisCacheBuilder {
    pub namespace: []const u8,
    pub prefix: ([]const u8)?,
    pub connection_string: ([]const u8)?,
    pub ttl_ns: i64?,
    pub refresh: bool,
    pub strict_deserialization: bool,
    pub client_side_caching: bool,
    pub pool_max_size: u32?,
    pub compression: IoValueCompression,
    pub clock: CacheClock,

    pub static fn new(): RedisCacheBuilder {
        return RedisCacheBuilder {
            namespace: REDIS_DEFAULT_NAMESPACE,
            prefix: null,
            connection_string: null,
            ttl_ns: null,
            refresh: false,
            strict_deserialization: false,
            client_side_caching: false,
            pool_max_size: null,
            compression: IoValueCompression.new(),
            clock: CacheClock.system(),
        };
    }

    pub fn setNamespace(*_, ns: []const u8): *RedisCacheBuilder {
        _.namespace = ns;
        return _;
    }

    pub fn setPrefix(*_, prefix: []const u8): *RedisCacheBuilder {
        _.prefix = prefix;
        return _;
    }

    pub fn setConnectionString(*_, conn: []const u8): *RedisCacheBuilder {
        _.connection_string = conn;
        return _;
    }

    pub fn setLifespanSecs(*_, secs: u64): *RedisCacheBuilder {
        _.ttl_ns = secsToNanos(secs);
        return _;
    }

    pub fn setLifespanNs(*_, ns: i64): *RedisCacheBuilder {
        _.ttl_ns = ns;
        return _;
    }

    pub fn setTtl(*_, dur: Duration): *RedisCacheBuilder {
        _.ttl_ns = dur.toNanos();
        return _;
    }

    pub fn setRefresh(*_, refresh: bool): *RedisCacheBuilder {
        _.refresh = refresh;
        return _;
    }

    pub fn setClientSideCaching(*_, enabled: bool): *RedisCacheBuilder {
        _.client_side_caching = enabled;
        return _;
    }

    pub fn setPoolMaxSize(*_, max_size: u32): *RedisCacheBuilder {
        _.pool_max_size = max_size;
        return _;
    }

    pub fn setCompression(*_, algorithm: Compression): *RedisCacheBuilder {
        _.compression.setAlgorithm(algorithm);
        return _;
    }

    pub fn setClock(*_, clock: CacheClock): *RedisCacheBuilder {
        _.clock = clock;
        return _;
    }

    pub fn build(): RedisCache ! RedisCacheBuildError {
        const pfx = _.prefix ?? return RedisCacheBuildError.MissingPrefix;
        const conn_raw = _.connection_string ?? return RedisCacheBuildError.MissingConnectionString;
        if (ttl := _.ttl_ns) {
            if (ttl <= 0) return RedisCacheBuildError.ZeroTtl;
        }
        const parsed = try ParsedRedisUrl.parse(conn_raw);
        if (_.client_side_caching && parsed.is_resp2_pinned) {
            return RedisCacheBuildError.Resp2DowngradeWithClientSideCaching;
        }
        const conn = try ConnectionString.new(conn_raw);
        const ns_copy = cloneKeyBytes(_.namespace) catch {
            let mut_conn = conn;
            mut_conn.deinit();
            return RedisCacheBuildError.OutOfMemory;
        };
        const pfx_copy = cloneKeyBytes(pfx) catch {
            freeKeyBytes(ns_copy);
            let mut_conn = conn;
            mut_conn.deinit();
            return RedisCacheBuildError.OutOfMemory;
        };
        const cap = tableCapacityFor(16);
        let slots_vec = CacheVec<RedisLocalSlot>.withCapacity(cap);
        let i: usize = 0;
        while (i < cap) {
            * = slots_vec.push(RedisLocalSlot.empty());
            i += 1;
        }
        return RedisCache {
            namespace: ns_copy,
            prefix: pfx_copy,
            connection: conn,
            parsed_url: parsed,
            ttl_ns: _.ttl_ns,
            refresh: _.refresh,
            strict_deserialization: _.strict_deserialization,
            client_side_caching: _.client_side_caching,
            compression: _.compression,
            slots: slots_vec,
            count: 0,
            tombstones: 0,
            hasher: KeyHasher.defaultHasher(),
            clock: _.clock,
            stats: CacheMetrics.new(),
        };
    }
}

pub type AsyncRedisCacheBuilder = RedisCacheBuilder;
