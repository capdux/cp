// Type definitions for CP

import { Base64Variant, encodeAlloc as b64EncodeAlloc, decodeAlloc as b64DecodeAlloc } from "cap:base64";
import { Base58Alphabet, encodeBase58With, decodeBase58With } from "bs58";
import { hexLowerEncode, hexUpperEncode, hexDecode } from "data-encoding";
export error MultibaseError { UnknownBase, InvalidBaseString, OutOfMemory }

export class Decoded {
    base: Base,
    data: []u8,
    fn deinit(alloc: std.mem.Allocator);
}

export enum Base {
    Identity,
    Base2,
    Base8,
    Base10,
    Base16Lower,
    Base16Upper,
    Base32Lower,
    Base32Upper,
    Base32PadLower,
    Base32PadUpper,
    Base32HexLower,
    Base32HexUpper,
    Base32HexPadLower,
    Base32HexPadUpper,
    Base32Z,
    Base36Lower,
    Base36Upper,
    Base45,
    Base58Flickr,
    Base58Btc,
    Base64,
    Base64Pad,
    Base64Url,
    Base64UrlPad,
    Base256Emoji
}

export fn encode(alloc: std.mem.Allocator, base: Base, input: &[]u8): []u8 ! MultibaseError;
export fn decode(alloc: std.mem.Allocator, input: &[]u8): Decoded ! MultibaseError;
export fn encodeHexAlloc(alloc: std.mem.Allocator, input: &[]u8, upper: bool): []u8 ! MultibaseError;
export fn decodeHexAlloc(alloc: std.mem.Allocator, input: &[]u8): []u8 ! MultibaseError;
export fn encodeBs58Alloc(alloc: std.mem.Allocator, input: &[]u8, alpha: Base58Alphabet): []u8 ! MultibaseError;
export fn decodeBs58Alloc(alloc: std.mem.Allocator, input: &[]u8, alpha: Base58Alphabet): []u8 ! MultibaseError;
export fn encodeBits(alloc: std.mem.Allocator, input: &[]u8, alphabet: &[]u8, bits: u5, pad: bool): []u8 ! MultibaseError;
export fn buildLookup(alphabet: &[]u8, case_insensitive: bool): [256]u8;
export fn decodeBits(alloc: std.mem.Allocator, input: &[]u8, alphabet: &[]u8, bits: u5, require_pad: bool, case_insensitive: bool): []u8 ! MultibaseError;
export fn encodeBaseX(alloc: std.mem.Allocator, input: &[]u8, alphabet: &[]u8): []u8 ! MultibaseError;
export fn decodeBaseX(alloc: std.mem.Allocator, input: &[]u8, alphabet: &[]u8, case_insensitive: bool): []u8 ! MultibaseError;
export fn encodeBase45(alloc: std.mem.Allocator, input: &[]u8): []u8 ! MultibaseError;
export fn base45Val(ch: u8): u8;
export fn decodeBase45(alloc: std.mem.Allocator, input: &[]u8): []u8 ! MultibaseError;
export fn encodeBase256Emoji(alloc: std.mem.Allocator, input: &[]u8): []u8 ! MultibaseError;
export fn decodeBase256Emoji(alloc: std.mem.Allocator, input: &[]u8): []u8 ! MultibaseError;
