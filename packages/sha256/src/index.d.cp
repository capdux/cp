// Type definitions for CP

import { sha256 as cryptoSha256, sha256Raw as cryptoSha256Raw, Hash, HashAlgorithm, bytesToHex } from "cap:crypto";
import { exists as fsExists, isDirectory as fsIsDirectory, readFileSync as fsReadFileSync } from "cap:fs";
export class HexDigest {
    buf: [64]u8,
    fn fromRaw(raw: [32]u8): HexDigest;
    fn asSlice(): &[]u8;
    fn eql(other: HexDigest): bool;
    fn eqlSlice(expected: &[]u8): bool;
    fn toOwned(alloc: std.mem.Allocator): ![]u8;
}

export class Sha256Calculator {
    hasher: &mut Hash,
    finalized: bool,
    fn init(): Sha256Calculator;
    fn updateInner(_: auto, data: &[]u8);
    fn update(_: auto, data: &[]u8);
    fn finishInner(_: auto): [32]u8;
    fn finishHex(_: auto): HexDigest;
    fn finishString(_: auto): string;
}

export class SliceInput {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): SliceInput;
    fn readInner(_: auto, buf: []u8): !usize;
    fn reset(_: auto);
    fn remaining(): usize;
}

export fn encodeHexString(raw: [32]u8): string;
export fn internalDigest(data: &[]u8): string;
export fn digest(input: &[]u8): string;
export fn digestRaw(input: &[]u8): [32]u8;
export fn digestStack(input: &[]u8): HexDigest;
export fn digestBytes(input: &[]u8): string;
export fn digestChar(codepoint: u21): !string;
export fn digestByte(b: u8): string;
export fn digestAlloc(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn calc(input: &mut SliceInput, selector: &mut Sha256Calculator): !string;
export fn asyncCalc(input: &mut SliceInput, selector: &mut Sha256Calculator): !string;
export fn tryDigest(path: string): !string;
export fn tryDigestInto(path: string, out_hex: &mut [64]u8): !void;
export fn tryDigestRaw(path: string): ![32]u8;
export fn digestFile(path: string): !string;
export fn tryAsyncDigest(path: string): !string;
export fn tryAsyncOpensslDigest(path: string): !string;
export fn verifyDigest(input: &[]u8, expected_hex: &[]u8): bool;
export fn tryVerifyFile(path: string, expected_hex: &[]u8): !bool;
export fn formatRawHex(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
