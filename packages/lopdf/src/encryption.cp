// PDF Encryption subsystem: RC4 stream cipher, PKCS#5 padding, Permissions bitflags,
// Standard Security Handler V1/V2/V4 MD5 key derivation & object key computation
// Ported from crates.io/lopdf@0.48.0 src/encryption/{rc4,pkcs5,algorithms,crypt_filters}.rs & encryption.rs
const std = @import("std");
import { PdfErr, ObjectId } from "./object.cp";

// Standard PDF 32-byte password padding string (ISO 32000-1 Table 21)
pub const PDF_PASSWORD_PADDING: [32]u8 = [
    0x28, 0xBF, 0x4E, 0x5E, 0x4E, 0x75, 0x8A, 0x41,
    0x64, 0x00, 0x4E, 0x56, 0xFF, 0xFA, 0x01, 0x08,
    0x2E, 0x2E, 0x00, 0xB6, 0xD0, 0x68, 0x3E, 0x80,
    0x2F, 0x0C, 0xA9, 0xFE, 0x64, 0x53, 0x69, 0x7A,
];

// RC4 (ARC4) stream cipher
pub struct Rc4 {
    pub s: [256]u8 = [0; 256];
    pub i: u8 = 0;
    pub j: u8 = 0;

    pub static fn init(key: []const u8): Rc4 {
        let rc = Rc4{};
        let k: usize = 0;
        while (k < 256) {
            rc.s[k] = k as u8;
            k += 1;
        }
        let j: u8 = 0;
        k = 0;
        while (k < 256) {
            const kb = if (key.len > 0) key[k % key.len] else 0;
            j = j +% rc.s[k] +% kb;
            const tmp = rc.s[k];
            rc.s[k] = rc.s[j as usize];
            rc.s[j as usize] = tmp;
            k += 1;
        }
        return rc;
    }

    pub fn applyInPlace(*_, data: []u8) {
        let idx: usize = 0;
        while (idx < data.len) {
            _.i = _.i +% 1;
            _.j = _.j +% _.s[_.i as usize];
            const tmp = _.s[_.i as usize];
            _.s[_.i as usize] = _.s[_.j as usize];
            _.s[_.j as usize] = tmp;
            const k_idx = _.s[_.i as usize] +% _.s[_.j as usize];
            data[idx] ^= _.s[k_idx as usize];
            idx += 1;
        }
    }

    pub static fn cryptAlloc(alloc: std.mem.Allocator, key: []const u8, data: []const u8): ![]u8 {
        let out = unsafe { alloc.dupe(u8, data) }?;
        let cipher = Rc4.init(key);
        cipher.applyInPlace(out);
        return out;
    }
}

// PKCS#5 / PKCS#7 padding & unpadding
pub fn pkcs5Pad(alloc: std.mem.Allocator, data: []const u8, block_size: usize): ![]u8 {
    if (block_size == 0 || block_size > 255) {
        return PdfErr.UnsupportedEncryption;
    }
    const pad_len = block_size - (data.len % block_size);
    let out = unsafe { alloc.alloc(u8, data.len + pad_len) }?;
    @memcpy(out[0..data.len], data);
    @memset(out[data.len..], pad_len as u8);
    return out;
}

pub fn pkcs5Unpad(data: []const u8, block_size: usize): ![]const u8 {
    if (data.len == 0 || (data.len % block_size) != 0) {
        return PdfErr.DecryptionFailed;
    }
    const pad_len = data[data.len - 1] as usize;
    if (pad_len == 0 || pad_len > block_size || pad_len > data.len) {
        return PdfErr.DecryptionFailed;
    }
    let i = data.len - pad_len;
    while (i < data.len) {
        if (data[i] != (pad_len as u8)) {
            return PdfErr.DecryptionFailed;
        }
        i += 1;
    }
    return data[0..(data.len - pad_len)];
}

// PDF User Access Permissions bitmask (ISO 32000-1 Table 22)
pub struct Permissions {
    pub bits: u32 = 0xfffffffc;

    pub const PRINTABLE: u32 = 1 << 2;
    pub const MODIFIABLE: u32 = 1 << 3;
    pub const COPYABLE: u32 = 1 << 4;
    pub const ADD_AND_MODIFY_ANNOTATIONS: u32 = 1 << 5;
    pub const FILLABLE: u32 = 1 << 8;
    pub const COPYABLE_FOR_ACCESSIBILITY: u32 = 1 << 9;
    pub const ASSEMBLABLE: u32 = 1 << 10;
    pub const PRINTABLE_IN_HIGH_QUALITY: u32 = 1 << 11;

    pub static fn all(): Permissions {
        return Permissions{ bits: 0xfffffffc };
    }

    pub static fn fromBits(b: u32): Permissions {
        return Permissions{ bits: b };
    }

    pub fn canPrint(): bool { return (_.bits & Permissions.PRINTABLE) != 0; }
    pub fn canModify(): bool { return (_.bits & Permissions.MODIFIABLE) != 0; }
    pub fn canCopy(): bool { return (_.bits & Permissions.COPYABLE) != 0; }
    pub fn canAnnotate(): bool { return (_.bits & Permissions.ADD_AND_MODIFY_ANNOTATIONS) != 0; }
    pub fn canFillForms(): bool { return (_.bits & Permissions.FILLABLE) != 0; }
}

// Pad or truncate a password to 32 bytes using PDF_PASSWORD_PADDING
pub fn padPdfPassword(password: []const u8): [32]u8 {
    let out: [32]u8 = [0; 32];
    const copy_len = if (password.len < 32) password.len else 32;
    @memcpy(out[0..copy_len], password[0..copy_len]);
    if (copy_len < 32) {
        @memcpy(out[copy_len..32], PDF_PASSWORD_PADDING[0..(32 - copy_len)]);
    }
    return out;
}

// Algorithm 2 (ISO 32000-1 7.6.3.3): Compute encryption key for Revision 2/3/4 (MD5)
pub fn computeFileEncryptionKey(
    password: []const u8,
    owner_entry: [32]u8,
    permissions: i32,
    file_id: []const u8,
    revision: u32,
    key_len_bytes: usize,
    encrypt_metadata: bool,
): [16]u8 {
    const padded = padPdfPassword(password);
    let md5 = std.crypto.hash.Md5.init(.{});
    md5.update(&padded);
    md5.update(&owner_entry);
    let perm_le: [4]u8 = [0; 4];
    std.mem.writeInt(i32, &perm_le, permissions, .little);
    md5.update(&perm_le);
    md5.update(file_id);
    if (revision >= 4 && !encrypt_metadata) {
        const ff: [4]u8 = [ 0xff, 0xff, 0xff, 0xff ];
        md5.update(&ff);
    }
    let digest: [16]u8 = [0; 16];
    md5.final(&digest);

    const eff_len = if (key_len_bytes <= 16) key_len_bytes else 16;
    if (revision >= 3) {
        let round: usize = 0;
        while (round < 50) {
            let h = std.crypto.hash.Md5.init(.{});
            h.update(digest[0..eff_len]);
            h.final(&digest);
            round += 1;
        }
    }
    return digest;
}

// Algorithm 1 (ISO 32000-1 7.6.2): Compute per-object RC4/AES encryption key
pub fn computeObjectKey(
    file_key: []const u8,
    obj_id: ObjectId,
    is_aes: bool,
    out_buf: *[16]u8,
): usize {
    let md5 = std.crypto.hash.Md5.init(.{});
    md5.update(file_key);
    const id_bytes: [5]u8 = [
        (obj_id.num & 0xff) as u8,
        ((obj_id.num >> 8) & 0xff) as u8,
        ((obj_id.num >> 16) & 0xff) as u8,
        (obj_id.gen & 0xff) as u8,
        ((obj_id.gen >> 8) & 0xff) as u8,
    ];
    md5.update(&id_bytes);
    if (is_aes) {
        md5.update("sAlT");
    }
    md5.final(out_buf);
    const key_len = file_key.len + 5;
    return if (key_len < 16) key_len else 16;
}
