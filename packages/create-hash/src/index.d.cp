// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
import { Hash as CapHash, HashAlgorithm, md5Raw as capMd5Raw } from "cap:crypto";
import { RIPEMD160, DigestEncoding } from "ripemd160";
import { ShaHash } from "sha.js";
export union Hash {
    md5: &mut CapHash,
    rmd160: RIPEMD160,
    sha: ShaHash,
    fn update(_: auto, data: &[]u8): &mut Hash;
    fn digestHex(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export fn createHash(alg: &[]u8): !Hash;
export fn md5(data: &[]u8): [16]u8;
