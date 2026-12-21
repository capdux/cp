// Hash providers and HashProviders registry for hashery (src/providers/*.ts, src/providers.ts)
const std = @import("std");
import { sha256Raw, sha384Raw, sha512Raw, sha1Raw, md5Raw } from "cap:crypto";

export const HashProviderError = error {
    UnsupportedAlgorithm,
    SyncNotSupported,
};

/// Formats a 32-bit unsigned integer as an 8-character lowercase hex string.
fn formatHexU32(allocator: std.mem.Allocator, value: u32): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, 8) };
    const hex_chars = "0123456789abcdef";
    let v = value;
    let i: usize = 8;
    while (i > 0) {
        i -= 1;
        out[i] = hex_chars[@as(usize, @intCast(v & 0x0f))];
        v >>= 4;
    }
    return out;
}

/// Formats a byte slice as a lowercase hexadecimal string.
fn formatHexBytes(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, bytes.len * 2) };
    const hex_chars = "0123456789abcdef";
    for (i of 0..bytes.len) {
        const b = bytes[i];
        out[i * 2] = hex_chars[@as(usize, b >> 4)];
        out[i * 2 + 1] = hex_chars[@as(usize, b & 0x0f)];
    }
    return out;
}

/// IEEE 802.3 CRC-32 hash provider.
export struct CRC {
    pub static fn init(): CRC {
        return CRC {};
    }

    pub fn name(): []const u8 {
        return "crc32";
    }

    pub fn computeU32(bytes: []const u8): u32 {
        const CRC32_POLYNOMIAL: u32 = 0xEDB88320;
        let crc: u32 = 0xFFFFFFFF;
        for (b of bytes) {
            crc ^= @as(u32, b);
            for (j of 0..8) {
                * = j;
                const mask: u32 = if ((crc & 1) != 0) CRC32_POLYNOMIAL else 0;
                crc = (crc >> 1) ^ mask;
            }
        }
        return crc ^ 0xFFFFFFFF;
    }

    pub fn toHashSync(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        return try formatHexU32(allocator, _.computeU32(data));
    }

    pub fn toHash(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        return try _.toHashSync(allocator, data);
    }
}

/// WebCrypto cryptographic hash provider backed by cap:crypto (SHA-256, SHA-384, SHA-512, SHA-1, MD5).
export struct WebCryptoOptions {
    algorithm: []const u8 = "SHA-256",
}

export struct WebCrypto {
    _algorithm: []const u8,

    pub static fn init(options: WebCryptoOptions): WebCrypto {
        return WebCrypto {
            _algorithm: options.algorithm,
        };
    }

    pub fn name(): []const u8 {
        return _._algorithm;
    }

    pub fn toHash(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        if (std.ascii.eqlIgnoreCase(_._algorithm, "SHA-256") || std.ascii.eqlIgnoreCase(_._algorithm, "sha256")) {
            let digest: [32]u8 = undefined;
            sha256Raw(&digest, data);
            return try formatHexBytes(allocator, &digest);
        }
        if (std.ascii.eqlIgnoreCase(_._algorithm, "SHA-384") || std.ascii.eqlIgnoreCase(_._algorithm, "sha384")) {
            let digest: [48]u8 = undefined;
            sha384Raw(&digest, data);
            return try formatHexBytes(allocator, &digest);
        }
        if (std.ascii.eqlIgnoreCase(_._algorithm, "SHA-512") || std.ascii.eqlIgnoreCase(_._algorithm, "sha512")) {
            let digest: [64]u8 = undefined;
            sha512Raw(&digest, data);
            return try formatHexBytes(allocator, &digest);
        }
        if (std.ascii.eqlIgnoreCase(_._algorithm, "SHA-1") || std.ascii.eqlIgnoreCase(_._algorithm, "sha1")) {
            let digest: [20]u8 = undefined;
            sha1Raw(&digest, data);
            return try formatHexBytes(allocator, &digest);
        }
        if (std.ascii.eqlIgnoreCase(_._algorithm, "MD5")) {
            let digest: [16]u8 = undefined;
            md5Raw(&digest, data);
            return try formatHexBytes(allocator, &digest);
        }
        return HashProviderError.UnsupportedAlgorithm;
    }
}

/// DJB2 32-bit non-cryptographic hash provider (hash = hash * 33 + byte, init 5381).
export struct DJB2 {
    pub static fn init(): DJB2 {
        return DJB2 {};
    }

    pub fn name(): []const u8 {
        return "djb2";
    }

    pub fn computeU32(bytes: []const u8): u32 {
        let hash: u32 = 5381;
        for (b of bytes) {
            hash = ((hash << 5) +% hash) +% @as(u32, b);
        }
        return hash;
    }

    pub fn toHashSync(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        return try formatHexU32(allocator, _.computeU32(data));
    }

    pub fn toHash(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        return try _.toHashSync(allocator, data);
    }
}

/// FNV-1 32-bit non-cryptographic hash provider (hash = (hash * FNV_prime) XOR byte).
export struct FNV1 {
    pub static fn init(): FNV1 {
        return FNV1 {};
    }

    pub fn name(): []const u8 {
        return "fnv1";
    }

    pub fn computeU32(bytes: []const u8): u32 {
        const FNV_OFFSET_BASIS: u32 = 2166136261;
        const FNV_PRIME: u32 = 16777619;
        let hash: u32 = FNV_OFFSET_BASIS;
        for (b of bytes) {
            hash = hash *% FNV_PRIME;
            hash ^= @as(u32, b);
        }
        return hash;
    }

    pub fn toHashSync(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        return try formatHexU32(allocator, _.computeU32(data));
    }

    pub fn toHash(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        return try _.toHashSync(allocator, data);
    }
}

/// MurmurHash3_x86_32 non-cryptographic hash provider.
export struct Murmur {
    _seed: u32,

    pub static fn init(seed_val: u32): Murmur {
        return Murmur { _seed: seed_val };
    }

    pub fn name(): []const u8 {
        return "murmur";
    }

    pub fn seed(): u32 {
        return _._seed;
    }

    static fn rotl32(x: u32, r: u5): u32 {
        return std.math.rotl(u32, x, r);
    }

    pub fn computeU32(bytes: []const u8): u32 {
        const c1: u32 = 0xcc9e2d51;
        const c2: u32 = 0x1b873593;
        const length = bytes.len;
        const nblocks = length / 4;
        let h1: u32 = _._seed;

        for (i of 0..nblocks) {
            const idx = i * 4;
            let k1: u32 = @as(u32, bytes[idx]) |
                (@as(u32, bytes[idx + 1]) << 8) |
                (@as(u32, bytes[idx + 2]) << 16) |
                (@as(u32, bytes[idx + 3]) << 24);
            k1 = k1 *% c1;
            k1 = Murmur.rotl32(k1, 15);
            k1 = k1 *% c2;
            h1 ^= k1;
            h1 = Murmur.rotl32(h1, 13);
            h1 = (h1 *% 5) +% 0xe6546b64;
        }

        const tail = nblocks * 4;
        const rem = length & 3;
        if (rem > 0) {
            let k1: u32 = 0;
            if (rem >= 3) {
                k1 ^= @as(u32, bytes[tail + 2]) << 16;
            }
            if (rem >= 2) {
                k1 ^= @as(u32, bytes[tail + 1]) << 8;
            }
            k1 ^= @as(u32, bytes[tail]);
            k1 = k1 *% c1;
            k1 = Murmur.rotl32(k1, 15);
            k1 = k1 *% c2;
            h1 ^= k1;
        }

        h1 ^= @as(u32, @truncate(length));
        h1 ^= h1 >> 16;
        h1 = h1 *% 0x85ebca6b;
        h1 ^= h1 >> 13;
        h1 = h1 *% 0xc2b2ae35;
        h1 ^= h1 >> 16;
        return h1;
    }

    pub fn toHashSync(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        return try formatHexU32(allocator, _.computeU32(data));
    }

    pub fn toHash(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        return try _.toHashSync(allocator, data);
    }
}

export type CustomHashFn = *const fn (allocator: std.mem.Allocator, data: []const u8) anyerror![]u8;

export struct CustomProvider {
    name: []const u8,
    to_hash_fn: CustomHashFn,
    to_hash_sync_fn: CustomHashFn?,
}

export union(enum) HashProvider {
    web_crypto: WebCrypto,
    crc: CRC,
    djb2: DJB2,
    fnv1: FNV1,
    murmur: Murmur,
    custom: CustomProvider,

    pub fn name(): []const u8 {
        return switch (_) {
            .web_crypto => |p| p.name(),
            .crc => |p| p.name(),
            .djb2 => |p| p.name(),
            .fnv1 => |p| p.name(),
            .murmur => |p| p.name(),
            .custom => |p| p.name,
        };
    }

    pub fn supportsSync(): bool {
        return switch (_) {
            .web_crypto => false,
            .crc, .djb2, .fnv1, .murmur => true,
            .custom => |p| p.to_hash_sync_fn != null,
        };
    }

    pub fn toHash(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        return switch (_) {
            .web_crypto => |p| try p.toHash(allocator, data),
            .crc => |p| try p.toHash(allocator, data),
            .djb2 => |p| try p.toHash(allocator, data),
            .fnv1 => |p| try p.toHash(allocator, data),
            .murmur => |p| try p.toHash(allocator, data),
            .custom => |p| try p.to_hash_fn(allocator, data),
        };
    }

    pub fn toHashSync(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
        return switch (_) {
            .web_crypto => HashProviderError.SyncNotSupported,
            .crc => |p| try p.toHashSync(allocator, data),
            .djb2 => |p| try p.toHashSync(allocator, data),
            .fnv1 => |p| try p.toHashSync(allocator, data),
            .murmur => |p| try p.toHashSync(allocator, data),
            .custom => |p| {
                if (sync_fn := p.to_hash_sync_fn) {
                    return try sync_fn(allocator, data);
                }
                return HashProviderError.SyncNotSupported;
            },
        };
    }
}

export struct HashProvidersOptions {
    providers: []const HashProvider = &.{},
    get_fuzzy: bool = true,
}

export struct GetProviderOptions {
    fuzzy: bool? = null,
}

/// Manages a collection of hash providers with optional fuzzy name matching.
export struct HashProviders {
    allocator: std.mem.Allocator,
    _providers: std.StringHashMap(HashProvider),
    _get_fuzzy: bool,

    pub static fn init(allocator: std.mem.Allocator, options: HashProvidersOptions): !HashProviders {
        let hp = HashProviders {
            allocator: allocator,
            _providers: std.StringHashMap(HashProvider).init(allocator),
            _get_fuzzy: options.get_fuzzy,
        };
        if (options.providers.len > 0) {
            try hp.loadProviders(options.providers);
        }
        return hp;
    }

    pub fn deinit(*_) {
        let it = _._providers.iterator();
        while (entry := it.next()) {
            unsafe { _.allocator.free(entry.key_ptr.*); }
        }
        _._providers.deinit();
    }

    /// Loads multiple hash providers at once.
    pub fn loadProviders(*_, list: []const HashProvider): !void {
        for (provider of list) {
            try _.add(provider);
        }
    }

    /// Adds a single hash provider, replacing any existing one with the same name.
    pub fn add(*_, provider: HashProvider): !void {
        const pname = provider.name();
        if (entry := _._providers.getEntry(pname)) {
            entry.value_ptr.* = provider;
            return;
        }
        const key_dup = try unsafe { _.allocator.dupe(u8, pname) };
        errdefer { unsafe { _.allocator.free(key_dup); } }
        try _._providers.put(key_dup, provider);
    }

    /// Removes a hash provider by name. Returns true if found and removed.
    pub fn remove(*_, pname: []const u8): bool {
        if (removed := _._providers.fetchRemove(pname)) {
            unsafe { _.allocator.free(removed.key); }
            return true;
        }
        return false;
    }

    /// Returns the number of registered providers.
    pub fn count(): usize {
        return _._providers.count();
    }

    /// Returns an allocated slice of all registered provider names. Caller owns the slice (not the strings).
    pub fn names(allocator: std.mem.Allocator): ![][]const u8 {
        let out = try unsafe { allocator.alloc([]const u8, _._providers.count()) };
        let it = _._providers.iterator();
        let idx: usize = 0;
        while (entry := it.next()) {
            out[idx] = entry.key_ptr.*;
            idx += 1;
        }
        return out;
    }

    /// Gets a hash provider by name with optional fuzzy matching:
    /// 1. Exact match (after trimming whitespace)
    /// 2. Case-insensitive match
    /// 3. Dash-removed case-insensitive match (e.g. "sha256" <-> "SHA-256")
    pub fn get(raw_name: []const u8, options: GetProviderOptions): HashProvider? {
        const use_fuzzy = options.fuzzy ?? _._get_fuzzy;
        const trimmed = std.mem.trim(u8, raw_name, " \t\r\n");

        if (exact := _._providers.get(trimmed)) {
            return exact;
        }
        if (!use_fuzzy) {
            return null;
        }

        // Case-insensitive match
        let it1 = _._providers.iterator();
        while (entry := it1.next()) {
            if (std.ascii.eqlIgnoreCase(entry.key_ptr.*, trimmed)) {
                return entry.value_ptr.*;
            }
        }

        // Dash-removed case-insensitive match
        let it2 = _._providers.iterator();
        while (entry := it2.next()) {
            if (eqlNoDashIgnoreCase(entry.key_ptr.*, trimmed)) {
                return entry.value_ptr.*;
            }
        }
        return null;
    }
}

fn eqlNoDashIgnoreCase(a: []const u8, b: []const u8): bool {
    let ia: usize = 0;
    let ib: usize = 0;
    while (true) {
        while (ia < a.len && a[ia] == '-') : (ia += 1) {}
        while (ib < b.len && b[ib] == '-') : (ib += 1) {}
        if (ia >= a.len || ib >= b.len) {
            return ia >= a.len && ib >= b.len;
        }
        if (std.ascii.toLower(a[ia]) != std.ascii.toLower(b[ib])) {
            return false;
        }
        ia += 1;
        ib += 1;
    }
}
