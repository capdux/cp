// RFC 8945 TSIG (Transaction Signature) HMAC-SHA256 signer and verifier for DNS messages.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { DnsNetErr } from "./error.cp";
import { encodeDnsName, writeU16Be } from "./wire_dns.cp";

pub const TSIG_ALG_HMAC_SHA256: []const u8 = "hmac-sha256.";
pub const DEFAULT_TSIG_FUDGE_SECS: u16 = 300;

/// RFC 8945 TSIG key and HMAC-SHA256 signer/verifier.
pub struct TsigSigner {
    key_name: []u8 = [],
    algorithm_name: []u8 = [],
    secret_key: []u8 = [],
    fudge_secs: u16 = DEFAULT_TSIG_FUDGE_SECS,

    pub static fn initHmacSha256(alloc: std.mem.Allocator, key_name: []const u8, secret: []const u8): TsigSigner! {
        const kn = unsafe { alloc.dupe(u8, key_name) }?;
        errdefer { unsafe { alloc.free(kn); } }
        const alg = unsafe { alloc.dupe(u8, TSIG_ALG_HMAC_SHA256) }?;
        errdefer { unsafe { alloc.free(alg); } }
        return TsigSigner{
            key_name: kn,
            algorithm_name: alg,
            secret_key: unsafe { alloc.dupe(u8, secret) }?,
            fudge_secs: DEFAULT_TSIG_FUDGE_SECS,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key_name.len > 0) unsafe { alloc.free(_.key_name); }
        if (_.algorithm_name.len > 0) unsafe { alloc.free(_.algorithm_name); }
        if (_.secret_key.len > 0) unsafe { alloc.free(_.secret_key); }
    }

    /// Compute the 32-byte HMAC-SHA256 TSIG MAC over `message_wire` and TSIG variables
    /// at timestamp `time_signed_secs`.
    pub fn computeMac(alloc: std.mem.Allocator, message_wire: []const u8, time_signed_secs: u64): [32]u8! {
        let tsig_vars: std.ArrayList(u8) = std.ArrayList(u8).empty;
        defer tsig_vars.deinit(alloc);

        encodeDnsName(&tsig_vars, alloc, _.key_name)?;
        writeU16Be(&tsig_vars, alloc, 255)?; // CLASS = ANY
        const zero_ttl: [4]u8 = [0, 0, 0, 0];
        tsig_vars.appendSlice(alloc, &zero_ttl)?; // TTL = 0
        encodeDnsName(&tsig_vars, alloc, _.algorithm_name)?;

        // 48-bit big-endian Time Signed
        tsig_vars.append(alloc, @truncate((time_signed_secs >> 40) & 0xff))?;
        tsig_vars.append(alloc, @truncate((time_signed_secs >> 32) & 0xff))?;
        tsig_vars.append(alloc, @truncate((time_signed_secs >> 24) & 0xff))?;
        tsig_vars.append(alloc, @truncate((time_signed_secs >> 16) & 0xff))?;
        tsig_vars.append(alloc, @truncate((time_signed_secs >> 8) & 0xff))?;
        tsig_vars.append(alloc, @truncate(time_signed_secs & 0xff))?;
        writeU16Be(&tsig_vars, alloc, _.fudge_secs)?;
        writeU16Be(&tsig_vars, alloc, 0)?; // Error = 0
        writeU16Be(&tsig_vars, alloc, 0)?; // Other Len = 0

        let mac: [32]u8 = std.mem.zeroes([32]u8);
        let h = std.crypto.auth.hmac.sha2.HmacSha256.init(_.secret_key);
        h.update(message_wire);
        h.update(tsig_vars.items);
        h.final(&mac);
        return mac;
    }

    /// Verify a TSIG MAC and check that `|now_secs - time_signed_secs| <= fudge_secs`.
    pub fn verifyMac(alloc: std.mem.Allocator, message_wire: []const u8, time_signed_secs: u64, now_secs: u64, mac: []const u8): bool! {
        if (mac.len != 32) return false;
        const delta = if (now_secs >= time_signed_secs) now_secs - time_signed_secs else time_signed_secs - now_secs;
        if (delta > @as(u64, _.fudge_secs)) return false;
        const expected = _.computeMac(alloc, message_wire, time_signed_secs)?;
        return std.mem.eql(u8, &expected, mac);
    }
}
