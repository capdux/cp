// Type definitions for CP

import { md5Raw, Hash, HashAlgorithm } from "cap:crypto";
export enum Encoding {
    Utf8,
    Binary
}

export class Md5Options {
    asBytes: bool,
    asString: bool,
    encoding: Encoding,
}

export enum Md5Error {
    InvalidHexLength,
    InvalidHexChar
}

export fn bytesToHex(digest: [16]u8): [32]u8;
export fn hexNibble(c: u8): u8?;
export fn hexToBytes(hex: &[]u8): ![16]u8;
export fn digestToWords(digest: [16]u8): [4]u32;
export fn md5Bytes(data: &[]u8): [16]u8;
export fn md5Hex(data: &[]u8): [32]u8;
export fn md5Words(data: &[]u8): [4]u32;
export fn md5(allocator: std.mem.Allocator, data: &[]u8): ![]u8;
export fn decodeBinaryLatin1(allocator: std.mem.Allocator, data: &[]u8): ![]u8;
export fn md5WithOptions(allocator: std.mem.Allocator, data: &[]u8, options: Md5Options): ![]u8;
export fn verify(data: &[]u8, expectedHex: &[]u8): bool;
export class Md5Hasher {
    inner: &mut Hash,
    fn init(): Md5Hasher;
    fn update(_: auto, chunk: &[]u8): &mut Md5Hasher;
    fn digestHex(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export fn md5Chunks(allocator: std.mem.Allocator, chunks: &[]&[]u8): ![]u8;
