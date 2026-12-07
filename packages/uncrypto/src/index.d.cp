// Type definitions for CP

import { randomBytes, randomUUID as capRandomUUID, sha1Raw, sha256Raw, sha512Raw, hmacSha256Raw, hmacSha384Raw, hmacSha512Raw } from "cap:crypto";
import { eqIgnoreCase } from "cap:ascii";
export enum DigestAlgorithm {
    Sha1,
    Sha256,
    Sha512
}

export fn parseAlgorithm(name: &[]u8): !DigestAlgorithm;
export fn getRandomValues(out: []u8): []u8;
export fn randomUUID(): &[]u8;
export fn subtleDigest(allocator: std.mem.Allocator, algo_name: &[]u8, data: &[]u8): ![]u8;
export fn subtleSignHmac(allocator: std.mem.Allocator, hash_name: &[]u8, key: &[]u8, data: &[]u8): ![]u8;
export fn subtleVerifyHmac(allocator: std.mem.Allocator, hash_name: &[]u8, key: &[]u8, signature: &[]u8, data: &[]u8): !bool;
