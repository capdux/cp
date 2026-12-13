// Hickory-Net DNSSEC/EDNS Extension: Nsec3OptOutChecker (ID 50, RFC 5155)
// NSEC3 Opt-Out insecure delegation & iteration cap checker

const std = @import("std");

pub enum Nsec3OptOutCheckerOutcome {
    Verified,
    BogusSignature,
    BogusKeyLength,
    InsecureDelegation,
    ExpiredWindow,
    NotYetValid,
    UnsupportedParam,
    IterationCapExceeded,
}

pub struct Nsec3OptOutCheckerPolicy {
    pub code_id: u16,
    pub min_sig_bytes: usize,
    pub max_iterations: u16,
    pub clock_skew_secs: u64,
    pub allow_opt_out: bool,
    pub require_strict_rfc: bool,
}

pub struct Nsec3OptOutChecker {
    pub policy: Nsec3OptOutCheckerPolicy,
    pub checks_total: u64,
    pub checks_verified: u64,
    pub checks_bogus: u64,
    pub checks_insecure: u64,
    pub last_key_tag: u16,
    pub last_digest: [32]u8,

    pub static fn defaultPolicy(): Nsec3OptOutCheckerPolicy {
        return Nsec3OptOutCheckerPolicy {
            code_id: 50,
            min_sig_bytes: 20,
            max_iterations: 100,
            clock_skew_secs: 300,
            allow_opt_out: true,
            require_strict_rfc: true,
        };
    }

    pub static fn init(policy: Nsec3OptOutCheckerPolicy): Nsec3OptOutChecker {
        return Nsec3OptOutChecker {
            policy: policy,
            checks_total: 0,
            checks_verified: 0,
            checks_bogus: 0,
            checks_insecure: 0,
            last_key_tag: 0,
            last_digest: std.mem.zeroes([32]u8),
        };
    }

    pub fn checkValidityWindow(inception: u64, expiration: u64, now_secs: u64): Nsec3OptOutCheckerOutcome {
        if (now_secs + _.policy.clock_skew_secs < inception) {
            return Nsec3OptOutCheckerOutcome.NotYetValid;
        }
        if (now_secs > expiration + _.policy.clock_skew_secs) {
            return Nsec3OptOutCheckerOutcome.ExpiredWindow;
        }
        return Nsec3OptOutCheckerOutcome.Verified;
    }

    pub fn verifyEnvelope(*_, key_tag: u16, key_bytes: []const u8, sig_bytes: []const u8, iterations: u16): Nsec3OptOutCheckerOutcome {
        _.checks_total += 1;
        _.last_key_tag = key_tag;
        if (iterations > _.policy.max_iterations) {
            _.checks_bogus += 1;
            return Nsec3OptOutCheckerOutcome.IterationCapExceeded;
        }
        if (key_bytes.len < 4) {
            _.checks_bogus += 1;
            return Nsec3OptOutCheckerOutcome.BogusKeyLength;
        }
        if (sig_bytes.len < _.policy.min_sig_bytes) {
            _.checks_bogus += 1;
            return Nsec3OptOutCheckerOutcome.BogusSignature;
        }
        let hasher = std.crypto.hash.sha2.Sha256.init(.{});
        hasher.update(key_bytes);
        hasher.update(sig_bytes);
        hasher.final(&_.last_digest);
        _.checks_verified += 1;
        return Nsec3OptOutCheckerOutcome.Verified;
    }

    pub fn recordInsecure(*_): Nsec3OptOutCheckerOutcome {
        _.checks_total += 1;
        _.checks_insecure += 1;
        return Nsec3OptOutCheckerOutcome.InsecureDelegation;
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
        return "Nsec3OptOutChecker (RFC 5155): NSEC3 Opt-Out insecure delegation & iteration cap checker";
    }
}
