// Streaming SHA-1 and SHA-256 hashers producing Git `ObjectId` digests.
// 1:1 port of `gix-hash/src/hasher.rs`.

const std = @import("std");
import { Kind, SIZE_OF_SHA1_DIGEST, SIZE_OF_SHA256_DIGEST } from "./kind.cp";
import { ObjectId } from "./objectId.cp";

/// Streaming hash implementation supporting SHA-1 and SHA-256.
/// Mirrors `gix_hash::Hasher`.
pub struct Hasher {
    pub kind_val: Kind = Kind.Sha1;
    pub sha1: std.crypto.hash.Sha1;
    pub sha256: std.crypto.hash.sha2.Sha256;

    /// Creates a new SHA-1 `Hasher`.
    pub static fn newSha1(): Hasher {
        return Hasher {
            kind_val: Kind.Sha1,
            sha1: std.crypto.hash.Sha1.init(.{}),
            sha256: std.crypto.hash.sha2.Sha256.init(.{}),
        };
    }

    /// Creates a new SHA-256 `Hasher`.
    pub static fn newSha256(): Hasher {
        return Hasher {
            kind_val: Kind.Sha256,
            sha1: std.crypto.hash.Sha1.init(.{}),
            sha256: std.crypto.hash.sha2.Sha256.init(.{}),
        };
    }

    /// Returns the `Kind` of hash this `Hasher` computes.
    pub fn kind(): Kind {
        return _.kind_val;
    }

    /// Feeds `data` into the running hash digest.
    /// Mirrors `Hasher::update`.
    pub fn update(*_, data: []const u8) {
        switch (_.kind_val) {
            Kind.Sha1 => _.sha1.update(data),
            Kind.Sha256 => _.sha256.update(data),
        }
    }

    /// Finalizes the hash and returns the resulting `ObjectId`.
    /// Mirrors `Hasher::try_finalize`.
    pub fn tryFinalize(*_): ObjectId {
        switch (_.kind_val) {
            Kind.Sha1 => {
                let digest: [20]u8 = [0; 20];
                _.sha1.final(&digest);
                return ObjectId.newSha1(digest);
            },
            Kind.Sha256 => {
                let digest: [32]u8 = [0; 32];
                _.sha256.final(&digest);
                return ObjectId.newSha256(digest);
            },
        }
    }

    /// Alias for `tryFinalize`.
    pub fn finalize(*_): ObjectId {
        return _.tryFinalize();
    }
}

/// Produce a `Hasher` suitable for the given `kind` of hash.
/// Mirrors `gix_hash::hasher(kind)`.
pub fn hasher(kind_val: Kind): Hasher {
    return switch (kind_val) {
        Kind.Sha1 => Hasher.newSha1(),
        Kind.Sha256 => Hasher.newSha256(),
    };
}
