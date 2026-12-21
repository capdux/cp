// AES-GCM-SIV: Misuse-Resistant Authenticated Encryption Cipher (RFC 8452).
// Ported 1:1 from RustCrypto `aes-gcm-siv` 0.12.1 (`src/lib.rs`).
// Reuses `packages/aes` for FIPS-197 AES-128 and AES-256 block ciphers.

const std = @import("std");
import { Aes128, Aes256 } from "../../aes/src/index.cp";
import { Polyval, ctEq16, zeroizeSlice } from "./polyval.cp";

pub const A_MAX: u64 = @as(u64, 1) << 36;
pub const P_MAX: u64 = @as(u64, 1) << 36;
pub const C_MAX: u64 = (@as(u64, 1) << 36) + 16;
pub const NONCE_SIZE: usize = 12;
pub const TAG_SIZE: usize = 16;

pub type Nonce = [12]u8;
pub type Tag = [16]u8;

pub const AesGcmSivError = error {
    AeadError,
};

struct Derived128 {
    enc_cipher: Aes128,
    polyval: Polyval,
}

struct Derived256 {
    enc_cipher: Aes256,
    polyval: Polyval,
}

fn finishTagCommon(polyval: *Polyval, nonce: Nonce, associated_data_len: usize, buffer_len: usize): [16]u8 {
    let len_block: [16]u8 = [0; 16];
    std.mem.writeInt(u64, len_block[0..8], @as(u64, associated_data_len) * 8, .little);
    std.mem.writeInt(u64, len_block[8..16], @as(u64, buffer_len) * 8, .little);
    polyval.updateBlock(len_block);

    let tag: [16]u8 = polyval.finalizeReset();
    for (i of 0..12) {
        tag[i] ^= nonce[i];
    }
    tag[15] &= 0x7f;
    return tag;
}

fn applyCtr128(cipher: Aes128, tag: Tag, buf: []u8) {
    let cb: [16]u8 = [0; 16];
    @memcpy(cb[0..16], tag[0..16]);
    cb[15] |= 0x80;
    let ctr: u32 = std.mem.readInt(u32, cb[0..4], .little);
    let offset: usize = 0;
    while (offset < buf.len) {
        cb[0] = @truncate(ctr);
        cb[1] = @truncate(ctr >> 8);
        cb[2] = @truncate(ctr >> 16);
        cb[3] = @truncate(ctr >> 24);
        const ks: [16]u8 = cipher.encryptBlock(cb);
        const take: usize = if (buf.len - offset < 16) (buf.len - offset) else 16;
        for (i of 0..take) {
            buf[offset + i] ^= ks[i];
        }
        ctr = ctr +% 1;
        offset += take;
    }
}

fn applyCtr256(cipher: Aes256, tag: Tag, buf: []u8) {
    let cb: [16]u8 = [0; 16];
    @memcpy(cb[0..16], tag[0..16]);
    cb[15] |= 0x80;
    let ctr: u32 = std.mem.readInt(u32, cb[0..4], .little);
    let offset: usize = 0;
    while (offset < buf.len) {
        cb[0] = @truncate(ctr);
        cb[1] = @truncate(ctr >> 8);
        cb[2] = @truncate(ctr >> 16);
        cb[3] = @truncate(ctr >> 24);
        const ks: [16]u8 = cipher.encryptBlock(cb);
        const take: usize = if (buf.len - offset < 16) (buf.len - offset) else 16;
        for (i of 0..take) {
            buf[offset + i] ^= ks[i];
        }
        ctr = ctr +% 1;
        offset += take;
    }
}

/// AES-GCM-SIV with a 128-bit key (RFC 8452).
pub struct Aes128GcmSiv {
    key_generating_key: Aes128,

    pub static fn new(key: [16]u8): Aes128GcmSiv {
        return Aes128GcmSiv { key_generating_key: Aes128.new(key) };
    }

    pub static fn from(key_generating_key: Aes128): Aes128GcmSiv {
        return Aes128GcmSiv { key_generating_key: key_generating_key };
    }

    fn deriveKeys(nonce: Nonce): Derived128 {
        let mac_key: [16]u8 = [0; 16];
        let enc_key: [16]u8 = [0; 16];
        let block: [16]u8 = [0; 16];
        @memcpy(block[4..16], nonce[0..12]);

        for (c of 0..4) {
            std.mem.writeInt(u32, block[0..4], @as(u32, @intCast(c)), .little);
            const out: [16]u8 = _.key_generating_key.encryptBlock(block);
            if (c < 2) {
                const idx: usize = @as(usize, @intCast(c)) * 8;
                @memcpy(mac_key[idx..(idx + 8)], out[0..8]);
            } else {
                const idx: usize = @as(usize, @intCast(c - 2)) * 8;
                @memcpy(enc_key[idx..(idx + 8)], out[0..8]);
            }
        }

        const enc_cipher = Aes128.new(enc_key);
        const polyval = Polyval.new(mac_key);
        zeroizeSlice(mac_key[0..16]);
        zeroizeSlice(enc_key[0..16]);
        zeroizeSlice(block[0..16]);
        return Derived128 { enc_cipher: enc_cipher, polyval: polyval };
    }

    /// Encrypt `buffer` in-place and return the 16-byte authentication tag.
    pub fn encryptInPlaceDetached(nonce: Nonce, associated_data: []const u8, buffer: []u8): !Tag {
        if (@as(u64, buffer.len) > P_MAX || @as(u64, associated_data.len) > A_MAX) {
            return AesGcmSivError.AeadError;
        }
        let derived = _.deriveKeys(nonce);
        derived.polyval.updatePadded(associated_data);
        derived.polyval.updatePadded(buffer);

        const pre_tag: [16]u8 = finishTagCommon(&derived.polyval, nonce, associated_data.len, buffer.len);
        const tag: Tag = derived.enc_cipher.encryptBlock(pre_tag);
        applyCtr128(derived.enc_cipher, tag, buffer);
        return tag;
    }

    /// Decrypt `buffer` in-place and verify `tag`. On failure, re-encrypts buffer.
    pub fn decryptInPlaceDetached(nonce: Nonce, associated_data: []const u8, buffer: []u8, tag: Tag): !void {
        if (@as(u64, buffer.len) > C_MAX || @as(u64, associated_data.len) > A_MAX) {
            return AesGcmSivError.AeadError;
        }
        let derived = _.deriveKeys(nonce);
        derived.polyval.updatePadded(associated_data);
        applyCtr128(derived.enc_cipher, tag, buffer);
        derived.polyval.updatePadded(buffer);

        const pre_tag: [16]u8 = finishTagCommon(&derived.polyval, nonce, associated_data.len, buffer.len);
        const expected_tag: Tag = derived.enc_cipher.encryptBlock(pre_tag);
        if (ctEq16(expected_tag, tag)) {
            return;
        }
        applyCtr128(derived.enc_cipher, tag, buffer);
        return AesGcmSivError.AeadError;
    }

    pub fn encrypt(allocator: std.mem.Allocator, nonce: Nonce, associated_data: []const u8, plaintext: []const u8): ![]u8 {
        let out = try unsafe { allocator.alloc(u8, plaintext.len + TAG_SIZE) };
        errdefer { unsafe { allocator.free(out); } }
        @memcpy(out[0..plaintext.len], plaintext);
        const tag = try _.encryptInPlaceDetached(nonce, associated_data, out[0..plaintext.len]);
        @memcpy(out[plaintext.len..(plaintext.len + TAG_SIZE)], tag[0..16]);
        return out;
    }

    pub fn decrypt(allocator: std.mem.Allocator, nonce: Nonce, associated_data: []const u8, ciphertext_with_tag: []const u8): ![]u8 {
        if (ciphertext_with_tag.len < TAG_SIZE) return AesGcmSivError.AeadError;
        const msg_len: usize = ciphertext_with_tag.len - TAG_SIZE;
        let tag: Tag = [0; 16];
        @memcpy(tag[0..16], ciphertext_with_tag[msg_len..ciphertext_with_tag.len]);
        let out = try unsafe { allocator.alloc(u8, msg_len) };
        errdefer { unsafe { allocator.free(out); } }
        @memcpy(out[0..msg_len], ciphertext_with_tag[0..msg_len]);
        try _.decryptInPlaceDetached(nonce, associated_data, out, tag);
        return out;
    }
}

/// AES-GCM-SIV with a 256-bit key (RFC 8452).
pub struct Aes256GcmSiv {
    key_generating_key: Aes256,

    pub static fn new(key: [32]u8): Aes256GcmSiv {
        return Aes256GcmSiv { key_generating_key: Aes256.new(key) };
    }

    pub static fn from(key_generating_key: Aes256): Aes256GcmSiv {
        return Aes256GcmSiv { key_generating_key: key_generating_key };
    }

    fn deriveKeys(nonce: Nonce): Derived256 {
        let mac_key: [16]u8 = [0; 16];
        let enc_key: [32]u8 = [0; 32];
        let block: [16]u8 = [0; 16];
        @memcpy(block[4..16], nonce[0..12]);

        for (c of 0..6) {
            std.mem.writeInt(u32, block[0..4], @as(u32, @intCast(c)), .little);
            const out: [16]u8 = _.key_generating_key.encryptBlock(block);
            if (c < 2) {
                const idx: usize = @as(usize, @intCast(c)) * 8;
                @memcpy(mac_key[idx..(idx + 8)], out[0..8]);
            } else {
                const idx: usize = @as(usize, @intCast(c - 2)) * 8;
                @memcpy(enc_key[idx..(idx + 8)], out[0..8]);
            }
        }

        const enc_cipher = Aes256.new(enc_key);
        const polyval = Polyval.new(mac_key);
        zeroizeSlice(mac_key[0..16]);
        zeroizeSlice(enc_key[0..32]);
        zeroizeSlice(block[0..16]);
        return Derived256 { enc_cipher: enc_cipher, polyval: polyval };
    }

    /// Encrypt `buffer` in-place and return the 16-byte authentication tag.
    pub fn encryptInPlaceDetached(nonce: Nonce, associated_data: []const u8, buffer: []u8): !Tag {
        if (@as(u64, buffer.len) > P_MAX || @as(u64, associated_data.len) > A_MAX) {
            return AesGcmSivError.AeadError;
        }
        let derived = _.deriveKeys(nonce);
        derived.polyval.updatePadded(associated_data);
        derived.polyval.updatePadded(buffer);

        const pre_tag: [16]u8 = finishTagCommon(&derived.polyval, nonce, associated_data.len, buffer.len);
        const tag: Tag = derived.enc_cipher.encryptBlock(pre_tag);
        applyCtr256(derived.enc_cipher, tag, buffer);
        return tag;
    }

    /// Decrypt `buffer` in-place and verify `tag`. On failure, re-encrypts buffer.
    pub fn decryptInPlaceDetached(nonce: Nonce, associated_data: []const u8, buffer: []u8, tag: Tag): !void {
        if (@as(u64, buffer.len) > C_MAX || @as(u64, associated_data.len) > A_MAX) {
            return AesGcmSivError.AeadError;
        }
        let derived = _.deriveKeys(nonce);
        derived.polyval.updatePadded(associated_data);
        applyCtr256(derived.enc_cipher, tag, buffer);
        derived.polyval.updatePadded(buffer);

        const pre_tag: [16]u8 = finishTagCommon(&derived.polyval, nonce, associated_data.len, buffer.len);
        const expected_tag: Tag = derived.enc_cipher.encryptBlock(pre_tag);
        if (ctEq16(expected_tag, tag)) {
            return;
        }
        applyCtr256(derived.enc_cipher, tag, buffer);
        return AesGcmSivError.AeadError;
    }

    pub fn encrypt(allocator: std.mem.Allocator, nonce: Nonce, associated_data: []const u8, plaintext: []const u8): ![]u8 {
        let out = try unsafe { allocator.alloc(u8, plaintext.len + TAG_SIZE) };
        errdefer { unsafe { allocator.free(out); } }
        @memcpy(out[0..plaintext.len], plaintext);
        const tag = try _.encryptInPlaceDetached(nonce, associated_data, out[0..plaintext.len]);
        @memcpy(out[plaintext.len..(plaintext.len + TAG_SIZE)], tag[0..16]);
        return out;
    }

    pub fn decrypt(allocator: std.mem.Allocator, nonce: Nonce, associated_data: []const u8, ciphertext_with_tag: []const u8): ![]u8 {
        if (ciphertext_with_tag.len < TAG_SIZE) return AesGcmSivError.AeadError;
        const msg_len: usize = ciphertext_with_tag.len - TAG_SIZE;
        let tag: Tag = [0; 16];
        @memcpy(tag[0..16], ciphertext_with_tag[msg_len..ciphertext_with_tag.len]);
        let out = try unsafe { allocator.alloc(u8, msg_len) };
        errdefer { unsafe { allocator.free(out); } }
        @memcpy(out[0..msg_len], ciphertext_with_tag[0..msg_len]);
        try _.decryptInPlaceDetached(nonce, associated_data, out, tag);
        return out;
    }
}
