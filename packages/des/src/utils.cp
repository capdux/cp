// Bit-level permutations, key schedule, and Feistel round function for DES.
// 1:1 port of `des/src/utils.rs`.

const std = @import("std");
import { SBOXES, SHIFTS } from "./consts.cp";

pub fn readBeU64(bytes: []const u8): u64 {
    return ((bytes[0] as u64) << 56) |
        ((bytes[1] as u64) << 48) |
        ((bytes[2] as u64) << 40) |
        ((bytes[3] as u64) << 32) |
        ((bytes[4] as u64) << 24) |
        ((bytes[5] as u64) << 16) |
        ((bytes[6] as u64) << 8) |
        (bytes[7] as u64);
}

pub fn writeBeU64(val: u64, out: []u8) {
    out[0] = ((val >> 56) & 0xFF) as u8;
    out[1] = ((val >> 48) & 0xFF) as u8;
    out[2] = ((val >> 40) & 0xFF) as u8;
    out[3] = ((val >> 32) & 0xFF) as u8;
    out[4] = ((val >> 24) & 0xFF) as u8;
    out[5] = ((val >> 16) & 0xFF) as u8;
    out[6] = ((val >> 8) & 0xFF) as u8;
    out[7] = (val & 0xFF) as u8;
}

fn rotl64(x: u64, n: u6): u64 {
    return std.math.rotl(u64, x, n);
}

pub fn rotr64(x: u64, n: u6): u64 {
    return std.math.rotr(u64, x, n);
}

/// Swap bits in `a` using a delta swap.
fn deltaSwap(a: u64, delta: u6, mask: u64): u64 {
    const b = (a ^ (a >> delta)) & mask;
    return a ^ b ^ (b << delta);
}

/// Swap bits using the PC-1 table.
fn pc1(key_in: u64): u64 {
    let key = key_in;
    key = deltaSwap(key, 2, 0x3333000033330000);
    key = deltaSwap(key, 4, 0x0f0f0f0f00000000);
    key = deltaSwap(key, 8, 0x009a000a00a200a8);
    key = deltaSwap(key, 16, 0x00006c6c0000cccc);
    key = deltaSwap(key, 1, 0x1045500500550550);
    key = deltaSwap(key, 32, 0x00000000f0f0f5fa);
    key = deltaSwap(key, 8, 0x00550055006a00aa);
    key = deltaSwap(key, 2, 0x0000333330000300);
    return key & 0xFFFFFFFFFFFFFF00;
}

/// Swap bits using the PC-2 table.
fn pc2(key_in: u64): u64 {
    const key = rotl64(key_in, 61);
    const b1 = (key & 0x0021000002000000) >> 7;
    const b2 = (key & 0x0008020010080000) << 1;
    const b3 = key & 0x0002200000000000;
    const b4 = (key & 0x0000000000100020) << 19;
    const b5 = ((rotl64(key, 54) & 0x0005312400000011) *% 0x0000000094200201) & 0xea40100880000000;
    const b6 = ((rotl64(key, 7) & 0x0022110000012001) *% 0x0001000000610006) & 0x1185004400000000;
    const b7 = ((rotl64(key, 6) & 0x0000520040200002) *% 0x00000080000000c1) & 0x0028811000200000;
    const b8 = ((key & 0x01000004c0011100) *% 0x0000000000004284) & 0x0400082244400000;
    const b9 = ((rotl64(key, 60) & 0x0000000000820280) *% 0x0000000000089001) & 0x0000000110880000;
    const b10 = ((rotl64(key, 49) & 0x0000000000024084) *% 0x0000000002040005) & 0x000000000a030000;
    return b1 | b2 | b3 | b4 | b5 | b6 | b7 | b8 | b9 | b10;
}

/// Swap bits using the reverse FP table (final permutation).
pub fn fp(message_in: u64): u64 {
    let message = message_in;
    message = deltaSwap(message, 24, 0x000000FF000000FF);
    message = deltaSwap(message, 24, 0x00000000FF00FF00);
    message = deltaSwap(message, 36, 0x000000000F0F0F0F);
    message = deltaSwap(message, 18, 0x0000333300003333);
    return deltaSwap(message, 9, 0x0055005500550055);
}

/// Swap bits using the IP table (initial permutation).
pub fn ip(message_in: u64): u64 {
    let message = message_in;
    message = deltaSwap(message, 9, 0x0055005500550055);
    message = deltaSwap(message, 18, 0x0000333300003333);
    message = deltaSwap(message, 36, 0x000000000F0F0F0F);
    message = deltaSwap(message, 24, 0x00000000FF00FF00);
    return deltaSwap(message, 24, 0x000000FF000000FF);
}

/// Swap bits using the E expansion table (32 -> 48 bits).
fn expandE(block: u64): u64 {
    const b1 = (block << 31) & 0x8000000000000000;
    const b2 = (block >> 1) & 0x7C00000000000000;
    const b3 = (block >> 3) & 0x03F0000000000000;
    const b4 = (block >> 5) & 0x000FC00000000000;
    const b5 = (block >> 7) & 0x00003F0000000000;
    const b6 = (block >> 9) & 0x000000FC00000000;
    const b7 = (block >> 11) & 0x00000003F0000000;
    const b8 = (block >> 13) & 0x000000000FC00000;
    const b9 = (block >> 15) & 0x00000000003E0000;
    const b10 = (block >> 47) & 0x0000000000010000;
    return b1 | b2 | b3 | b4 | b5 | b6 | b7 | b8 | b9 | b10;
}

/// Swap bits using the P permutation table.
fn permuteP(block_in: u64): u64 {
    const block = rotl64(block_in, 44);
    const b1 = (block & 0x0000000000200000) << 32;
    const b2 = (block & 0x0000000000480000) << 13;
    const b3 = (block & 0x0000088000000000) << 12;
    const b4 = (block & 0x0000002020120000) << 25;
    const b5 = (block & 0x0000000442000000) << 14;
    const b6 = (block & 0x0000000001800000) << 37;
    const b7 = (block & 0x0000000004000000) << 24;
    const b8 = ((block & 0x0000020280015000) *% 0x0000020080800083) & 0x02000a6400000000;
    const b9 = ((rotl64(block, 29) & 0x01001400000000aa) *% 0x0000210210008081) & 0x0902c01200000000;
    const b10 = ((block & 0x0000000910040000) *% 0x0000000c04000020) & 0x8410010000000000;
    return b1 | b2 | b3 | b4 | b5 | b6 | b7 | b8 | b9 | b10;
}

/// Performs a left rotate on a 28-bit number.
fn rotate28(val_in: u64, shift: u8): u64 {
    const s = shift as u6;
    const r = (28 - shift) as u6;
    const top_bits = val_in >> r;
    const shifted = val_in << s;
    return (shifted | top_bits) & 0x0FFFFFFF;
}

/// Generate the 16 48-bit DES round subkeys.
pub fn genKeys(key_in: u64): [16]u64 {
    let keys: [16]u64 = [0; 16];
    const key = pc1(key_in) >> 8;
    let c = key >> 28;
    let d = key & 0x0FFFFFFF;
    for (i of 0..16) {
        c = rotate28(c, SHIFTS[i]);
        d = rotate28(d, SHIFTS[i]);
        keys[i] = pc2(((c << 28) | d) << 8);
    }
    return keys;
}

/// Applies all eight S-boxes to the 48-bit input.
fn applySboxes(input: u64): u64 {
    let output: u64 = 0;
    for (i of 0..8) {
        const shift_in = (58 - (i * 6)) as u6;
        const shift_out = (60 - (i * 4)) as u6;
        const val = ((input >> shift_in) & 0x3F) as usize;
        output |= (SBOXES[i][val] as u64) << shift_out;
    }
    return output;
}

fn feistel(input: u64, key: u64): u64 {
    let val = expandE(input);
    val ^= key;
    val = applySboxes(val);
    return permuteP(val);
}

/// Executes a single DES Feistel round.
pub fn round(input: u64, key: u64): u64 {
    const l = input & 0xFFFFFFFF00000000;
    const r = input << 32;
    return r | ((feistel(r, key) ^ l) >> 32);
}
