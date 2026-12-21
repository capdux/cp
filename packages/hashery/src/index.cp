// Source: npm/hashery@3.0.6 (https://github.com/jaredwray/hashery, MIT) | Upstream LOC: 921 -> CP LOC: 935 (101.5%)
const std = @import("std");

export { CacheOptions, Cache } from "./cache.cp";
export {
    HashProviderError,
    CRC,
    WebCryptoOptions,
    WebCrypto,
    DJB2,
    FNV1,
    Murmur,
    CustomHashFn,
    CustomProvider,
    HashProvider,
    HashProvidersOptions,
    GetProviderOptions,
    HashProviders,
} from "./providers.cp";

import { CacheOptions, Cache } from "./cache.cp";
import {
    HashProviderError,
    CRC,
    WebCryptoOptions,
    WebCrypto,
    DJB2,
    FNV1,
    Murmur,
    HashProvider,
    HashProvidersOptions,
    GetProviderOptions,
    HashProviders,
} from "./providers.cp";

export const HasheryError = error {
    MinGreaterThanMax,
    DefaultProviderNotFound,
    SyncNotSupported,
    InvalidHexHash,
};

export struct ToHashContext {
    data: []const u8,
    algorithm: []const u8,
    max_length: usize?,
}

export struct ToHashResult {
    hash: []const u8,
    data: []const u8,
    algorithm: []const u8,
}

export type BeforeHookFn = *const fn (ctx: *ToHashContext) void;
export type AfterHookFn = *const fn (res: *ToHashResult) void;
export type WarnHandlerFn = *const fn (msg: []const u8) void;

export struct HasheryOptions {
    default_algorithm: []const u8 = "SHA-256",
    default_algorithm_sync: []const u8 = "djb2",
    cache: CacheOptions = CacheOptions {},
    providers: []const HashProvider = &.{},
    include_base: bool = true,
    get_fuzzy: bool = true,
    before_to_hash: BeforeHookFn? = null,
    after_to_hash: AfterHookFn? = null,
    before_to_hash_sync: BeforeHookFn? = null,
    after_to_hash_sync: AfterHookFn? = null,
    on_warn: WarnHandlerFn? = null,
}

export struct ToHashOptions {
    algorithm: ([]const u8)? = null,
    max_length: usize? = null,
}

export struct ToNumberOptions {
    min: i64 = 0,
    max: i64 = 100,
    algorithm: ([]const u8)? = null,
    hash_length: usize = 16,
}

export struct LoadProvidersOptions {
    include_base: bool = true,
}

/// Main Hashery class providing cached, extensible cryptographic and non-cryptographic hashing.
export struct Hashery {
    allocator: std.mem.Allocator,
    _providers: HashProviders,
    _default_algorithm: []const u8,
    _default_algorithm_sync: []const u8,
    _cache: Cache,
    _before_to_hash: BeforeHookFn?,
    _after_to_hash: AfterHookFn?,
    _before_to_hash_sync: BeforeHookFn?,
    _after_to_hash_sync: AfterHookFn?,
    _on_warn: WarnHandlerFn?,
    _warn_count: usize,

    pub static fn init(allocator: std.mem.Allocator, options: HasheryOptions): !Hashery {
        let prov = try HashProviders.init(allocator, HashProvidersOptions {
            get_fuzzy: options.get_fuzzy,
        });
        errdefer prov.deinit();

        let h = Hashery {
            allocator: allocator,
            _providers: prov,
            _default_algorithm: options.default_algorithm,
            _default_algorithm_sync: options.default_algorithm_sync,
            _cache: Cache.init(allocator, options.cache),
            _before_to_hash: options.before_to_hash,
            _after_to_hash: options.after_to_hash,
            _before_to_hash_sync: options.before_to_hash_sync,
            _after_to_hash_sync: options.after_to_hash_sync,
            _on_warn: options.on_warn,
            _warn_count: 0,
        };
        try h.loadProviders(options.providers, LoadProvidersOptions {
            include_base: options.include_base,
        });
        return h;
    }

    pub fn deinit(*_) {
        _._cache.deinit();
        _._providers.deinit();
    }

    /// Gets the default hash algorithm (defaults to "SHA-256").
    pub fn defaultAlgorithm(): []const u8 {
        return _._default_algorithm;
    }

    /// Sets the default hash algorithm.
    pub fn setDefaultAlgorithm(*_, value: []const u8) {
        _._default_algorithm = value;
    }

    /// Gets the default synchronous hash algorithm (defaults to "djb2").
    pub fn defaultAlgorithmSync(): []const u8 {
        return _._default_algorithm_sync;
    }

    /// Sets the default synchronous hash algorithm.
    pub fn setDefaultAlgorithmSync(*_, value: []const u8) {
        _._default_algorithm_sync = value;
    }

    /// Gets a mutable pointer to the Cache instance.
    pub fn cache(*_): *Cache {
        return &_._cache;
    }

    /// Gets a mutable pointer to the HashProviders instance.
    pub fn providers(*_): *HashProviders {
        return &_._providers;
    }

    /// Gets an allocated slice of all registered provider names.
    pub fn names(allocator: std.mem.Allocator): ![][]const u8 {
        return try _._providers.names(allocator);
    }

    /// Returns how many fallback warnings have been emitted.
    pub fn warnCount(): usize {
        return _._warn_count;
    }

    fn emitWarn(*_, msg: []const u8) {
        _._warn_count += 1;
        if (handler := _._on_warn) {
            handler(msg);
        }
    }

    static fn buildCacheKey(allocator: std.mem.Allocator, algorithm: []const u8, data: []const u8): ![]u8 {
        let key = try unsafe { allocator.alloc(u8, algorithm.len + 1 + data.len) };
        @memcpy(key[0..algorithm.len], algorithm);
        key[algorithm.len] = ':';
        @memcpy(key[algorithm.len + 1..], data);
        return key;
    }

    static fn truncateAlloc(allocator: std.mem.Allocator, hash: []const u8, max_length: usize?): ![]u8 {
        if (ml := max_length) {
            if (ml > 0 && hash.len > ml) {
                return try unsafe { allocator.dupe(u8, hash[0..ml]) };
            }
        }
        return try unsafe { allocator.dupe(u8, hash) };
    }

    /// Generates a cryptographic or non-cryptographic hash of the provided string/bytes.
    /// Falls back to defaultAlgorithm with a warning if the requested algorithm is unknown.
    pub fn toHash(*_, allocator: std.mem.Allocator, data: []const u8, options: ToHashOptions): ![]u8 {
        let ctx = ToHashContext {
            data: data,
            algorithm: options.algorithm ?? _._default_algorithm,
            max_length: options.max_length,
        };
        if (hook := _._before_to_hash) {
            hook(&ctx);
        }

        const cache_key = try Hashery.buildCacheKey(_.allocator, ctx.algorithm, ctx.data);
        defer { unsafe { _.allocator.free(cache_key); } }

        if (_._cache.enabled()) {
            if (cached := _._cache.get(cache_key)) {
                const out = try Hashery.truncateAlloc(allocator, cached, ctx.max_length);
                let res = ToHashResult {
                    hash: out,
                    data: ctx.data,
                    algorithm: ctx.algorithm,
                };
                if (hook := _._after_to_hash) {
                    hook(&res);
                }
                return out;
            }
        }

        let provider_opt = _._providers.get(ctx.algorithm, GetProviderOptions {});
        if (provider_opt == null) {
            _.emitWarn("Invalid algorithm not found; falling back to default algorithm.");
            provider_opt = HashProvider { .web_crypto = WebCrypto.init(WebCryptoOptions { algorithm: _._default_algorithm }) };
        }
        const provider = provider_opt.?;

        const full_hash = try provider.toHash(_.allocator, ctx.data);
        defer { unsafe { _.allocator.free(full_hash); } }

        if (_._cache.enabled()) {
            try _._cache.set(cache_key, full_hash);
        }

        const out = try Hashery.truncateAlloc(allocator, full_hash, ctx.max_length);
        let res = ToHashResult {
            hash: out,
            data: ctx.data,
            algorithm: ctx.algorithm,
        };
        if (hook := _._after_to_hash) {
            hook(&res);
        }
        return out;
    }

    /// Generates a deterministic number within [min, max] (inclusive) based on toHash.
    pub fn toNumber(*_, data: []const u8, options: ToNumberOptions): !i64 {
        if (options.min > options.max) {
            return HasheryError.MinGreaterThanMax;
        }
        const hash = try _.toHash(_.allocator, data, ToHashOptions {
            algorithm: options.algorithm ?? _._default_algorithm,
            max_length: options.hash_length,
        });
        defer { unsafe { _.allocator.free(hash); } }
        return try mapHexHashToRange(hash, options.min, options.max);
    }

    /// Generates a hash synchronously using a non-cryptographic provider (djb2, fnv1, murmur, crc32).
    pub fn toHashSync(*_, allocator: std.mem.Allocator, data: []const u8, options: ToHashOptions): ![]u8 {
        let ctx = ToHashContext {
            data: data,
            algorithm: options.algorithm ?? _._default_algorithm_sync,
            max_length: options.max_length,
        };
        if (hook := _._before_to_hash_sync) {
            hook(&ctx);
        }

        const cache_key = try Hashery.buildCacheKey(_.allocator, ctx.algorithm, ctx.data);
        defer { unsafe { _.allocator.free(cache_key); } }

        if (_._cache.enabled()) {
            if (cached := _._cache.get(cache_key)) {
                const out = try Hashery.truncateAlloc(allocator, cached, ctx.max_length);
                let res = ToHashResult {
                    hash: out,
                    data: ctx.data,
                    algorithm: ctx.algorithm,
                };
                if (hook := _._after_to_hash_sync) {
                    hook(&res);
                }
                return out;
            }
        }

        let provider_opt = _._providers.get(ctx.algorithm, GetProviderOptions {});
        if (provider_opt == null) {
            _.emitWarn("Invalid algorithm not found; falling back to default sync algorithm.");
            provider_opt = _._providers.get(_._default_algorithm_sync, GetProviderOptions {});
            if (provider_opt == null) {
                return HasheryError.DefaultProviderNotFound;
            }
        }
        const provider = provider_opt.?;
        if (!provider.supportsSync()) {
            return HasheryError.SyncNotSupported;
        }

        const full_hash = try provider.toHashSync(_.allocator, ctx.data);
        defer { unsafe { _.allocator.free(full_hash); } }

        if (_._cache.enabled()) {
            try _._cache.set(cache_key, full_hash);
        }

        const out = try Hashery.truncateAlloc(allocator, full_hash, ctx.max_length);
        let res = ToHashResult {
            hash: out,
            data: ctx.data,
            algorithm: ctx.algorithm,
        };
        if (hook := _._after_to_hash_sync) {
            hook(&res);
        }
        return out;
    }

    /// Generates a deterministic number within [min, max] (inclusive) synchronously.
    pub fn toNumberSync(*_, data: []const u8, options: ToNumberOptions): !i64 {
        if (options.min > options.max) {
            return HasheryError.MinGreaterThanMax;
        }
        const hash = try _.toHashSync(_.allocator, data, ToHashOptions {
            algorithm: options.algorithm ?? _._default_algorithm_sync,
            max_length: options.hash_length,
        });
        defer { unsafe { _.allocator.free(hash); } }
        return try mapHexHashToRange(hash, options.min, options.max);
    }

    /// Loads custom providers and optionally registers the 7 base providers
    /// (SHA-256, SHA-384, SHA-512, crc32, djb2, fnv1, murmur).
    pub fn loadProviders(*_, list: []const HashProvider, options: LoadProvidersOptions): !void {
        if (list.len > 0) {
            try _._providers.loadProviders(list);
        }
        if (options.include_base) {
            try _._providers.add(HashProvider { .web_crypto = WebCrypto.init(WebCryptoOptions { algorithm: "SHA-256" }) });
            try _._providers.add(HashProvider { .web_crypto = WebCrypto.init(WebCryptoOptions { algorithm: "SHA-384" }) });
            try _._providers.add(HashProvider { .web_crypto = WebCrypto.init(WebCryptoOptions { algorithm: "SHA-512" }) });
            try _._providers.add(HashProvider { .crc = CRC.init() });
            try _._providers.add(HashProvider { .djb2 = DJB2.init() });
            try _._providers.add(HashProvider { .fnv1 = FNV1.init() });
            try _._providers.add(HashProvider { .murmur = Murmur.init(0) });
        }
    }
}

fn mapHexHashToRange(hash: []const u8, min_val: i64, max_val: i64): !i64 {
    const slice_len = if (hash.len > 15) 15 else hash.len;
    const parsed = std.fmt.parseInt(u64, hash[0..slice_len], 16) catch return HasheryError.InvalidHexHash;
    const span: u64 = @as(u64, @intCast(max_val - min_val)) + 1;
    const offset: i64 = @as(i64, @intCast(parsed % span));
    return min_val + offset;
}
