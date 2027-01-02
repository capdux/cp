// DNSSEC TrustAnchor (IANA Root KSKs) and bounded validation cache (src/dnssec/mod.rs).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { ManagedVec } from "cap:col";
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
    keys: ManagedVec<TrustAnchorKey> = ManagedVec<TrustAnchorKey>.init(std.heap.page_allocator),

    pub static fn defaultRoot(alloc: std.mem.Allocator): TrustAnchor! {
        let ta = TrustAnchor{ keys: ManagedVec<TrustAnchorKey>.init(alloc) };
        errdefer ta.deinit(alloc);
        ta.keys.push(TrustAnchorKey.init(alloc, ".", IANA_ROOT_KSK_2017_KEY_TAG, .RsaSha256, "IANA-ROOT-KSK-2017")?)?;
        ta.keys.push(TrustAnchorKey.init(alloc, ".", IANA_ROOT_KSK_2024_KEY_TAG, .RsaSha256, "IANA-ROOT-KSK-2024")?)?;
        return ta;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*k of _.keys.items) k.deinit(alloc);
        _.keys.deinit();
    }

    pub fn insertKey(*_, alloc: std.mem.Allocator, zone: []const u8, key: *const DnskeyRecord): !void {
        if (_.keys.capacity() == 0) {
            _.keys.alloc = alloc;
        }
        _.keys.push(TrustAnchorKey.init(alloc, zone, key.calculateKeyTag(), key.algorithm, key.public_key)?)?;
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
    entries: ManagedVec<ValidationCacheEntry> = ManagedVec<ValidationCacheEntry>.init(std.heap.page_allocator),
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
        _.entries.deinit();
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
            if (oldest := _.entries.orderedRemove(0)) {
                let mut_oldest = oldest;
                mut_oldest.deinit(alloc);
            }
        }
        if (_.entries.capacity() == 0) {
            _.entries.alloc = alloc;
        }
        _.entries.push(ValidationCacheEntry{
            name: unsafe { alloc.dupe(u8, name) }?,
            rr_type: rr_type,
            proof: proof,
            expires_at_secs: now_secs +| ttl_secs,
        })?;
    }

    pub fn len(): usize { return _.entries.items.len; }
}
