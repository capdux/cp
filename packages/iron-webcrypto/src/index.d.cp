// Type definitions for CP

import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";
import { hmacSha256Raw, fillRandom, aeadSecureZero } from "cap:crypto";
export error IronError { EmptyPassword, PasswordTooShort, KeyTooSmall, MissingSalt, InvalidPasswordId, InvalidSealFormat, WrongMacPrefix, InvalidExpiration, ExpiredSeal, BadHmac, InvalidIvLength, InvalidCiphertext, InvalidPadding, PasswordNotFound, OutOfMemory }

export enum AlgorithmKind {
    Aes256Cbc,
    Aes128Ctr,
    Sha256
}

export class KeyOptions {
    algorithm: AlgorithmKind,
    salt_bits: usize,
    iterations: u32,
    min_password_length: usize,
    salt: (&[]u8)?,
    iv: (&[]u8)?,
}

export class SealOptions {
    encryption: KeyOptions,
    integrity: KeyOptions,
    ttl: i64,
    timestamp_skew_sec: i64,
    localtime_offset_msec: i64,
    fn defaults(): SealOptions;
}

export class PasswordSpec {
    id: &[]u8,
    encryption: &[]u8,
    integrity: &[]u8,
    is_raw_key: bool,
    fn fromSecret(secret: &[]u8): PasswordSpec;
    fn withId(id: &[]u8, secret: &[]u8): PasswordSpec;
}

export class GeneratedKey {
    key: [32]u8,
    key_len: usize,
    iv: [16]u8,
    has_iv: bool,
    salt: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EncryptResult {
    encrypted: []u8,
    key: GeneratedKey,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HmacResult {
    digest: []u8,
    salt: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn randomBits(alloc: std.mem.Allocator, bits: usize): ![]u8;
export fn bytesToHexAlloc(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn generateKey(alloc: std.mem.Allocator, password: &[]u8, is_raw: bool, opts: KeyOptions): !GeneratedKey;
export fn aes256CbcEncrypt(alloc: std.mem.Allocator, key: [32]u8, iv: [16]u8, data: &[]u8): ![]u8;
export fn aes256CbcDecrypt(alloc: std.mem.Allocator, key: [32]u8, iv: [16]u8, data: &[]u8): ![]u8;
export fn aes128CtrCrypt(alloc: std.mem.Allocator, key: [16]u8, iv: [16]u8, data: &[]u8): ![]u8;
export fn encrypt(alloc: std.mem.Allocator, password: &[]u8, is_raw: bool, opts: KeyOptions, data: &[]u8): !EncryptResult;
export fn decrypt(alloc: std.mem.Allocator, password: &[]u8, is_raw: bool, opts: KeyOptions, data: &[]u8): ![]u8;
export fn hmacWithPassword(alloc: std.mem.Allocator, password: &[]u8, is_raw: bool, opts: KeyOptions, data: &[]u8): !HmacResult;
export fn isValidPasswordId(id: &[]u8): bool;
export fn seal(alloc: std.mem.Allocator, payload: &[]u8, pass: PasswordSpec, opts: SealOptions, now_ms: i64): ![]u8;
export fn unseal(alloc: std.mem.Allocator, sealed: &[]u8, pass: PasswordSpec, opts: SealOptions, now_ms: i64): ![]u8;
