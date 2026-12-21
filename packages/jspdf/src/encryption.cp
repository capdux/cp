// Pure CP port of jsPDF 4.2.1 MD5, RC4, and PDF Standard Security Handler (PDF 1.4 / R=3 128-bit RC4).
const std = @import("std");
import { EncryptionPermissions, JsPdfError } from "./types.cp";
import { bytesToHex, hexToBytes } from "./utils.cp";

/// Standard PDF 32-byte password padding string (PDF Reference 1.4, Algorithm 3.2).
pub const PDF_ENCRYPTION_PADDING: [32]u8 = [
    0x28, 0xBF, 0x4E, 0x5E, 0x4E, 0x75, 0x8A, 0x41,
    0x64, 0x00, 0x4E, 0x56, 0xFF, 0xFA, 0x01, 0x08,
    0x2E, 0x2E, 0x00, 0xB6, 0xD0, 0x68, 0x3E, 0x80,
    0x2F, 0x0C, 0xA9, 0xFE, 0x64, 0x53, 0x69, 0x7A,
];

/// RFC 1321 MD5 streaming context (100% pure CP, matching jsPDF's md5cycle/md51/md5Bin).
pub struct Md5 {
    state: [4]u32,
    count: u64,
    buffer: [64]u8,

    pub static fn init(): Md5 {
        return .{
            .state = .{ 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476 },
            .count = 0,
            .buffer = [@as(u8, 0); 64],
        };
    }

    pub fn update(*_, input: []const u8) {
        let offset: usize = 0;
        let idx: usize = @intCast(_.count % 64);
        _.count += input.len;

        if (idx > 0) {
            const need = 64 - idx;
            if (input.len < need) {
                @memcpy(_.buffer[idx .. idx + input.len], input);
                return;
            }
            @memcpy(_.buffer[idx..64], input[0..need]);
            _.transform(&_.buffer);
            offset = need;
        }

        while (offset + 64 <= input.len) {
            _.transform(input[offset .. offset + 64][0..64]);
            offset += 64;
        }

        if (offset < input.len) {
            @memcpy(_.buffer[0 .. input.len - offset], input[offset..]);
        }
    }

    pub fn finalize(*_): [16]u8 {
        const bit_len: u64 = _.count * 8;
        let idx: usize = @intCast(_.count % 64);
        _.buffer[idx] = 0x80;
        idx += 1;

        if (idx > 56) {
            while (idx < 64) {
                _.buffer[idx] = 0;
                idx += 1;
            }
            _.transform(&_.buffer);
            idx = 0;
        }
        while (idx < 56) {
            _.buffer[idx] = 0;
            idx += 1;
        }

        std.mem.writeInt(u64, _.buffer[56..64], bit_len, .little);
        _.transform(&_.buffer);

        let digest: [16]u8 = undefined;
        std.mem.writeInt(u32, digest[0..4], _.state[0], .little);
        std.mem.writeInt(u32, digest[4..8], _.state[1], .little);
        std.mem.writeInt(u32, digest[8..12], _.state[2], .little);
        std.mem.writeInt(u32, digest[12..16], _.state[3], .little);
        return digest;
    }

    fn transform(*_, block: *const [64]u8) {
        let m: [16]u32 = undefined;
        let i: usize = 0;
        while (i < 16) {
            m[i] = std.mem.readInt(u32, block[i * 4 ..][0..4], .little);
            i += 1;
        }

        let a = _.state[0];
        let b = _.state[1];
        let c = _.state[2];
        let d = _.state[3];

        // Round 1
        a = md5Ff(a, b, c, d, m[0], 7, 0xd76aa478);
        d = md5Ff(d, a, b, c, m[1], 12, 0xe8c7b756);
        c = md5Ff(c, d, a, b, m[2], 17, 0x242070db);
        b = md5Ff(b, c, d, a, m[3], 22, 0xc1bdceee);
        a = md5Ff(a, b, c, d, m[4], 7, 0xf57c0faf);
        d = md5Ff(d, a, b, c, m[5], 12, 0x4787c62a);
        c = md5Ff(c, d, a, b, m[6], 17, 0xa8304613);
        b = md5Ff(b, c, d, a, m[7], 22, 0xfd469501);
        a = md5Ff(a, b, c, d, m[8], 7, 0x698098d8);
        d = md5Ff(d, a, b, c, m[9], 12, 0x8b44f7af);
        c = md5Ff(c, d, a, b, m[10], 17, 0xffff5bb1);
        b = md5Ff(b, c, d, a, m[11], 22, 0x895cd7be);
        a = md5Ff(a, b, c, d, m[12], 7, 0x6b901122);
        d = md5Ff(d, a, b, c, m[13], 12, 0xfd987193);
        c = md5Ff(c, d, a, b, m[14], 17, 0xa679438e);
        b = md5Ff(b, c, d, a, m[15], 22, 0x49b40821);

        // Round 2
        a = md5Gg(a, b, c, d, m[1], 5, 0xf61e2562);
        d = md5Gg(d, a, b, c, m[6], 9, 0xc040b340);
        c = md5Gg(c, d, a, b, m[11], 14, 0x265e5a51);
        b = md5Gg(b, c, d, a, m[0], 20, 0xe9b6c7aa);
        a = md5Gg(a, b, c, d, m[5], 5, 0xd62f105d);
        d = md5Gg(d, a, b, c, m[10], 9, 0x02441453);
        c = md5Gg(c, d, a, b, m[15], 14, 0xd8a1e681);
        b = md5Gg(b, c, d, a, m[4], 20, 0xe7d3fbc8);
        a = md5Gg(a, b, c, d, m[9], 5, 0x21e1cde6);
        d = md5Gg(d, a, b, c, m[14], 9, 0xc33707d6);
        c = md5Gg(c, d, a, b, m[3], 14, 0xf4d50d87);
        b = md5Gg(b, c, d, a, m[8], 20, 0x455a14ed);
        a = md5Gg(a, b, c, d, m[13], 5, 0xa9e3e905);
        d = md5Gg(d, a, b, c, m[2], 9, 0xfcefa3f8);
        c = md5Gg(c, d, a, b, m[7], 14, 0x676f02d9);
        b = md5Gg(b, c, d, a, m[12], 20, 0x8d2a4c8a);

        // Round 3
        a = md5Hh(a, b, c, d, m[5], 4, 0xfffa3942);
        d = md5Hh(d, a, b, c, m[8], 11, 0x8771f681);
        c = md5Hh(c, d, a, b, m[11], 16, 0x6d9d6122);
        b = md5Hh(b, c, d, a, m[14], 23, 0xfde5380c);
        a = md5Hh(a, b, c, d, m[1], 4, 0xa4beea44);
        d = md5Hh(d, a, b, c, m[4], 11, 0x4bdecfa9);
        c = md5Hh(c, d, a, b, m[7], 16, 0xf6bb4b60);
        b = md5Hh(b, c, d, a, m[10], 23, 0xbebfbc70);
        a = md5Hh(a, b, c, d, m[13], 4, 0x289b7ec6);
        d = md5Hh(d, a, b, c, m[0], 11, 0xeaa127fa);
        c = md5Hh(c, d, a, b, m[3], 16, 0xd4ef3085);
        b = md5Hh(b, c, d, a, m[6], 23, 0x04881d05);
        a = md5Hh(a, b, c, d, m[9], 4, 0xd9d4d039);
        d = md5Hh(d, a, b, c, m[12], 11, 0xe6db99e5);
        c = md5Hh(c, d, a, b, m[15], 16, 0x1fa27cf8);
        b = md5Hh(b, c, d, a, m[2], 23, 0xc4ac5665);

        // Round 4
        a = md5Ii(a, b, c, d, m[0], 6, 0xf4292244);
        d = md5Ii(d, a, b, c, m[7], 10, 0x432aff97);
        c = md5Ii(c, d, a, b, m[14], 15, 0xab9423a7);
        b = md5Ii(b, c, d, a, m[5], 21, 0xfc93a039);
        a = md5Ii(a, b, c, d, m[12], 6, 0x655b59c3);
        d = md5Ii(d, a, b, c, m[3], 10, 0x8f0ccc92);
        c = md5Ii(c, d, a, b, m[10], 15, 0xffeff47d);
        b = md5Ii(b, c, d, a, m[1], 21, 0x85845dd1);
        a = md5Ii(a, b, c, d, m[8], 6, 0x6fa87e4f);
        d = md5Ii(d, a, b, c, m[15], 10, 0xfe2ce6e0);
        c = md5Ii(c, d, a, b, m[6], 15, 0xa3014314);
        b = md5Ii(b, c, d, a, m[13], 21, 0x4e0811a1);
        a = md5Ii(a, b, c, d, m[4], 6, 0xf7537e82);
        d = md5Ii(d, a, b, c, m[11], 10, 0xbd3af235);
        c = md5Ii(c, d, a, b, m[2], 15, 0x2ad7d2bb);
        b = md5Ii(b, c, d, a, m[9], 21, 0xeb86d391);

        _.state[0] = _.state[0] +% a;
        _.state[1] = _.state[1] +% b;
        _.state[2] = _.state[2] +% c;
        _.state[3] = _.state[3] +% d;
    }
}

fn md5Cmn(q: u32, a: u32, b: u32, x: u32, s: u5, t: u32): u32 {
    const sum = a +% q +% x +% t;
    return std.math.rotl(u32, sum, s) +% b;
}

fn md5Ff(a: u32, b: u32, c: u32, d: u32, x: u32, s: u5, t: u32): u32 {
    return md5Cmn((b & c) | ((~b) & d), a, b, x, s, t);
}

fn md5Gg(a: u32, b: u32, c: u32, d: u32, x: u32, s: u5, t: u32): u32 {
    return md5Cmn((b & d) | (c & (~d)), a, b, x, s, t);
}

fn md5Hh(a: u32, b: u32, c: u32, d: u32, x: u32, s: u5, t: u32): u32 {
    return md5Cmn(b ^ c ^ d, a, b, x, s, t);
}

fn md5Ii(a: u32, b: u32, c: u32, d: u32, x: u32, s: u5, t: u32): u32 {
    return md5Cmn(c ^ (b | (~d)), a, b, x, s, t);
}

/// Compute 16-byte raw MD5 digest.
pub fn md5Bytes(data: []const u8): [16]u8 {
    let ctx = Md5.init();
    ctx.update(data);
    return ctx.finalize();
}

/// Compute 32-char lowercase hexadecimal MD5 digest.
pub fn md5Hex(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    const digest = md5Bytes(data);
    return bytesToHex(alloc, &digest);
}

/// RC4 stream cipher (symmetric encrypt/decrypt, matching jsPDF `rc4`).
pub fn rc4(alloc: std.mem.Allocator, key: []const u8, data: []const u8): ![]u8 {
    if (key.len == 0) return JsPdfError.EncryptionFailed;
    let s: [256]u8 = undefined;
    let i: usize = 0;
    while (i < 256) {
        s[i] = @intCast(i);
        i += 1;
    }

    // Key-scheduling algorithm (KSA)
    let j: usize = 0;
    i = 0;
    while (i < 256) {
        j = (j + s[i] + key[i % key.len]) & 0xFF;
        const tmp = s[i];
        s[i] = s[j];
        s[j] = tmp;
        i += 1;
    }

    // Pseudo-random generation algorithm (PRGA)
    let out = try unsafe { alloc.alloc(u8, data.len) };
    let a: usize = 0;
    let b: usize = 0;
    let idx: usize = 0;
    while (idx < data.len) {
        a = (a + 1) & 0xFF;
        b = (b + s[a]) & 0xFF;
        const tmp = s[a];
        s[a] = s[b];
        s[b] = tmp;
        const k = s[(@as(usize, s[a]) + @as(usize, s[b])) & 0xFF];
        out[idx] = data[idx] ^ k;
        idx += 1;
    }
    return out;
}

/// In-place RC4 transformation into an existing buffer.
pub fn rc4InPlace(key: []const u8, buf: []u8) {
    if (key.len == 0) return;
    let s: [256]u8 = undefined;
    let i: usize = 0;
    while (i < 256) {
        s[i] = @intCast(i);
        i += 1;
    }
    let j: usize = 0;
    i = 0;
    while (i < 256) {
        j = (j + s[i] + key[i % key.len]) & 0xFF;
        const tmp = s[i];
        s[i] = s[j];
        s[j] = tmp;
        i += 1;
    }
    let a: usize = 0;
    let b: usize = 0;
    let idx: usize = 0;
    while (idx < buf.len) {
        a = (a + 1) & 0xFF;
        b = (b + s[a]) & 0xFF;
        const tmp = s[a];
        s[a] = s[b];
        s[b] = tmp;
        const k = s[(@as(usize, s[a]) + @as(usize, s[b])) & 0xFF];
        buf[idx] ^= k;
        idx += 1;
    }
}

/// Pad or truncate a password to 32 bytes using PDF_ENCRYPTION_PADDING.
pub fn padPdfPassword(password: []const u8): [32]u8 {
    let padded: [32]u8 = undefined;
    const copy_len = @min(password.len, 32);
    if (copy_len > 0) {
        @memcpy(padded[0..copy_len], password[0..copy_len]);
    }
    if (copy_len < 32) {
        @memcpy(padded[copy_len..32], PDF_ENCRYPTION_PADDING[0 .. 32 - copy_len]);
    }
    return padded;
}

/// PDF Standard Security Handler (V=2, R=3, 128-bit RC4) matching jsPDF `PDFSecurity`.
pub struct PdfSecurity {
    permissions: i32,
    encryption_key: [16]u8,
    owner_key: [32]u8,
    user_key: [32]u8,
    file_id_bytes: [16]u8,

    /// Construct a PdfSecurity handler from permissions, user/owner passwords, and 32-char hex fileId.
    pub static fn init(
        alloc: std.mem.Allocator,
        perms: EncryptionPermissions,
        user_password: []const u8,
        owner_password: []const u8,
        file_id_hex: []const u8,
    ): !PdfSecurity {
        const p_val = perms.toPdfFlags();
        const owner_pw = if (owner_password.len == 0) user_password else owner_password;

        // Decode fileId hex to 16 bytes
        let file_id: [16]u8 = [0; 16];
        const decoded_id = hexToBytes(alloc, file_id_hex) catch &.{};
        defer if (decoded_id.len > 0) unsafe { alloc.free(decoded_id); }
        const id_copy = @min(decoded_id.len, 16);
        if (id_copy > 0) {
            @memcpy(file_id[0..id_copy], decoded_id[0..id_copy]);
        }

        // Algorithm 3.3: Compute Owner Key (/O)
        const padded_owner = padPdfPassword(owner_pw);
        let owner_hash = md5Bytes(&padded_owner);
        // R=3: 50 additional MD5 rounds
        let round: usize = 0;
        while (round < 50) {
            owner_hash = md5Bytes(&owner_hash);
            round += 1;
        }

        let owner_key = padPdfPassword(user_password);
        let iter: u8 = 0;
        while (iter < 20) {
            let iter_key: [16]u8 = undefined;
            let k: usize = 0;
            while (k < 16) {
                iter_key[k] = owner_hash[k] ^ iter;
                k += 1;
            }
            rc4InPlace(&iter_key, &owner_key);
            iter += 1;
        }

        // Algorithm 3.2: Compute Encryption Key
        const padded_user = padPdfPassword(user_password);
        let p_bytes: [4]u8 = undefined;
        std.mem.writeInt(i32, &p_bytes, p_val, .little);

        let md = Md5.init();
        md.update(&padded_user);
        md.update(&owner_key);
        md.update(&p_bytes);
        md.update(&file_id);
        let enc_key = md.finalize();

        // R=3: 50 additional MD5 rounds on key
        round = 0;
        while (round < 50) {
            enc_key = md5Bytes(&enc_key);
            round += 1;
        }

        // Algorithm 3.5: Compute User Key (/U) for R=3
        let u_md = Md5.init();
        u_md.update(&PDF_ENCRYPTION_PADDING);
        u_md.update(&file_id);
        let u_hash = u_md.finalize();

        iter = 0;
        while (iter < 20) {
            let iter_key: [16]u8 = undefined;
            let k: usize = 0;
            while (k < 16) {
                iter_key[k] = enc_key[k] ^ iter;
                k += 1;
            }
            rc4InPlace(&iter_key, &u_hash);
            iter += 1;
        }

        let user_key: [32]u8 = [0; 32];
        @memcpy(user_key[0..16], &u_hash);

        return .{
            .permissions = p_val,
            .encryption_key = enc_key,
            .owner_key = owner_key,
            .user_key = user_key,
            .file_id_bytes = file_id,
        };
    }

    /// Derive per-object RC4 key (Algorithm 3.1) for object `obj_id` (generation 0).
    pub fn deriveObjectKey(obj_id: u32): [16]u8 {
        let input: [21]u8 = undefined;
        @memcpy(input[0..16], &_.encryption_key);
        input[16] = @truncate(obj_id & 0xFF);
        input[17] = @truncate((obj_id >> 8) & 0xFF);
        input[18] = @truncate((obj_id >> 16) & 0xFF);
        input[19] = 0; // generation low byte
        input[20] = 0; // generation high byte
        return md5Bytes(&input);
    }

    /// Encrypt or decrypt bytes belonging to PDF object `obj_id`.
    pub fn encryptObject(alloc: std.mem.Allocator, obj_id: u32, data: []const u8): ![]u8 {
        const obj_key = _.deriveObjectKey(obj_id);
        return rc4(alloc, &obj_key, data);
    }

    /// Encrypt bytes and return uppercase hex string suitable for `<...>` PDF hex string.
    pub fn encryptObjectHex(alloc: std.mem.Allocator, obj_id: u32, data: []const u8): ![]u8 {
        const cipher = try _.encryptObject(alloc, obj_id, data);
        defer { unsafe { alloc.free(cipher); } }
        return bytesToHex(alloc, cipher);
    }

    /// Serialize PDF `/Encrypt` dictionary object body.
    pub fn toEncryptDict(alloc: std.mem.Allocator): ![]u8 {
        const o_hex = try bytesToHex(alloc, &_.owner_key);
        defer { unsafe { alloc.free(o_hex); } }
        const u_hex = try bytesToHex(alloc, &_.user_key);
        defer { unsafe { alloc.free(u_hex); } }
        return std.fmt.allocPrint(
            alloc,
            "<< /Filter /Standard /V 2 /R 3 /Length 128 /P {d} /O <{s}> /U <{s}> >>",
            .{ _.permissions, o_hex, u_hex },
        );
    }
}
