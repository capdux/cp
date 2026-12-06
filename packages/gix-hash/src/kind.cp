// Hash kind, digest size constants, empty Git object digests, and hex/reverse-hex codecs.
// 1:1 port of `gix-hash/src/kind.rs` and constants in `gix-hash/src/lib.rs`.

const std = @import("std");
import { Vec } from "cap:collections";

/// The size of a SHA1 hash digest in bytes (20).
pub const SIZE_OF_SHA1_DIGEST: usize = 20;

/// The size of a SHA1 hash digest in hexadecimal characters (40).
pub const SIZE_OF_SHA1_HEX_DIGEST: usize = 40;

/// The size of a SHA256 hash digest in bytes (32).
pub const SIZE_OF_SHA256_DIGEST: usize = 32;

/// The size of a SHA256 hash digest in hexadecimal characters (64).
pub const SIZE_OF_SHA256_HEX_DIGEST: usize = 64;

/// Lowercase hexadecimal alphabet `0..=f`.
pub const HEX_ALPHABET: [16]u8 = [
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
];

/// Jujutsu reverse-hex alphabet `z..=k`.
pub const REVERSE_HEX_ALPHABET: [16]u8 = [
    'z', 'y', 'x', 'w', 'v', 'u', 't', 's',
    'r', 'q', 'p', 'o', 'n', 'm', 'l', 'k',
];

/// Raw SHA-1 digest of Git's empty blob (`e69de29bb2d1d6434b8b29ae775ad8c2e48c5391`).
pub const EMPTY_BLOB_SHA1: [20]u8 = [
    0xe6, 0x9d, 0xe2, 0x9b, 0xb2, 0xd1, 0xd6, 0x43, 0x4b, 0x8b,
    0x29, 0xae, 0x77, 0x5a, 0xd8, 0xc2, 0xe4, 0x8c, 0x53, 0x91,
];

/// Raw SHA-1 digest of Git's empty tree (`4b825dc642cb6eb9a060e54bf8d69288fbee4904`).
pub const EMPTY_TREE_SHA1: [20]u8 = [
    0x4b, 0x82, 0x5d, 0xc6, 0x42, 0xcb, 0x6e, 0xb9, 0xa0, 0x60,
    0xe5, 0x4b, 0xf8, 0xd6, 0x92, 0x88, 0xfb, 0xee, 0x49, 0x04,
];

/// Raw SHA-256 digest of Git's empty blob.
pub const EMPTY_BLOB_SHA256: [32]u8 = [
    0x47, 0x3a, 0x0f, 0x4c, 0x3b, 0xe8, 0xa9, 0x36,
    0x81, 0xa2, 0x67, 0xe3, 0xb1, 0xe9, 0xa7, 0xdc,
    0xda, 0x11, 0x85, 0x43, 0x6f, 0xe1, 0x41, 0xf7,
    0x74, 0x91, 0x20, 0xa3, 0x03, 0x72, 0x18, 0x13,
];

/// Raw SHA-256 digest of Git's empty tree.
pub const EMPTY_TREE_SHA256: [32]u8 = [
    0x6e, 0xf1, 0x9b, 0x41, 0x22, 0x5c, 0x53, 0x69,
    0xf1, 0xc1, 0x04, 0xd4, 0x5d, 0x8d, 0x85, 0xef,
    0xa9, 0xb0, 0x57, 0xb5, 0x3b, 0x14, 0xb4, 0xb9,
    0xb9, 0x39, 0xdd, 0x74, 0xde, 0xcc, 0x53, 0x21,
];

/// All-zero SHA-1 null digest.
pub const NULL_SHA1_BYTES: [20]u8 = [0; 20];

/// All-zero SHA-256 null digest.
pub const NULL_SHA256_BYTES: [32]u8 = [0; 32];

/// Error classification for `gix-hash` operations.
pub enum HashErrorKind {
    None,
    InvalidLength,
    InvalidHexChar,
    InvalidKind,
    InvalidKindByte,
    PrefixTooShort,
    PrefixTooLong,
    HashMismatch,
    Interrupted,
    IoFailure,
}

/// Lexicographical comparison ordering.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Compares two byte slices lexicographically.
pub fn compareBytes(a: []const u8, b: []const u8): Ordering {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) return Ordering.Less;
        if (a[i] > b[i]) return Ordering.Greater;
        i += 1;
    }
    if (a.len < b.len) return Ordering.Less;
    if (a.len > b.len) return Ordering.Greater;
    return Ordering.Equal;
}

/// Computes a 64-bit hash over digest bytes (matching `gix-hash` raw-slice hashing).
pub fn hashDigestBytes(bytes: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < bytes.len) {
        h = h ^ (bytes[i] as u64);
        h = h *% 0x100000001b3;
        i += 1;
    }
    return h;
}

/// Appends `bytes` onto `out`.
pub fn appendBytes(out: *Vec<u8>, bytes: []const u8) {
    let i: usize = 0;
    while (i < bytes.len) {
        out.push(bytes[i]);
        i += 1;
    }
}

/// Decodes a single ASCII hex digit into its 4-bit nibble (`0..=15`), or `null`.
pub fn hexCharToNibble(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

/// Encodes raw `src` bytes into lowercase hexadecimal inside `dst`.
/// Returns the initialized slice `dst[0..(src.len * 2)]`.
pub fn hexEncode(src: []const u8, dst: []u8): []u8 {
    let i: usize = 0;
    while (i < src.len) {
        const b = src[i];
        dst[i * 2] = HEX_ALPHABET[@as(usize, @intCast(b >> 4))];
        dst[i * 2 + 1] = HEX_ALPHABET[@as(usize, @intCast(b & 0x0f))];
        i += 1;
    }
    return dst[0..(src.len * 2)];
}

/// Decodes `src` hexadecimal bytes (even length) into `dst`.
/// Returns `true` on success, `false` if any character is invalid or lengths mismatch.
pub fn hexDecode(src: []const u8, dst: []u8): bool {
    if (src.len % 2 != 0) return false;
    if (dst.len < src.len / 2) return false;
    let i: usize = 0;
    while (i < src.len / 2) {
        const hi_opt = hexCharToNibble(src[i * 2]);
        const lo_opt = hexCharToNibble(src[i * 2 + 1]);
        if (hi_opt == null || lo_opt == null) return false;
        dst[i] = (hi_opt.? << 4) | lo_opt.?;
        i += 1;
    }
    return true;
}

/// Translates Jujutsu reverse-hex (`k..=z` or `K..=Z`) into standard lowercase hex (`0..=f`).
/// Mirrors `gix_hash::change_id::reverse_hex_to_hex`.
pub fn reverseHexToHex(reverse_hex: []const u8, hex_out: []u8): bool {
    if (hex_out.len < reverse_hex.len) return false;
    let i: usize = 0;
    while (i < reverse_hex.len) {
        const c = reverse_hex[i];
        let nibble: u8 = 0;
        if (c >= 'k' && c <= 'z') {
            nibble = 'z' - c;
        } else if (c >= 'K' && c <= 'Z') {
            nibble = 'Z' - c;
        } else {
            return false;
        }
        hex_out[i] = HEX_ALPHABET[@as(usize, @intCast(nibble))];
        i += 1;
    }
    return true;
}

/// Encodes raw hash bytes into Jujutsu reverse-hex inside `buf`.
pub fn encodeReverseHex(raw_bytes: []const u8, buf: []u8): []u8 {
    let i: usize = 0;
    while (i < raw_bytes.len) {
        const b = raw_bytes[i];
        buf[i * 2] = REVERSE_HEX_ALPHABET[@as(usize, @intCast(b >> 4))];
        buf[i * 2 + 1] = REVERSE_HEX_ALPHABET[@as(usize, @intCast(b & 0x0f))];
        i += 1;
    }
    return buf[0..(raw_bytes.len * 2)];
}

/// Denotes the kind of hash function used to produce an `ObjectId`.
/// Mirrors `gix_hash::Kind`.
pub enum Kind {
    /// The SHA-1 hash with 160 bits (20 bytes / 40 hex chars).
    Sha1,
    /// The SHA-256 hash with 256 bits (32 bytes / 64 hex chars).
    Sha256,

    /// Converts a Git binary format byte (`1` -> `Sha1`, `2` -> `Sha256`).
    /// Mirrors `TryFrom<u8> for Kind`.
    pub static fn tryFromU8(value: u8): Kind? {
        if (value == 1) return Kind.Sha1;
        if (value == 2) return Kind.Sha256;
        return null;
    }

    /// Parses a string name (`"sha1"`, `"SHA1"`, `"SHA-1"`, `"sha256"`, `"SHA256"`, `"SHA-256"`).
    /// Mirrors `FromStr for Kind`.
    pub static fn fromStr(s: []const u8): Kind? {
        if (std.mem.eql(u8, s, "sha1") || std.mem.eql(u8, s, "SHA1") || std.mem.eql(u8, s, "SHA-1")) {
            return Kind.Sha1;
        }
        if (std.mem.eql(u8, s, "sha256") || std.mem.eql(u8, s, "SHA256") || std.mem.eql(u8, s, "SHA-256")) {
            return Kind.Sha256;
        }
        return null;
    }

    /// Returns the shortest hash kind supported (`Kind.Sha1`).
    pub static fn shortest(): Kind {
        return Kind.Sha1;
    }

    /// Returns the longest hash kind supported (`Kind.Sha256`).
    pub static fn longest(): Kind {
        return Kind.Sha256;
    }

    /// Returns a buffer suitable to hold the longest possible hash in hex (64 bytes).
    pub static fn hexBuf(): [64]u8 {
        return [0; 64];
    }

    /// Returns a buffer suitable to hold the longest possible hash as raw bytes (32 bytes).
    pub static fn buf(): [32]u8 {
        return [0; 32];
    }

    /// Returns the kind of hash that fits `hex_len` (`0..=40` -> `Sha1`, `41..=64` -> `Sha256`),
    /// or `null` if `hex_len > 64`.
    pub static fn fromHexLen(hex_len: usize): Kind? {
        if (hex_len <= SIZE_OF_SHA1_HEX_DIGEST) return Kind.Sha1;
        if (hex_len <= SIZE_OF_SHA256_HEX_DIGEST) return Kind.Sha256;
        return null;
    }

    /// Converts a byte length (`20` or `32`) into its corresponding `Kind`, or `null`.
    pub static fn fromLenInBytes(byte_len: usize): Kind? {
        if (byte_len == SIZE_OF_SHA1_DIGEST) return Kind.Sha1;
        if (byte_len == SIZE_OF_SHA256_DIGEST) return Kind.Sha256;
        return null;
    }

    /// Returns all supported hash kinds `[Kind.Sha1, Kind.Sha256]`.
    pub static fn all(): [2]Kind {
        return [Kind.Sha1, Kind.Sha256];
    }

    /// Returns the binary format discriminant (`1` for SHA-1, `2` for SHA-256).
    pub fn toU8(): u8 {
        return switch (_) {
            Kind.Sha1 => 1,
            Kind.Sha256 => 2,
        };
    }

    /// Returns the canonical lowercase name (`"sha1"` or `"sha256"`).
    pub fn asStr(): []const u8 {
        return switch (_) {
            Kind.Sha1 => "sha1",
            Kind.Sha256 => "sha256",
        };
    }

    /// Returns the number of hexadecimal characters needed to encode this hash kind.
    pub fn lenInHex(): usize {
        return switch (_) {
            Kind.Sha1 => SIZE_OF_SHA1_HEX_DIGEST,
            Kind.Sha256 => SIZE_OF_SHA256_HEX_DIGEST,
        };
    }

    /// Returns the number of raw bytes taken up by a digest of this kind.
    pub fn lenInBytes(): usize {
        return switch (_) {
            Kind.Sha1 => SIZE_OF_SHA1_DIGEST,
            Kind.Sha256 => SIZE_OF_SHA256_DIGEST,
        };
    }

    /// Writes Display representation (`"sha1"` or `"sha256"`) to `out`.
    pub fn formatDisplay(out: *Vec<u8>) {
        appendBytes(out, _.asStr());
    }
}
