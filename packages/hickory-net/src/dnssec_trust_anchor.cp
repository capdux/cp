// DNSSEC TrustAnchor (IANA Root KSKs) and bounded validation cache (src/dnssec/mod.rs).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { Proof } from "./error.cp";
import { RecordType } from "./wire_dns.cp";
import { DnssecAlgorithm, DnskeyRecord } from "./dnssec_types.cp";

pub const IANA_ROOT_KSK_2017_KEY_TAG: u16 = 20326;
pub const IANA_ROOT_KSK_2024_KEY_TAG: u16 = 38696;
pub const DEFAULT_VALIDATION_CACHE_SIZE: usize = 1024;

pub struct TrustAnchorKey {
    zone: []u8 = [],
    key_tag: u16 = 0,
    algorithm: DnssecAlgorithm = .RsaSha256,
    public_key: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, zone: []const u8, key_tag: u16, alg: DnssecAlgorithm, pub_key: []const u8): TrustAnchorKey! {
        const z = unsafe { alloc.dupe(u8, zone) }?;
        errdefer { unsafe { alloc.free(z); } }
        return TrustAnchorKey{
            zone: z,
            key_tag: key_tag,
            algorithm: alg,
            public_key: unsafe { alloc.dupe(u8, pub_key) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.zone.len > 0) unsafe { alloc.free(_.zone); }
        if (_.public_key.len > 0) unsafe { alloc.free(_.public_key); }
    }
}

/// DNSSEC root & custom trust anchor store.
pub struct TrustAnchor {
    keys: std.ArrayList(TrustAnchorKey) = std.ArrayList(TrustAnchorKey).empty,

    pub static fn defaultRoot(alloc: std.mem.Allocator): TrustAnchor! {
        let ta = TrustAnchor{};
        errdefer ta.deinit(alloc);
        ta.keys.append(alloc, TrustAnchorKey.init(alloc, ".", IANA_ROOT_KSK_2017_KEY_TAG, .RsaSha256, "IANA-ROOT-KSK-2017")?)?;
        ta.keys.append(alloc, TrustAnchorKey.init(alloc, ".", IANA_ROOT_KSK_2024_KEY_TAG, .RsaSha256, "IANA-ROOT-KSK-2024")?)?;
        return ta;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*k of _.keys.items) k.deinit(alloc);
        _.keys.deinit(alloc);
    }

    pub fn insertKey(*_, alloc: std.mem.Allocator, zone: []const u8, key: *const DnskeyRecord): !void {
        _.keys.append(alloc, TrustAnchorKey.init(alloc, zone, key.calculateKeyTag(), key.algorithm, key.public_key)?)?;
    }

    pub fn contains(zone: []const u8, key_tag: u16, alg: DnssecAlgorithm): bool {
        for (k of _.keys.items) {
            if (k.key_tag == key_tag && k.algorithm == alg && eqIgnoreCase(k.zone, zone)) {
                return true;
            }
        }
        return false;
    }

    pub fn len(): usize { return _.keys.items.len; }
}

/// Cached DNSSEC validation outcome keyed by `(zone_name, record_type)`.
pub struct ValidationCacheEntry {
    name: []u8 = [],
    rr_type: RecordType = .DNSKEY,
    proof: Proof = .Indeterminate,
    expires_at_secs: u32 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
    }
}

/// Bounded DNSSEC validation cache avoiding redundant DNSKEY/DS chain re-verification.
pub struct ValidationCache {
    entries: std.ArrayList(ValidationCacheEntry) = std.ArrayList(ValidationCacheEntry).empty,
    max_entries: usize = DEFAULT_VALIDATION_CACHE_SIZE,
    hits: u64 = 0,
    misses: u64 = 0,

    pub static fn init(max_entries: usize): ValidationCache {
        return ValidationCache{
            max_entries: if (max_entries == 0) DEFAULT_VALIDATION_CACHE_SIZE else max_entries,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit(alloc);
    }

    pub fn get(*_, name: []const u8, rr_type: RecordType, now_secs: u32): Proof? {
        for (e of _.entries.items) {
            if (e.rr_type == rr_type && eqIgnoreCase(e.name, name)) {
                if (now_secs <= e.expires_at_secs) {
                    _.hits += 1;
                    return e.proof;
                }
            }
        }
        _.misses += 1;
        return null;
    }

    pub fn put(*_, alloc: std.mem.Allocator, name: []const u8, rr_type: RecordType, proof: Proof, ttl_secs: u32, now_secs: u32): !void {
        for (*e of _.entries.items) {
            if (e.rr_type == rr_type && eqIgnoreCase(e.name, name)) {
                e.proof = proof;
                e.expires_at_secs = now_secs +| ttl_secs;
                return;
            }
        }
        if (_.entries.items.len >= _.max_entries) {
            let oldest = _.entries.orderedRemove(0);
            oldest.deinit(alloc);
        }
        _.entries.append(alloc, ValidationCacheEntry{
            name: unsafe { alloc.dupe(u8, name) }?,
            rr_type: rr_type,
            proof: proof,
            expires_at_secs: now_secs +| ttl_secs,
        })?;
    }

    pub fn len(): usize { return _.entries.items.len; }
}
