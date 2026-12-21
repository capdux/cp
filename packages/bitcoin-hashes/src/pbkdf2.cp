// RFC 2898 PBKDF2-HMAC-SHA512 (BIP-39 mnemonic-to-seed) and PBKDF2-HMAC-SHA256
// built directly on `HmacSha512Engine` and `HmacSha256Engine`.

const std = @import("std");
import { HmacSha512, HmacSha512Engine, HmacSha256, HmacSha256Engine } from "./hmac.cp";
import { secureZero } from "./cmp.cp";

pub const Pbkdf2Error = error{
    InvalidIterations,
    InvalidOutputLength,
    OutOfMemory,
};

/// Standard BIP-39 PBKDF2-HMAC-SHA512 iteration count (2048 rounds).
pub const BIP39_ITERATIONS: u32 = 2048;
/// Standard BIP-39 derived seed length in bytes (512 bits).
pub const BIP39_SEED_LEN: usize = 64;

fn writeBe32(dst: *[4]u8, v: u32) {
    dst[0] = @intCast((v >> 24) & 0xff);
    dst[1] = @intCast((v >> 16) & 0xff);
    dst[2] = @intCast((v >> 8) & 0xff);
    dst[3] = @intCast(v & 0xff);
}

/// Derives `out.len` bytes using RFC 2898 PBKDF2-HMAC-SHA512.
pub fn pbkdf2HmacSha512(
    password: []const u8,
    salt: []const u8,
    iterations: u32,
    out: []u8,
): Pbkdf2Error!void {
    if (iterations == 0) return Pbkdf2Error.InvalidIterations;
    if (out.len == 0) return Pbkdf2Error.InvalidOutputLength;

    let pos: usize = 0;
    let block_index: u32 = 1;
    let u_buf: [64]u8 = undefined;
    let t_buf: [64]u8 = undefined;
    let idx_be: [4]u8 = undefined;

    while (pos < out.len) {
        writeBe32(&idx_be, block_index);
        let eng = HmacSha512Engine.init(password);
        eng.input(salt);
        eng.input(&idx_be);
        u_buf = eng.finalize().bytes;
        t_buf = u_buf;

        let iter: u32 = 1;
        while (iter < iterations) {
            u_buf = HmacSha512.compute(password, &u_buf).bytes;
            for (j of 0..64) {
                t_buf[j] ^= u_buf[j];
            }
            iter += 1;
        }

        const rem = out.len - pos;
        const take = if (rem < 64) rem else 64;
        @memcpy(out[pos .. pos + take], t_buf[0..take]);
        pos += take;
        block_index += 1;
    }

    secureZero(&u_buf);
    secureZero(&t_buf);
}

/// Derives `out.len` bytes using RFC 2898 PBKDF2-HMAC-SHA256.
pub fn pbkdf2HmacSha256(
    password: []const u8,
    salt: []const u8,
    iterations: u32,
    out: []u8,
): Pbkdf2Error!void {
    if (iterations == 0) return Pbkdf2Error.InvalidIterations;
    if (out.len == 0) return Pbkdf2Error.InvalidOutputLength;

    let pos: usize = 0;
    let block_index: u32 = 1;
    let u_buf: [32]u8 = undefined;
    let t_buf: [32]u8 = undefined;
    let idx_be: [4]u8 = undefined;

    while (pos < out.len) {
        writeBe32(&idx_be, block_index);
        let eng = HmacSha256Engine.init(password);
        eng.input(salt);
        eng.input(&idx_be);
        u_buf = eng.finalize().bytes;
        t_buf = u_buf;

        let iter: u32 = 1;
        while (iter < iterations) {
            u_buf = HmacSha256.compute(password, &u_buf).bytes;
            for (j of 0..32) {
                t_buf[j] ^= u_buf[j];
            }
            iter += 1;
        }

        const rem = out.len - pos;
        const take = if (rem < 32) rem else 32;
        @memcpy(out[pos .. pos + take], t_buf[0..take]);
        pos += take;
        block_index += 1;
    }

    secureZero(&u_buf);
    secureZero(&t_buf);
}

/// Derives a 64-byte BIP-39 seed from a UTF-8 mnemonic sentence and optional passphrase
/// (`salt = "mnemonic" || passphrase`, 2048 rounds of PBKDF2-HMAC-SHA512).
pub fn bip39MnemonicToSeed(
    alloc: std.mem.Allocator,
    mnemonic: []const u8,
    passphrase: []const u8,
): Pbkdf2Error![BIP39_SEED_LEN]u8 {
    const prefix = "mnemonic";
    let salt = unsafe { alloc.alloc(u8, prefix.len + passphrase.len) } catch return Pbkdf2Error.OutOfMemory;
    defer {
        secureZero(salt);
        unsafe { alloc.free(salt); }
    }
    @memcpy(salt[0..prefix.len], prefix);
    if (passphrase.len > 0) {
        @memcpy(salt[prefix.len..], passphrase);
    }
    let seed: [BIP39_SEED_LEN]u8 = undefined;
    try pbkdf2HmacSha512(mnemonic, salt, BIP39_ITERATIONS, &seed);
    return seed;
}
