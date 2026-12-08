// Extended DiskCache utilities: portable snapshots, prefix scanning, compaction policies & typed POD disk cache
// Complementing `stores/disk.cp`

import { exists, readFileSync, writeFileSync } from "cap:fs";
import { crc32 } from "cap:deflate";
import { bytesEq, startsWithBytes } from "../traits.cp";
import {
    CacheVec,
    NO_EXPIRATION_NS,
    cloneKeyBytes,
    freeKeyBytes,
} from "../traits.cp";
import {
    DiskCache,
    DiskCacheBuildError,
    DiskCacheError,
    DiskCacheStats,
    DiskConnectionConfig,
} from "./disk.cp";

// ============================================================================
// Snapshot Format Constants
// ============================================================================

pub const DISK_SNAPSHOT_MAGIC: [4]u8 = [0x43, 0x53, 0x4e, 0x31]; // "CSN1"
pub const DISK_SNAPSHOT_HEADER_LEN: usize = 16;

fn snapWriteU32LE(buf: []u8, off: usize, v: u32) {
    buf[off] = (v & 0xff) as u8;
    buf[off + 1] = ((v >> 8) & 0xff) as u8;
    buf[off + 2] = ((v >> 16) & 0xff) as u8;
    buf[off + 3] = ((v >> 24) & 0xff) as u8;
}

fn snapWriteI64LE(buf: []u8, off: usize, v: i64) {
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

fn snapReadU32LE(buf: []const u8, off: usize): u32 {
    return (buf[off] as u32) |
        ((buf[off + 1] as u32) << 8) |
        ((buf[off + 2] as u32) << 16) |
        ((buf[off + 3] as u32) << 24);
}

fn snapReadI64LE(buf: []const u8, off: usize): i64 {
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
// CompactionPolicy & CompactionReport
// ============================================================================

/// Policy deciding when `DiskCache` should trigger automatic compaction.
pub struct CompactionPolicy {
    pub min_dead_records: usize,
    pub max_waste_ratio: f64,
    pub max_file_size_bytes: usize,

    pub static fn defaultPolicy(): CompactionPolicy {
        return CompactionPolicy {
            min_dead_records: 64,
            max_waste_ratio: 0.4,
            max_file_size_bytes: 64 * 1024 * 1024,
        };
    }

    pub static fn aggressive(): CompactionPolicy {
        return CompactionPolicy {
            min_dead_records: 16,
            max_waste_ratio: 0.2,
            max_file_size_bytes: 16 * 1024 * 1024,
        };
    }

    pub fn shouldCompact(stats: DiskCacheStats): bool {
        if (stats.total_records_on_disk <= stats.live_entries) {
            return false;
        }
        const dead = stats.total_records_on_disk - stats.live_entries;
        if (dead >= _.min_dead_records) {
            return true;
        }
        if (stats.wasteRatio() >= _.max_waste_ratio) {
            return true;
        }
        if (stats.file_size_bytes >= _.max_file_size_bytes) {
            return true;
        }
        return false;
    }
}

/// Summary returned after running a compaction pass on a `DiskCache`.
pub struct CompactionReport {
    pub before_bytes: usize,
    pub after_bytes: usize,
    pub before_records: usize,
    pub after_records: usize,
    pub bytes_reclaimed: usize,

    pub fn savingsPercent(): f64 {
        if (_.before_bytes == 0) return 0.0;
        return ((_.bytes_reclaimed as f64) / (_.before_bytes as f64)) * 100.0;
    }
}

/// Runs compaction on `cache` if `policy` triggers (or unconditionally when `force` is true).
pub fn runDiskCompaction(cache: *DiskCache, policy: CompactionPolicy, force: bool): CompactionReport ! DiskCacheError {
    const before = cache.getStats();
    if (!force && !policy.shouldCompact(before)) {
        return CompactionReport {
            before_bytes: before.file_size_bytes,
            after_bytes: before.file_size_bytes,
            before_records: before.total_records_on_disk,
            after_records: before.total_records_on_disk,
            bytes_reclaimed: 0,
        };
    }
    try cache.compact();
    const after = cache.getStats();
    const reclaimed = if (before.file_size_bytes > after.file_size_bytes)
        (before.file_size_bytes - after.file_size_bytes)
    else
        0;
    return CompactionReport {
        before_bytes: before.file_size_bytes,
        after_bytes: after.file_size_bytes,
        before_records: before.total_records_on_disk,
        after_records: after.total_records_on_disk,
        bytes_reclaimed: reclaimed,
    };
}

// ============================================================================
// DiskPrefixScanner — Prefix-Scoped Key Inspection & Bulk Delete
// ============================================================================

/// Helper scanning keys in a `DiskCache` matching a given byte prefix.
pub struct DiskPrefixScanner {
    /// Appends borrowed slices of all live keys starting with `key_prefix` into `out`.
    pub static fn collectKeysWithPrefix(cache: *const DiskCache, key_prefix: []const u8, out: *CacheVec<[]const u8>): usize {
        const now_ns = cache.clock.nowNs();
        let matched: usize = 0;
        let i: usize = 0;
        while (i < cache.slots.len) {
            if (@intFromEnum(cache.slots.ptr[i].state) == 1 && !cache.slots.ptr[i].isExpiredAt(now_ns)) {
                if (startsWithBytes(cache.slots.ptr[i].key, key_prefix)) {
                    * = out.push(cache.slots.ptr[i].key);
                    matched += 1;
                }
            }
            i += 1;
        }
        return matched;
    }

    /// Counts live keys matching `key_prefix`.
    pub static fn countKeysWithPrefix(cache: *const DiskCache, key_prefix: []const u8): usize {
        const now_ns = cache.clock.nowNs();
        let matched: usize = 0;
        let i: usize = 0;
        while (i < cache.slots.len) {
            if (@intFromEnum(cache.slots.ptr[i].state) == 1 && !cache.slots.ptr[i].isExpiredAt(now_ns)) {
                if (startsWithBytes(cache.slots.ptr[i].key, key_prefix)) {
                    matched += 1;
                }
            }
            i += 1;
        }
        return matched;
    }

    /// Deletes all keys matching `key_prefix`, returning the count removed.
    pub static fn removeKeysWithPrefix(cache: *DiskCache, key_prefix: []const u8): usize ! DiskCacheError {
        let keys = CacheVec<[]u8>.new();
        defer {
            let k: usize = 0;
            while (k < keys.len) {
                freeKeyBytes(keys.ptr[k]);
                k += 1;
            }
            keys.deinit();
        }
        let i: usize = 0;
        while (i < cache.slots.len) {
            if (@intFromEnum(cache.slots.ptr[i].state) == 1 && startsWithBytes(cache.slots.ptr[i].key, key_prefix)) {
                const kcopy = cloneKeyBytes(cache.slots.ptr[i].key) catch return DiskCacheError.OutOfMemory;
                * = keys.push(kcopy);
            }
            i += 1;
        }
        let removed: usize = 0;
        let j: usize = 0;
        while (j < keys.len) {
            if (cache.deleteInMemory(keys.ptr[j])) {
                removed += 1;
            }
            j += 1;
        }
        if (removed > 0 && cache.durable) {
            try cache.compact();
        }
        return removed;
    }
}

// ============================================================================
// DiskCacheSnapshot — Portable Binary Export / Import
// ============================================================================

/// Portable checksummed snapshot serializer for `DiskCache` backup & migration.
pub struct DiskCacheSnapshot {
    /// Exports all live entries of `cache` into a self-contained checksummed byte vector.
    pub static fn exportBytes(cache: *const DiskCache): CacheVec<u8> ! DiskCacheError {
        const now_ns = cache.clock.nowNs();
        let body = CacheVec<u8>.withCapacity(256);
        defer body.deinit();
        let entry_count: u32 = 0;
        let i: usize = 0;
        while (i < cache.slots.len) {
            if (@intFromEnum(cache.slots.ptr[i].state) == 1 && !cache.slots.ptr[i].isExpiredAt(now_ns)) {
                let rec: [16]u8 = [0; 16];
                snapWriteU32LE(rec[0..16], 0, cache.slots.ptr[i].key.len as u32);
                snapWriteU32LE(rec[0..16], 4, cache.slots.ptr[i].value.len as u32);
                snapWriteI64LE(rec[0..16], 8, cache.slots.ptr[i].expires_at_ns);
                if (!body.pushSlice(rec[0..16]) ||
                    !body.pushSlice(cache.slots.ptr[i].key) ||
                    !body.pushSlice(cache.slots.ptr[i].value))
                {
                    return DiskCacheError.OutOfMemory;
                }
                entry_count += 1;
            }
            i += 1;
        }
        let out = CacheVec<u8>.withCapacity(DISK_SNAPSHOT_HEADER_LEN + body.len);
        let hdr: [16]u8 = [0; 16];
        hdr[0] = DISK_SNAPSHOT_MAGIC[0];
        hdr[1] = DISK_SNAPSHOT_MAGIC[1];
        hdr[2] = DISK_SNAPSHOT_MAGIC[2];
        hdr[3] = DISK_SNAPSHOT_MAGIC[3];
        snapWriteU32LE(hdr[0..16], 4, entry_count);
        snapWriteU32LE(hdr[0..16], 8, body.len as u32);
        snapWriteU32LE(hdr[0..16], 12, crc32(body.asSlice()));
        if (!out.pushSlice(hdr[0..16]) || !out.pushSlice(body.asSlice())) {
            out.deinit();
            return DiskCacheError.OutOfMemory;
        }
        return out;
    }

    /// Exports `cache` directly to `path`.
    pub static fn exportToFile(cache: *const DiskCache, path: []const u8): usize ! DiskCacheError {
        let bytes = try DiskCacheSnapshot.exportBytes(cache);
        defer bytes.deinit();
        writeFileSync(path, bytes.asSlice());
        return bytes.len;
    }

    /// Imports entries from a snapshot byte slice into `cache`, verifying CRC32 integrity.
    /// Returns the number of live entries imported.
    pub static fn importBytes(cache: *DiskCache, data: []const u8): usize ! DiskCacheError {
        if (data.len < DISK_SNAPSHOT_HEADER_LEN) {
            return DiskCacheError.CorruptRecord;
        }
        if (data[0] != DISK_SNAPSHOT_MAGIC[0] ||
            data[1] != DISK_SNAPSHOT_MAGIC[1] ||
            data[2] != DISK_SNAPSHOT_MAGIC[2] ||
            data[3] != DISK_SNAPSHOT_MAGIC[3])
        {
            return DiskCacheError.CorruptRecord;
        }
        const entry_count = snapReadU32LE(data, 4) as usize;
        const body_len = snapReadU32LE(data, 8) as usize;
        const expected_crc = snapReadU32LE(data, 12);
        if (DISK_SNAPSHOT_HEADER_LEN + body_len > data.len) {
            return DiskCacheError.CorruptRecord;
        }
        const body = data[DISK_SNAPSHOT_HEADER_LEN .. DISK_SNAPSHOT_HEADER_LEN + body_len];
        if (crc32(body) != expected_crc) {
            return DiskCacheError.ChecksumMismatch;
        }
        const now_ns = cache.clock.nowNs();
        let pos: usize = 0;
        let imported: usize = 0;
        let n: usize = 0;
        while (n < entry_count) {
            if (pos + 16 > body.len) return DiskCacheError.CorruptRecord;
            const klen = snapReadU32LE(body, pos) as usize;
            const vlen = snapReadU32LE(body, pos + 4) as usize;
            const exp_ns = snapReadI64LE(body, pos + 8);
            pos += 16;
            if (pos + klen + vlen > body.len) return DiskCacheError.CorruptRecord;
            const kslice = body[pos .. pos + klen];
            pos += klen;
            const vslice = body[pos .. pos + vlen];
            pos += vlen;
            if (exp_ns == NO_EXPIRATION_NS || now_ns < exp_ns) {
                if (cache.putInMemory(kslice, vslice, now_ns, exp_ns)) {
                    imported += 1;
                }
            }
            n += 1;
        }
        if (imported > 0 && cache.durable) {
            try cache.compact();
        }
        return imported;
    }

    /// Imports entries from a snapshot file on disk into `cache`.
    pub static fn importFromFile(cache: *DiskCache, path: []const u8): usize ! DiskCacheError {
        if (!exists(path)) return DiskCacheError.IoError;
        const raw = readFileSync(path);
        return DiskCacheSnapshot.importBytes(cache, raw);
    }
}

// ============================================================================
// TypedDiskCacheI64 — Typed Integer Value Wrapper over DiskCache
// ============================================================================

/// Convenience wrapper persisting `i64` values in a `DiskCache` using little-endian 8-byte encoding.
pub struct TypedDiskCacheI64 {
    pub inner: DiskCache,

    pub static fn open(cfg: DiskConnectionConfig): TypedDiskCacheI64 ! DiskCacheBuildError {
        const inner = try DiskCache.open(cfg);
        return TypedDiskCacheI64 { inner: inner };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn set(*_, key: []const u8, value: i64): void ! DiskCacheError {
        let buf: [8]u8 = [0; 8];
        snapWriteI64LE(buf[0..8], 0, value);
        try _.inner.set(key, buf[0..8]);
    }

    pub fn get(*_, key: []const u8): i64? {
        if (raw := _.inner.get(key)) {
            let owned = raw;
            defer owned.deinit();
            if (owned.len != 8) return null;
            return snapReadI64LE(owned.asSlice(), 0);
        }
        return null;
    }

    pub fn remove(*_, key: []const u8): bool ! DiskCacheError {
        return _.inner.remove(key);
    }

    pub fn len(): usize {
        return _.inner.len();
    }
}
