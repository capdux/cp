// Type definitions for CP

import { Encoding } from "./hash.cp";
import { Sha0 } from "./sha0.cp";
import { Sha1 } from "./sha1.cp";
import { Sha224 } from "./sha224.cp";
import { Sha256 } from "./sha256.cp";
import { Sha384 } from "./sha384.cp";
import { Sha512 } from "./sha512.cp";
export enum ShaAlgorithm {
    sha,
    sha1,
    sha224,
    sha256,
    sha384,
    sha512
}

export union ShaHash {
    sha: Sha0,
    sha1: Sha1,
    sha224: Sha224,
    sha256: Sha256,
    sha384: Sha384,
    sha512: Sha512,
    fn init(algo: ShaAlgorithm): ShaHash;
    fn fromName(algo_name: &[]u8): !ShaHash;
    fn algorithm(): ShaAlgorithm;
    fn digestLength(): usize;
    fn blockSize(): usize;
    fn reset(_: auto);
    fn clone(): ShaHash;
    fn update(_: auto, data: &[]u8): &mut ShaHash;
    fn updateEncoded(_: auto, alloc: std.mem.Allocator, data: &[]u8, enc: Encoding): !&mut ShaHash;
    fn digest(_: auto, alloc: std.mem.Allocator, enc: Encoding): ![]u8;
    fn digestHex(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn digestBase64(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn verifyHex(_: auto, expected_hex: &[]u8): bool;
}

export fn sha(algorithm: &[]u8): !ShaHash;
export fn digestHex(alloc: std.mem.Allocator, algorithm: &[]u8, data: &[]u8): ![]u8;
export fn isSupported(algorithm: &[]u8): bool;
