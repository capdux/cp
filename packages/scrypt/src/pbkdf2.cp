// packages/scrypt/src/pbkdf2.cp — SHA-256, HMAC-SHA256, PBKDF2-HMAC-SHA256 & constant-time compare via cap:crypto

import { sha256Raw, hmacSha256Raw, pbkdf2Into } from "cap:crypto";

pub fn sha256(data: []const u8, out: []u8) {
    let digest: [32]u8 = [0; 32];
    sha256Raw(&digest, data);
    const n = @min(out.len, 32);
    @memcpy(out[0..n], digest[0..n]);
}

pub fn hmacSha256(key: []const u8, msg: []const u8, out: []u8) {
    let mac: [32]u8 = [0; 32];
    hmacSha256Raw(&mac, key, msg);
    const n = @min(out.len, 32);
    @memcpy(out[0..n], mac[0..n]);
}

pub fn pbkdf2HmacSha256(password: []const u8, salt: []const u8, rounds: u32, output: []u8) {
    if (output.len == 0 || rounds == 0) return;
    * = pbkdf2Into(output, password, salt, rounds);
}

pub fn ctEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    for (i of 0..a.len) diff |= a[i] ^ b[i];
    return diff == 0;
}