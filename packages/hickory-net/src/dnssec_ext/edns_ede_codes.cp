// Hickory-Net DNSSEC/EDNS Extension: EdnsEdeRegistry (ID 15, RFC 8914)
// Extended DNS Errors (EDE 0..29) diagnostic registry

const std = @import("std");

pub enum EdnsEdeRegistryOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded,
}

pub struct EdnsEdeRegistryPolicy {
    pub code_id: u16,
    pub min_sig_bytes: usize,
    pub max_iterations: u16,
    pub clock_skew_secs: u64,
    pub allow_opt_out: bool,
    pub require_strict_rfc: bool,
}

pub struct EdnsEdeRegistry {
    pub policy: EdnsEdeRegistryPolicy,
    pub checks_total: u64,
    pub checks_verified: u64,
    pub checks_bogus: u64,
    pub checks_insecure: u64,
    pub last_key_tag: u16,
    pub last_digest: [32]u8,

    pub static fn defaultPolicy(): EdnsEdeRegistryPolicy {
        return EdnsEdeRegistryPolicy {
            code_id: 15,
            min_sig_bytes: 4,
            max_iterations: 100,
            clock_skew_secs: 300,
            allow_opt_out: true,
            require_strict_rfc: true,
        };
    }

    pub static fn init(policy: EdnsEdeRegistryPolicy): EdnsEdeRegistry {
        return EdnsEdeRegistry {
            policy: policy,
            checks_total: 0,
            checks_verified: 0,
            checks_bogus: 0,
            checks_insecure: 0,
            last_key_tag: 0,
            last_digest: std.mem.zeroes([32]u8),
        };
    }

    pub fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): EdnsEdeRegistryOutcome {
        if (now_secs + _.policy.clock_skew_secs < inception) {
            return EdnsEdeRegistryOutcome.NotYetValid;
        }
        if (now_secs > expiration + _.policy.clock_skew_secs) {
            return EdnsEdeRegistryOutcome.ExpiredWindow;
        }
        return EdnsEdeRegistryOutcome.Verified;
    }

    pub fn verifyEnvelope(*_, key_tag: u16, key_bytes: []const u8, sig_bytes: []const u8, iterations: u16): EdnsEdeRegistryOutcome {
        _.checks_total += 1;
        _.last_key_tag = key_tag;
        if (iterations > _.policy.max_iterations) {
            _.checks_bogus += 1;
            return EdnsEdeRegistryOutcome.IterationCapExceeded;
        }
        if (key_bytes.len < 4) {
            _.checks_bogus += 1;
            return EdnsEdeRegistryOutcome.BogusKeyLength;
        }
        if (sig_bytes.len < _.policy.min_sig_bytes) {
            _.checks_bogus += 1;
            return EdnsEdeRegistryOutcome.BogusSignature;
        }
        let hasher = std.crypto.hash.sha2.Sha256.init(.{});
        hasher.update(key_bytes);
        hasher.update(sig_bytes);
        hasher.final(&_.last_digest);
        _.checks_verified += 1;
        return EdnsEdeRegistryOutcome.Verified;
    }

    pub fn recordInsecure(*_): EdnsEdeRegistryOutcome {
        _.checks_total += 1;
        _.checks_insecure += 1;
        return EdnsEdeRegistryOutcome.InsecureDelegation;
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
        return "EdnsEdeRegistry (RFC 8914): Extended DNS Errors (EDE 0..29) diagnostic registry";
    }
}
