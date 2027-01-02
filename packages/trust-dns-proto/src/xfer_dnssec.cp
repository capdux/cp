// Source: crates.io/trust-dns-proto@0.23.2 (src/xfer/dnssec_dns_handle.rs)
// DNSSEC-validating DNS Handle: DnssecDnsHandle, DnssecValidationState, DnssecKeyCache,
// recursive chain-of-trust validation, NSEC/NSEC3 negative response proofs, CNAME/DNAME chasing,
// and RRSIG verification integrated with Part A's rr_dnssec_verify.cp.

import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { Name, LowerName } from "./rr_domain.cp";
import { DNSClass, RecordType, RrKey } from "./rr_types.cp";
import { Proof, TrustAnchor, Algorithm, DigestType } from "./rr_dnssec_types.cp";
import { DNSKEY, DS, RRSIG } from "./rr_dnssec_rdata_1.cp";
import { NSEC, NSEC3, MAX_SAFE_NSEC3_ITERATIONS } from "./rr_dnssec_rdata_2.cp";
import { RData } from "./rr_record_data.cp";
import { Record } from "./rr_resource.cp";
import { DnssecVerifier } from "./rr_dnssec_verify.cp";
import { ResponseCode } from "./op_header.cp";
import { Query, Edns, DEFAULT_EDNS_PAYLOAD_SIZE } from "./op_query.cp";
import { DnsMessage } from "./op_message.cp";
import {
    DnsRequestOptions,
    DnsRequest,
    DnsResponse,
    DnsRequestSender,
} from "./xfer_request.cp";

const std = @import("std");

import { ManagedVec } from "cap:col";

/// Maximum CNAME/DNAME chase depth before declaring a loop (RFC 1034 / RFC 6672).
pub const MAX_CNAME_CHASE_DEPTH: usize = 16;
/// Maximum DNSKEY zones retained in the in-memory `DnssecKeyCache`.
pub const DEFAULT_DNSKEY_CACHE_CAPACITY: usize = 128;

// ============================================================================
// DnssecValidationState & DnssecProofSummary
// ============================================================================

/// State machine phases for recursive DNSSEC chain-of-trust validation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DnssecValidationState: u8 {
    Init = 0,
    FetchingDnskey = 1,
    FetchingDs = 2,
    VerifyingTrustAnchor = 3,
    VerifyingRrsig = 4,
    VerifyingNegativeProof = 5,
    ChasingCname = 6,
    Complete = 7,
    Failed = 8,

    pub fn isTerminal(): bool {
        return _ == DnssecValidationState.Complete || _ == DnssecValidationState.Failed;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Init => "Init",
            .FetchingDnskey => "FetchingDnskey",
            .FetchingDs => "FetchingDs",
            .VerifyingTrustAnchor => "VerifyingTrustAnchor",
            .VerifyingRrsig => "VerifyingRrsig",
            .VerifyingNegativeProof => "VerifyingNegativeProof",
            .ChasingCname => "ChasingCname",
            .Complete => "Complete",
            .Failed => "Failed",
        };
    }
}

/// Specific reason why DNSSEC validation concluded with `Bogus` or `Insecure`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DnssecFailureReason: u8 {
    None = 0,
    MissingRrsig = 1,
    MissingDnskey = 2,
    SignatureInvalid = 3,
    SignatureExpired = 4,
    TrustAnchorMismatch = 5,
    DsChainBroken = 6,
    InvalidNsecProof = 7,
    InvalidNsec3Proof = 8,
    CnameLoopDetected = 9,
    CnameDepthExceeded = 10,
    InsecureDelegation = 11,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .None => "None",
            .MissingRrsig => "MissingRrsig",
            .MissingDnskey => "MissingDnskey",
            .SignatureInvalid => "SignatureInvalid",
            .SignatureExpired => "SignatureExpired",
            .TrustAnchorMismatch => "TrustAnchorMismatch",
            .DsChainBroken => "DsChainBroken",
            .InvalidNsecProof => "InvalidNsecProof",
            .InvalidNsec3Proof => "InvalidNsec3Proof",
            .CnameLoopDetected => "CnameLoopDetected",
            .CnameDepthExceeded => "CnameDepthExceeded",
            .InsecureDelegation => "InsecureDelegation",
        };
    }
}

/// Aggregated DNSSEC validation outcome for a DNS response.
@[Copy, Clone, Debug]
pub struct DnssecProofSummary {
    proof: Proof = Proof.Indeterminate;
    state: DnssecValidationState = DnssecValidationState.Init;
    failure_reason: DnssecFailureReason = DnssecFailureReason.None;
    validated_rrsets: usize = 0;
    bogus_rrsets: usize = 0;
    insecure_rrsets: usize = 0;
    cname_hops: usize = 0;
    nsec_checked: bool = false;
    nsec3_checked: bool = false;
    trust_anchor_matched: bool = false;

    pub static fn indeterminate(): DnssecProofSummary {
        return DnssecProofSummary {};
    }

    pub fn isSecure(): bool { return _.proof == Proof.Secure; }
    pub fn isBogus(): bool { return _.proof == Proof.Bogus; }
    pub fn isInsecure(): bool { return _.proof == Proof.Insecure; }
    pub fn getProof(): Proof { return _.proof; }
    pub fn getFailureReason(): DnssecFailureReason { return _.failure_reason; }
}

// ============================================================================
// DnssecConfig & DnssecKeyCache
// ============================================================================

/// Configuration controlling `DnssecDnsHandle` validation behavior.
@[Copy, Clone, Debug]
pub struct DnssecConfig {
    max_cname_depth: usize = MAX_CNAME_CHASE_DEPTH;
    max_nsec3_iterations: u16 = MAX_SAFE_NSEC3_ITERATIONS;
    allow_insecure_delegation: bool = true;
    reject_bogus: bool = true;
    edns_payload_size: u16 = DEFAULT_EDNS_PAYLOAD_SIZE;

    pub static fn defaultConfig(): DnssecConfig {
        return DnssecConfig {};
    }

    pub static fn strict(): DnssecConfig {
        return DnssecConfig {
            max_cname_depth: MAX_CNAME_CHASE_DEPTH,
            max_nsec3_iterations: 100,
            allow_insecure_delegation: false,
            reject_bogus: true,
            edns_payload_size: DEFAULT_EDNS_PAYLOAD_SIZE,
        };
    }
}

/// Cached DNSKEY set for a single zone origin along with its chain-of-trust `Proof`.
pub struct CachedDnskeyZone {
    zone: LowerName = LowerName.fromName(Name.root());
    keys: ManagedVec<DNSKEY>? = null;
    proof: Proof = Proof.Indeterminate;
    expires_at_unix: u32 = 0;

    pub static fn init(zone: Name, proof: Proof, expires_at_unix: u32): CachedDnskeyZone {
        return CachedDnskeyZone {
            zone: LowerName.fromName(zone),
            proof: proof,
            expires_at_unix: expires_at_unix,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.keys != null) {
            let i: usize = 0;
            while (i < _.keys.?.items.len) {
                _.keys.?.items[i].deinit(alloc);
                i += 1;
            }
            _.keys.?.deinit();
            _.keys = null;
        }
    }

    pub fn addKey(*_, alloc: std.mem.Allocator, key: DNSKEY): ProtoErr!void {
        const cloned = key.clone(alloc)?;
        if (_.keys == null) {
            _.keys = ManagedVec<DNSKEY>.init(alloc);
        }
        _.keys.?.push(cloned) catch {
            let tmp = cloned;
            tmp.deinit(alloc);
            return error.OutOfMemory;
        };
    }

    pub fn isExpired(now_unix: u32): bool {
        return _.expires_at_unix > 0 && now_unix >= _.expires_at_unix;
    }

    pub fn keysSlice(): []const DNSKEY {
        if (_.keys == null) { return &.{}; }
        return _.keys.?.items;
    }
    pub fn getProof(): Proof { return _.proof; }
}

/// In-memory cache of validated zone `DNSKEY` sets for chain-of-trust resolution.
pub struct DnssecKeyCache {
    zones: ManagedVec<CachedDnskeyZone>? = null;
    capacity: usize = DEFAULT_DNSKEY_CACHE_CAPACITY;

    pub static fn init(capacity: usize): DnssecKeyCache {
        return DnssecKeyCache {
            capacity: if (capacity == 0) DEFAULT_DNSKEY_CACHE_CAPACITY else capacity,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.zones != null) {
            let i: usize = 0;
            while (i < _.zones.?.items.len) {
                _.zones.?.items[i].deinit(alloc);
                i += 1;
            }
            _.zones.?.deinit();
            _.zones = null;
        }
    }

    pub fn len(): usize {
        if (_.zones == null) { return 0; }
        return _.zones.?.items.len;
    }

    /// Insert or replace a cached `DNSKEY` set for `zone`.
    pub fn put(
        *_,
        alloc: std.mem.Allocator,
        zone: Name,
        keys: []const DNSKEY,
        proof: Proof,
        expires_at_unix: u32,
    ): ProtoErr!void {
        const lower = LowerName.fromName(zone);
        let entry = CachedDnskeyZone.init(zone, proof, expires_at_unix);
        errdefer entry.deinit(alloc);
        let k: usize = 0;
        while (k < keys.len) {
            entry.addKey(alloc, keys[k])?;
            k += 1;
        }

        if (_.zones == null) {
            _.zones = ManagedVec<CachedDnskeyZone>.init(alloc);
        }

        let i: usize = 0;
        while (i < _.zones.?.items.len) {
            if (_.zones.?.items[i].zone.equals(lower)) {
                _.zones.?.items[i].deinit(alloc);
                _.zones.?.items[i] = entry;
                return;
            }
            i += 1;
        }

        if (_.zones.?.items.len >= _.capacity && _.zones.?.items.len > 0) {
            // Evict oldest entry (FIFO)
            _.zones.?.items[0].deinit(alloc);
            * = _.zones.?.orderedRemove(0);
        }
        _.zones.?.push(entry) catch {
            entry.deinit(alloc);
            return error.OutOfMemory;
        };
    }

    /// Look up cached `DNSKEY`s for `zone` (ignoring expired entries).
    pub fn get(*_, zone: Name, now_unix: u32): (*const CachedDnskeyZone)? {
        if (_.zones == null) { return null; }
        const lower = LowerName.fromName(zone);
        let i: usize = 0;
        while (i < _.zones.?.items.len) {
            if (_.zones.?.items[i].zone.equals(lower)) {
                if (_.zones.?.items[i].isExpired(now_unix)) {
                    return null;
                }
                return &_.zones.?.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Evict a zone's cached DNSKEYs.
    pub fn invalidate(*_, alloc: std.mem.Allocator, zone: Name): bool {
        if (_.zones == null) { return false; }
        const lower = LowerName.fromName(zone);
        let i: usize = 0;
        while (i < _.zones.?.items.len) {
            if (_.zones.?.items[i].zone.equals(lower)) {
                _.zones.?.items[i].deinit(alloc);
                * = _.zones.?.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }
}

// ============================================================================
// CNAME / DNAME Chasing Helpers (RFC 1034 §3.6.2, RFC 6672)
// ============================================================================

/// Result of chasing a CNAME / DNAME chain inside a DNS response's Answer section.
@[Copy, Clone, Debug]
pub struct CnameChaseResult {
    final_name: Name = Name.root();
    hops: usize = 0;
    loop_detected: bool = false;
    depth_exceeded: bool = false;

    pub fn isOk(): bool {
        return !_.loop_detected && !_.depth_exceeded;
    }
}

/// Follow CNAME records in `answers` starting from `start_name`, detecting loops and depth limits.
pub fn chaseCnameChain(
    start_name: Name,
    answers: []const Record,
    max_depth: usize,
): CnameChaseResult {
    let visited: [32]LowerName = [LowerName.fromName(Name.root()); 32];
    let visited_count: usize = 0;
    let current = start_name;
    let hops: usize = 0;
    const cap: usize = if (max_depth > 32) 32 else max_depth;

    while (true) {
        const cur_lower = LowerName.fromName(current);
        let v: usize = 0;
        while (v < visited_count) {
            if (visited[v].equals(cur_lower)) {
                return CnameChaseResult {
                    final_name: current,
                    hops: hops,
                    loop_detected: true,
                    depth_exceeded: false,
                };
            }
            v += 1;
        }
        if (visited_count < 32) {
            visited[visited_count] = cur_lower;
            visited_count += 1;
        }

        // Find a CNAME whose owner matches `current`
        let next_target: Name? = null;
        let i: usize = 0;
        while (i < answers.len) {
            if (answers[i].getRecordType().equals(RecordType.CNAME)
                && answers[i].getName().equals(current))
            {
                if (rd := answers[i].rdata) {
                    switch (rd) {
                        .CNAME => |target| {
                            next_target = target.getName();
                            break;
                        },
                        else => {},
                    }
                }
            }
            i += 1;
        }

        if (target := next_target) {
            if (hops >= cap) {
                return CnameChaseResult {
                    final_name: current,
                    hops: hops,
                    loop_detected: false,
                    depth_exceeded: true,
                };
            }
            current = target;
            hops += 1;
        } else {
            break;
        }
    }

    return CnameChaseResult {
        final_name: current,
        hops: hops,
        loop_detected: false,
        depth_exceeded: false,
    };
}

/// Synthesize a target name via RFC 6672 DNAME substitution if `qname` is a subdomain of `dname_owner`.
pub fn synthesizeDnameTarget(qname: Name, dname_owner: Name, dname_target: Name): ProtoErr!(Name?) {
    if (!dname_owner.zoneOf(qname) || qname.equals(dname_owner)) {
        return null;
    }
    const owner_labels = dname_owner.numLabels();
    const q_labels = qname.numLabels();
    if (q_labels <= owner_labels) {
        return null;
    }
    const prefix_count = q_labels - owner_labels;
    let combined: [260]u8 = [0; 260];
    let pos: usize = 0;
    let i: usize = 0;
    while (i < prefix_count) {
        const lbl = qname.labelAt(i) orelse return error.InvalidName;
        const lbl_bytes = lbl.asBytes();
        if (pos + lbl_bytes.len + 1 >= 256) {
            return error.DomainNameTooLong;
        }
        let j: usize = 0;
        while (j < lbl_bytes.len) {
            combined[pos] = lbl_bytes[j];
            pos += 1;
            j += 1;
        }
        combined[pos] = '.';
        pos += 1;
        i += 1;
    }
    let tbuf: [260]u8 = [0; 260];
    const tstr = dname_target.formatInto(tbuf[0..260])?;
    if (pos + tstr.len >= 260) {
        return error.DomainNameTooLong;
    }
    let k: usize = 0;
    while (k < tstr.len) {
        combined[pos] = tstr[k];
        pos += 1;
        k += 1;
    }
    return Name.fromAscii(combined[0..pos])?;
}

// ============================================================================
// DnssecDnsHandle (Recursive DNSSEC Validation Handle)
// ============================================================================

/// DNSSEC-validating DNS client wrapper (`xfer::dnssec_dns_handle::DnssecDnsHandle`).
/// Validates RRSIG signatures, DS -> DNSKEY -> TrustAnchor chains, CNAME/DNAME chases,
/// and NSEC/NSEC3 negative proofs (NXDOMAIN / NODATA).
pub struct DnssecDnsHandle {
    trust_anchor: TrustAnchor;
    verifier: DnssecVerifier;
    config: DnssecConfig = DnssecConfig.defaultConfig();
    key_cache: DnssecKeyCache = DnssecKeyCache.init(DEFAULT_DNSKEY_CACHE_CAPACITY);

    pub static fn init(trust_anchor: TrustAnchor): DnssecDnsHandle {
        return DnssecDnsHandle {
            trust_anchor: trust_anchor,
            verifier: DnssecVerifier.init(),
            config: DnssecConfig.defaultConfig(),
            key_cache: DnssecKeyCache.init(DEFAULT_DNSKEY_CACHE_CAPACITY),
        };
    }

    pub static fn withConfig(trust_anchor: TrustAnchor, config: DnssecConfig): DnssecDnsHandle {
        return DnssecDnsHandle {
            trust_anchor: trust_anchor,
            verifier: DnssecVerifier.withMaxNsec3Iterations(config.max_nsec3_iterations),
            config: config,
            key_cache: DnssecKeyCache.init(DEFAULT_DNSKEY_CACHE_CAPACITY),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.trust_anchor.deinit(alloc);
        _.key_cache.deinit(alloc);
    }

    pub fn keyCacheMut(*_): *DnssecKeyCache { return &_.key_cache; }
    pub fn getConfig(): DnssecConfig { return _.config; }
    pub fn setConfig(*_, config: DnssecConfig) {
        _.config = config;
        _.verifier = DnssecVerifier.withMaxNsec3Iterations(config.max_nsec3_iterations);
    }

    /// Seed the key cache with a verified zone's `DNSKEY`s after checking them against
    /// either the root `TrustAnchor` or parent `DS` records.
    pub fn installZoneKeys(
        *_,
        alloc: std.mem.Allocator,
        zone: Name,
        dnskeys: []const DNSKEY,
        parent_ds: []const DS,
        expires_at_unix: u32,
    ): ProtoErr!Proof {
        if (dnskeys.len == 0) {
            return Proof.Bogus;
        }
        let proof = Proof.Indeterminate;
        if (zone.isRoot()) {
            if (_.verifier.verifyTrustAnchor(_.trust_anchor, dnskeys)) {
                proof = Proof.Secure;
            } else {
                proof = Proof.Bogus;
            }
        } else if (parent_ds.len > 0) {
            const ok = _.verifier.verifyDsChain(zone, parent_ds, dnskeys)?;
            proof = if (ok) Proof.Secure else Proof.Bogus;
        } else if (_.verifier.verifyTrustAnchor(_.trust_anchor, dnskeys)) {
            proof = Proof.Secure;
        } else if (_.config.allow_insecure_delegation) {
            proof = Proof.Insecure;
        } else {
            proof = Proof.Bogus;
        }

        if (proof == Proof.Secure || proof == Proof.Insecure) {
            _.key_cache.put(alloc, zone, dnskeys, proof, expires_at_unix)?;
        }
        return proof;
    }

    /// Verify a single RRset (records sharing `(owner, type)`) against candidate `RRSIG` records
    /// using keys in `key_cache` for each RRSIG's `signer_name`.
    pub fn verifyRrsetRecords(
        *_,
        alloc: std.mem.Allocator,
        rrset_records: []const Record,
        all_records: []const Record,
        now_unix: u32,
    ): ProtoErr!Proof {
        if (rrset_records.len == 0) {
            return Proof.Indeterminate;
        }
        const owner = rrset_records[0].getName();
        const rt = rrset_records[0].getRecordType();

        let found_rrsig = false;
        let i: usize = 0;
        while (i < all_records.len) {
            if (all_records[i].getRecordType().equals(RecordType.RRSIG)
                && all_records[i].getName().equals(owner))
            {
                if (rd := all_records[i].rdata) {
                    switch (rd) {
                        .DNSSEC => |dr| {
                            switch (dr) {
                                .RRSIG => |sig| {
                                    if (sig.getTypeCovered().equals(rt)) {
                                        found_rrsig = true;
                                        if (cached := _.key_cache.get(sig.getSignerName(), now_unix)) {
                                            if (cached.getProof() == Proof.Bogus) {
                                                return Proof.Bogus;
                                            }
                                            const keys = cached.keysSlice();
                                            let k: usize = 0;
                                            while (k < keys.len) {
                                                const p = _.verifier.verifyRrsig(
                                                    alloc,
                                                    &sig,
                                                    &keys[k],
                                                    rrset_records,
                                                    now_unix,
                                                ) catch Proof.Bogus;
                                                if (p == Proof.Secure) {
                                                    return if (cached.getProof() == Proof.Secure) Proof.Secure else Proof.Insecure;
                                                }
                                                k += 1;
                                            }
                                        }
                                    }
                                },
                                else => {},
                            }
                        },
                        else => {},
                    }
                }
            }
            i += 1;
        }

        if (!found_rrsig) {
            return if (_.config.allow_insecure_delegation) Proof.Insecure else Proof.Bogus;
        }
        return Proof.Bogus;
    }

    /// Validate a complete DNS response `DnsMessage` (positive answers, CNAME chain, and negative NSEC/NSEC3 proofs).
    /// Updates the `Proof` field on validated records and sets/clears the header's `AD` bit.
    pub fn validateMessage(
        *_,
        alloc: std.mem.Allocator,
        msg: *DnsMessage,
        query: Query,
        now_unix: u32,
    ): ProtoErr!DnssecProofSummary {
        let summary = DnssecProofSummary.indeterminate();
        summary.state = DnssecValidationState.ChasingCname;

        const answers = msg.answersSlice();
        const chase = chaseCnameChain(query.getName(), answers, _.config.max_cname_depth);
        summary.cname_hops = chase.hops;
        if (chase.loop_detected) {
            summary.proof = Proof.Bogus;
            summary.state = DnssecValidationState.Failed;
            summary.failure_reason = DnssecFailureReason.CnameLoopDetected;
            msg.setAuthenticData(false);
            return summary;
        }
        if (chase.depth_exceeded) {
            summary.proof = Proof.Bogus;
            summary.state = DnssecValidationState.Failed;
            summary.failure_reason = DnssecFailureReason.CnameDepthExceeded;
            msg.setAuthenticData(false);
            return summary;
        }

        // Case 1: Positive response with Answer records
        if (answers.len > 0) {
            summary.state = DnssecValidationState.VerifyingRrsig;
            let overall = Proof.Secure;
            let idx: usize = 0;
            while (idx < answers.len) {
                const rt = answers[idx].getRecordType();
                if (rt.equals(RecordType.RRSIG)) {
                    idx += 1;
                    continue;
                }
                // Check if we already validated this (owner, rt) group
                const owner = answers[idx].getName();
                let seen = false;
                let prev: usize = 0;
                while (prev < idx) {
                    if (answers[prev].getName().equals(owner) && answers[prev].getRecordType().equals(rt)) {
                        seen = true;
                        break;
                    }
                    prev += 1;
                }
                if (seen) {
                    idx += 1;
                    continue;
                }

                // Collect all records belonging to this RRset
                let group = ManagedVec<Record>.init(alloc);
                let g: usize = idx;
                while (g < answers.len) {
                    if (answers[g].getName().equals(owner) && answers[g].getRecordType().equals(rt)) {
                        group.push(answers[g]) catch return error.OutOfMemory;
                    }
                    g += 1;
                }

                const rrset_proof = _.verifyRrsetRecords(alloc, group.items, answers, now_unix)?;
                // Stamp proof onto matching records in msg.answers
                const ans_mut = msg.answersSliceMut();
                let m: usize = 0;
                while (m < ans_mut.len) {
                    if (ans_mut[m].getName().equals(owner)
                        && ans_mut[m].getRecordType().equals(rt))
                    {
                        ans_mut[m].setProof(rrset_proof);
                    }
                    m += 1;
                }

                if (rrset_proof == Proof.Secure) {
                    summary.validated_rrsets += 1;
                } else if (rrset_proof == Proof.Insecure) {
                    summary.insecure_rrsets += 1;
                    if (overall == Proof.Secure) {
                        overall = Proof.Insecure;
                    }
                } else {
                    summary.bogus_rrsets += 1;
                    overall = Proof.Bogus;
                    summary.failure_reason = DnssecFailureReason.SignatureInvalid;
                }
                idx += 1;
            }

            summary.proof = overall;
            summary.state = if (overall == Proof.Bogus) DnssecValidationState.Failed else DnssecValidationState.Complete;
            msg.setAuthenticData(overall == Proof.Secure);
            return summary;
        }

        // Case 2: Negative response (NXDOMAIN or NODATA) — verify NSEC / NSEC3 proofs in Authority section
        summary.state = DnssecValidationState.VerifyingNegativeProof;
        const authorities = msg.nameServersSlice();
        const is_nxdomain = msg.getResponseCode().isNxDomain();

        // Determine zone name from SOA in Authority section (fallback to parent of query name)
        let zone_name = chase.final_name.baseName();
        if (soa_rec := msg.findAuthoritySoa()) {
            zone_name = soa_rec.getName();
        }

        // Check if NSEC or NSEC3 records are present
        let has_nsec = false;
        let has_nsec3 = false;
        let a: usize = 0;
        while (a < authorities.len) {
            if (authorities[a].getRecordType().equals(RecordType.NSEC)) { has_nsec = true; }
            if (authorities[a].getRecordType().equals(RecordType.NSEC3)) { has_nsec3 = true; }
            a += 1;
        }

        if (has_nsec) {
            summary.nsec_checked = true;
            const neg_proof = if (is_nxdomain)
                _.verifier.verifyNsecNxdomain(zone_name, chase.final_name, authorities)
            else
                _.verifier.verifyNsecNodata(chase.final_name, query.getQueryType(), authorities);
            summary.proof = neg_proof;
            if (neg_proof == Proof.Bogus) {
                summary.failure_reason = DnssecFailureReason.InvalidNsecProof;
                summary.state = DnssecValidationState.Failed;
            } else {
                summary.state = DnssecValidationState.Complete;
            }
            msg.setAuthenticData(neg_proof == Proof.Secure);
            return summary;
        }

        if (has_nsec3) {
            summary.nsec3_checked = true;
            const neg_proof = if (is_nxdomain)
                _.verifier.verifyNsec3Nxdomain(alloc, zone_name, chase.final_name, authorities)?
            else
                _.verifier.verifyNsec3Nodata(alloc, zone_name, chase.final_name, query.getQueryType(), authorities)?;
            summary.proof = neg_proof;
            if (neg_proof == Proof.Bogus) {
                summary.failure_reason = DnssecFailureReason.InvalidNsec3Proof;
                summary.state = DnssecValidationState.Failed;
            } else {
                summary.state = DnssecValidationState.Complete;
            }
            msg.setAuthenticData(neg_proof == Proof.Secure);
            return summary;
        }

        summary.proof = if (_.config.allow_insecure_delegation) Proof.Insecure else Proof.Bogus;
        summary.failure_reason = if (summary.proof == Proof.Insecure)
            DnssecFailureReason.InsecureDelegation
        else
            DnssecFailureReason.InvalidNsecProof;
        summary.state = if (summary.proof == Proof.Bogus) DnssecValidationState.Failed else DnssecValidationState.Complete;
        msg.setAuthenticData(false);
        return summary;
    }

    /// Dispatch a `DnsRequest` through `sender` with EDNS0 `DO=1`, then run DNSSEC validation.
    /// Rejects `Bogus` responses with `error.DnsSecError` unless `CD=1` is set on the request.
    pub fn sendAndValidate(
        *_,
        alloc: std.mem.Allocator,
        sender: *DnsRequestSender,
        request: *DnsRequest,
        now_unix: u32,
        out_summary: *DnssecProofSummary,
    ): ProtoErr!DnsResponse {
        let opts = request.getOptions();
        opts.use_edns = true;
        opts.edns_set_dnssec_ok = true;
        opts.edns_max_payload = _.config.edns_payload_size;
        request.setOptions(opts);
        request.messageMut().setAuthenticData(true);

        let stream = sender.sendMessage(alloc, request)?;
        defer stream.deinit(alloc);
        let resp = stream.firstAnswer(alloc)?;
        errdefer resp.deinit(alloc);

        const q = request.getOriginalQuery() orelse Query.new();
        const summary = _.validateMessage(alloc, resp.messageMut(), q, now_unix)?;
        out_summary.* = summary;

        if (summary.isBogus() && _.config.reject_bogus && !request.message.isCheckingDisabled()) {
            resp.deinit(alloc);
            return error.DnsSecError;
        }
        return resp;
    }
}
