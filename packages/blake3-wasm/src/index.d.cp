// Type definitions for CP

import { Blake3, blake3, blake3Raw } from "cap:crypto";
import { Base64 } from "cap:encoding";
export enum DigestEncoding {
    Raw,
    Hex,
    Base64
}

export error Blake3Error { InvalidKeyLength, HasherDisposed }

export class DigestOptions {
    length: usize,
}

export fn load(): bool;
export fn isLoaded(): bool;
export class NodeHash {
    hasher: std.crypto.hash.Blake3,
    disposed: bool,
    fn update(_: auto, data: &[]u8): !&mut NodeHash;
    fn updateHex(_: auto, allocator: std.mem.Allocator, hex_str: &[]u8): !&mut NodeHash;
    fn digestInto(_: auto, out: []u8): !void;
    fn digest(_: auto, allocator: std.mem.Allocator, opts: DigestOptions): ![]u8;
    fn digestEncoded(_: auto, allocator: std.mem.Allocator, encoding: DigestEncoding, opts: DigestOptions): ![]u8;
    fn dispose(_: auto);
    fn isDisposed(): bool;
}

export fn createHash(): NodeHash;
export fn createKeyed(key: &[]u8): !NodeHash;
export fn createDeriveKey(context: &[]u8): NodeHash;
export fn hashInto(input: &[]u8, out: []u8);
export fn hash(allocator: std.mem.Allocator, input: &[]u8, opts: DigestOptions): ![]u8;
export fn hashHex(input: &[]u8): string;
export fn keyedHashInto(key: &[]u8, input: &[]u8, out: []u8): !void;
export fn keyedHash(allocator: std.mem.Allocator, key: &[]u8, input: &[]u8, opts: DigestOptions): ![]u8;
export fn keyedHashHex(key: &[]u8, input: &[]u8): string?;
export fn deriveKeyInto(context: &[]u8, material: &[]u8, out: []u8);
export fn deriveKey(allocator: std.mem.Allocator, context: &[]u8, material: &[]u8, opts: DigestOptions): ![]u8;
export fn encodeHexAlloc(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
