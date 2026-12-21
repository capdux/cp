// Source: npm/iron-webcrypto@2.0.0 (https://github.com/brc-dd/iron-webcrypto, MIT) | Upstream LOC: 219 -> CP LOC: 254 (116.0%)
const std = @import("std");
import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";
import { hmacSha256Raw, fillRandom, aeadSecureZero } from "cap:crypto";

pub const MAC_FORMAT_VERSION: []const u8 = "2";
pub const MAC_PREFIX: []const u8 = "Fe26.2";

pub err IronError {
    EmptyPassword, PasswordTooShort, KeyTooSmall, MissingSalt, InvalidPasswordId,
    InvalidSealFormat, WrongMacPrefix, InvalidExpiration, ExpiredSeal, BadHmac,
    InvalidIvLength, InvalidCiphertext, InvalidPadding, PasswordNotFound, OutOfMemory,
}

pub enum AlgorithmKind {
    Aes256Cbc, Aes128Ctr, Sha256,
    pub fn keyBytes(): usize { return if (_ == AlgorithmKind.Aes128Ctr) 16 else 32; }
    pub fn hasIv(): bool { return _ != AlgorithmKind.Sha256; }
}

pub struct KeyOptions {
    algorithm: AlgorithmKind = AlgorithmKind.Aes256Cbc;
    salt_bits: usize = 256;
    iterations: u32 = 1;
    min_password_length: usize = 32;
    salt: ([]const u8)? = null;
    iv: ([]const u8)? = null;
}

pub struct SealOptions {
    encryption: KeyOptions = KeyOptions { algorithm: AlgorithmKind.Aes256Cbc };
    integrity: KeyOptions = KeyOptions { algorithm: AlgorithmKind.Sha256 };
    ttl: i64 = 0;
    timestamp_skew_sec: i64 = 60;
    localtime_offset_msec: i64 = 0;
    pub static fn defaults(): SealOptions { return SealOptions {}; }
}

pub struct PasswordSpec {
    id: []const u8 = "";
    encryption: []const u8;
    integrity: []const u8;
    is_raw_key: bool = false;
    pub static fn fromSecret(secret: []const u8): PasswordSpec { return PasswordSpec { encryption: secret, integrity: secret }; }
    pub static fn withId(id: []const u8, secret: []const u8): PasswordSpec { return PasswordSpec { id: id, encryption: secret, integrity: secret }; }
}

pub struct GeneratedKey {
    key: [32]u8 = [0; 32];
    key_len: usize = 32;
    iv: [16]u8 = [0; 16];
    has_iv: bool = false;
    salt: []u8;
    pub fn deinit(*_, alloc: std.mem.Allocator) { aeadSecureZero(&_.key); aeadSecureZero(&_.iv); unsafe { alloc.free(_.salt); } }
}

pub struct EncryptResult {
    encrypted: []u8;
    key: GeneratedKey;
    pub fn deinit(*_, alloc: std.mem.Allocator) { unsafe { alloc.free(_.encrypted); } _.key.deinit(alloc); }
}

pub struct HmacResult {
    digest: []u8;
    salt: []u8;
    pub fn deinit(*_, alloc: std.mem.Allocator) { unsafe { alloc.free(_.digest); } unsafe { alloc.free(_.salt); } }
}

pub fn randomBits(alloc: std.mem.Allocator, bits: usize): ![]u8 {
    const out = try unsafe { alloc.alloc(u8, bits / 8) };
    fillRandom(out);
    return out;
}

fn bytesToHexAlloc(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    const hex_chars = "0123456789abcdef";
    let out = try unsafe { alloc.alloc(u8, data.len * 2) };
    for (i of 0..data.len) { out[i * 2] = hex_chars[data[i] >> 4]; out[i * 2 + 1] = hex_chars[data[i] & 0x0f]; }
    return out;
}

pub fn generateKey(alloc: std.mem.Allocator, password: []const u8, is_raw: bool, opts: KeyOptions): !GeneratedKey {
    if (password.len == 0) return IronError.EmptyPassword;
    const key_len = opts.algorithm.keyBytes();
    let res = GeneratedKey { key_len: key_len, has_iv: opts.algorithm.hasIv(), salt: &.{} };
    if (res.has_iv) {
        if (iv_in := opts.iv) {
            if (iv_in.len != 16) return IronError.InvalidIvLength;
            @memcpy(&res.iv, iv_in[0..16]);
        } else fillRandom(&res.iv);
    }
    if (is_raw) {
        if (password.len < key_len) return IronError.KeyTooSmall;
        @memcpy(res.key[0..key_len], password[0..key_len]);
        res.salt = try unsafe { alloc.dupe(u8, "") };
        return res;
    }
    if (password.len < opts.min_password_length) return IronError.PasswordTooShort;
    const salt = if (s := opts.salt) try unsafe { alloc.dupe(u8, s) } else blk: {
        if (opts.salt_bits == 0) return IronError.MissingSalt;
        const rnd = try randomBits(alloc, opts.salt_bits);
        defer { unsafe { alloc.free(rnd); } }
        break :blk try bytesToHexAlloc(alloc, rnd);
    };
    errdefer { unsafe { alloc.free(salt); } }
    std.crypto.pwhash.pbkdf2(res.key[0..key_len], password, salt, opts.iterations, std.crypto.auth.hmac.HmacSha1) catch return IronError.KeyTooSmall;
    res.salt = salt;
    return res;
}

fn aes256CbcEncrypt(alloc: std.mem.Allocator, key: [32]u8, iv: [16]u8, data: []const u8): ![]u8 {
    const pad_len: usize = 16 - (data.len % 16);
    const total = data.len + pad_len;
    let out = try unsafe { alloc.alloc(u8, total) };
    const ctx = std.crypto.core.aes.Aes256.initEnc(key);
    let prev: [16]u8 = iv;
    let off: usize = 0;
    while (off < total) : (off += 16) {
        let block: [16]u8 = undefined;
        let j: usize = 0; while (j < 16) : (j += 1) block[j] = (if (off + j < data.len) data[off + j] else @as(u8, @intCast(pad_len))) ^ prev[j];
        let enc_blk: [16]u8 = undefined;
        ctx.encrypt(&enc_blk, &block);
        @memcpy(out[off .. off + 16], &enc_blk);
        prev = enc_blk;
    }
    return out;
}

fn aes256CbcDecrypt(alloc: std.mem.Allocator, key: [32]u8, iv: [16]u8, data: []const u8): ![]u8 {
    if (data.len == 0 || (data.len % 16) != 0) return IronError.InvalidCiphertext;
    let buf = try unsafe { alloc.alloc(u8, data.len) };
    errdefer { unsafe { alloc.free(buf); } }
    const ctx = std.crypto.core.aes.Aes256.initDec(key);
    let prev: [16]u8 = iv;
    let off: usize = 0;
    while (off < data.len) : (off += 16) {
        let cipher_blk: [16]u8 = data[off .. off + 16][0..16].*;
        let dec_blk: [16]u8 = undefined;
        ctx.decrypt(&dec_blk, &cipher_blk);
        let j: usize = 0; while (j < 16) : (j += 1) buf[off + j] = dec_blk[j] ^ prev[j];
        prev = cipher_blk;
    }
    const pad_len: usize = buf[data.len - 1];
    if (pad_len == 0 || pad_len > 16 || pad_len > data.len) return IronError.InvalidPadding;
    let jp: usize = 0;
    while (jp < pad_len) : (jp += 1) { if (buf[data.len - 1 - jp] != @as(u8, @intCast(pad_len))) return IronError.InvalidPadding; }
    const plain = try unsafe { alloc.dupe(u8, buf[0 .. data.len - pad_len]) };
    unsafe { alloc.free(buf); }
    return plain;
}

fn aes128CtrCrypt(alloc: std.mem.Allocator, key: [16]u8, iv: [16]u8, data: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, data.len) };
    const ctx = std.crypto.core.aes.Aes128.initEnc(key);
    let ctr: [16]u8 = [0; 16];
    @memcpy(&ctr, &iv);
    let off: usize = 0;
    while (off < data.len) : (off += 16) {
        let ks: [16]u8 = undefined;
        ctx.encrypt(&ks, &ctr);
        const take = @min(@as(usize, 16), data.len - off);
        let jk: usize = 0;
        while (jk < take) : (jk += 1) out[off + jk] = data[off + jk] ^ ks[jk];
        let k: usize = 16;
        while (k > 0) { k -= 1; ctr[k] = ctr[k] +% 1; if (ctr[k] != 0) break; }
    }
    return out;
}

pub fn encrypt(alloc: std.mem.Allocator, password: []const u8, is_raw: bool, opts: KeyOptions, data: []const u8): !EncryptResult {
    let key = try generateKey(alloc, password, is_raw, opts);
    errdefer key.deinit(alloc);
    const encrypted = switch (opts.algorithm) {
        .Aes256Cbc => try aes256CbcEncrypt(alloc, key.key, key.iv, data),
        .Aes128Ctr => try aes128CtrCrypt(alloc, key.key[0..16].*, key.iv, data),
        .Sha256 => return IronError.InvalidCiphertext,
    };
    return EncryptResult { encrypted: encrypted, key: key };
}

pub fn decrypt(alloc: std.mem.Allocator, password: []const u8, is_raw: bool, opts: KeyOptions, data: []const u8): ![]u8 {
    let key = try generateKey(alloc, password, is_raw, opts);
    defer key.deinit(alloc);
    return switch (opts.algorithm) {
        .Aes256Cbc => try aes256CbcDecrypt(alloc, key.key, key.iv, data),
        .Aes128Ctr => try aes128CtrCrypt(alloc, key.key[0..16].*, key.iv, data),
        .Sha256 => return IronError.InvalidCiphertext,
    };
}

pub fn hmacWithPassword(alloc: std.mem.Allocator, password: []const u8, is_raw: bool, opts: KeyOptions, data: []const u8): !HmacResult {
    let key = try generateKey(alloc, password, is_raw, opts);
    defer aeadSecureZero(&key.key);
    let mac_raw: [32]u8 = undefined;
    hmacSha256Raw(&mac_raw, key.key[0..key.key_len], data);
    return HmacResult { digest: try encodeAlloc(alloc, &mac_raw, Base64Variant.UrlSafeNoPad), salt: key.salt };
}

fn isValidPasswordId(id: []const u8): bool {
    for (c of id) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return false;
    }
    return true;
}

pub fn seal(alloc: std.mem.Allocator, payload: []const u8, pass: PasswordSpec, opts: SealOptions, now_ms: i64): ![]u8 {
    if (pass.id.len > 0 && !isValidPasswordId(pass.id)) return IronError.InvalidPasswordId;
    const now = now_ms + opts.localtime_offset_msec;
    let enc = try encrypt(alloc, pass.encryption, pass.is_raw_key, opts.encryption, payload);
    defer enc.deinit(alloc);
    const iv_b64 = try encodeAlloc(alloc, &enc.key.iv, Base64Variant.UrlSafeNoPad);
    defer { unsafe { alloc.free(iv_b64); } }
    const ct_b64 = try encodeAlloc(alloc, enc.encrypted, Base64Variant.UrlSafeNoPad);
    defer { unsafe { alloc.free(ct_b64); } }
    const exp_str = if (opts.ttl > 0) try std.fmt.allocPrint(alloc, "{d}", .{ now + opts.ttl }) else try unsafe { alloc.dupe(u8, "") };
    defer { unsafe { alloc.free(exp_str); } }
    const mac_base = try std.mem.concat(alloc, u8, &.{ MAC_PREFIX, "*", pass.id, "*", enc.key.salt, "*", iv_b64, "*", ct_b64, "*", exp_str });
    defer { unsafe { alloc.free(mac_base); } }
    let mac = try hmacWithPassword(alloc, pass.integrity, pass.is_raw_key, opts.integrity, mac_base);
    defer mac.deinit(alloc);
    return try std.mem.concat(alloc, u8, &.{ mac_base, "*", mac.salt, "*", mac.digest });
}

pub fn unseal(alloc: std.mem.Allocator, sealed: []const u8, pass: PasswordSpec, opts: SealOptions, now_ms: i64): ![]u8 {
    const now = now_ms + opts.localtime_offset_msec;
    let parts: [8][]const u8 = undefined;
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, sealed, '*');
    while (p := it.next()) { if (count >= 8) return IronError.InvalidSealFormat; parts[count] = p; count += 1; }
    if (count != 8) return IronError.InvalidSealFormat;
    if (!std.mem.eql(u8, parts[0], MAC_PREFIX)) return IronError.WrongMacPrefix;
    if (parts[5].len > 0) {
        if (parts[5][0] < '1' || parts[5][0] > '9') return IronError.InvalidExpiration;
        const exp = std.fmt.parseInt(i64, parts[5], 10) catch return IronError.InvalidExpiration;
        if (exp <= now - opts.timestamp_skew_sec * 1000) return IronError.ExpiredSeal;
    }
    const mac_base = try std.mem.concat(alloc, u8, &.{ parts[0], "*", parts[1], "*", parts[2], "*", parts[3], "*", parts[4], "*", parts[5] });
    defer { unsafe { alloc.free(mac_base); } }
    let int_opts = opts.integrity;
    int_opts.salt = parts[6];
    let int_key = try generateKey(alloc, pass.integrity, pass.is_raw_key, int_opts);
    defer int_key.deinit(alloc);
    let expected_mac: [32]u8 = undefined;
    hmacSha256Raw(&expected_mac, int_key.key[0..int_key.key_len], mac_base);
    const got_mac = decodeAlloc(alloc, parts[7], Base64Variant.UrlSafeNoPad) catch return IronError.BadHmac;
    defer { unsafe { alloc.free(got_mac); } }
    if (got_mac.len != 32 || !std.crypto.timing_safe.eql([32]u8, expected_mac, got_mac[0..32].*)) return IronError.BadHmac;
    const iv_bytes = decodeAlloc(alloc, parts[3], Base64Variant.UrlSafeNoPad) catch return IronError.InvalidIvLength;
    defer { unsafe { alloc.free(iv_bytes); } }
    const ct_bytes = decodeAlloc(alloc, parts[4], Base64Variant.UrlSafeNoPad) catch return IronError.InvalidCiphertext;
    defer { unsafe { alloc.free(ct_bytes); } }
    let enc_opts = opts.encryption;
    enc_opts.salt = parts[2];
    enc_opts.iv = iv_bytes;
    return try decrypt(alloc, pass.encryption, pass.is_raw_key, enc_opts, ct_bytes);
}
