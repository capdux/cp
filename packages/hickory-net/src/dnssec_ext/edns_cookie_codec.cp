// Hickory-Net DNSSEC/EDNS Extension: EdnsCookieCodec (ID 10, RFC 7873)
// EDNS0 Client (8B) & Server (8-32B) DNS Cookie codec

const std = @import("std");

pub enum EdnsCookieCodecOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded,
}

pub struct EdnsCookieCodecPolicy {
    pub code_id: u16,
    pub min_sig_bytes: usize,
    pub max_iterations: u16,
    pub clock_skew_secs: u64,
    pub allow_opt_out: bool,
    pub require_strict_rfc: bool,
}

pub struct EdnsCookieCodec {
    pub policy: EdnsCookieCodecPolicy,
    pub checks_total: u64,
    pub checks_verified: u64,
    pub checks_bogus: u64,
    pub checks_insecure: u64,
    pub last_key_tag: u16,
    pub last_digest: [32]u8,

    pub static fn defaultPolicy(): EdnsCookieCodecPolicy {
        return EdnsCookieCodecPolicy {
            code_id: 10,
            min_sig_bytes: 24,
            max_iterations: 100,
            clock_skew_secs: 300,
            allow_opt_out: true,
            require_strict_rfc: true,
        };
    }

    pub static fn init(policy: EdnsCookieCodecPolicy): EdnsCookieCodec {
        return EdnsCookieCodec {
            policy: policy,
            checks_total: 0,
            checks_verified: 0,
            checks_bogus: 0,
            checks_insecure: 0,
            last_key_tag: 0,
            last_digest: std.mem.zeroes([32]u8),
        };
    }

    pub fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): EdnsCookieCodecOutcome {
        if (now_secs + _.policy.clock_skew_secs < inception) {
            return EdnsCookieCodecOutcome.NotYetValid;
        }
        if (now_secs > expiration + _.policy.clock_skew_secs) {
            return EdnsCookieCodecOutcome.ExpiredWindow;
        }
        return EdnsCookieCodecOutcome.Verified;
    }

    pub fn verifyEnvelope(*_, key_tag: u16, key_bytes: []const u8, sig_bytes: []const u8, iterations: u16): EdnsCookieCodecOutcome {
        _.checks_total += 1;
        _.last_key_tag = key_tag;
        if (iterations > _.policy.max_iterations) {
            _.checks_bogus += 1;
            return EdnsCookieCodecOutcome.IterationCapExceeded;
        }
        if (key_bytes.len < 4) {
            _.checks_bogus += 1;
            return EdnsCookieCodecOutcome.BogusKeyLength;
        }
        if (sig_bytes.len < _.policy.min_sig_bytes) {
            _.checks_bogus += 1;
            return EdnsCookieCodecOutcome.BogusSignature;
        }
        let hasher = std.crypto.hash.sha2.Sha256.init(.{});
        hasher.update(key_bytes);
        hasher.update(sig_bytes);
        hasher.final(&_.last_digest);
        _.checks_verified += 1;
        return EdnsCookieCodecOutcome.Verified;
    }

    pub fn recordInsecure(*_): EdnsCookieCodecOutcome {
        _.checks_total += 1;
        _.checks_insecure += 1;
        return EdnsCookieCodecOutcome.InsecureDelegation;
    }

    pub fn passRatePercent(): u32 {
        if (_.checks_total == 0) return 100;
        return @intCast((_.checks_verified * 100) / _.checks_total);
    }

    pub fn digestPrefixHex(alloc: std.mem.Allocator): string! {
        return std.fmt.allocPrint(
            alloc,
            "{x:0>2}{x:0>2}{x:0>2}{x:0>2}",
            .{ _.last_digest[0], _.last_digest[1], _.last_digest[2], _.last_digest[3] }
        );
    }

    pub fn describe(): string {
        return "EdnsCookieCodec (RFC 7873): EDNS0 Client (8B) & Server (8-32B) DNS Cookie codec";
    }
}
