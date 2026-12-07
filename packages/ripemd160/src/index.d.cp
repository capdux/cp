// Type definitions for CP

import { hexVal, eqIgnoreCase } from "cap:ascii";
import { encodeStandardSlice } from "cap:base64";
import { Ripemd160 as CoreRipemd160, RIPEMD160_DIGEST_LEN, RIPEMD160_BLOCK_LEN } from "ripemd";
export enum InputEncoding {
    utf8,
    hex,
    latin1
}

export enum DigestEncoding {
    raw,
    hex,
    base64
}

export fn parseInputEncoding(name: string): InputEncoding ! RipemdError;
export fn parseDigestEncoding(name: string): DigestEncoding ! RipemdError;
export class RIPEMD160 {
    inner: CoreRipemd160,
    finalized: bool,
    fn new(): RIPEMD160;
    fn reset(_: auto);
    fn clone(): RIPEMD160;
    fn bytesProcessed(): u64;
    fn isFinalized(): bool;
    fn update(_: auto, data: &[]u8): void ! RipemdError;
    fn updateStr(_: auto, s: string): void ! RipemdError;
    fn updateEncoded(_: auto, data: string, encoding: InputEncoding): void ! RipemdError;
    fn digest(_: auto, out: []u8): []u8 ! RipemdError;
    fn digestBytes(_: auto): [DIGEST_LEN]u8 ! RipemdError;
    fn digestHex(_: auto, out: []u8): []u8 ! RipemdError;
    fn digestBase64(_: auto, out: []u8): []u8 ! RipemdError;
    fn digestAlloc(_: auto, alloc: std.mem.Allocator, encoding: DigestEncoding): ![]u8;
}

export fn createHash(): RIPEMD160;
export fn ripemd160(data: &[]u8): [DIGEST_LEN]u8;
export fn ripemd160Hex(data: &[]u8, out: []u8): []u8 ! RipemdError;
export fn ripemd160Base64(data: &[]u8, out: []u8): []u8 ! RipemdError;
export fn verifyHex(data: &[]u8, expected_hex: string): bool;
