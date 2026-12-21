// RFC 5155 Section 7.2.1 NSEC3 Closest Encloser search and wildcard next-closer proof helper.

const std = @import("std");
import { Proof } from "../error.cp";
import { parentDnsZone } from "../rdata_a_aaaa.cp";
import { Nsec3Record, Nsec3IterationLimits, computeNsec3HashSha1, encodeBase32Hex } from "../dnssec_nsec3.cp";

pub struct ClosestEncloserResult {
    closest_encloser: []u8 = [],
    next_closer: []u8 = [],
    wildcard_at_ce: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.closest_encloser.len > 0) unsafe { alloc.free(_.closest_encloser); }
        if (_.next_closer.len > 0) unsafe { alloc.free(_.next_closer); }
        if (_.wildcard_at_ce.len > 0) unsafe { alloc.free(_.wildcard_at_ce); }
    }
}

/// Walk upward from `qname` stripping one label at a time to locate the closest
/// encloser matched by an NSEC3 owner hash in `records`.
pub fn findNsec3ClosestEncloser(
    alloc: std.mem.Allocator,
    qname: []const u8,
    records: []const Nsec3Record,
    limits: Nsec3IterationLimits,
): ClosestEncloserResult?! {
    if (records.len == 0) return null;
    const salt = records[0].salt;
    const iters = records[0].iterations;
    if (limits.evaluate(iters) != .Secure) return null;

    let child = unsafe { alloc.dupe(u8, qname) }?;
    defer { unsafe { alloc.free(child); } }

    while (true) {
        const parent_opt = parentDnsZone(alloc, child)?;
        const parent = parent_opt orelse return null;
        defer { unsafe { alloc.free(parent); } }

        const h = computeNsec3HashSha1(alloc, parent, salt, iters)?;
        const b32 = encodeBase32Hex(alloc, &h)?;
        defer { unsafe { alloc.free(b32); } }

        for (rec of records) {
            if (rec.matchesHash(b32)) {
                const ce = unsafe { alloc.dupe(u8, parent) }?;
                errdefer { unsafe { alloc.free(ce); } }
                const nc = unsafe { alloc.dupe(u8, child) }?;
                errdefer { unsafe { alloc.free(nc); } }
                const wc = std.fmt.allocPrint(alloc, "*.{s}", .{parent})?;
                return ClosestEncloserResult{
                    closest_encloser: ce,
                    next_closer: nc,
                    wildcard_at_ce: wc,
                };
            }
        }
        const next_child = unsafe { alloc.dupe(u8, parent) }?;
        unsafe { alloc.free(child); }
        child = next_child;
    }
}
