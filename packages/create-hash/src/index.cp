// Source: npm/create-hash@1.2.0 (https://github.com/crypto-browserify/createHash, MIT) | Upstream LOC: 36 -> CP LOC: 41 (113.9%)
const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { Hash as CapHash, HashAlgorithm, md5Raw as capMd5Raw } from "cap:crypto";
import { RIPEMD160, DigestEncoding } from "ripemd160";
import { ShaHash } from "sha.js";

pub union(enum) Hash {
    md5: *CapHash,
    rmd160: RIPEMD160,
    sha: ShaHash,

    pub fn update(*_, data: []const u8): *Hash {
        switch (_.*) {
            .md5 => |h| { * = h.update(data); },
            .rmd160 => |*h| { h.update(data) catch unreachable; },
            .sha => |*h| { * = h.update(data); },
        }
        return _;
    }

    pub fn digestHex(*_, alloc: std.mem.Allocator): ([]u8)! {
        switch (_.*) {
            .md5 => |h| return unsafe { alloc.dupe(u8, h.digest()) },
            .rmd160 => |*h| return h.digestAlloc(alloc, DigestEncoding.hex),
            .sha => |*h| return h.digestHex(alloc),
        }
    }
}

pub fn createHash(alg: []const u8): Hash! {
    if (eqIgnoreCase(alg, "md5")) return Hash { .md5 = CapHash.init(HashAlgorithm.Md5) };
    if (eqIgnoreCase(alg, "rmd160") || eqIgnoreCase(alg, "ripemd160")) return Hash { .rmd160 = RIPEMD160.new() };
    return Hash { .sha = try ShaHash.fromName(alg) };
}

pub fn md5(data: []const u8): [16]u8 {
    let out: [16]u8 = undefined;
    capMd5Raw(&out, data);
    return out;
}
