// PBES2 symmetric encryption/decryption engine mirroring `pkcs5/src/pbes2/encryption.rs`.
// Reuses `cap:crypto` (`Aes256Gcm`, `aeadSecureZero`, `aeadXorSimd`) for AES-256-GCM & zeroization,
// plus Zig stdlib `Aes128`/`Aes256`/`Aes128Gcm` for AES-CBC and AES-128-GCM.

const std = @import("std");
import { Aes256Gcm, aeadSecureZero, aeadXorSimd } from "cap:crypto";
import { Pkcs5Error } from "./error.cp";
import { Kdf } from "./pbes2_kdf.cp";

/// Maximum symmetric key length supported by PBES2 (32 bytes = 256 bits).
pub const MAX_KEY_LEN: usize = 32;

/// AES block size in bytes (128 bits).
pub const AES_BLOCK_SIZE: usize = 16;

/// AES-GCM nonce size in bytes (96 bits).
pub const GCM_NONCE_SIZE: usize = 12;

/// AES-GCM authentication tag size in bytes (128 bits).
pub const GCM_TAG_SIZE: usize = 16;

/// DES / 3DES block size in bytes (64 bits).
pub const DES_BLOCK_SIZE: usize = 8;

/// Stack-allocated symmetric encryption key that zeroizes itself on `deinit()`.
pub struct EncryptionKey {
    pub buf: [MAX_KEY_LEN]u8,
    pub len: usize,

    /// Derives a `length`-byte key from `password` using `kdf`.
    pub static fn deriveFromPassword(password: []const u8, kdf: *Kdf, length: usize): Pkcs5Error!EncryptionKey {
        if (length == 0 or length > MAX_KEY_LEN) {
            return Pkcs5Error.AlgorithmParametersInvalid;
        }
        let key = EncryptionKey {
            buf: std.mem.zeroes([MAX_KEY_LEN]u8),
            len: length,
        };
        try kdf.deriveKey(password, key.buf[0..length]);
        return key;
    }

    /// Returns the active derived key bytes.
    pub fn asSlice(*_): []const u8 {
        return _.buf[0.._.len];
    }

    /// Securely wipes the key buffer using `cap:crypto` `aeadSecureZero`.
    pub fn deinit(*_) {
        aeadSecureZero(&_.buf);
        _.len = 0;
    }
}

/// Applies PKCS#7 padding to `buf[0..pos]` for `block_size`, returning the padded length.
pub fn pkcs7PadInPlace(buf: []u8, pos: usize, block_size: usize): Pkcs5Error!usize {
    if (block_size == 0 or block_size > 255) return Pkcs5Error.AlgorithmParametersInvalid;
    const pad_len = block_size - (pos % block_size);
    const total = pos + pad_len;
    if (total > buf.len) return Pkcs5Error.BufferTooSmall;
    const pad_byte: u8 = @intCast(pad_len);
    for (i of pos..total) {
        buf[i] = pad_byte;
    }
    return total;
}

/// Validates and strips PKCS#7 padding from `data` in constant time, returning the unpadded length.
pub fn pkcs7UnpadLen(data: []const u8, block_size: usize): Pkcs5Error!usize {
    if (data.len == 0 or block_size == 0 or (data.len % block_size) != 0) {
        return Pkcs5Error.Cryptographic;
    }
    const pad_byte = data[data.len - 1];
    const pad_len: usize = pad_byte;
    if (pad_len == 0 or pad_len > block_size or pad_len > data.len) {
        return Pkcs5Error.Cryptographic;
    }
    // Constant-time verification of all padding bytes
    let diff: u8 = 0;
    const start = data.len - pad_len;
    for (i of start..data.len) {
        diff |= data[i] ^ pad_byte;
    }
    if (diff != 0) {
        return Pkcs5Error.Cryptographic;
    }
    return start;
}

/// Encrypts `buf[0..pos]` in-place using AES-128-CBC with PKCS#7 padding.
pub fn aes128CbcEncryptInPlace(
    key: []const u8,
    iv: *const [AES_BLOCK_SIZE]u8,
    buf: []u8,
    pos: usize,
): Pkcs5Error![]const u8 {
    if (key.len != 16) return Pkcs5Error.AlgorithmParametersInvalid;
    const padded_len = try pkcs7PadInPlace(buf, pos, AES_BLOCK_SIZE);
    let k: [16]u8 = undefined;
    defer aeadSecureZero(&k);
    @memcpy(&k, key[0..16]);
    const enc = std.crypto.core.aes.Aes128.initEnc(k);
    let prev: [AES_BLOCK_SIZE]u8 = iv.*;
    let off: usize = 0;
    while (off < padded_len) {
        let xored: [AES_BLOCK_SIZE]u8 = undefined;
        * = aeadXorSimd(&xored, buf[off..off + AES_BLOCK_SIZE], &prev);
        let out_blk: [AES_BLOCK_SIZE]u8 = undefined;
        enc.encrypt(&out_blk, &xored);
        @memcpy(buf[off..off + AES_BLOCK_SIZE], &out_blk);
        prev = out_blk;
        off += AES_BLOCK_SIZE;
    }
    return buf[0..padded_len];
}

/// Decrypts `buf` in-place using AES-128-CBC and strips PKCS#7 padding.
pub fn aes128CbcDecryptInPlace(
    key: []const u8,
    iv: *const [AES_BLOCK_SIZE]u8,
    buf: []u8,
): Pkcs5Error![]const u8 {
    if (key.len != 16) return Pkcs5Error.AlgorithmParametersInvalid;
    if (buf.len == 0 or (buf.len % AES_BLOCK_SIZE) != 0) return Pkcs5Error.Cryptographic;
    let k: [16]u8 = undefined;
    defer aeadSecureZero(&k);
    @memcpy(&k, key[0..16]);
    const aes_dec = std.crypto.core.aes.Aes128.initDec(k);
    let prev: [AES_BLOCK_SIZE]u8 = iv.*;
    let off: usize = 0;
    while (off < buf.len) {
        let ct_blk: [AES_BLOCK_SIZE]u8 = undefined;
        @memcpy(&ct_blk, buf[off..off + AES_BLOCK_SIZE]);
        let pt_blk: [AES_BLOCK_SIZE]u8 = undefined;
        aes_dec.decrypt(&pt_blk, &ct_blk);
        * = aeadXorSimd(buf[off..off + AES_BLOCK_SIZE], &pt_blk, &prev);
        prev = ct_blk;
        off += AES_BLOCK_SIZE;
    }
    const unpadded = try pkcs7UnpadLen(buf, AES_BLOCK_SIZE);
    return buf[0..unpadded];
}

/// Encrypts `buf[0..pos]` in-place using AES-256-CBC with PKCS#7 padding.
pub fn aes256CbcEncryptInPlace(
    key: []const u8,
    iv: *const [AES_BLOCK_SIZE]u8,
    buf: []u8,
    pos: usize,
): Pkcs5Error![]const u8 {
    if (key.len != 32) return Pkcs5Error.AlgorithmParametersInvalid;
    const padded_len = try pkcs7PadInPlace(buf, pos, AES_BLOCK_SIZE);
    let k: [32]u8 = undefined;
    defer aeadSecureZero(&k);
    @memcpy(&k, key[0..32]);
    const enc = std.crypto.core.aes.Aes256.initEnc(k);
    let prev: [AES_BLOCK_SIZE]u8 = iv.*;
    let off: usize = 0;
    while (off < padded_len) {
        let xored: [AES_BLOCK_SIZE]u8 = undefined;
        * = aeadXorSimd(&xored, buf[off..off + AES_BLOCK_SIZE], &prev);
        let out_blk: [AES_BLOCK_SIZE]u8 = undefined;
        enc.encrypt(&out_blk, &xored);
        @memcpy(buf[off..off + AES_BLOCK_SIZE], &out_blk);
        prev = out_blk;
        off += AES_BLOCK_SIZE;
    }
    return buf[0..padded_len];
}

/// Decrypts `buf` in-place using AES-256-CBC and strips PKCS#7 padding.
pub fn aes256CbcDecryptInPlace(
    key: []const u8,
    iv: *const [AES_BLOCK_SIZE]u8,
    buf: []u8,
): Pkcs5Error![]const u8 {
    if (key.len != 32) return Pkcs5Error.AlgorithmParametersInvalid;
    if (buf.len == 0 or (buf.len % AES_BLOCK_SIZE) != 0) return Pkcs5Error.Cryptographic;
    let k: [32]u8 = undefined;
    defer aeadSecureZero(&k);
    @memcpy(&k, key[0..32]);
    const aes_dec = std.crypto.core.aes.Aes256.initDec(k);
    let prev: [AES_BLOCK_SIZE]u8 = iv.*;
    let off: usize = 0;
    while (off < buf.len) {
        let ct_blk: [AES_BLOCK_SIZE]u8 = undefined;
        @memcpy(&ct_blk, buf[off..off + AES_BLOCK_SIZE]);
        let pt_blk: [AES_BLOCK_SIZE]u8 = undefined;
        aes_dec.decrypt(&pt_blk, &ct_blk);
        * = aeadXorSimd(buf[off..off + AES_BLOCK_SIZE], &pt_blk, &prev);
        prev = ct_blk;
        off += AES_BLOCK_SIZE;
    }
    const unpadded = try pkcs7UnpadLen(buf, AES_BLOCK_SIZE);
    return buf[0..unpadded];
}

/// Encrypts `buf[0..pos]` in-place using AES-128-GCM and appends the 16-byte authentication tag.
pub fn aes128GcmEncryptInPlace(
    key: []const u8,
    nonce: *const [GCM_NONCE_SIZE]u8,
    buf: []u8,
    pos: usize,
): Pkcs5Error![]const u8 {
    if (key.len != 16) return Pkcs5Error.AlgorithmParametersInvalid;
    if (pos + GCM_TAG_SIZE > buf.len) return Pkcs5Error.BufferTooSmall;
    let k: [16]u8 = undefined;
    defer aeadSecureZero(&k);
    @memcpy(&k, key[0..16]);
    let tag: [GCM_TAG_SIZE]u8 = undefined;
    std.crypto.aead.aes_gcm.Aes128Gcm.encrypt(
        buf[0..pos],
        &tag,
        buf[0..pos],
        "",
        nonce.*,
        k,
    );
    @memcpy(buf[pos..pos + GCM_TAG_SIZE], &tag);
    return buf[0..pos + GCM_TAG_SIZE];
}

/// Verifies the trailing 16-byte authentication tag and decrypts `buf` in-place using AES-128-GCM.
pub fn aes128GcmDecryptInPlace(
    key: []const u8,
    nonce: *const [GCM_NONCE_SIZE]u8,
    buf: []u8,
): Pkcs5Error![]const u8 {
    if (key.len != 16) return Pkcs5Error.AlgorithmParametersInvalid;
    if (buf.len < GCM_TAG_SIZE) return Pkcs5Error.Cryptographic;
    const ct_len = buf.len - GCM_TAG_SIZE;
    let k: [16]u8 = undefined;
    defer aeadSecureZero(&k);
    @memcpy(&k, key[0..16]);
    let tag: [GCM_TAG_SIZE]u8 = undefined;
    @memcpy(&tag, buf[ct_len..buf.len]);
    std.crypto.aead.aes_gcm.Aes128Gcm.decrypt(
        buf[0..ct_len],
        buf[0..ct_len],
        tag,
        "",
        nonce.*,
        k,
    ) catch {
        aeadSecureZero(buf[0..ct_len]);
        return Pkcs5Error.Cryptographic;
    };
    return buf[0..ct_len];
}

/// Encrypts `buf[0..pos]` in-place using `cap:crypto` `Aes256Gcm` and appends the 16-byte tag.
pub fn aes256GcmEncryptInPlace(
    key: []const u8,
    nonce: *const [GCM_NONCE_SIZE]u8,
    buf: []u8,
    pos: usize,
): Pkcs5Error![]const u8 {
    if (key.len != 32) return Pkcs5Error.AlgorithmParametersInvalid;
    if (pos + GCM_TAG_SIZE > buf.len) return Pkcs5Error.BufferTooSmall;
    let tag: [GCM_TAG_SIZE]u8 = undefined;
    Aes256Gcm.encrypt(key, nonce, buf[0..pos], "", buf[0..pos], &tag);
    @memcpy(buf[pos..pos + GCM_TAG_SIZE], &tag);
    return buf[0..pos + GCM_TAG_SIZE];
}

/// Verifies the trailing 16-byte tag and decrypts `buf` in-place using `cap:crypto` `Aes256Gcm`.
pub fn aes256GcmDecryptInPlace(
    key: []const u8,
    nonce: *const [GCM_NONCE_SIZE]u8,
    buf: []u8,
): Pkcs5Error![]const u8 {
    if (key.len != 32) return Pkcs5Error.AlgorithmParametersInvalid;
    if (buf.len < GCM_TAG_SIZE) return Pkcs5Error.Cryptographic;
    const ct_len = buf.len - GCM_TAG_SIZE;
    let tag: [GCM_TAG_SIZE]u8 = undefined;
    @memcpy(&tag, buf[ct_len..buf.len]);
    const ok = Aes256Gcm.decrypt(key, nonce, buf[0..ct_len], "", &tag, buf[0..ct_len]);
    if (!ok) {
        aeadSecureZero(buf[0..ct_len]);
        return Pkcs5Error.Cryptographic;
    }
    return buf[0..ct_len];
}
