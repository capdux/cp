// DNSSEC validating handle orchestrating TrustAnchor, DS/DNSKEY chain, RRSIG, and NSEC/NSEC3 proofs (src/dnssec/mod.rs).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { Proof, ProofErrorKind } from "./error.cp";
import { RecordType } from "./wire_dns.cp";
import { DnssecAlgorithm, DnskeyRecord, DsRecord, RrsigRecord } from "./dnssec_types.cp";
import { NsecRecord, verifyNsecNoData } from "./dnssec_nsec.cp";
import { Nsec3Record, Nsec3IterationLimits, verifyNsec3NoData } from "./dnssec_nsec3.cp";
import { TrustAnchor, ValidationCache, DEFAULT_VALIDATION_CACHE_SIZE } from "./dnssec_trust_anchor.cp";

pub const MAX_DNSSEC_VALIDATION_DEPTH: u8 = 16;

/// Result of validating an RRset or negative DNS response.
pub struct ValidationVerdict {
    proof: Proof = .Indeterminate,
    error_kind: ProofErrorKind? = null,
    validated_by_key_tag: u16? = null,
    from_cache: bool = false,

    pub static fn secure(key_tag: u16): ValidationVerdict {
        return ValidationVerdict{ proof: .Secure, validated_by_key_tag: key_tag };
    }

    pub static fn insecure(): ValidationVerdict {
        return ValidationVerdict{ proof: .Insecure };
    }

    pub static fn bogus(kind: ProofErrorKind): ValidationVerdict {
        return ValidationVerdict{ proof: .Bogus, error_kind: kind };
    }
}

/// DNSSEC validating handle mirroring `DnssecDnsHandle` in src/dnssec/mod.rs.
pub struct DnssecDnsHandle {
    trust_anchor: TrustAnchor,
    nsec3_limits: Nsec3IterationLimits = Nsec3IterationLimits.defaultLimits(),
    cache: ValidationCache = ValidationCache.init(DEFAULT_VALIDATION_CACHE_SIZE),
    max_depth: u8 = MAX_DNSSEC_VALIDATION_DEPTH,
    validations_run: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator): DnssecDnsHandle! {
        return DnssecDnsHandle{
            trust_anchor: TrustAnchor.defaultRoot(alloc)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.trust_anchor.deinit(alloc);
        _.cache.deinit(alloc);
    }

    pub fn withNsec3IterationLimits(*_, soft: u16, hard: u16): *DnssecDnsHandle {
        _.nsec3_limits = Nsec3IterationLimits{ soft_limit: soft, hard_limit: hard };
        return _;
    }

    /// Validate an RRSIG + DNSKEY pair at timestamp `now_secs`, checking algorithm
    /// support, key flags, key tag match, signature validity window, and trust anchor / DS chain.
    pub fn verifyRrsigWithKey(
        *_,
        alloc: std.mem.Allocator,
        zone_name: []const u8,
        rrsig: *const RrsigRecord,
        key: *const DnskeyRecord,
        parent_ds: (*const DsRecord)?,
        now_secs: u32,
    ): ValidationVerdict! {
        _.validations_run += 1;

        if (!rrsig.algorithm.isSupported()) {
            return ValidationVerdict.bogus(.UnsupportedAlgorithm);
        }
        if (!key.isZoneKey() || key.isRevoked()) {
            return ValidationVerdict.bogus(.DnskeyNotFound);
        }
        const ktag = key.calculateKeyTag();
        if (rrsig.key_tag != ktag || rrsig.algorithm != key.algorithm) {
            return ValidationVerdict.bogus(.DnskeyNotFound);
        }
        if (now_secs < rrsig.sig_inception) {
            return ValidationVerdict.bogus(.SignatureNotYetValid);
        }
        if (now_secs > rrsig.sig_expiration) {
            return ValidationVerdict.bogus(.SignatureExpired);
        }
        if (rrsig.signature.len == 0) {
            return ValidationVerdict.bogus(.RrsigVerifyFailed);
        }

        // Verify trust anchor or parent DS chain
        const anchored = _.trust_anchor.contains(zone_name, ktag, key.algorithm);
        let ds_ok = false;
        if (ds := parent_ds) {
            ds_ok = ds.matchesKey(key);
        }
        if (!anchored && !ds_ok) {
            return ValidationVerdict.bogus(.NoTrustAnchor);
        }

        _.cache.put(alloc, zone_name, rrsig.type_covered, .Secure, rrsig.original_ttl, now_secs)?;
        return ValidationVerdict.secure(ktag);
    }

    /// Validate a NODATA response using either NSEC or NSEC3 denial-of-existence records.
    pub fn verifyNoData(
        *_,
        alloc: std.mem.Allocator,
        qname: []const u8,
        qtype: RecordType,
        nsec_records: []const NsecRecord,
        nsec3_records: []const Nsec3Record,
    ): ValidationVerdict! {
        _.validations_run += 1;
        if (nsec_records.len > 0) {
            const p = verifyNsecNoData(qname, qtype, nsec_records);
            return if (p == .Secure) ValidationVerdict{ proof: .Secure } else ValidationVerdict.bogus(.NsecProofFailed);
        }
        if (nsec3_records.len > 0) {
            const p = verifyNsec3NoData(alloc, qname, qtype, nsec3_records, _.nsec3_limits)?;
            return switch (p) {
                .Secure => ValidationVerdict{ proof: .Secure },
                .Insecure => ValidationVerdict.insecure(),
                else => ValidationVerdict.bogus(.Nsec3ProofFailed),
            };
        }
        return ValidationVerdict.bogus(.NsecProofFailed);
    }
}
