// Content-addressable cache (`cacache`) model, index/content path hashing, TTL policy, and `_npx` cache.
// Ported from npm@12.2.3 (cacache, make-fetch-happen, lib/commands/cache.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
} from "./types.cp";
import { computeSha512Sri, parseSri, isValidSri } from "./registry.cp";

pub const MAX_CACHE_ENTRIES: usize = 64;
pub const MAX_NPX_CACHE_ENTRIES: usize = 24;

pub enum CachePolicy {
    default_policy,
    prefer_offline,
    prefer_online,
    force_offline,
    no_cache,
}

pub fn parseCachePolicy(offline: bool, prefer_offline: bool, prefer_online: bool): CachePolicy {
    if (offline) return .force_offline;
    if (prefer_offline) return .prefer_offline;
    if (prefer_online) return .prefer_online;
    return .default_policy;
}

pub struct CacheIndexEntry {
    pub key: LongStr = LongStr{},
    pub integrity: MedStr = MedStr{},
    pub size: u64 = 0,
    pub timestamp_ms: u64 = 0,
    pub max_age_sec: u64 = 300,
    pub etag: SmallStr = SmallStr{},
    pub content_type: SmallStr = SmallStr.from("application/octet-stream"),
    pub verified: bool = true,

    pub fn isFresh(now_ms: u64): bool {
        if (now_ms < _.timestamp_ms) return true;
        const elapsed_sec = (now_ms - _.timestamp_ms) / 1000;
        return elapsed_sec <= _.max_age_sec;
    }
}

pub struct CacheVerifyStats {
    pub total_entries: usize = 0,
    pub verified_content: usize = 0,
    pub corrupted_entries: usize = 0,
    pub reclaimed_entries: usize = 0,
    pub total_bytes: u64 = 0,
    pub reclaimed_bytes: u64 = 0,
}

pub struct NpxCacheEntry {
    pub hash_key: SmallStr = SmallStr{},
    pub package_spec: MedStr = MedStr{},
    pub install_dir: PathStr = PathStr{},
    pub created_ms: u64 = 0,
}

/// Computes a SHA-256 hex digest of a cache key (used for `_cacache/index-v5/aa/bb/<hash>`).
pub fn hashCacheKeySha256(key: []const u8, out: *SmallStr) {
    out.clear();
    let digest: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(key, &digest, .{});
    const hex = "0123456789abcdef";
    let i: usize = 0;
    while (i < 32) {
        out.appendByte(hex[digest[i] >> 4]);
        out.appendByte(hex[digest[i] & 0x0f]);
        i += 1;
    }
}

/// Computes the cacache v5 index bucket path: `<cache_dir>/_cacache/index-v5/<h0..2>/<h2..4>/<h4..>`.
pub fn buildCacheIndexPath(cache_dir: []const u8, key: []const u8, out: *PathStr) {
    let h = SmallStr{};
    hashCacheKeySha256(key, &h);
    const hs = h.slice();
    out.clear();
    out.append(cache_dir);
    if (!std.mem.endsWith(u8, out.slice(), "/")) out.appendByte('/');
    out.append("_cacache/index-v5/");
    if (hs.len >= 4) {
        out.append(hs[0..2]);
        out.appendByte('/');
        out.append(hs[2..4]);
        out.appendByte('/');
        out.append(hs[4..]);
    } else {
        out.append(hs);
    }
}

/// Computes the cacache v2 content path: `<cache_dir>/_cacache/content-v2/sha512/<aa>/<bb>/<rest>`.
pub fn buildCacheContentPath(cache_dir: []const u8, integrity: []const u8, out: *PathStr): bool {
    const sri = parseSri(integrity);
    if (!sri.valid) return false;
    let hex_h = SmallStr{};
    hashCacheKeySha256(sri.digest.slice(), &hex_h);
    const hs = hex_h.slice();
    out.clear();
    out.append(cache_dir);
    if (!std.mem.endsWith(u8, out.slice(), "/")) out.appendByte('/');
    out.append("_cacache/content-v2/");
    out.append(if (sri.algo == .sha512) "sha512" else if (sri.algo == .sha256) "sha256" else "sha1");
    out.appendByte('/');
    if (hs.len >= 4) {
        out.append(hs[0..2]);
        out.appendByte('/');
        out.append(hs[2..4]);
        out.appendByte('/');
        out.append(hs[4..]);
    }
    return true;
}

pub struct CacheStore {
    pub cache_dir: PathStr = PathStr.from("/root/.npm"),
    pub entries: [MAX_CACHE_ENTRIES]CacheIndexEntry = std.mem.zeroes([MAX_CACHE_ENTRIES]CacheIndexEntry),
    pub count: usize = 0,
    pub npx_entries: [MAX_NPX_CACHE_ENTRIES]NpxCacheEntry = std.mem.zeroes([MAX_NPX_CACHE_ENTRIES]NpxCacheEntry),
    pub npx_count: usize = 0,

    pub static fn init(dir: []const u8): CacheStore {
        let cs = CacheStore{};
        cs.cache_dir.set(dir);
        return cs;
    }

    pub fn put(*_, key: []const u8, payload: []const u8, now_ms: u64, max_age_sec: u64): bool {
        let sri = MedStr{};
        computeSha512Sri(payload, &sri);
        return _.putWithIntegrity(key, sri.slice(), payload.len, now_ms, max_age_sec, "");
    }

    pub fn putWithIntegrity(
        *_,
        key: []const u8,
        integrity: []const u8,
        size: u64,
        now_ms: u64,
        max_age_sec: u64,
        etag: []const u8,
    ): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].key.eql(key)) {
                _.entries[i].integrity.set(integrity);
                _.entries[i].size = size;
                _.entries[i].timestamp_ms = now_ms;
                _.entries[i].max_age_sec = max_age_sec;
                _.entries[i].etag.set(etag);
                _.entries[i].verified = isValidSri(integrity);
                return true;
            }
            i += 1;
        }
        if (_.count >= MAX_CACHE_ENTRIES) return false;
        let e = CacheIndexEntry{};
        e.key.set(key);
        e.integrity.set(integrity);
        e.size = size;
        e.timestamp_ms = now_ms;
        e.max_age_sec = max_age_sec;
        e.etag.set(etag);
        e.verified = isValidSri(integrity);
        _.entries[_.count] = e;
        _.count += 1;
        return true;
    }

    pub fn lookup(key: []const u8, now_ms: u64, policy: CachePolicy): CacheIndexEntry? {
        if (policy == .no_cache) return null;
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].key.eql(key)) {
                const e = _.entries[i];
                if (!e.verified) return null;
                if (policy == .force_offline or policy == .prefer_offline) return e;
                if (policy == .prefer_online) return null;
                if (e.isFresh(now_ms)) return e;
                return null;
            }
            i += 1;
        }
        return null;
    }

    pub fn remove(*_, key: []const u8): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].key.eql(key)) {
                let j = i;
                while (j + 1 < _.count) {
                    _.entries[j] = _.entries[j + 1];
                    j += 1;
                }
                _.count -= 1;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn clear(*_): usize {
        const old = _.count;
        _.count = 0;
        return old;
    }

    /// Runs `npm cache verify`, removing entries with invalid integrity digests and returning stats.
    pub fn verify(*_): CacheVerifyStats {
        let st = CacheVerifyStats{};
        st.total_entries = _.count;
        let i: usize = 0;
        while (i < _.count) {
            if (!isValidSri(_.entries[i].integrity.slice()) or !_.entries[i].verified) {
                st.corrupted_entries += 1;
                st.reclaimed_entries += 1;
                st.reclaimed_bytes += _.entries[i].size;
                let j = i;
                while (j + 1 < _.count) {
                    _.entries[j] = _.entries[j + 1];
                    j += 1;
                }
                _.count -= 1;
            } else {
                st.verified_content += 1;
                st.total_bytes += _.entries[i].size;
                i += 1;
            }
        }
        return st;
    }

    /// Registers an ephemeral `_npx` cached package entry.
    pub fn registerNpx(*_, spec: []const u8, now_ms: u64): bool {
        if (_.npx_count >= MAX_NPX_CACHE_ENTRIES) return false;
        let h = SmallStr{};
        hashCacheKeySha256(spec, &h);
        let e = NpxCacheEntry{};
        e.hash_key.set(if (h.len > 16) h.slice()[0..16] else h.slice());
        e.package_spec.set(spec);
        e.install_dir.set(_.cache_dir.slice());
        if (!std.mem.endsWith(u8, e.install_dir.slice(), "/")) e.install_dir.appendByte('/');
        e.install_dir.append("_npx/");
        e.install_dir.append(e.hash_key.slice());
        e.created_ms = now_ms;
        _.npx_entries[_.npx_count] = e;
        _.npx_count += 1;
        return true;
    }

    pub fn clearNpx(*_): usize {
        const old = _.npx_count;
        _.npx_count = 0;
        return old;
    }
}

/// Formats `npm cache verify` output summary.
pub fn formatCacheVerifyReport(cache_dir: []const u8, stats: CacheVerifyStats, out: *HugeStr) {
    out.clear();
    out.append("Cache verified and compressed (");
    out.append(cache_dir);
    out.append("/_cacache)\nContent verified: ");
    out.appendU64(stats.verified_content);
    out.append(" (");
    out.appendU64(stats.total_bytes);
    out.append(" bytes)\nIndex entries: ");
    out.appendU64(stats.total_entries);
    if (stats.reclaimed_entries > 0) {
        out.append("\nGarbage collected: ");
        out.appendU64(stats.reclaimed_entries);
        out.append(" (");
        out.appendU64(stats.reclaimed_bytes);
        out.append(" bytes)");
    }
}
