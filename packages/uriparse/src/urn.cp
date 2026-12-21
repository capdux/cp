// RFC 8141 Uniform Resource Name (URN) strict parser, normalizer, and equivalence checker.
// Syntax: `urn:<NID>:<NSS>[?+<r-component>][?=<q-component>][#<f-component>]`.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    isPcharUnencoded,
    percentEncodedEquality,
    normalizePercentEncoded,
    validatePercentEncodedSlice,
} from "./utility.cp";

pub error UrnError {
    NotUrnScheme,
    MissingNid,
    InvalidNid,
    MissingNss,
    InvalidNss,
    InvalidRComponent,
    InvalidQComponent,
    InvalidFComponent,
    OutOfMemory,
}

fn isAlphaNum(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9');
}

/// Validates RFC 8141 Section 2 Namespace Identifier (NID):
/// `alphanum 0*30(ldh) alphanum` (length 2..=32).
pub fn validateNid(nid: []const u8): bool {
    if (nid.len < 2 || nid.len > 32) return false;
    if (!isAlphaNum(nid[0]) || !isAlphaNum(nid[nid.len - 1])) return false;
    for (i of 1..nid.len - 1) {
        const b = nid[i];
        if (!isAlphaNum(b) && b != '-') return false;
    }
    return true;
}

/// RFC 8141 Uniform Resource Name (`urn:<NID>:<NSS>` + optional r/q/f components).
pub struct Urn {
    pub alloc: std.mem.Allocator,
    pub nid: []u8,
    pub nss: []u8,
    pub r_component: ([]u8)?,
    pub q_component: ([]u8)?,
    pub f_component: ([]u8)?,

    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !Urn {
        if (input.len < 6 || !std.ascii.eqlIgnoreCase(input[0..4], "urn:")) {
            return UrnError.NotUrnScheme;
        }
        let rest = input[4..];

        // Extract optional #f-component
        let f_opt: ([]u8)? = null;
        errdefer if (f_opt != null) unsafe { alloc.free(f_opt.?); }
        if (hash := std.mem.indexOfScalar(u8, rest, '#')) {
            const f_slice = rest[hash + 1 ..];
            let norm = true;
            if (!validatePercentEncodedSlice(f_slice, true, true, true, true, true, &norm)) {
                return UrnError.InvalidFComponent;
            }
            f_opt = try unsafe { alloc.dupe(u8, f_slice) };
            rest = rest[0..hash];
        }

        // Extract optional ?=q-component
        let q_opt: ([]u8)? = null;
        errdefer if (q_opt != null) unsafe { alloc.free(q_opt.?); }
        if (q_idx := std.mem.indexOf(u8, rest, "?=")) {
            const q_slice = rest[q_idx + 2 ..];
            if (q_slice.len == 0) return UrnError.InvalidQComponent;
            let norm = true;
            if (!validatePercentEncodedSlice(q_slice, true, true, true, true, true, &norm)) {
                return UrnError.InvalidQComponent;
            }
            q_opt = try unsafe { alloc.dupe(u8, q_slice) };
            rest = rest[0..q_idx];
        }

        // Extract optional ?+r-component
        let r_opt: ([]u8)? = null;
        errdefer if (r_opt != null) unsafe { alloc.free(r_opt.?); }
        if (r_idx := std.mem.indexOf(u8, rest, "?+")) {
            const r_slice = rest[r_idx + 2 ..];
            if (r_slice.len == 0) return UrnError.InvalidRComponent;
            let norm = true;
            if (!validatePercentEncodedSlice(r_slice, true, true, true, true, true, &norm)) {
                return UrnError.InvalidRComponent;
            }
            r_opt = try unsafe { alloc.dupe(u8, r_slice) };
            rest = rest[0..r_idx];
        }

        // Split NID:NSS
        const colon = std.mem.indexOfScalar(u8, rest, ':') orelse return UrnError.MissingNid;
        const nid_slice = rest[0..colon];
        const nss_slice = rest[colon + 1 ..];
        if (!validateNid(nid_slice)) return UrnError.InvalidNid;
        if (nss_slice.len == 0) return UrnError.MissingNss;
        if (nss_slice[0] == '/') return UrnError.InvalidNss;
        let norm_nss = true;
        if (!validatePercentEncodedSlice(nss_slice, true, true, true, true, false, &norm_nss)) {
            return UrnError.InvalidNss;
        }

        const nid_owned = try unsafe { alloc.dupe(u8, nid_slice) };
        errdefer { unsafe { alloc.free(nid_owned); } }
        const nss_owned = try unsafe { alloc.dupe(u8, nss_slice) };
        errdefer { unsafe { alloc.free(nss_owned); } }

        return Urn {
            alloc: alloc,
            nid: nid_owned,
            nss: nss_owned,
            r_component: r_opt,
            q_component: q_opt,
            f_component: f_opt,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.nid); }
        unsafe { _.alloc.free(_.nss); }
        if (r := _.r_component) unsafe { _.alloc.free(r); }
        if (q := _.q_component) unsafe { _.alloc.free(q); }
        if (f := _.f_component) unsafe { _.alloc.free(f); }
    }

    /// RFC 8141 Section 3 URN-equivalence: compares lowercased NID and percent-normalized NSS,
    /// ignoring r-, q-, and f-components.
    pub fn urnEquivalent(other: *const Urn): bool {
        if (!std.ascii.eqlIgnoreCase(_.nid, other.nid)) return false;
        return percentEncodedEquality(_.nss, other.nss, true);
    }

    /// Normalizes NID to lowercase and NSS percent-encoding hex digits to uppercase.
    pub fn normalize(*_): !void {
        for (i of 0.._.nid.len) {
            _.nid[i] = std.ascii.toLower(_.nid[i]);
        }
        const norm_nss = try normalizePercentEncoded(_.alloc, _.nss, true);
        unsafe { _.alloc.free(_.nss); }
        _.nss = norm_nss;
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("urn:");
        try out.appendSlice(_.nid);
        try out.appendByte(':');
        try out.appendSlice(_.nss);
        if (r := _.r_component) {
            try out.appendSlice("?+");
            try out.appendSlice(r);
        }
        if (q := _.q_component) {
            try out.appendSlice("?=");
            try out.appendSlice(q);
        }
        if (f := _.f_component) {
            try out.appendByte('#');
            try out.appendSlice(f);
        }
        return try out.toOwnedSlice();
    }
}
