// packages/scrypt/src/pbkdf2.cp — SHA-256, HMAC-SHA256, PBKDF2-HMAC-SHA256 & constant-time compare via std.crypto

const std = @import("std");

pub const Sha256 = std.crypto.hash.sha2.Sha256;
pub const HmacSha256 = std.crypto.auth.hmac.sha2.HmacSha256;

pub fn sha256(data: []const u8, out: []u8) {
    let digest: [32]u8 = [0; 32];
    Sha256.hash(data, &digest, .{});
    const n = @min(out.len, 32);
    @memcpy(out[0..n], digest[0..n]);
}

pub fn hmacSha256(key: []const u8, msg: []const u8, out: []u8) {
    let mac: [32]u8 = [0; 32];
    HmacSha256.create(&mac, msg, key);
    const n = @min(out.len, 32);
    @memcpy(out[0..n], mac[0..n]);
}

pub fn pbkdf2HmacSha256(password: []const u8, salt: []const u8, rounds: u32, output: []u8) {
    if (output.len == 0 || rounds == 0) return;
    std.crypto.pwhash.pbkdf2(output, password, salt, rounds, HmacSha256) catch {};
}

pub fn ctEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let diff: u8 = 0;
    for (i of 0..a.len) diff |= a[i] ^ b[i];
    return diff == 0;
}
