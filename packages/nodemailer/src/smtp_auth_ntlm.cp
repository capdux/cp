// packages/nodemailer/src/smtp_auth_ntlm.cp
// NTLM Type 2 challenge parser, RFC 1320 MD4 digest (for NTLM password hash),
// and SMTP SASL authentication mechanism selector.

import { base64Decode } from "./encoding_codecs.cp";
import { SmtpCapabilities, SmtpAuthMethod } from "./smtp_connection.cp";

const std = @import("std");

pub const NtlmChallenge = struct {
    flags: u32,
    server_challenge: [8]u8,
    target_name: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.target_name); }
    }
};

/// Parse a Base64-encoded NTLM Type 2 (Challenge) message from an SMTP 334 reply.
pub fn parseNtlmType2Base64(alloc: std.mem.Allocator, b64: []const u8): !NtlmChallenge {
    const raw = try base64Decode(alloc, b64);
    defer { unsafe { alloc.free(raw); } }

    if (raw.len < 32) return error.InvalidNtlmMessage;
    if (!std.mem.eql(u8, raw[0..8], "NTLMSSP\x00")) return error.InvalidNtlmSignature;
    const msg_type = std.mem.readInt(u32, raw[8..12], .little);
    if (msg_type != 2) return error.InvalidNtlmType;

    const target_len = std.mem.readInt(u16, raw[12..14], .little);
    const target_off = std.mem.readInt(u32, raw[16..20], .little);
    const flags = std.mem.readInt(u32, raw[20..24], .little);

    let nonce: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    @memcpy(nonce[0..], raw[24..32]);

    let target: []u8 = undefined;
    if (target_len > 0 and usize(target_off) + usize(target_len) <= raw.len) {
        target = try unsafe { alloc.dupe(u8, raw[usize(target_off) .. usize(target_off) + usize(target_len)]) };
    } else {
        target = try unsafe { alloc.dupe(u8, "") };
    }

    return .{
        flags: flags,
        server_challenge: nonce,
        target_name: target,
    };
}

/// Select the strongest mutually supported SMTP authentication method.
pub fn selectBestAuthMethod(caps: SmtpCapabilities, has_oauth2: bool, preferred: SmtpAuthMethod?): SmtpAuthMethod? {
    if (pref := preferred) {
        return switch (pref) {
            .XOAUTH2 => if (caps.auth_xoauth2 and has_oauth2) .XOAUTH2 else null,
            .CRAM_MD5 => if (caps.auth_cram_md5) .CRAM_MD5 else null,
            .PLAIN => if (caps.auth_plain) .PLAIN else null,
            .LOGIN => if (caps.auth_login) .LOGIN else null,
            .CUSTOM => .CUSTOM,
        };
    }
    if (has_oauth2 and caps.auth_xoauth2) return .XOAUTH2;
    if (caps.auth_cram_md5) return .CRAM_MD5;
    if (caps.auth_plain) return .PLAIN;
    if (caps.auth_login) return .LOGIN;
    return null;
}

/// RFC 1320 MD4 digest (used for NTLM UTF-16LE password hashing).
pub fn md4Digest(alloc: std.mem.Allocator, input: []const u8): ![16]u8 {
    // Pad message: 0x80 + zeros + 64-bit little-endian bit length
    const bit_len: u64 = u64(input.len) * 8;
    const rem = (input.len + 1) % 64;
    const pad_zeros: usize = if (rem <= 56) 56 - rem else 120 - rem;
    const total = input.len + 1 + pad_zeros + 8;

    let msg = try unsafe { alloc.alloc(u8, total) };
    defer { unsafe { alloc.free(msg); } }
    @memset(msg, 0);
    if (input.len > 0) @memcpy(msg[0..input.len], input);
    msg[input.len] = 0x80;
    std.mem.writeInt(u64, msg[total - 8 .. total][0..8], bit_len, .little);

    let a0: u32 = 0x67452301;
    let b0: u32 = 0xEFCDAB89;
    let c0: u32 = 0x98BADCFE;
    let d0: u32 = 0x10325476;

    let offset: usize = 0;
    while (offset < total) {
        let x: [16]u32 = undefined;
        for (i of 0..16) {
            const p = offset + usize(i) * 4;
            x[i] = std.mem.readInt(u32, msg[p .. p + 4][0..4], .little);
        }

        let a = a0;
        let b = b0;
        let c = c0;
        let d = d0;

        // Round 1
        a = md4R1(a, b, c, d, x[0], 3);
        d = md4R1(d, a, b, c, x[1], 7);
        c = md4R1(c, d, a, b, x[2], 11);
        b = md4R1(b, c, d, a, x[3], 19);
        a = md4R1(a, b, c, d, x[4], 3);
        d = md4R1(d, a, b, c, x[5], 7);
        c = md4R1(c, d, a, b, x[6], 11);
        b = md4R1(b, c, d, a, x[7], 19);
        a = md4R1(a, b, c, d, x[8], 3);
        d = md4R1(d, a, b, c, x[9], 7);
        c = md4R1(c, d, a, b, x[10], 11);
        b = md4R1(b, c, d, a, x[11], 19);
        a = md4R1(a, b, c, d, x[12], 3);
        d = md4R1(d, a, b, c, x[13], 7);
        c = md4R1(c, d, a, b, x[14], 11);
        b = md4R1(b, c, d, a, x[15], 19);

        // Round 2
        a = md4R2(a, b, c, d, x[0], 3);
        d = md4R2(d, a, b, c, x[4], 5);
        c = md4R2(c, d, a, b, x[8], 9);
        b = md4R2(b, c, d, a, x[12], 13);
        a = md4R2(a, b, c, d, x[1], 3);
        d = md4R2(d, a, b, c, x[5], 5);
        c = md4R2(c, d, a, b, x[9], 9);
        b = md4R2(b, c, d, a, x[13], 13);
        a = md4R2(a, b, c, d, x[2], 3);
        d = md4R2(d, a, b, c, x[6], 5);
        c = md4R2(c, d, a, b, x[10], 9);
        b = md4R2(b, c, d, a, x[14], 13);
        a = md4R2(a, b, c, d, x[3], 3);
        d = md4R2(d, a, b, c, x[7], 5);
        c = md4R2(c, d, a, b, x[11], 9);
        b = md4R2(b, c, d, a, x[15], 13);

        // Round 3
        a = md4R3(a, b, c, d, x[0], 3);
        d = md4R3(d, a, b, c, x[8], 9);
        c = md4R3(c, d, a, b, x[4], 11);
        b = md4R3(b, c, d, a, x[12], 15);
        a = md4R3(a, b, c, d, x[2], 3);
        d = md4R3(d, a, b, c, x[10], 9);
        c = md4R3(c, d, a, b, x[6], 11);
        b = md4R3(b, c, d, a, x[14], 15);
        a = md4R3(a, b, c, d, x[1], 3);
        d = md4R3(d, a, b, c, x[9], 9);
        c = md4R3(c, d, a, b, x[5], 11);
        b = md4R3(b, c, d, a, x[13], 15);
        a = md4R3(a, b, c, d, x[3], 3);
        d = md4R3(d, a, b, c, x[11], 9);
        c = md4R3(c, d, a, b, x[7], 11);
        b = md4R3(b, c, d, a, x[15], 15);

        a0 +%= a;
        b0 +%= b;
        c0 +%= c;
        d0 +%= d;
        offset += 64;
    }

    let out: [16]u8 = undefined;
    std.mem.writeInt(u32, out[0..4], a0, .little);
    std.mem.writeInt(u32, out[4..8], b0, .little);
    std.mem.writeInt(u32, out[8..12], c0, .little);
    std.mem.writeInt(u32, out[12..16], d0, .little);
    return out;
}

fn rotl32(v: u32, s: u5): u32 {
    return (v << s) | (v >> (@as(u5, 0) -% s));
}

fn md4R1(a: u32, b: u32, c: u32, d: u32, xk: u32, s: u5): u32 {
    const f = (b & c) | ((~b) & d);
    return rotl32(a +% f +% xk, s);
}

fn md4R2(a: u32, b: u32, c: u32, d: u32, xk: u32, s: u5): u32 {
    const g = (b & c) | (b & d) | (c & d);
    return rotl32(a +% g +% xk +% 0x5A827999, s);
}

fn md4R3(a: u32, b: u32, c: u32, d: u32, xk: u32, s: u5): u32 {
    const h = b ^ c ^ d;
    return rotl32(a +% h +% xk +% 0x6ED9EBA1, s);
}

/// Compute NTLM NT password hash: MD4(UTF-16LE(password)).
pub fn computeNtlmPasswordHash(alloc: std.mem.Allocator, password: []const u8): ![16]u8 {
    let utf16 = try unsafe { alloc.alloc(u8, password.len * 2) };
    defer { unsafe { alloc.free(utf16); } }
    for (i of 0..password.len) {
        utf16[i * 2] = password[i];
        utf16[i * 2 + 1] = 0;
    }
    return try md4Digest(alloc, utf16);
}
