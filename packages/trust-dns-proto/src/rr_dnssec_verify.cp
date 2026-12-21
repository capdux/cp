// Source: crates.io/trust-dns-proto@0.23.2 (src/rr/dnssec/{tbs,verifier,signer,tsig}.rs)
// DNSSEC To-Be-Signed (TBS) canonical builder, RRSIG/DS/TrustAnchor/NSEC/NSEC3 verification,
// RRset signing, and RFC 8945 TSIG MAC signing & verification (reusing cap:crypto & cap:bin).

import { ctEqual } from "cap:bin";
import {
    Ed25519KeyPair,
    EcdsaP256KeyPair,
    hmacSha256Raw,
    hmacSha384Raw,
    hmacSha512Raw,
    sha256Raw,
    sha512Raw,
} from "cap:crypto";
import { ProtoErr } from "./error.cp";
import {
    BinEncoder,
    EncodeMode,
    compareWireBytes,
    dupeBytes,
} from "./serialize_binary.cp";
import { Name } from "./rr_domain.cp";
import { DNSClass, RecordType, TypeBitMap } from "./rr_types.cp";
import { TLSA, Matching } from "./rr_rdata_ext.cp";
import {
    Algorithm,
    DigestType,
    Nsec3HashAlgorithm,
    Proof,
    TrustAnchor,
    KeyPair,
    EcPublicKey,
    DNSKEY_FLAG_ZONE,
    DNSKEY_FLAG_SEP,
    DNSKEY_PROTOCOL_DNSSEC,
    calculateKeyTag,
} from "./rr_dnssec_types.cp";
import { DNSKEY, DS, RRSIG, SIG } from "./rr_dnssec_rdata_1.cp";
import {
    NSEC,
    NSEC3,
    TSIG,
    TsigAlgorithm,
    MAX_SAFE_NSEC3_ITERATIONS,
    decodeBase32HexInto,
    encodeBase32HexInto,
    nsec3Hash,
} from "./rr_dnssec_rdata_2.cp";
import { RData } from "./rr_record_data.cp";
import { Record } from "./rr_resource.cp";

const std = @import("std");

import { ManagedVec } from "cap:col";

// ============================================================================
// RFC 1982 Serial Number Arithmetic & RRSIG Time Window Validation
// ============================================================================

/// RFC 1982 §3.2 serial number less-than (`a < b` modulo 2^32).
pub fn serialLt(a: u32, b: u32): bool {
    if (a == b) { return false; }
    const diff: u32 = b -% a;
    return diff < 0x80000000;
}

/// RFC 1982 §3.2 serial number less-than-or-equal (`a <= b` modulo 2^32).
pub fn serialLe(a: u32, b: u32): bool {
    return a == b || serialLt(a, b);
}

/// RFC 1982 §3.2 serial number greater-than (`a > b` modulo 2^32).
pub fn serialGt(a: u32, b: u32): bool {
    return serialLt(b, a);
}

/// RFC 1982 §3.2 serial number greater-than-or-equal (`a >= b` modulo 2^32).
pub fn serialGe(a: u32, b: u32): bool {
    return a == b || serialGt(a, b);
}

/// Check whether `now_unix` falls inside `[inception, expiration]` using RFC 1982 serial arithmetic.
pub fn isRrsigTimeValid(now_unix: u32, inception: u32, expiration: u32): bool {
    return serialLe(inception, now_unix) && serialLe(now_unix, expiration);
}

// ============================================================================
// TBS — To-Be-Signed Canonical Wire Builder (RFC 4034 §3.1.8.1, RFC 2931, RFC 8945)
// ============================================================================

/// Canonical To-Be-Signed byte buffer for DNSSEC RRSIG, SIG(0), and TSIG operations.
pub struct TBS {
    data: []u8 = "";
    owned: bool = false;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.data.len > 0) {
            unsafe { alloc.free(_.data); }
        }
        _.data = "";
        _.owned = false;
    }

    pub fn asBytes(): []const u8 {
        return _.data;
    }

    /// Build RFC 4034 §3.1.8.1 RRSIG To-Be-Signed wire bytes:
    /// `RRSIG_RDATA_without_sig || RR(1) || RR(2) || ... || RR(n)`
    /// where RR(i) are sorted in RFC 4034 §6.3 canonical RDATA order, owner names are lowercased
    /// (and synthesized as `*.<trimmed>` for wildcard expansions), and TTL is set to `rrsig.original_ttl`.
    pub static fn fromRrsigAndRecords(
        alloc: std.mem.Allocator,
        rrsig: RRSIG,
        owner_name: Name,
        dns_class: DNSClass,
        records: []const Record,
    ): ProtoErr!TBS {
        if (records.len == 0) {
            return error.RrsigsNotPresent;
        }
        const owner_labels = owner_name.numLabels();
        const sig_labels = rrsig.num_labels as usize;
        if (sig_labels > owner_labels) {
            return error.InvalidSignature;
        }

        // RFC 4034 §3.1.3: If owner has more labels than rrsig.num_labels, synthesize wildcard owner name.
        let signing_owner = owner_name.toLowercase();
        if (sig_labels < owner_labels) {
            const trimmed = signing_owner.trimTo(sig_labels);
            signing_owner = trimmed.prependWildcard()?;
        }

        // Encode each matching RR's canonical RDATA wire bytes for sorting (RFC 4034 §6.3).
        let rdata_wires = ManagedVec<[]u8>.init(alloc);
        defer {
            let k: usize = 0;
            while (k < rdata_wires.items.len) {
                unsafe { alloc.free(rdata_wires.items[k]); }
                k += 1;
            }
            rdata_wires.deinit();
        }

        let i: usize = 0;
        while (i < records.len) {
            const rec = records[i];
            if (rec.getRecordType().equals(rrsig.type_covered) && rec.getDnsClass().equals(dns_class)) {
                let rd_enc = BinEncoder.withMode(alloc, EncodeMode.Signing);
                defer rd_enc.deinit();
                if (rd := rec.rdata) {
                    rd.emit(*rd_enc)?;
                }
                const wire = rd_enc.intoOwnedSlice()?;
                rdata_wires.push(wire) catch {
                    unsafe { alloc.free(wire); }
                    return error.OutOfMemory;
                };
            }
            i += 1;
        }

        if (rdata_wires.items.len == 0) {
            return error.RrsigsNotPresent;
        }

        // Insertion sort canonical RDATA wire slices lexicographically (RFC 4034 §6.3).
        let s: usize = 1;
        while (s < rdata_wires.items.len) {
            let j = s;
            while (j > 0 && compareWireBytes(rdata_wires.items[j - 1], rdata_wires.items[j]) > 0) {
                const tmp = rdata_wires.items[j - 1];
                rdata_wires.items[j - 1] = rdata_wires.items[j];
                rdata_wires.items[j] = tmp;
                j -= 1;
            }
            s += 1;
        }

        // Assemble final TBS buffer
        let enc = BinEncoder.withMode(alloc, EncodeMode.Signing);
        defer enc.deinit();
        rrsig.emitPreSig(*enc)?;

        i = 0;
        while (i < rdata_wires.items.len) {
            // Skip exact duplicate canonical RRs per RFC 4034 §6.3
            if (i > 0 && compareWireBytes(rdata_wires.items[i - 1], rdata_wires.items[i]) == 0) {
                i += 1;
                continue;
            }
            signing_owner.emitAsCanonical(*enc, true)?;
            rrsig.type_covered.emit(*enc)?;
            dns_class.emit(*enc)?;
            enc.emitU32(rrsig.original_ttl)?;
            enc.emitU16(rdata_wires.items[i].len as u16)?;
            enc.emitVec(rdata_wires.items[i])?;
            i += 1;
        }

        const owned_bytes = enc.intoOwnedSlice()?;
        return TBS { data: owned_bytes, owned: true };
    }

    /// Build RFC 2931 SIG(0) To-Be-Signed wire bytes: `SIG_RDATA_without_sig || DNS_MESSAGE`.
    pub static fn fromMessageForSig0(
        alloc: std.mem.Allocator,
        message_wire: []const u8,
        sig: SIG,
    ): ProtoErr!TBS {
        let enc = BinEncoder.withMode(alloc, EncodeMode.Signing);
        defer enc.deinit();
        sig.emitPreSig(*enc)?;
        enc.emitVec(message_wire)?;
        const owned_bytes = enc.intoOwnedSlice()?;
        return TBS { data: owned_bytes, owned: true };
    }

    /// Build RFC 8945 §4.3 TSIG To-Be-Signed wire bytes:
    /// `[request_mac_len(2B) || request_mac] || DNS_MESSAGE || TSIG_Variables`
    /// where `TSIG_Variables = canonical(key_name) || ANY(255) || TTL(0) || canonical(alg_name) || time(48b) || fudge(16b) || error(16b) || other_len(16b) || other`.
    pub static fn fromMessageForTsig(
        alloc: std.mem.Allocator,
        message_wire: []const u8,
        key_name: Name,
        tsig: TSIG,
        request_mac: ([]const u8)?,
    ): ProtoErr!TBS {
        let enc = BinEncoder.withMode(alloc, EncodeMode.Signing);
        defer enc.deinit();
        if (rmac := request_mac) {
            enc.emitU16(rmac.len as u16)?;
            enc.emitVec(rmac)?;
        }
        enc.emitVec(message_wire)?;
        key_name.emitAsCanonical(*enc, true)?;
        enc.emitU16(255)?; // CLASS ANY
        enc.emitU32(0)?;   // TTL 0
        tsig.algorithm.toName().emitAsCanonical(*enc, true)?;
        enc.emitU48(tsig.time)?;
        enc.emitU16(tsig.fudge)?;
        enc.emitU16(tsig.error_code)?;
        enc.emitU16(tsig.other.len as u16)?;
        enc.emitVec(tsig.other)?;
        const owned_bytes = enc.intoOwnedSlice()?;
        return TBS { data: owned_bytes, owned: true };
    }
}

// ============================================================================
// Cryptographic Signature Verification (cap:crypto Ed25519 & ECDSA P-256)
// ============================================================================

/// Verify a raw DNSSEC signature against `tbs` using a DNSKEY wire public key.
pub fn verifyDnssecSignature(
    algorithm: Algorithm,
    public_key_wire: []const u8,
    tbs: []const u8,
    signature: []const u8,
): ProtoErr!bool {
    return switch (algorithm) {
        .ED25519 => Ed25519KeyPair.verify(signature, tbs, public_key_wire),
        .ECDSAP256SHA256 => blk: {
            const ec = EcPublicKey.fromWire(algorithm, public_key_wire)?;
            let sec1: [65]u8 = [0; 65];
            const sec1_slice = ec.toSec1UncompressedInto(sec1[0..65])?;
            break :blk EcdsaP256KeyPair.verify(signature, tbs, sec1_slice);
        },
        else => error.UnsupportedAlgorithm,
    };
}

// ============================================================================
// DnssecVerifier — RRSIG, DS Chain, TrustAnchor, NSEC, and NSEC3 Verification
// ============================================================================

pub struct DnssecVerifier {
    max_nsec3_iterations: u16 = MAX_SAFE_NSEC3_ITERATIONS;

    pub static fn init(): DnssecVerifier {
        return DnssecVerifier {};
    }

    pub static fn withMaxNsec3Iterations(max_iter: u16): DnssecVerifier {
        return DnssecVerifier { max_nsec3_iterations: max_iter };
    }

    /// Verify a single `RRSIG` over `records` using `dnskey` at `now_unix`.
    pub fn verifyRrsig(
        alloc: std.mem.Allocator,
        rrsig: RRSIG,
        dnskey: DNSKEY,
        owner_name: Name,
        dns_class: DNSClass,
        records: []const Record,
        now_unix: u32,
    ): ProtoErr!Proof {
        // 1. Check DNSKEY flags (RFC 4035 §5.3.1: MUST have ZONE flag and NOT REVOKE flag).
        if (!dnskey.isZoneKey() || dnskey.isRevoked()) {
            return Proof.Bogus;
        }
        // 2. Check algorithm & key tag match.
        if (!rrsig.algorithm.equals(dnskey.getAlgorithm())) {
            return Proof.Bogus;
        }
        if (rrsig.key_tag != dnskey.calculateKeyTag()) {
            return Proof.Bogus;
        }
        // 3. Check signer name is an ancestor zone of owner_name.
        if (!rrsig.signer_name.zoneOf(owner_name)) {
            return Proof.Bogus;
        }
        // 4. Check signature validity time window (RFC 4035 §5.3.1).
        if (!isRrsigTimeValid(now_unix, rrsig.sig_inception, rrsig.sig_expiration)) {
            return Proof.Bogus;
        }
        // 5. Build canonical TBS and cryptographically verify.
        let tbs = TBS.fromRrsigAndRecords(alloc, rrsig, owner_name, dns_class, records)?;
        defer tbs.deinit(alloc);

        const valid = verifyDnssecSignature(
            rrsig.algorithm,
            dnskey.publicKey(),
            tbs.asBytes(),
            rrsig.sig,
        ) catch return Proof.Indeterminate;
        return if (valid) Proof.Secure else Proof.Bogus;
    }

    /// Verify that at least one `DNSKEY` in `dnskeys` matches at least one `DS` in `ds_list` for `zone_name`.
    pub fn verifyDsChain(
        alloc: std.mem.Allocator,
        zone_name: Name,
        ds_list: []const DS,
        dnskeys: []const DNSKEY,
    ): ProtoErr!bool {
        let i: usize = 0;
        while (i < ds_list.len) {
            let j: usize = 0;
            while (j < dnskeys.len) {
                if (dnskeys[j].isZoneKey() && !dnskeys[j].isRevoked()) {
                    const matched = ds_list[i].coversDnskey(alloc, zone_name, dnskeys[j]) catch false;
                    if (matched) {
                        return true;
                    }
                }
                j += 1;
            }
            i += 1;
        }
        return false;
    }

    /// Verify that at least one `DNSKEY` is directly trusted by `trust_anchor`.
    pub fn verifyTrustAnchor(trust_anchor: TrustAnchor, dnskeys: []const DNSKEY): bool {
        let i: usize = 0;
        while (i < dnskeys.len) {
            if (dnskeys[i].isZoneKey() && !dnskeys[i].isRevoked()) {
                if (trust_anchor.containsBytes(dnskeys[i].publicKey())) {
                    return true;
                }
            }
            i += 1;
        }
        return false;
    }

    /// Verify an NSEC NXDOMAIN proof (RFC 4035 §5.4):
    /// 1) An NSEC record covers `query_name`, AND
    /// 2) An NSEC record covers the closest encloser wildcard (`*.<encloser>`).
    pub fn verifyNsecNxdomain(zone_name: Name, query_name: Name, nsec_records: []const Record): Proof {
        let covers_qname = false;
        let closest_encloser = zone_name;

        let i: usize = 0;
        while (i < nsec_records.len) {
            const rec = nsec_records[i];
            if (rd := rec.rdata) {
                if (nsec := rd.asNsec()) {
                    if (nsec.coversName(rec.getName(), query_name)) {
                        covers_qname = true;
                        // Determine closest encloser from owner and next domain name
                        const owner_enc = commonSuffix(query_name, rec.getName());
                        const next_enc = commonSuffix(query_name, nsec.getNextDomainName());
                        const candidate = if (owner_enc.numLabels() >= next_enc.numLabels()) owner_enc else next_enc;
                        if (candidate.numLabels() > closest_encloser.numLabels()) {
                            closest_encloser = candidate;
                        }
                    }
                }
            }
            i += 1;
        }
        if (!covers_qname) {
            return Proof.Bogus;
        }

        const wildcard_name = closest_encloser.prependWildcard() catch return Proof.Bogus;
        let covers_wildcard = false;
        i = 0;
        while (i < nsec_records.len) {
            const rec = nsec_records[i];
            if (rd := rec.rdata) {
                if (nsec := rd.asNsec()) {
                    if (nsec.coversName(rec.getName(), wildcard_name)) {
                        covers_wildcard = true;
                        break;
                    }
                }
            }
            i += 1;
        }
        return if (covers_wildcard) Proof.Secure else Proof.Bogus;
    }

    /// Verify an NSEC NODATA proof (RFC 4035 §5.4):
    /// An NSEC record with owner == `query_name` exists and its TypeBitMap does NOT contain `query_type` or `CNAME`.
    pub fn verifyNsecNodata(query_name: Name, query_type: RecordType, nsec_records: []const Record): Proof {
        let i: usize = 0;
        while (i < nsec_records.len) {
            const rec = nsec_records[i];
            if (rec.getName().eqIgnoreCase(query_name)) {
                if (rd := rec.rdata) {
                    if (nsec := rd.asNsec()) {
                        if (!nsec.containsType(query_type) && !nsec.containsType(RecordType.CNAME)) {
                            return Proof.Secure;
                        }
                        return Proof.Bogus;
                    }
                }
            }
            i += 1;
        }
        return Proof.Bogus;
    }

    /// Verify an NSEC3 NODATA proof (RFC 5155 §8.5):
    /// An NSEC3 record matches `H(query_name)` and its TypeBitMap lacks `query_type` and `CNAME`.
    pub fn verifyNsec3Nodata(
        query_name: Name,
        query_type: RecordType,
        nsec3_records: []const Record,
    ): ProtoErr!Proof {
        let i: usize = 0;
        while (i < nsec3_records.len) {
            const rec = nsec3_records[i];
            if (rd := rec.rdata) {
                if (n3 := rd.asNsec3()) {
                    if (n3.getIterations() > _.max_nsec3_iterations) {
                        return Proof.Bogus;
                    }
                    const first_lbl = rec.getName().labelBytesAt(0) ?? continue;
                    let owner_hash: [32]u8 = [0; 32];
                    const decoded_owner = decodeBase32HexInto(owner_hash[0..32], first_lbl) catch continue;
                    let qhash: [20]u8 = [0; 20];
                    n3.hashName(query_name, *qhash)?;
                    if (compareWireBytes(decoded_owner, qhash[0..20]) == 0) {
                        const tbm = n3.getTypeBitMaps();
                        if (!tbm.contains(query_type) && !tbm.contains(RecordType.CNAME)) {
                            return Proof.Secure;
                        }
                        return Proof.Bogus;
                    }
                }
            }
            i += 1;
        }
        return Proof.Bogus;
    }

    /// Verify an NSEC3 NXDOMAIN proof (RFC 5155 §8.4):
    /// 1) Find matching NSEC3 for closest encloser,
    /// 2) Find covering NSEC3 for next closer name,
    /// 3) Find covering NSEC3 for `*.<closest_encloser>` (or opt-out).
    pub fn verifyNsec3Nxdomain(
        zone_name: Name,
        query_name: Name,
        nsec3_records: []const Record,
    ): ProtoErr!Proof {
        if (nsec3_records.len == 0) {
            return Proof.Bogus;
        }
        // Walk from query_name up to zone_name to find closest encloser
        let candidate = query_name.baseName();
        let next_closer = query_name;
        let found_encloser = false;

        while (zone_name.zoneOf(candidate)) {
            let i: usize = 0;
            while (i < nsec3_records.len) {
                const rec = nsec3_records[i];
                if (rd := rec.rdata) {
                    if (n3 := rd.asNsec3()) {
                        if (n3.getIterations() > _.max_nsec3_iterations) {
                            return Proof.Bogus;
                        }
                        const first_lbl = rec.getName().labelBytesAt(0) ?? continue;
                        let owner_hash: [32]u8 = [0; 32];
                        const dec_owner = decodeBase32HexInto(owner_hash[0..32], first_lbl) catch continue;
                        let chash: [20]u8 = [0; 20];
                        n3.hashName(candidate, *chash)?;
                        if (compareWireBytes(dec_owner, chash[0..20]) == 0) {
                            found_encloser = true;
                            break;
                        }
                    }
                }
                i += 1;
            }
            if (found_encloser) { break; }
            if (candidate.eqIgnoreCase(zone_name) || candidate.isRoot()) { break; }
            next_closer = candidate;
            candidate = candidate.baseName();
        }
        if (!found_encloser) {
            return Proof.Bogus;
        }

        // Verify next_closer is covered
        let covers_next_closer = false;
        let covers_wildcard = false;
        const wildcard_name = candidate.prependWildcard()?;

        let i: usize = 0;
        while (i < nsec3_records.len) {
            const rec = nsec3_records[i];
            if (rd := rec.rdata) {
                if (n3 := rd.asNsec3()) {
                    const first_lbl = rec.getName().labelBytesAt(0) ?? continue;
                    let owner_hash: [32]u8 = [0; 32];
                    const dec_owner = decodeBase32HexInto(owner_hash[0..32], first_lbl) catch continue;

                    let nc_hash: [20]u8 = [0; 20];
                    n3.hashName(next_closer, *nc_hash)?;
                    if (n3.coversHash(dec_owner, nc_hash[0..20])) {
                        covers_next_closer = true;
                    }

                    let wc_hash: [20]u8 = [0; 20];
                    n3.hashName(wildcard_name, *wc_hash)?;
                    if (n3.coversHash(dec_owner, wc_hash[0..20])) {
                        covers_wildcard = true;
                    }
                }
            }
            i += 1;
        }

        return if (covers_next_closer && covers_wildcard) Proof.Secure else Proof.Bogus;
    }
}

/// Compute the longest common suffix domain name between `a` and `b`.
fn commonSuffix(a: Name, b: Name): Name {
    const a_len = a.numLabels();
    const b_len = b.numLabels();
    let matched: usize = 0;
    while (matched < a_len && matched < b_len) {
        const la = a.labelAt(a_len - 1 - matched) ?? break;
        const lb = b.labelAt(b_len - 1 - matched) ?? break;
        if (!la.eqIgnoreCase(lb)) { break; }
        matched += 1;
    }
    return a.trimTo(matched);
}

// ============================================================================
// DnssecSigner — Authoritative Zone Signing Helper
// ============================================================================

pub struct DnssecSigner {
    signer_name: Name = Name.root();
    flags: u16 = DNSKEY_FLAG_ZONE;
    key_tag: u16 = 0;

    pub static fn init(signer_name: Name, keypair: KeyPair, zone_key: bool, sep: bool): ProtoErr!DnssecSigner {
        let flags: u16 = 0;
        if (zone_key) { flags = flags | DNSKEY_FLAG_ZONE; }
        if (sep) { flags = flags | DNSKEY_FLAG_SEP; }
        let pk_buf: [512]u8 = [0; 512];
        const pk_wire = keypair.toPublicKeyWireInto(pk_buf[0..512])?;
        const key_tag = calculateKeyTag(flags, DNSKEY_PROTOCOL_DNSSEC, keypair.getAlgorithm(), pk_wire);
        return DnssecSigner {
            signer_name: signer_name,
            flags: flags,
            key_tag: key_tag,
        };
    }

    pub fn getKeyTag(): u16 { return _.key_tag; }
    pub fn getSignerName(): Name { return _.signer_name; }

    /// Build a `DNSKEY` `Record` for this signer's `KeyPair`.
    pub fn toDnskeyRecord(alloc: std.mem.Allocator, keypair: KeyPair, ttl: u32): ProtoErr!Record {
        let pk_buf: [512]u8 = [0; 512];
        const pk_wire = keypair.toPublicKeyWireInto(pk_buf[0..512])?;
        const dk = DNSKEY.init(
            alloc,
            (_.flags & DNSKEY_FLAG_ZONE) != 0,
            (_.flags & DNSKEY_FLAG_SEP) != 0,
            false,
            keypair.getAlgorithm(),
            pk_wire,
        )?;
        return Record.fromRdata(_.signer_name, ttl, RData { DNSKEY: dk });
    }

    /// Sign an RRset and return the resulting `RRSIG` RDATA.
    pub fn signRrset(
        alloc: std.mem.Allocator,
        keypair: KeyPair,
        owner_name: Name,
        dns_class: DNSClass,
        type_covered: RecordType,
        original_ttl: u32,
        inception: u32,
        expiration: u32,
        records: []const Record,
    ): ProtoErr!RRSIG {
        let num_labels = owner_name.numLabels();
        if (owner_name.isWildcard() && num_labels > 0) {
            num_labels -= 1;
        }
        const pre_sig = RRSIG {
            type_covered: type_covered,
            algorithm: keypair.getAlgorithm(),
            num_labels: num_labels as u8,
            original_ttl: original_ttl,
            sig_expiration: expiration,
            sig_inception: inception,
            key_tag: _.key_tag,
            signer_name: _.signer_name,
            sig: "",
            owned: false,
        };
        let tbs = TBS.fromRrsigAndRecords(alloc, pre_sig, owner_name, dns_class, records)?;
        defer tbs.deinit(alloc);

        const sig_bytes = keypair.signAlloc(alloc, tbs.asBytes())?;
        return RRSIG {
            type_covered: type_covered,
            algorithm: keypair.getAlgorithm(),
            num_labels: num_labels as u8,
            original_ttl: original_ttl,
            sig_expiration: expiration,
            sig_inception: inception,
            key_tag: _.key_tag,
            signer_name: _.signer_name,
            sig: sig_bytes,
            owned: true,
        };
    }
}

// ============================================================================
// TSIG Signer & Verifier (RFC 8945 using cap:crypto HMAC-SHA256/384/512)
// ============================================================================

/// Compute an RFC 8945 TSIG HMAC digest into `out_buf` (up to 64 bytes).
pub fn computeTsigMacInto(
    algorithm: TsigAlgorithm,
    key: []const u8,
    tbs: []const u8,
    out_buf: []u8,
): ProtoErr![]const u8 {
    switch (algorithm) {
        .HmacSha256 => {
            if (out_buf.len < 32) { return error.BufferTooSmall; }
            let tmp: [32]u8 = [0; 32];
            hmacSha256Raw(*tmp, key, tbs);
            let i: usize = 0;
            while (i < 32) { out_buf[i] = tmp[i]; i += 1; }
            return out_buf[0..32];
        },
        .HmacSha256_128 => {
            if (out_buf.len < 16) { return error.BufferTooSmall; }
            let tmp: [32]u8 = [0; 32];
            hmacSha256Raw(*tmp, key, tbs);
            let i: usize = 0;
            while (i < 16) { out_buf[i] = tmp[i]; i += 1; }
            return out_buf[0..16];
        },
        .HmacSha384 => {
            if (out_buf.len < 48) { return error.BufferTooSmall; }
            let tmp: [48]u8 = [0; 48];
            hmacSha384Raw(*tmp, key, tbs);
            let i: usize = 0;
            while (i < 48) { out_buf[i] = tmp[i]; i += 1; }
            return out_buf[0..48];
        },
        .HmacSha384_192 => {
            if (out_buf.len < 24) { return error.BufferTooSmall; }
            let tmp: [48]u8 = [0; 48];
            hmacSha384Raw(*tmp, key, tbs);
            let i: usize = 0;
            while (i < 24) { out_buf[i] = tmp[i]; i += 1; }
            return out_buf[0..24];
        },
        .HmacSha512 => {
            if (out_buf.len < 64) { return error.BufferTooSmall; }
            let tmp: [64]u8 = [0; 64];
            hmacSha512Raw(*tmp, key, tbs);
            let i: usize = 0;
            while (i < 64) { out_buf[i] = tmp[i]; i += 1; }
            return out_buf[0..64];
        },
        .HmacSha512_256 => {
            if (out_buf.len < 32) { return error.BufferTooSmall; }
            let tmp: [64]u8 = [0; 64];
            hmacSha512Raw(*tmp, key, tbs);
            let i: usize = 0;
            while (i < 32) { out_buf[i] = tmp[i]; i += 1; }
            return out_buf[0..32];
        },
        else => return error.UnsupportedAlgorithm,
    }
}

/// RFC 8945 TSIG Signer & Verifier holding shared secret key material.
pub struct TsigSigner {
    key_name: Name = Name.root();
    algorithm: TsigAlgorithm = TsigAlgorithm.HmacSha256;
    key: []u8 = "";
    fudge: u16 = 300;
    owned: bool = false;

    pub static fn init(
        alloc: std.mem.Allocator,
        key_name: Name,
        algorithm: TsigAlgorithm,
        key: []const u8,
        fudge: u16,
    ): ProtoErr!TsigSigner {
        const k = dupeBytes(alloc, key)?;
        return TsigSigner {
            key_name: key_name,
            algorithm: algorithm,
            key: k,
            fudge: fudge,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.key.len > 0) {
            unsafe { alloc.free(_.key); }
        }
        _.key = "";
        _.owned = false;
    }

    pub fn getKeyName(): Name { return _.key_name; }
    pub fn getAlgorithm(): TsigAlgorithm { return _.algorithm; }

    /// Sign a DNS message wire buffer and return the resulting `TSIG` RDATA.
    pub fn signMessage(
        alloc: std.mem.Allocator,
        message_wire: []const u8,
        now_unix: u64,
        original_id: u16,
        request_mac: ([]const u8)?,
    ): ProtoErr!TSIG {
        const stub = TSIG {
            algorithm: _.algorithm,
            time: now_unix & 0xFFFFFFFFFFFF,
            fudge: _.fudge,
            mac: "",
            oid: original_id,
            error_code: 0,
            other: "",
            owned: false,
        };
        let tbs = TBS.fromMessageForTsig(alloc, message_wire, _.key_name, stub, request_mac)?;
        defer tbs.deinit(alloc);

        let mac_buf: [64]u8 = [0; 64];
        const mac = computeTsigMacInto(_.algorithm, _.key, tbs.asBytes(), mac_buf[0..64])?;
        return TSIG.init(alloc, _.algorithm, now_unix, _.fudge, mac, original_id, 0, "");
    }

    /// Verify an incoming `TSIG` record against `message_wire` and `now_unix` (constant-time MAC + fudge window check).
    pub fn verifyMessage(
        alloc: std.mem.Allocator,
        message_wire: []const u8,
        tsig_owner: Name,
        tsig: TSIG,
        now_unix: u64,
        request_mac: ([]const u8)?,
    ): ProtoErr!bool {
        if (!_.key_name.eqIgnoreCase(tsig_owner)) {
            return error.InvalidTsig;
        }
        if (!_.algorithm.equals(tsig.algorithm)) {
            return error.InvalidTsig;
        }
        // RFC 8945 §5.2.3: Check timestamp within fudge window
        const diff: u64 = if (now_unix >= tsig.time) (now_unix - tsig.time) else (tsig.time - now_unix);
        if (diff > (tsig.fudge as u64)) {
            return error.InvalidTsig;
        }

        let tbs = TBS.fromMessageForTsig(alloc, message_wire, tsig_owner, tsig, request_mac)?;
        defer tbs.deinit(alloc);

        let expected_buf: [64]u8 = [0; 64];
        const expected = computeTsigMacInto(_.algorithm, _.key, tbs.asBytes(), expected_buf[0..64])?;
        if (tsig.mac.len < 10 || tsig.mac.len > expected.len) {
            return error.InvalidTsig;
        }
        return ctEqual(tsig.mac, expected[0..tsig.mac.len]);
    }
}

// ============================================================================
// RFC 4034 NSEC Chain Builder & RFC 5155 NSEC3 Chain Builder
// ============================================================================

/// Entry describing a zone owner name and the record types present at that owner.
@[Copy, Clone, Debug]
pub struct ZoneOwnerEntry {
    owner: Name = Name.root();
    types: TypeBitMap = TypeBitMap.empty();

    pub static fn init(owner: Name, types: TypeBitMap): ZoneOwnerEntry {
        return ZoneOwnerEntry { owner: owner, types: types };
    }
}

/// Build a complete RFC 4034 §4 NSEC chain for a zone from its owner entries.
/// Sorts owners in canonical DNS order and links each owner to the next (wrapping last -> first).
pub fn buildNsecChain(
    alloc: std.mem.Allocator,
    entries_in: []const ZoneOwnerEntry,
    ttl: u32,
): ProtoErr!std.ArrayListUnmanaged(Record) {
    let out = std.ArrayListUnmanaged(Record).empty;
    if (entries_in.len == 0) {
        return out;
    }
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) { out.items[k].deinit(alloc); k += 1; }
        out.deinit(alloc);
    }

    let sorted = unsafe { alloc.alloc(ZoneOwnerEntry, entries_in.len) } catch return error.OutOfMemory;
    defer { unsafe { alloc.free(sorted); } }
    let i: usize = 0;
    while (i < entries_in.len) { sorted[i] = entries_in[i]; i += 1; }

    // Canonical DNS name sort (RFC 4034 §6.1)
    let s: usize = 1;
    while (s < sorted.len) {
        let j = s;
        while (j > 0 && sorted[j - 1].owner.cmpCanonical(sorted[j].owner) > 0) {
            const tmp = sorted[j - 1];
            sorted[j - 1] = sorted[j];
            sorted[j] = tmp;
            j -= 1;
        }
        s += 1;
    }

    i = 0;
    while (i < sorted.len) {
        const next_idx = if (i + 1 < sorted.len) (i + 1) else 0;
        let tbm = sorted[i].types;
        tbm.insert(RecordType.NSEC)?;
        tbm.insert(RecordType.RRSIG)?;
        const nsec = NSEC.init(sorted[next_idx].owner, tbm);
        const rec = Record.fromRdata(sorted[i].owner, ttl, RData { NSEC: nsec });
        out.append(alloc, rec) catch return error.OutOfMemory;
        i += 1;
    }
    return out;
}

struct Nsec3HashedOwner {
    digest: [20]u8 = [0; 20];
    types: TypeBitMap = TypeBitMap.empty();
}

/// Build a complete RFC 5155 NSEC3 chain for `zone_origin` from its owner entries.
/// Computes salted iterative SHA-1 hashes, sorts in canonical hash order, and emits NSEC3 records
/// with Base32hex hashed owner names under `zone_origin`.
pub fn buildNsec3Chain(
    alloc: std.mem.Allocator,
    zone_origin: Name,
    entries_in: []const ZoneOwnerEntry,
    salt: []const u8,
    iterations: u16,
    opt_out: bool,
    ttl: u32,
): ProtoErr!std.ArrayListUnmanaged(Record) {
    let out = std.ArrayListUnmanaged(Record).empty;
    if (entries_in.len == 0) {
        return out;
    }
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) { out.items[k].deinit(alloc); k += 1; }
        out.deinit(alloc);
    }

    let hashed = unsafe { alloc.alloc(Nsec3HashedOwner, entries_in.len) } catch return error.OutOfMemory;
    defer { unsafe { alloc.free(hashed); } }

    let i: usize = 0;
    while (i < entries_in.len) {
        let d: [20]u8 = [0; 20];
        nsec3Hash(Nsec3HashAlgorithm.SHA1, salt, iterations, entries_in[i].owner, *d)?;
        hashed[i] = Nsec3HashedOwner {
            digest: d,
            types: entries_in[i].types,
        };
        i += 1;
    }

    // Sort by raw 20-byte hash order (equivalent to RFC 5155 Base32hex canonical order)
    let s: usize = 1;
    while (s < hashed.len) {
        let j = s;
        while (j > 0 && compareWireBytes(hashed[j - 1].digest[0..20], hashed[j].digest[0..20]) > 0) {
            const tmp = hashed[j - 1];
            hashed[j - 1] = hashed[j];
            hashed[j] = tmp;
            j -= 1;
        }
        s += 1;
    }

    i = 0;
    while (i < hashed.len) {
        const next_idx = if (i + 1 < hashed.len) (i + 1) else 0;
        let b32_buf: [64]u8 = [0; 64];
        const b32_lbl = encodeBase32HexInto(b32_buf[0..64], hashed[i].digest[0..20])?;
        let owner_name = Name.new();
        owner_name.appendLabelBytes(b32_lbl)?;
        owner_name.appendName(zone_origin)?;

        const n3 = NSEC3.init(
            alloc,
            Nsec3HashAlgorithm.SHA1,
            opt_out,
            iterations,
            salt,
            hashed[next_idx].digest[0..20],
            hashed[i].types,
        )?;
        const rec = Record.fromRdata(owner_name, ttl, RData { NSEC3: n3 });
        out.append(alloc, rec) catch {
            let tmp = rec;
            tmp.deinit(alloc);
            return error.OutOfMemory;
        };
        i += 1;
    }
    return out;
}

// ============================================================================
// RFC 6698 / RFC 7218 DANE/TLSA Certificate Verification Helper (via cap:crypto)
// ============================================================================

/// Verify whether `cert_or_spki_der` matches a `TLSA` record's matching type (`Raw`, `Sha256`, `Sha512`)
/// using constant-time comparison (`cap:bin` `ctEqual`) and `cap:crypto` SHA-256/SHA-512.
pub fn verifyTlsaCertMatch(tlsa: *const TLSA, cert_or_spki_der: []const u8): ProtoErr!bool {
    const expected = tlsa.getCertData();
    return switch (tlsa.getMatching()) {
        .Raw => ctEqual(expected, cert_or_spki_der),
        .Sha256 => blk: {
            if (expected.len != 32) { break :blk false; }
            let digest: [32]u8 = [0; 32];
            sha256Raw(*digest, cert_or_spki_der);
            break :blk ctEqual(expected, digest[0..32]);
        },
        .Sha512 => blk: {
            if (expected.len != 64) { break :blk false; }
            let digest: [64]u8 = [0; 64];
            sha512Raw(*digest, cert_or_spki_der);
            break :blk ctEqual(expected, digest[0..64]);
        },
        else => error.UnsupportedAlgorithm,
    };
}

// ============================================================================
// RFC 8945 §5.3 Multi-DnsMessage TSIG Chaining Context (AXFR / IXFR)
// ============================================================================

/// RFC 8945 TSIG Extended Error Codes.
pub const TSIG_ERR_NOERROR: u16 = 0;
pub const TSIG_ERR_BADSIG: u16 = 16;
pub const TSIG_ERR_BADKEY: u16 = 17;
pub const TSIG_ERR_BADTIME: u16 = 18;
pub const TSIG_ERR_BADTRUNC: u16 = 22;

/// Stateful TSIG chaining context for multi-message DNS zone transfers (AXFR/IXFR) per RFC 8945 §5.3.
/// Tracks the previous message's MAC so subsequent messages chain `prior_mac` into their TBS digest.
pub struct TsigContext {
    signer: TsigSigner;
    last_mac: [64]u8 = [0; 64];
    last_mac_len: usize = 0;
    message_index: usize = 0;

    pub static fn init(signer: TsigSigner): TsigContext {
        return TsigContext {
            signer: signer,
            last_mac_len: 0,
            message_index: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.signer.deinit(alloc);
        _.last_mac_len = 0;
    }

    pub fn messageCount(): usize { return _.message_index; }

    pub fn lastMacSlice(): ([]const u8)? {
        if (_.last_mac_len == 0) { return null; }
        return _.last_mac[0.._.last_mac_len];
    }

    /// Sign the next message in the stream, chaining the previous MAC and updating `last_mac`.
    pub fn signNext(
        *_,
        alloc: std.mem.Allocator,
        message_wire: []const u8,
        now_unix: u64,
        original_id: u16,
    ): ProtoErr!TSIG {
        const prior = _.lastMacSlice();
        const tsig = _.signer.signMessage(alloc, message_wire, now_unix, original_id, prior)?;
        const mac = tsig.getMac();
        const copy_len = if (mac.len <= 64) mac.len else 64;
        let i: usize = 0;
        while (i < copy_len) { _.last_mac[i] = mac[i]; i += 1; }
        _.last_mac_len = copy_len;
        _.message_index += 1;
        return tsig;
    }

    /// Verify the next incoming message in the stream, advancing `last_mac` on success.
    pub fn verifyNext(
        *_,
        alloc: std.mem.Allocator,
        message_wire: []const u8,
        tsig_owner: Name,
        tsig: TSIG,
        now_unix: u64,
    ): ProtoErr!bool {
        const prior = _.lastMacSlice();
        const ok = _.signer.verifyMessage(alloc, message_wire, tsig_owner, tsig, now_unix, prior)?;
        if (ok) {
            const mac = tsig.getMac();
            const copy_len = if (mac.len <= 64) mac.len else 64;
            let i: usize = 0;
            while (i < copy_len) { _.last_mac[i] = mac[i]; i += 1; }
            _.last_mac_len = copy_len;
            _.message_index += 1;
        }
        return ok;
    }
}
