// RFC 4034 / 4035 NSEC canonical DNS name ordering and denial-of-existence proof verifier (src/dnssec/mod.rs).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { Proof } from "./error.cp";
import { RecordType } from "./wire_dns.cp";
import { TypeBitMap } from "./dnssec_types.cp";

/// RFC 4034 Section 4 NSEC Resource Record.
pub struct NsecRecord {
    owner_name: []u8 = [],
    next_domain_name: []u8 = [],
    types: TypeBitMap = TypeBitMap.init(),

    pub static fn init(alloc: std.mem.Allocator, owner: []const u8, next_domain: []const u8): NsecRecord! {
        const ow = unsafe { alloc.dupe(u8, owner) }?;
        errdefer { unsafe { alloc.free(ow); } }
        return NsecRecord{
            owner_name: ow,
            next_domain_name: unsafe { alloc.dupe(u8, next_domain) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owner_name.len > 0) unsafe { alloc.free(_.owner_name); }
        if (_.next_domain_name.len > 0) unsafe { alloc.free(_.next_domain_name); }
        _.types.deinit(alloc);
    }

    /// Check whether this NSEC record strictly covers `target_name` in canonical DNS name order
    /// (handling zone-apex wrap-around when `owner >= next_domain_name`).
    pub fn coversName(alloc: std.mem.Allocator, target_name: []const u8): bool! {
        const cmp_own_next = canonicalDnsNameCmp(alloc, _.owner_name, _.next_domain_name)?;
        const cmp_own_tgt = canonicalDnsNameCmp(alloc, _.owner_name, target_name)?;
        const cmp_tgt_next = canonicalDnsNameCmp(alloc, target_name, _.next_domain_name)?;

        if (cmp_own_next < 0) {
            return cmp_own_tgt < 0 && cmp_tgt_next < 0;
        }
        // Last NSEC in the zone wraps around to the zone apex
        return cmp_own_tgt < 0 || cmp_tgt_next < 0;
    }

    pub fn matchesOwner(name: []const u8): bool {
        return eqIgnoreCase(_.owner_name, name);
    }
}

/// Compare two DNS domain names in RFC 4034 Section 6.1 Canonical DNS Name Order
/// (rightmost label first, case-insensitive ASCII comparison).
pub fn canonicalDnsNameCmp(alloc: std.mem.Allocator, a: []const u8, b: []const u8): i32! {
    let la = splitLabels(alloc, a)?;
    defer la.deinit(alloc);
    let lb = splitLabels(alloc, b)?;
    defer lb.deinit(alloc);

    let ia = la.items.len;
    let ib = lb.items.len;
    while (ia > 0 && ib > 0) {
        ia -= 1;
        ib -= 1;
        const cmp = cmpLabelLower(la.items[ia], lb.items[ib]);
        if (cmp != 0) return cmp;
    }
    if (la.items.len < lb.items.len) return -1;
    if (la.items.len > lb.items.len) return 1;
    return 0;
}

/// Verify an RFC 4035 Section 5.4 NSEC NODATA proof (exact owner match, qtype & CNAME absent).
pub fn verifyNsecNoData(qname: []const u8, qtype: RecordType, records: []const NsecRecord): Proof {
    for (rec of records) {
        if (rec.matchesOwner(qname)) {
            if (!rec.types.contains(qtype) && !rec.types.contains(.CNAME)) {
                return .Secure;
            }
            return .Bogus;
        }
    }
    return .Bogus;
}

/// Verify an RFC 4035 Section 5.4 NSEC NXDOMAIN proof:
/// requires an NSEC covering `qname` and an NSEC covering the closest encloser wildcard.
pub fn verifyNsecNxDomain(alloc: std.mem.Allocator, qname: []const u8, wildcard_name: []const u8, records: []const NsecRecord): Proof! {
    let qname_covered = false;
    let wildcard_covered = false;

    for (rec of records) {
        if (rec.coversName(alloc, qname)?) qname_covered = true;
        if (rec.coversName(alloc, wildcard_name)?) wildcard_covered = true;
    }
    if (qname_covered && wildcard_covered) return .Secure;
    return .Bogus;
}

fn splitLabels(alloc: std.mem.Allocator, name: []const u8): std.ArrayList([]const u8)! {
    let labels: std.ArrayList([]const u8) = std.ArrayList([]const u8).empty;
    errdefer labels.deinit(alloc);
    const trimmed = std.mem.trimEnd(u8, name, ".");
    if (trimmed.len == 0) return labels;
    let pos: usize = 0;
    while (pos < trimmed.len) {
        let end = pos;
        while (end < trimmed.len && trimmed[end] != '.') : (end += 1) {}
        if (end > pos) labels.append(alloc, trimmed[pos..end])?;
        pos = if (end < trimmed.len) end + 1 else trimmed.len;
    }
    return labels;
}

fn cmpLabelLower(a: []const u8, b: []const u8): i32 {
    const m = if (a.len < b.len) a.len else b.len;
    for (i of 0..m) {
        const ca = std.ascii.toLower(a[i]);
        const cb = std.ascii.toLower(b[i]);
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}
