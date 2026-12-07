// Source: npm/sha.js@2.4.12 (https://github.com/crypto-browserify/sha.js, (MIT AND BSD-3-Clause)) | Upstream LOC: 1045 -> CP LOC: 983 (94.1%)
const std = @import("std");

export { Encoding, decodeInput, formatDigest, formatDigestHexInto, verifyDigestHex } from "./hash.cp";
export { Sha0, sha0Raw, sha0Hex } from "./sha0.cp";
export { Sha1, sha1Raw, sha1Hex, hmacSha1Raw } from "./sha1.cp";
export { Sha224, sha224Raw, sha224Hex, hmacSha224Raw } from "./sha224.cp";
export { Sha256, sha256Raw, sha256Hex, hmacSha256Raw, hmacSha256Hex } from "./sha256.cp";
export { Sha384, sha384Raw, sha384Hex, hmacSha384Raw, hmacSha384Hex } from "./sha384.cp";
export { Sha512, sha512Raw, sha512Hex, hmacSha512Raw, hmacSha512Hex } from "./sha512.cp";

import { Encoding } from "./hash.cp";
import { Sha0 } from "./sha0.cp";
import { Sha1 } from "./sha1.cp";
import { Sha224 } from "./sha224.cp";
import { Sha256 } from "./sha256.cp";
import { Sha384 } from "./sha384.cp";
import { Sha512 } from "./sha512.cp";

pub enum ShaAlgorithm {
    sha,
    sha1,
    sha224,
    sha256,
    sha384,
    sha512,

    pub static fn parse(s: []const u8): ShaAlgorithm? {
        if (std.ascii.eqlIgnoreCase(s, "sha") || std.ascii.eqlIgnoreCase(s, "sha0") || std.ascii.eqlIgnoreCase(s, "sha-0")) return .sha;
        if (std.ascii.eqlIgnoreCase(s, "sha1") || std.ascii.eqlIgnoreCase(s, "sha-1")) return .sha1;
        if (std.ascii.eqlIgnoreCase(s, "sha224") || std.ascii.eqlIgnoreCase(s, "sha-224")) return .sha224;
        if (std.ascii.eqlIgnoreCase(s, "sha256") || std.ascii.eqlIgnoreCase(s, "sha-256")) return .sha256;
        if (std.ascii.eqlIgnoreCase(s, "sha384") || std.ascii.eqlIgnoreCase(s, "sha-384")) return .sha384;
        if (std.ascii.eqlIgnoreCase(s, "sha512") || std.ascii.eqlIgnoreCase(s, "sha-512")) return .sha512;
        return null;
    }

    pub fn name(): []const u8 {
        switch (_) {
            .sha => return "sha",
            .sha1 => return "sha1",
            .sha224 => return "sha224",
            .sha256 => return "sha256",
            .sha384 => return "sha384",
            .sha512 => return "sha512",
        }
    }

    pub fn digestLength(): usize {
        switch (_) {
            .sha => return Sha0.DIGEST_LENGTH,
            .sha1 => return Sha1.DIGEST_LENGTH,
            .sha224 => return Sha224.DIGEST_LENGTH,
            .sha256 => return Sha256.DIGEST_LENGTH,
            .sha384 => return Sha384.DIGEST_LENGTH,
            .sha512 => return Sha512.DIGEST_LENGTH,
        }
    }

    pub fn blockSize(): usize {
        switch (_) {
            .sha, .sha1, .sha224, .sha256 => return 64,
            .sha384, .sha512 => return 128,
        }
    }
}

pub union(enum) ShaHash {
    sha: Sha0,
    sha1: Sha1,
    sha224: Sha224,
    sha256: Sha256,
    sha384: Sha384,
    sha512: Sha512,

    pub static fn init(algo: ShaAlgorithm): ShaHash {
        switch (algo) {
            .sha => return ShaHash { .sha = Sha0.init() },
            .sha1 => return ShaHash { .sha1 = Sha1.init() },
            .sha224 => return ShaHash { .sha224 = Sha224.init() },
            .sha256 => return ShaHash { .sha256 = Sha256.init() },
            .sha384 => return ShaHash { .sha384 = Sha384.init() },
            .sha512 => return ShaHash { .sha512 = Sha512.init() },
        }
    }

    pub static fn fromName(algo_name: []const u8): ShaHash! {
        const algo = ShaAlgorithm.parse(algo_name) orelse return error.UnsupportedAlgorithm;
        return ShaHash.init(algo);
    }

    pub fn algorithm(): ShaAlgorithm {
        switch (_) {
            .sha => return .sha,
            .sha1 => return .sha1,
            .sha224 => return .sha224,
            .sha256 => return .sha256,
            .sha384 => return .sha384,
            .sha512 => return .sha512,
        }
    }

    pub fn digestLength(): usize {
        return _.algorithm().digestLength();
    }

    pub fn blockSize(): usize {
        return _.algorithm().blockSize();
    }

    pub fn reset(*_) {
        switch (_.*) {
            .sha => |*h| h.reset(),
            .sha1 => |*h| h.reset(),
            .sha224 => |*h| h.reset(),
            .sha256 => |*h| h.reset(),
            .sha384 => |*h| h.reset(),
            .sha512 => |*h| h.reset(),
        }
    }

    pub fn clone(): ShaHash {
        return _.*;
    }

    pub fn update(*_, data: []const u8): *ShaHash {
        switch (_.*) {
            .sha => |*h| { * = h.update(data); },
            .sha1 => |*h| { * = h.update(data); },
            .sha224 => |*h| { * = h.update(data); },
            .sha256 => |*h| { * = h.update(data); },
            .sha384 => |*h| { * = h.update(data); },
            .sha512 => |*h| { * = h.update(data); },
        }
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, data: []const u8, enc: Encoding): (*ShaHash)! {
        switch (_.*) {
            .sha => |*h| { * = try h.updateEncoded(alloc, data, enc); },
            .sha1 => |*h| { * = try h.updateEncoded(alloc, data, enc); },
            .sha224 => |*h| { * = try h.updateEncoded(alloc, data, enc); },
            .sha256 => |*h| { * = try h.updateEncoded(alloc, data, enc); },
            .sha384 => |*h| { * = try h.updateEncoded(alloc, data, enc); },
            .sha512 => |*h| { * = try h.updateEncoded(alloc, data, enc); },
        }
        return _;
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: Encoding): ([]u8)! {
        switch (_.*) {
            .sha => |*h| return h.digest(alloc, enc),
            .sha1 => |*h| return h.digest(alloc, enc),
            .sha224 => |*h| return h.digest(alloc, enc),
            .sha256 => |*h| return h.digest(alloc, enc),
            .sha384 => |*h| return h.digest(alloc, enc),
            .sha512 => |*h| return h.digest(alloc, enc),
        }
    }

    pub fn digestHex(*_, alloc: std.mem.Allocator): ([]u8)! {
        return _.digest(alloc, .hex);
    }

    pub fn digestBase64(*_, alloc: std.mem.Allocator): ([]u8)! {
        return _.digest(alloc, .base64);
    }

    pub fn verifyHex(*_, expected_hex: []const u8): bool {
        switch (_.*) {
            .sha => |*h| return h.verifyHex(expected_hex),
            .sha1 => |*h| return h.verifyHex(expected_hex),
            .sha224 => |*h| return h.verifyHex(expected_hex),
            .sha256 => |*h| return h.verifyHex(expected_hex),
            .sha384 => |*h| return h.verifyHex(expected_hex),
            .sha512 => |*h| return h.verifyHex(expected_hex),
        }
    }
}

pub fn sha(algorithm: []const u8): ShaHash! {
    return ShaHash.fromName(algorithm);
}

pub fn digestHex(alloc: std.mem.Allocator, algorithm: []const u8, data: []const u8): ([]u8)! {
    let h = try sha(algorithm);
    * = h.update(data);
    return h.digestHex(alloc);
}

pub fn isSupported(algorithm: []const u8): bool {
    return ShaAlgorithm.parse(algorithm) != null;
}
