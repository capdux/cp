// DNSSEC validation telemetry counters and algorithm breakdown tracker.

const std = @import("std");
import { Proof } from "../error.cp";
import { DnssecAlgorithm } from "../dnssec_types.cp";

pub struct DnssecMetrics {
    secure_count: u64 = 0,
    insecure_count: u64 = 0,
    bogus_count: u64 = 0,
    indeterminate_count: u64 = 0,
    rsa_validations: u64 = 0,
    ecdsa_validations: u64 = 0,
    ed25519_validations: u64 = 0,
    nsec3_limit_rejections: u64 = 0,

    pub static fn init(): DnssecMetrics { return DnssecMetrics{}; }

    pub fn recordProof(*_, proof: Proof, alg: DnssecAlgorithm?) {
        switch (proof) {
            .Secure => { _.secure_count += 1; },
            .Insecure => { _.insecure_count += 1; },
            .Bogus => { _.bogus_count += 1; },
            .Indeterminate => { _.indeterminate_count += 1; },
        }
        if (a := alg) {
            switch (a) {
                .RsaSha1, .RsaSha1Nsec3Sha1, .RsaSha256, .RsaSha512 => { _.rsa_validations += 1; },
                .EcdsaP256Sha256, .EcdsaP384Sha384 => { _.ecdsa_validations += 1; },
                .Ed25519, .Ed448 => { _.ed25519_validations += 1; },
                else => {},
            }
        }
    }

    pub fn totalValidations(): u64 {
        return _.secure_count + _.insecure_count + _.bogus_count + _.indeterminate_count;
    }

    pub fn bogusRatio(): f64 {
        const tot = _.totalValidations();
        if (tot == 0) return 0.0;
        return @as(f64, @floatFromInt(_.bogus_count)) / @as(f64, @floatFromInt(tot));
    }
}
