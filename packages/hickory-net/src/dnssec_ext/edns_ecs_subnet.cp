// Hickory-Net DNSSEC/EDNS Extension: EdnsEcsSubnetCodec (ID 8, RFC 7871)
// EDNS0 Client Subnet (ECS) IPv4/IPv6 prefix masking codec

const std = @import("std");

pub enum EdnsEcsSubnetCodecOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded,
}

pub struct EdnsEcsSubnetCodecPolicy {
    pub code_id: u16,
    pub min_sig_bytes: usize,
    pub max_iterations: u16,
    pub clock_skew_secs: u64,
    pub allow_opt_out: bool,
    pub require_strict_rfc: bool,
}

pub struct EdnsEcsSubnetCodec {
    pub policy: EdnsEcsSubnetCodecPolicy,
    pub checks_total: u64,
    pub checks_verified: u64,
    pub checks_bogus: u64,
    pub checks_insecure: u64,
    pub last_key_tag: u16,
    pub last_digest: [32]u8,

    pub static fn defaultPolicy(): EdnsEcsSubnetCodecPolicy {
        return EdnsEcsSubnetCodecPolicy {
            code_id: 8,
            min_sig_bytes: 16,
            max_iterations: 100,
            clock_skew_secs: 300,
            allow_opt_out: true,
            require_strict_rfc: true,
        };
    }

    pub static fn init(policy: EdnsEcsSubnetCodecPolicy): EdnsEcsSubnetCodec {
        return EdnsEcsSubnetCodec {
            policy: policy,
            checks_total: 0,
            checks_verified: 0,
            checks_bogus: 0,
            checks_insecure: 0,
            last_key_tag: 0,
            last_digest: std.mem.zeroes([32]u8),
        };
    }

    pub fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): EdnsEcsSubnetCodecOutcome {
        if (now_secs + _.policy.clock_skew_secs < inception) {
            return EdnsEcsSubnetCodecOutcome.NotYetValid;
        }
        if (now_secs > expiration + _.policy.clock_skew_secs) {
            return EdnsEcsSubnetCodecOutcome.ExpiredWindow;
        }
        return EdnsEcsSubnetCodecOutcome.Verified;
    }

    pub fn verifyEnvelope(*_, key_tag: u16, key_bytes: []const u8, sig_bytes: []const u8, iterations: u16): EdnsEcsSubnetCodecOutcome {
        _.checks_total += 1;
        _.last_key_tag = key_tag;
        if (iterations > _.policy.max_iterations) {
            _.checks_bogus += 1;
            return EdnsEcsSubnetCodecOutcome.IterationCapExceeded;
        }
        if (key_bytes.len < 4) {
            _.checks_bogus += 1;
            return EdnsEcsSubnetCodecOutcome.BogusKeyLength;
        }
        if (sig_bytes.len < _.policy.min_sig_bytes) {
            _.checks_bogus += 1;
            return EdnsEcsSubnetCodecOutcome.BogusSignature;
        }
        let hasher = std.crypto.hash.sha2.Sha256.init(.{});
        hasher.update(key_bytes);
        hasher.update(sig_bytes);
        hasher.final(&_.last_digest);
        _.checks_verified += 1;
        return EdnsEcsSubnetCodecOutcome.Verified;
    }

    pub fn recordInsecure(*_): EdnsEcsSubnetCodecOutcome {
        _.checks_total += 1;
        _.checks_insecure += 1;
        return EdnsEcsSubnetCodecOutcome.InsecureDelegation;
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
        return "EdnsEcsSubnetCodec (RFC 7871): EDNS0 Client Subnet (ECS) IPv4/IPv6 prefix masking codec";
    }
}
