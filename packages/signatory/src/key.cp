// KeyName, KeyInfo, KeyHandle, and FsKeyStore for PKCS#8 key management.
// Mirrors crates.io/signatory src/key/{name,info,handle,store/fs}.rs.

const std = @import("std");
import { Algorithm } from "./algorithm.cp";
import { decodePkcs8Der, PK8_OK } from "../../pkcs8/src/index.cp";

pub const MAX_KEY_NAME_LEN: usize = 128;

/// Validated key name identifier (ASCII lowercase/uppercase letters, digits, '-', '_', '.').
pub struct KeyName {
    buf: [MAX_KEY_NAME_LEN]u8;
    len: usize;

    pub static fn parse(name: string): !KeyName {
        if (name.len == 0 or name.len > MAX_KEY_NAME_LEN) {
            return error.KeyNameInvalid;
        }
        if (name[0] == '.' or name[0] == '-') {
            return error.KeyNameInvalid;
        }
        let i: usize = 0;
        while (i < name.len) : (i += 1) {
            const c = name[i];
            const ok = (c >= 'a' and c <= 'z') or
                (c >= 'A' and c <= 'Z') or
                (c >= '0' and c <= '9') or
                c == '-' or c == '_' or c == '.';
            if (!ok) {
                return error.KeyNameInvalid;
            }
            if (c == '.' and i + 1 < name.len and name[i + 1] == '.') {
                return error.KeyNameInvalid;
            }
        }
        let kn = KeyName{
            .buf = undefined,
            .len = name.len,
        };
        std.mem.copyForwards(u8, kn.buf[0..name.len], name);
        return kn;
    }

    pub fn asStr(): string {
        return _.buf[0.._.len];
    }

    pub fn eql(other: KeyName): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }
}

/// Descriptive metadata for a stored key.
pub struct KeyInfo {
    pub name: KeyName;
    pub algorithm: Algorithm;
    pub encrypted: bool;

    pub static fn init(name: KeyName, algorithm: Algorithm, encrypted: bool): KeyInfo {
        return KeyInfo{
            .name = name,
            .algorithm = algorithm,
            .encrypted = encrypted,
        };
    }
}

pub enum KeyHandleTag {
    Ed25519,
    EcdsaNistP256,
    EcdsaNistP384,
    EcdsaSecp256k1,
}

/// Unique handle identifying a key loaded into a KeyRing by its public key bytes.
pub union(KeyHandleTag) KeyHandle {
    Ed25519: [32]u8,
    EcdsaNistP256: [33]u8,
    EcdsaNistP384: [49]u8,
    EcdsaSecp256k1: [33]u8,

    pub static fn fromEd25519(pk: [32]u8): KeyHandle {
        return KeyHandle{ .Ed25519 = pk };
    }

    pub static fn fromNistP256(pk: [33]u8): KeyHandle {
        return KeyHandle{ .EcdsaNistP256 = pk };
    }

    pub static fn fromNistP384(pk: [49]u8): KeyHandle {
        return KeyHandle{ .EcdsaNistP384 = pk };
    }

    pub static fn fromSecp256k1(pk: [33]u8): KeyHandle {
        return KeyHandle{ .EcdsaSecp256k1 = pk };
    }

    pub fn algorithm(): Algorithm {
        return switch (std.meta.activeTag(_)) {
            .Ed25519 => .Ed25519,
            .EcdsaNistP256 => .EcdsaNistP256,
            .EcdsaNistP384 => .EcdsaNistP384,
            .EcdsaSecp256k1 => .EcdsaSecp256k1,
        };
    }

    pub fn eql(other: KeyHandle): bool {
        if (std.meta.activeTag(_) != std.meta.activeTag(other)) {
            return false;
        }
        const eq = switch (std.meta.activeTag(_)) {
            .Ed25519 => std.mem.eql(u8, _.Ed25519[0..], other.Ed25519[0..]),
            .EcdsaNistP256 => std.mem.eql(u8, _.EcdsaNistP256[0..], other.EcdsaNistP256[0..]),
            .EcdsaNistP384 => std.mem.eql(u8, _.EcdsaNistP384[0..], other.EcdsaNistP384[0..]),
            .EcdsaSecp256k1 => std.mem.eql(u8, _.EcdsaSecp256k1[0..], other.EcdsaSecp256k1[0..]),
        };
        return eq;
    }
}

/// In-memory & filesystem-backed PKCS#8 key store (mirrors `signatory::FsKeyStore`).
pub struct StoredKeyEntry {
    pub name: KeyName;
    pub info: KeyInfo;
    pub pkcs8Der: []u8;
}

pub struct FsKeyStore {
    allocator: std.mem.Allocator;
    pub rootPath: []u8;
    entries: std.ArrayListUnmanaged(StoredKeyEntry);

    pub static fn createOrOpen(allocator: std.mem.Allocator, rootPath: string): !FsKeyStore {
        const ownedPath = try unsafe { allocator.dupe(u8, rootPath) };
        return FsKeyStore{
            .allocator = allocator,
            .rootPath = ownedPath,
            .entries = std.ArrayListUnmanaged(StoredKeyEntry).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            // Zeroize key material before freeing
            @memset(_.entries.items[i].pkcs8Der, 0);
            unsafe { _.allocator.free(_.entries.items[i].pkcs8Der); }
        }
        _.entries.deinit(_.allocator);
        unsafe { _.allocator.free(_.rootPath); }
    }

    /// Formats the canonical `.pkcs8.pem` file path for a key name under `rootPath`.
    pub fn keyPath(name: KeyName, buf: []u8): string {
        return std.fmt.bufPrint(buf, "{s}/{s}.pkcs8.pem", .{ _.rootPath, name.asStr() }) catch "";
    }

    /// Stores a PKCS#8 DER-encoded private key under `name` (validates DER via `packages/pkcs8`).
    pub fn importPkcs8(*_, name: KeyName, algorithm: Algorithm, derBytes: []const u8): !KeyInfo {
        if (_.findIndex(name) != null) {
            return error.DuplicateKey;
        }
        // Validate PKCS#8 structure via packages/pkcs8
        const parsed = decodePkcs8Der(derBytes);
        if (!parsed.ok or parsed.err != PK8_OK) {
            return error.Pkcs8Error;
        }
        const copy = try unsafe { _.allocator.dupe(u8, derBytes) };
        errdefer { unsafe { _.allocator.free(copy); } }
        const keyInfo = KeyInfo.init(name, algorithm, false);
        try _.entries.append(_.allocator, StoredKeyEntry{
            .name = name,
            .info = keyInfo,
            .pkcs8Der = copy,
        });
        return keyInfo;
    }

    /// Stores raw key bytes under `name` without strict DER parsing (e.g. encrypted/custom blobs).
    pub fn storeRaw(*_, name: KeyName, algorithm: Algorithm, encrypted: bool, bytes: []const u8): !KeyInfo {
        if (_.findIndex(name) != null) {
            return error.DuplicateKey;
        }
        const copy = try unsafe { _.allocator.dupe(u8, bytes) };
        errdefer { unsafe { _.allocator.free(copy); } }
        const keyInfo = KeyInfo.init(name, algorithm, encrypted);
        try _.entries.append(_.allocator, StoredKeyEntry{
            .name = name,
            .info = keyInfo,
            .pkcs8Der = copy,
        });
        return keyInfo;
    }

    /// Loads stored PKCS#8 bytes for `name`.
    pub fn load(name: KeyName): ![]const u8 {
        if (idx := _.findIndex(name)) {
            return _.entries.items[idx].pkcs8Der;
        }
        return error.KeyNotFound;
    }

    /// Returns KeyInfo for `name`.
    pub fn info(name: KeyName): !KeyInfo {
        if (idx := _.findIndex(name)) {
            return _.entries.items[idx].info;
        }
        return error.KeyNotFound;
    }

    /// Deletes a key by name, zeroizing its key material.
    pub fn delete(*_, name: KeyName): !void {
        if (idx := _.findIndex(name)) {
            @memset(_.entries.items[idx].pkcs8Der, 0);
            unsafe { _.allocator.free(_.entries.items[idx].pkcs8Der); }
            * = _.entries.orderedRemove(idx);
            return;
        }
        return error.KeyNotFound;
    }

    pub fn exists(name: KeyName): bool {
        return _.findIndex(name) != null;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    fn findIndex(name: KeyName): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].name.eql(name)) {
                return i;
            }
        }
        return null;
    }
}
