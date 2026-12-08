// Persistent file-backed disk cache (`DiskCache` / `RedbCache`, builders, WAL framing & compaction)
// Migrated from crates.io/cached@4.2.0 (src/stores/redb/mod.rs)

import { Duration } from "../traits.cp";
import { exists, mkdir, readFileSync, writeFileSync } from "cap:fs";
import { crc32 } from "cap:deflate";
import { bytesEq } from "../traits.cp";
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
import { Compression, CompressionError, IoValueCompression } from "./compression.cp";

const std = @import("std");

// ============================================================================
// On-Disk Format Constants (Version 3 — matches upstream redb/mod.rs)
// ============================================================================

pub const DISK_FILE_PREFIX: string = "cached_disk_cache";
pub const DISK_FILE_VERSION: u64 = 3;
pub const DISK_WAL_MAGIC: [4]u8 = [0x43, 0x44, 0x4b, 0x33]; // "CDK3"
pub const DISK_REC_SET: u8 = 1;
pub const DISK_REC_DEL: u8 = 2;
pub const DISK_REC_CLEAR: u8 = 3;
pub const DISK_REC_HEADER_LEN: usize = 32;

// ============================================================================
// Errors & Stats
// ============================================================================

/// Error returned when building a `DiskCache` / `RedbCache`.
pub err DiskCacheBuildError {
    MissingName,
    InvalidCacheName,
    ZeroTtl,
    IoError,
    StorageError,
    CorruptFile,
    OutOfMemory,
}

pub type RedbCacheBuildError = DiskCacheBuildError;

/// Error returned by `DiskCache` / `RedbCache` operations.
pub err DiskCacheError {
    IoError,
    StorageError,
    SerializationError,
    DeserializationError,
    CompressionError,
    CorruptRecord,
    ChecksumMismatch,
    OutOfMemory,
    InvalidConfig,
}

pub type RedbCacheError = DiskCacheError;

/// Telemetry snapshot for `DiskCache` / `RedbCache`.
pub struct DiskCacheStats {
    pub live_entries: usize,
    pub total_records_on_disk: usize,
    pub file_size_bytes: usize,
    pub compactions: u64,
    pub flushes: u64,
    pub hits: u64,
    pub misses: u64,
    pub expirations: u64,
    pub corrupt_records_skipped: u64,

    pub static fn new(): DiskCacheStats {
        return DiskCacheStats {
            live_entries: 0,
            total_records_on_disk: 0,
            file_size_bytes: 0,
            compactions: 0,
            flushes: 0,
            hits: 0,
            misses: 0,
            expirations: 0,
            corrupt_records_skipped: 0,
        };
    }

    pub fn wasteRatio(): f64 {
        if (_.total_records_on_disk == 0) return 0.0;
        if (_.live_entries >= _.total_records_on_disk) return 0.0;
        const dead = _.total_records_on_disk - _.live_entries;
        return (dead as f64) / (_.total_records_on_disk as f64);
    }
}

pub type RedbCacheStats = DiskCacheStats;

// ============================================================================
// Cross-Platform Cache Name Validation (exact upstream redb/mod.rs rules)
// ============================================================================

/// Validates that `name` is safe as a cross-platform filename component:
/// - must not be empty, `.`, or `..`
/// - must not contain `/`, `\`, `:`, `<`, `>`, `"`, `|`, `?`, `*`
/// - must not contain ASCII control characters (`0x00..=0x1F` or `0x7F`)
pub fn validateCacheName(name: []const u8): bool {
    if (name.len == 0) return false;
    if (bytesEq(name, ".") || bytesEq(name, "..")) return false;
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        if (c <= 0x1f || c == 0x7f) return false;
        if (c == '/' || c == '\\' || c == ':' || c == '<' || c == '>' ||
            c == '"' || c == '|' || c == '?' || c == '*')
        {
            return false;
        }
        i += 1;
    }
    return true;
}

// ============================================================================
// DiskConnectionConfig
// ============================================================================

/// Configuration descriptor for `DiskCache` / `RedbCache`.
pub struct DiskConnectionConfig {
    pub disk_dir: []const u8,
    pub cache_name: []const u8,
    pub ttl_ns: i64?,
    pub refresh: bool,
    pub durable: bool,
    pub strict_deserialization: bool,
    pub auto_compact_threshold: usize,
    pub compression: IoValueCompression,

    pub static fn new(disk_dir: []const u8, cache_name: []const u8): DiskConnectionConfig {
        return DiskConnectionConfig {
            disk_dir: disk_dir,
            cache_name: cache_name,
            ttl_ns: null,
            refresh: false,
            durable: true,
            strict_deserialization: false,
            auto_compact_threshold: 256,
            compression: IoValueCompression.new(),
        };
    }
}

// ============================================================================
// Binary Endian Helpers
// ============================================================================

fn diskWriteU32LE(buf: []u8, off: usize, v: u32) {
    buf[off] = (v & 0xff) as u8;
    buf[off + 1] = ((v >> 8) & 0xff) as u8;
    buf[off + 2] = ((v >> 16) & 0xff) as u8;
    buf[off + 3] = ((v >> 24) & 0xff) as u8;
}

fn diskWriteI64LE(buf: []u8, off: usize, v: i64) {
    const u: u64 = @bitCast(v);
    buf[off] = (u & 0xff) as u8;
    buf[off + 1] = ((u >> 8) & 0xff) as u8;
    buf[off + 2] = ((u >> 16) & 0xff) as u8;
    buf[off + 3] = ((u >> 24) & 0xff) as u8;
    buf[off + 4] = ((u >> 32) & 0xff) as u8;
    buf[off + 5] = ((u >> 40) & 0xff) as u8;
    buf[off + 6] = ((u >> 48) & 0xff) as u8;
    buf[off + 7] = ((u >> 56) & 0xff) as u8;
}

fn diskReadU32LE(buf: []const u8, off: usize): u32 {
    return (buf[off] as u32) |
        ((buf[off + 1] as u32) << 8) |
        ((buf[off + 2] as u32) << 16) |
        ((buf[off + 3] as u32) << 24);
}

fn diskReadI64LE(buf: []const u8, off: usize): i64 {
    const u: u64 = (buf[off] as u64) |
        ((buf[off + 1] as u64) << 8) |
        ((buf[off + 2] as u64) << 16) |
        ((buf[off + 3] as u64) << 24) |
        ((buf[off + 4] as u64) << 32) |
        ((buf[off + 5] as u64) << 40) |
        ((buf[off + 6] as u64) << 48) |
        ((buf[off + 7] as u64) << 56);
    return @bitCast(u);
}

// ============================================================================
// In-Memory Index Entry for Persistent Byte Values
// ============================================================================

enum DiskSlotState: u8 {
    Empty = 0,
    Occupied = 1,
    Tombstone = 2,
}

struct DiskIndexSlot {
    pub state: DiskSlotState,
    pub hash: u64,
    pub key: []u8,
    pub value: []u8,
    pub created_at_ns: i64,
    pub expires_at_ns: i64,

    pub static fn empty(): DiskIndexSlot {
        let e1: [0]u8 = [];
        let e2: [0]u8 = [];
        return DiskIndexSlot {
            state: DiskSlotState.Empty,
            hash: 0,
            key: e1[0..0],
            value: e2[0..0],
            created_at_ns: 0,
            expires_at_ns: NO_EXPIRATION_NS,
        };
    }

    pub fn isExpiredAt(now_ns: i64): bool {
        if (_.expires_at_ns <= NO_EXPIRATION_NS) return false;
        return now_ns >= _.expires_at_ns;
    }
}

// ============================================================================
// DiskCache / RedbCache — Persistent Binary-Framed Key-Value Cache
// ============================================================================

/// Persistent file-backed key-value cache with binary WAL framing, CRC32 integrity checks,
/// optional `IoValueCompression`, TTL expiration, prefix namespace, and compaction.
///
/// Mirrors `cached::stores::RedbCache` / `DiskCache`.
pub struct DiskCache {
    pub file_path: []u8,
    pub dir_path: []u8,
    pub cache_name: []u8,
    pub prefix: []u8,
    pub slots: CacheVec<DiskIndexSlot>,
    pub count: usize,
    pub tombstones: usize,
    pub ttl_ns: i64?,
    pub refresh: bool,
    pub durable: bool,
    pub strict_deserialization: bool,
    pub compression: IoValueCompression,
    pub hasher: KeyHasher,
    pub clock: CacheClock,
    pub stats: DiskCacheStats,

    static fn buildFilePath(dir: []const u8, name: []const u8): []u8 ! DiskCacheBuildError {
        let out = CacheVec<u8>.withCapacity(dir.len + name.len + 40);
        if (dir.len > 0) {
            if (!out.pushSlice(dir)) {
                out.deinit();
                return DiskCacheBuildError.OutOfMemory;
            }
            if (dir[dir.len - 1] != '/') {
                if (!out.push('/')) {
                    out.deinit();
                    return DiskCacheBuildError.OutOfMemory;
                }
            }
        }
        if (!out.pushSlice(DISK_FILE_PREFIX) ||
            !out.push('_') ||
            !out.pushSlice(name) ||
            !out.pushSlice("_v3.cdb"))
        {
            out.deinit();
            return DiskCacheBuildError.OutOfMemory;
        }
        const res = cloneKeyBytes(out.asSlice()) catch {
            out.deinit();
            return DiskCacheBuildError.OutOfMemory;
        };
        out.deinit();
        return res;
    }

    pub static fn open(cfg: DiskConnectionConfig): DiskCache ! DiskCacheBuildError {
        if (!validateCacheName(cfg.cache_name)) {
            return DiskCacheBuildError.InvalidCacheName;
        }
        if (ttl := cfg.ttl_ns) {
            if (ttl <= 0) return DiskCacheBuildError.ZeroTtl;
        }
        if (cfg.disk_dir.len > 0 && !exists(cfg.disk_dir)) {
            mkdir(cfg.disk_dir);
        }
        const fpath = try DiskCache.buildFilePath(cfg.disk_dir, cfg.cache_name);
        const dpath = cloneKeyBytes(cfg.disk_dir) catch {
            freeKeyBytes(fpath);
            return DiskCacheBuildError.OutOfMemory;
        };
        const cname = cloneKeyBytes(cfg.cache_name) catch {
            freeKeyBytes(fpath);
            freeKeyBytes(dpath);
            return DiskCacheBuildError.OutOfMemory;
        };
        let empty_prefix: [0]u8 = [];
        const table_cap = tableCapacityFor(32);
        let slots_vec = CacheVec<DiskIndexSlot>.withCapacity(table_cap);
        let i: usize = 0;
        while (i < table_cap) {
            * = slots_vec.push(DiskIndexSlot.empty());
            i += 1;
        }
        let cache = DiskCache {
            file_path: fpath,
            dir_path: dpath,
            cache_name: cname,
            prefix: empty_prefix[0..0],
            slots: slots_vec,
            count: 0,
            tombstones: 0,
            ttl_ns: cfg.ttl_ns,
            refresh: cfg.refresh,
            durable: cfg.durable,
            strict_deserialization: cfg.strict_deserialization,
            compression: cfg.compression,
            hasher: KeyHasher.defaultHasher(),
            clock: CacheClock.system(),
            stats: DiskCacheStats.new(),
        };
        if (exists(cache.file_path)) {
            cache.loadFromDisk() catch {
                if (cache.strict_deserialization) {
                    cache.deinit();
                    return DiskCacheBuildError.CorruptFile;
                }
            };
        }
        return cache;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == DiskSlotState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
                freeKeyBytes(_.slots.ptr[i].value);
            }
            i += 1;
        }
        _.slots.deinit();
        freeKeyBytes(_.file_path);
        freeKeyBytes(_.dir_path);
        freeKeyBytes(_.cache_name);
        freeKeyBytes(_.prefix);
        let e: [0]u8 = [];
        _.file_path = e[0..0];
        _.dir_path = e[0..0];
        _.cache_name = e[0..0];
        _.prefix = e[0..0];
        _.count = 0;
        _.tombstones = 0;
    }

    pub fn capabilities(): CacheCapabilities {
        return CacheCapabilities.disk();
    }

    pub fn filePath(): []const u8 {
        return _.file_path;
    }

    pub fn connectionConfig(): DiskConnectionConfig {
        return DiskConnectionConfig {
            disk_dir: _.dir_path,
            cache_name: _.cache_name,
            ttl_ns: _.ttl_ns,
            refresh: _.refresh,
            durable: _.durable,
            strict_deserialization: _.strict_deserialization,
            auto_compact_threshold: 256,
            compression: _.compression,
        };
    }

    pub fn setPrefix(*_, prefix: []const u8) {
        freeKeyBytes(_.prefix);
        if (cloned := cloneKeyBytes(prefix) catch null) {
            _.prefix = cloned;
        } else {
            let e: [0]u8 = [];
            _.prefix = e[0..0];
        }
    }

    fn formatPrefixedKey(key: []const u8): CacheVec<u8> {
        let out = CacheVec<u8>.withCapacity(_.prefix.len + key.len + 1);
        if (_.prefix.len > 0) {
            * = out.pushSlice(_.prefix);
            * = out.push(':');
        }
        * = out.pushSlice(key);
        return out;
    }

    fn rehash(*_, new_cap: usize): bool {
        let new_vec = CacheVec<DiskIndexSlot>.withCapacity(new_cap);
        if (new_vec.cap < new_cap) {
            new_vec.deinit();
            return false;
        }
        let i: usize = 0;
        while (i < new_cap) {
            * = new_vec.push(DiskIndexSlot.empty());
            i += 1;
        }
        const idx_mask = new_cap - 1;
        let j: usize = 0;
        while (j < _.slots.len) {
            if (_.slots.ptr[j].state == DiskSlotState.Occupied) {
                let idx = (_.slots.ptr[j].hash as usize) & idx_mask;
                while (new_vec.ptr[idx].state == DiskSlotState.Occupied) {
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

    fn maybeGrow(*_): bool {
        if (_.slots.len == 0) return _.rehash(16);
        if ((_.count + _.tombstones + 1) * 4 >= _.slots.len * 3) {
            const next_cap = if (_.count * 2 >= _.slots.len) (_.slots.len * 2) else _.slots.len;
            return _.rehash(next_cap);
        }
        return true;
    }

    fn findSlotRaw(full_key: []const u8, hash: u64): usize? {
        if (_.slots.len == 0) return null;
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == DiskSlotState.Empty) return null;
            if (st == DiskSlotState.Occupied &&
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

    fn putInMemory(*_, full_key: []const u8, val: []const u8, created_at_ns: i64, expires_at_ns: i64): bool {
        if (!_.maybeGrow()) return false;
        const hash = _.hasher.hashBytes(full_key);
        const idx_mask = _.slots.len - 1;
        let idx = (hash as usize) & idx_mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.slots.len) {
            const st = _.slots.ptr[idx].state;
            if (st == DiskSlotState.Empty) {
                const target = first_tombstone ?? idx;
                const k_copy = cloneKeyBytes(full_key) catch return false;
                const v_copy = cloneKeyBytes(val) catch {
                    freeKeyBytes(k_copy);
                    return false;
                };
                if (first_tombstone != null) _.tombstones -= 1;
                _.slots.ptr[target] = DiskIndexSlot {
                    state: DiskSlotState.Occupied,
                    hash: hash,
                    key: k_copy,
                    value: v_copy,
                    created_at_ns: created_at_ns,
                    expires_at_ns: expires_at_ns,
                };
                _.count += 1;
                _.stats.live_entries = _.count;
                return true;
            }
            if (st == DiskSlotState.Tombstone) {
                if (first_tombstone == null) first_tombstone = idx;
            } else if (_.slots.ptr[idx].hash == hash && keysEqual(_.slots.ptr[idx].key, full_key)) {
                const v_copy = cloneKeyBytes(val) catch return false;
                freeKeyBytes(_.slots.ptr[idx].value);
                _.slots.ptr[idx].value = v_copy;
                _.slots.ptr[idx].created_at_ns = created_at_ns;
                _.slots.ptr[idx].expires_at_ns = expires_at_ns;
                return true;
            }
            idx = (idx + 1) & idx_mask;
            probes += 1;
        }
        return false;
    }

    fn deleteInMemory(*_, full_key: []const u8): bool {
        const hash = _.hasher.hashBytes(full_key);
        if (idx := _.findSlotRaw(full_key, hash)) {
            freeKeyBytes(_.slots.ptr[idx].key);
            freeKeyBytes(_.slots.ptr[idx].value);
            _.slots.ptr[idx] = DiskIndexSlot.empty();
            _.slots.ptr[idx].state = DiskSlotState.Tombstone;
            _.count -= 1;
            _.tombstones += 1;
            _.stats.live_entries = _.count;
            return true;
        }
        return false;
    }

    fn clearInMemory(*_) {
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == DiskSlotState.Occupied) {
                freeKeyBytes(_.slots.ptr[i].key);
                freeKeyBytes(_.slots.ptr[i].value);
            }
            _.slots.ptr[i] = DiskIndexSlot.empty();
            i += 1;
        }
        _.count = 0;
        _.tombstones = 0;
        _.stats.live_entries = 0;
    }

    /// Serializes all live entries into a compact binary snapshot and writes to disk via `cap:fs`.
    pub fn compact(*_): void ! DiskCacheError {
        const now_ns = _.clock.nowNs();
        let out = CacheVec<u8>.withCapacity(256);
        defer out.deinit();
        if (!out.pushSlice(DISK_WAL_MAGIC[0..4])) return DiskCacheError.OutOfMemory;
        let written_records: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == DiskSlotState.Occupied) {
                if (_.slots.ptr[i].isExpiredAt(now_ns)) {
                    freeKeyBytes(_.slots.ptr[i].key);
                    freeKeyBytes(_.slots.ptr[i].value);
                    _.slots.ptr[i] = DiskIndexSlot.empty();
                    _.slots.ptr[i].state = DiskSlotState.Tombstone;
                    _.count -= 1;
                    _.tombstones += 1;
                    _.stats.expirations += 1;
                } else {
                    let encoded_val = _.compression.encode(_.slots.ptr[i].value) catch {
                        return DiskCacheError.CompressionError;
                    };
                    defer encoded_val.deinit();
                    let rec_hdr: [32]u8 = [0; 32];
                    rec_hdr[0] = DISK_REC_SET;
                    diskWriteU32LE(rec_hdr[0..32], 4, _.slots.ptr[i].key.len as u32);
                    diskWriteU32LE(rec_hdr[0..32], 8, encoded_val.len as u32);
                    diskWriteI64LE(rec_hdr[0..32], 12, _.slots.ptr[i].created_at_ns);
                    diskWriteI64LE(rec_hdr[0..32], 20, _.slots.ptr[i].expires_at_ns);
                    const sum = crc32(encoded_val.asSlice());
                    diskWriteU32LE(rec_hdr[0..32], 28, sum);
                    if (!out.pushSlice(rec_hdr[0..32]) ||
                        !out.pushSlice(_.slots.ptr[i].key) ||
                        !out.pushSlice(encoded_val.asSlice()))
                    {
                        return DiskCacheError.OutOfMemory;
                    }
                    written_records += 1;
                }
            }
            i += 1;
        }
        writeFileSync(_.file_path, out.asSlice());
        _.stats.live_entries = _.count;
        _.stats.total_records_on_disk = written_records;
        _.stats.file_size_bytes = out.len;
        _.stats.compactions += 1;
        _.stats.flushes += 1;
    }

    /// Loads records from the binary cache file on disk.
    pub fn loadFromDisk(*_): void ! DiskCacheError {
        if (!exists(_.file_path)) {
            return;
        }
        const raw = readFileSync(_.file_path);
        if (raw.len < 4) {
            return DiskCacheError.CorruptRecord;
        }
        if (raw[0] != DISK_WAL_MAGIC[0] ||
            raw[1] != DISK_WAL_MAGIC[1] ||
            raw[2] != DISK_WAL_MAGIC[2] ||
            raw[3] != DISK_WAL_MAGIC[3])
        {
            return DiskCacheError.CorruptRecord;
        }
        let pos: usize = 4;
        let records: usize = 0;
        const now_ns = _.clock.nowNs();
        while (pos + DISK_REC_HEADER_LEN <= raw.len) {
            const op = raw[pos];
            const klen = diskReadU32LE(raw, pos + 4) as usize;
            const vlen = diskReadU32LE(raw, pos + 8) as usize;
            const created_at = diskReadI64LE(raw, pos + 12);
            const expires_at = diskReadI64LE(raw, pos + 20);
            const expected_crc = diskReadU32LE(raw, pos + 28);
            pos += DISK_REC_HEADER_LEN;
            if (pos + klen + vlen > raw.len) {
                _.stats.corrupt_records_skipped += 1;
                if (_.strict_deserialization) return DiskCacheError.CorruptRecord;
                break;
            }
            const kslice = raw[pos .. pos + klen];
            pos += klen;
            const vslice = raw[pos .. pos + vlen];
            pos += vlen;
            records += 1;
            if (op == DISK_REC_CLEAR) {
                _.clearInMemory();
            } else if (op == DISK_REC_DEL) {
                * = _.deleteInMemory(kslice);
            } else if (op == DISK_REC_SET) {
                const actual_crc = crc32(vslice);
                if (actual_crc != expected_crc) {
                    _.stats.corrupt_records_skipped += 1;
                    if (_.strict_deserialization) return DiskCacheError.ChecksumMismatch;
                    continue;
                }
                if (expires_at > NO_EXPIRATION_NS && now_ns >= expires_at) {
                    _.stats.expirations += 1;
                    continue;
                }
                let decoded = _.compression.decode(vslice) catch {
                    _.stats.corrupt_records_skipped += 1;
                    if (_.strict_deserialization) return DiskCacheError.CompressionError;
                    continue;
                };
                defer decoded.deinit();
                * = _.putInMemory(kslice, decoded.asSlice(), created_at, expires_at);
            }
        }
        _.stats.total_records_on_disk = records;
        _.stats.file_size_bytes = raw.len;
        _.stats.live_entries = _.count;
    }

    /// Inserts `key` -> `value` bytes and persists to disk if `durable` is enabled.
    pub fn set(*_, key: []const u8, value: []const u8): void ! DiskCacheError {
        const ttl = _.ttl_ns ?? 0;
        return _.setWithTtlNs(key, value, ttl);
    }

    /// Inserts `key` -> `value` bytes with an explicit TTL in nanoseconds (`0` = no expiry).
    pub fn setWithTtlNs(*_, key: []const u8, value: []const u8, ttl_ns: i64): void ! DiskCacheError {
        let fkey = _.formatPrefixedKey(key);
        defer fkey.deinit();
        const now_ns = _.clock.nowNs();
        const exp_ns: i64 = if (ttl_ns > 0) (now_ns + ttl_ns) else NO_EXPIRATION_NS;
        if (!_.putInMemory(fkey.asSlice(), value, now_ns, exp_ns)) {
            return DiskCacheError.OutOfMemory;
        }
        if (_.durable) {
            try _.compact();
        }
    }

    /// Retrieves `key` bytes as a newly allocated `CacheVec<u8>`, or `null` if missing/expired.
    pub fn get(*_, key: []const u8): CacheVec<u8>? {
        let fkey = _.formatPrefixedKey(key);
        defer fkey.deinit();
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(fkey.asSlice());
        if (idx := _.findSlotRaw(fkey.asSlice(), hash)) {
            if (_.slots.ptr[idx].isExpiredAt(now_ns)) {
                * = _.deleteInMemory(fkey.asSlice());
                _.stats.expirations += 1;
                _.stats.misses += 1;
                return null;
            }
            if (_.refresh) {
                if (ttl := _.ttl_ns) {
                    if (ttl > 0) {
                        _.slots.ptr[idx].expires_at_ns = now_ns + ttl;
                    }
                }
            }
            _.stats.hits += 1;
            let out = CacheVec<u8>.withCapacity(_.slots.ptr[idx].value.len);
            * = out.pushSlice(_.slots.ptr[idx].value);
            return out;
        }
        _.stats.misses += 1;
        return null;
    }

    pub fn containsKey(key: []const u8): bool {
        let fkey = _.formatPrefixedKey(key);
        defer fkey.deinit();
        const now_ns = _.clock.nowNs();
        const hash = _.hasher.hashBytes(fkey.asSlice());
        if (idx := _.findSlotRaw(fkey.asSlice(), hash)) {
            return !_.slots.ptr[idx].isExpiredAt(now_ns);
        }
        return false;
    }

    pub fn remove(*_, key: []const u8): bool ! DiskCacheError {
        let fkey = _.formatPrefixedKey(key);
        defer fkey.deinit();
        const existed = _.deleteInMemory(fkey.asSlice());
        if (existed && _.durable) {
            try _.compact();
        }
        return existed;
    }

    pub fn pruneExpired(*_): usize ! DiskCacheError {
        const now_ns = _.clock.nowNs();
        let pruned: usize = 0;
        let i: usize = 0;
        while (i < _.slots.len) {
            if (_.slots.ptr[i].state == DiskSlotState.Occupied && _.slots.ptr[i].isExpiredAt(now_ns)) {
                freeKeyBytes(_.slots.ptr[i].key);
                freeKeyBytes(_.slots.ptr[i].value);
                _.slots.ptr[i] = DiskIndexSlot.empty();
                _.slots.ptr[i].state = DiskSlotState.Tombstone;
                _.count -= 1;
                _.tombstones += 1;
                _.stats.expirations += 1;
                pruned += 1;
            }
            i += 1;
        }
        _.stats.live_entries = _.count;
        if (pruned > 0 && _.durable) {
            try _.compact();
        }
        return pruned;
    }

    pub fn clear(*_): void ! DiskCacheError {
        _.clearInMemory();
        if (_.durable) {
            try _.compact();
        }
    }

    pub fn sync(*_): void ! DiskCacheError {
        try _.compact();
    }

    /// Removes the backing cache file from disk.
    pub fn deleteBackingFile(*_) {
        if (exists(_.file_path)) {
            @fs_remove(_.file_path);
        }
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn getStats(): DiskCacheStats {
        let s = _.stats;
        s.live_entries = _.count;
        return s;
    }
}

/// Alias matching upstream `cached::stores::RedbCache`.
pub type RedbCache = DiskCache;

// ============================================================================
// DiskCacheBuilder / RedbCacheBuilder
// ============================================================================

/// Fluent builder for `DiskCache` / `RedbCache`.
pub struct DiskCacheBuilder {
    pub disk_dir: []const u8,
    pub cache_name: ([]const u8)?,
    pub prefix: ([]const u8)?,
    pub ttl_ns: i64?,
    pub refresh: bool,
    pub durable: bool,
    pub strict_deserialization: bool,
    pub compression: IoValueCompression,
    pub clock: CacheClock,

    pub static fn new(): DiskCacheBuilder {
        return DiskCacheBuilder {
            disk_dir: "/tmp",
            cache_name: null,
            prefix: null,
            ttl_ns: null,
            refresh: false,
            durable: true,
            strict_deserialization: false,
            compression: IoValueCompression.new(),
            clock: CacheClock.system(),
        };
    }

    pub fn setDiskDirectory(*_, dir: []const u8): *DiskCacheBuilder {
        _.disk_dir = dir;
        return _;
    }

    pub fn name(*_, cache_name: []const u8): *DiskCacheBuilder {
        _.cache_name = cache_name;
        return _;
    }

    pub fn setPrefix(*_, prefix: []const u8): *DiskCacheBuilder {
        _.prefix = prefix;
        return _;
    }

    pub fn setLifespanSecs(*_, secs: u64): *DiskCacheBuilder {
        _.ttl_ns = secsToNanos(secs);
        return _;
    }

    pub fn setLifespanNs(*_, ns: i64): *DiskCacheBuilder {
        _.ttl_ns = ns;
        return _;
    }

    pub fn setTtl(*_, dur: Duration): *DiskCacheBuilder {
        _.ttl_ns = dur.toNanos();
        return _;
    }

    pub fn setRefresh(*_, refresh: bool): *DiskCacheBuilder {
        _.refresh = refresh;
        return _;
    }

    pub fn setDurable(*_, durable: bool): *DiskCacheBuilder {
        _.durable = durable;
        return _;
    }

    pub fn setStrictDeserialization(*_, strict: bool): *DiskCacheBuilder {
        _.strict_deserialization = strict;
        return _;
    }

    pub fn setCompression(*_, algorithm: Compression): *DiskCacheBuilder {
        _.compression.setAlgorithm(algorithm);
        return _;
    }

    pub fn setMinCompressSize(*_, size: usize): *DiskCacheBuilder {
        _.compression.setMinCompressSize(size);
        return _;
    }

    pub fn setClock(*_, clock: CacheClock): *DiskCacheBuilder {
        _.clock = clock;
        return _;
    }

    pub fn build(): DiskCache ! DiskCacheBuildError {
        const cname = _.cache_name ?? return DiskCacheBuildError.MissingName;
        if (!validateCacheName(cname)) {
            return DiskCacheBuildError.InvalidCacheName;
        }
        if (ttl := _.ttl_ns) {
            if (ttl <= 0) return DiskCacheBuildError.ZeroTtl;
        }
        let cfg = DiskConnectionConfig.new(_.disk_dir, cname);
        cfg.ttl_ns = _.ttl_ns;
        cfg.refresh = _.refresh;
        cfg.durable = _.durable;
        cfg.strict_deserialization = _.strict_deserialization;
        cfg.compression = _.compression;
        let cache = try DiskCache.open(cfg);
        cache.clock = _.clock;
        if (pfx := _.prefix) {
            cache.setPrefix(pfx);
        }
        return cache;
    }
}

pub type RedbCacheBuilder = DiskCacheBuilder;
