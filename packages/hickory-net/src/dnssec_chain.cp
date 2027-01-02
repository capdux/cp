// DNSSEC chain-of-trust walker, CNAME loop detector, and RFC 4035 wildcard label verifier (src/dnssec/mod.rs).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { ManagedVec } from "cap:col";
import { Proof, ProofErrorKind } from "./error.cp";
import { parentDnsZone, countDnsLabels, isSubdomainOf } from "./rdata_a_aaaa.cp";
import { RrsigRecord } from "./dnssec_types.cp";

pub const MAX_CNAME_CHAIN_LEN: usize = 8;

/// Tracks visited CNAME/DNAME targets to prevent infinite resolution loops.
pub struct CnameChainTracker {
    visited: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub static fn init(): CnameChainTracker { return CnameChainTracker{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (v of _.visited.items) unsafe { alloc.free(v); }
        _.visited.deinit();
    }

    /// Record a CNAME hop; returns `false` if a loop or max chain depth is detected.
    pub fn recordHop(*_, alloc: std.mem.Allocator, target: []const u8): bool! {
        if (_.visited.items.len >= MAX_CNAME_CHAIN_LEN) return false;
        for (v of _.visited.items) {
            if (eqIgnoreCase(v, target)) return false;
        }
        if (_.visited.capacity() == 0) {
            _.visited.alloc = alloc;
        }
        _.visited.push(unsafe { alloc.dupe(u8, target) }?)?;
        return true;
    }

    pub fn hopCount(): usize { return _.visited.items.len; }
}

/// Build the ordered delegation chain from root `.` down to `target_zone`
/// (e.g. `["." , "com.", "example.com.", "sub.example.com."]`).
pub fn buildZoneDelegationChain(alloc: std.mem.Allocator, target_zone: []const u8): ManagedVec<[]u8>! {
    let rev = ManagedVec<[]u8>.init(alloc);
    defer {
        for (z of rev.items) unsafe { alloc.free(z); }
    }
    let cur = unsafe { alloc.dupe(u8, target_zone) }?;
    while (true) {
        rev.push(cur)?;
        const parent = parentDnsZone(alloc, cur)?;
        if (p := parent) {
            cur = p;
        } else {
            break;
        }
    }

    let chain = ManagedVec<[]u8>.init(alloc);
    errdefer {
        for (z of chain.items) unsafe { alloc.free(z); }
    }
    let idx = rev.items.len;
    while (idx > 0) {
        idx -= 1;
        chain.push(unsafe { alloc.dupe(u8, rev.items[idx]) }?)?;
    }
    return chain;
}

/// RFC 4035 Section 5.3.1 & 5.3.4: Check whether an RRSIG's `labels` count indicates
/// a wildcard expansion for `owner_name`, and verify signer authority (`owner` inside `signer_name`).
pub enum WildcardVerification: u8 {
    ExactMatch,
    WildcardExpanded,
    InvalidSigner,
    InvalidLabelCount,
}

pub fn checkRrsigLabelsAndSigner(owner_name: []const u8, rrsig: *const RrsigRecord): WildcardVerification {
    if (!isSubdomainOf(owner_name, rrsig.signer_name)) {
        return .InvalidSigner;
    }
    const owner_labels = countDnsLabels(owner_name);
    if (rrsig.labels > owner_labels) {
        return .InvalidLabelCount;
    }
    if (rrsig.labels == owner_labels) {
        return .ExactMatch;
    }
    return .WildcardExpanded;
}

/// Derive the wildcard source-of-synthesis name (e.g. `*.example.com.`) when
/// `rrsig.labels < countDnsLabels(owner_name)`.
pub fn synthesizeWildcardName(alloc: std.mem.Allocator, owner_name: []const u8, sig_labels: u8): ([]u8)?! {
    const owner_labels = countDnsLabels(owner_name);
    if (sig_labels >= owner_labels) return null;

    let drop_count: u8 = owner_labels - sig_labels;
    let cur = std.mem.trimEnd(u8, owner_name, ".");
    while (drop_count > 0) : (drop_count -= 1) {
        if (dot := std.mem.indexOfScalar(u8, cur, '.')) {
            cur = cur[dot + 1 ..];
        } else {
            return unsafe { alloc.dupe(u8, "*.") }?;
        }
    }
    return std.fmt.allocPrint(alloc, "*.{s}.", .{cur})?;
}
