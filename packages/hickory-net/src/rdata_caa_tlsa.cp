// RFC 8659 CAA, RFC 6698 TLSA (DANE), and RFC 4255 SSHFP RDATA codecs.

const std = @import("std");
import { strEq } from "cap:ascii";
import { DnsNetErr } from "./error.cp";

/// RFC 8659 Certification Authority Authorization (CAA) RDATA.
pub struct RDataCAA {
    issuer_critical: bool = false,
    tag: []u8 = [],
    value: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, critical: bool, tag: []const u8, val: []const u8): RDataCAA! {
        const t = unsafe { alloc.dupe(u8, tag) }?;
        errdefer { unsafe { alloc.free(t); } }
        return RDataCAA{
            issuer_critical: critical,
            tag: t,
            value: unsafe { alloc.dupe(u8, val) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tag.len > 0) unsafe { alloc.free(_.tag); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
    }

    pub fn encode(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, if (_.issuer_critical) 0x80 else 0x00)?;
        out.append(alloc, @intCast(_.tag.len))?;
        out.appendSlice(alloc, _.tag)?;
        out.appendSlice(alloc, _.value)?;
        return out.toOwnedSlice(alloc);
    }

    pub static fn decode(alloc: std.mem.Allocator, rdata: []const u8): RDataCAA! {
        if (rdata.len < 2) return DnsNetErr.MessageTooShort;
        const critical = (rdata[0] & 0x80) != 0;
        const tag_len: usize = rdata[1];
        if (2 + tag_len > rdata.len) return DnsNetErr.MessageTooShort;
        return RDataCAA.init(alloc, critical, rdata[2 .. 2 + tag_len], rdata[2 + tag_len ..]);
    }
}

/// RFC 6698 TLSA (DANE) RDATA.
pub struct RDataTLSA {
    cert_usage: u8 = 3,    // 3 = DANE-EE
    selector: u8 = 1,      // 1 = SubjectPublicKeyInfo
    matching_type: u8 = 1, // 1 = SHA-256
    cert_data: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, usage: u8, selector: u8, matching: u8, data: []const u8): RDataTLSA! {
        return RDataTLSA{
            cert_usage: usage,
            selector: selector,
            matching_type: matching,
            cert_data: unsafe { alloc.dupe(u8, data) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.cert_data.len > 0) unsafe { alloc.free(_.cert_data); }
    }

    pub fn encode(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, _.cert_usage)?;
        out.append(alloc, _.selector)?;
        out.append(alloc, _.matching_type)?;
        out.appendSlice(alloc, _.cert_data)?;
        return out.toOwnedSlice(alloc);
    }

    pub static fn decode(alloc: std.mem.Allocator, rdata: []const u8): RDataTLSA! {
        if (rdata.len < 4) return DnsNetErr.MessageTooShort;
        return RDataTLSA.init(alloc, rdata[0], rdata[1], rdata[2], rdata[3..]);
    }

    pub fn matchesDigest(expected_digest: []const u8): bool {
        return std.mem.eql(u8, _.cert_data, expected_digest);
    }
}
