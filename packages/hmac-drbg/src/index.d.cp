// Type definitions for CP

import { HashAlg, StreamingHmac, MAX_DIGEST_LEN, digestLen, digestHex } from "cap:crypto";
export enum Encoding {
    raw,
    hex,
    utf8
}

export class Options {
    hash: HashAlg,
    predResist: bool,
    minEntropy: usize,
    entropy: &[]u8,
    entropyEnc: Encoding,
    nonce: (&[]u8)?,
    nonceEnc: Encoding,
    pers: (&[]u8)?,
    persEnc: Encoding,
}

export fn hmacStrength(alg: HashAlg): usize;
export fn hexNibble(c: u8): !u8;
export fn decodeInput(alloc: std.mem.Allocator, data: &[]u8, enc: Encoding): ![]u8;
export class HmacDRBG {
    hash: HashAlg,
    predResist: bool,
    outLen: usize,
    minEntropy: usize,
    reseedCount: u64,
    reseedInterval: u64,
    k_buf: [MAX_DIGEST_LEN]u8,
    v_buf: [MAX_DIGEST_LEN]u8,
    fn init(alloc: std.mem.Allocator, options: Options): !HmacDRBG;
    fn update(_: auto, seed: (&[]u8)?);
    fn reseed(_: auto, alloc: std.mem.Allocator, entropy: &[]u8, entropyEnc: Encoding, add: (&[]u8)?, addEnc: Encoding): !void;
    fn generate(_: auto, alloc: std.mem.Allocator, len: usize, add: (&[]u8)?, addEnc: Encoding): ![]u8;
    fn generateHex(_: auto, alloc: std.mem.Allocator, len: usize, add: (&[]u8)?, addEnc: Encoding): ![]u8;
}

