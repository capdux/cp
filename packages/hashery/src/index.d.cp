// Type definitions for CP

import { CacheOptions, Cache } from "./cache.cp";
import { HashProviderError, CRC, WebCryptoOptions, WebCrypto, DJB2, FNV1, Murmur, HashProvider, HashProvidersOptions, GetProviderOptions, HashProviders } from "./providers.cp";
export class ToHashContext {
    data: &[]u8,
    algorithm: &[]u8,
    max_length: usize?,
}

export class ToHashResult {
    hash: &[]u8,
    data: &[]u8,
    algorithm: &[]u8,
}

export class HasheryOptions {
    default_algorithm: &[]u8,
    default_algorithm_sync: &[]u8,
    cache: CacheOptions,
    providers: &[]HashProvider,
    include_base: bool,
    get_fuzzy: bool,
    before_to_hash: BeforeHookFn?,
    after_to_hash: AfterHookFn?,
    before_to_hash_sync: BeforeHookFn?,
    after_to_hash_sync: AfterHookFn?,
    on_warn: WarnHandlerFn?,
}

export class ToHashOptions {
    algorithm: (&[]u8)?,
    max_length: usize?,
}

export class ToNumberOptions {
    min: i64,
    max: i64,
    algorithm: (&[]u8)?,
    hash_length: usize,
}

export class LoadProvidersOptions {
    include_base: bool,
}

export class Hashery {
    allocator: std.mem.Allocator,
    _providers: HashProviders,
    _default_algorithm: &[]u8,
    _default_algorithm_sync: &[]u8,
    _cache: Cache,
    _before_to_hash: BeforeHookFn?,
    _after_to_hash: AfterHookFn?,
    _before_to_hash_sync: BeforeHookFn?,
    _after_to_hash_sync: AfterHookFn?,
    _on_warn: WarnHandlerFn?,
    _warn_count: usize,
    fn init(allocator: std.mem.Allocator, options: HasheryOptions): !Hashery;
    fn deinit(_: auto);
    fn defaultAlgorithm(): &[]u8;
    fn setDefaultAlgorithm(_: auto, value: &[]u8);
    fn defaultAlgorithmSync(): &[]u8;
    fn setDefaultAlgorithmSync(_: auto, value: &[]u8);
    fn cache(_: auto): &mut Cache;
    fn providers(_: auto): &mut HashProviders;
    fn names(allocator: std.mem.Allocator): ![]&[]u8;
    fn warnCount(): usize;
    fn emitWarn(_: auto, msg: &[]u8);
    fn buildCacheKey(allocator: std.mem.Allocator, algorithm: &[]u8, data: &[]u8): ![]u8;
    fn truncateAlloc(allocator: std.mem.Allocator, hash: &[]u8, max_length: usize?): ![]u8;
    fn toHash(_: auto, allocator: std.mem.Allocator, data: &[]u8, options: ToHashOptions): ![]u8;
    fn toNumber(_: auto, data: &[]u8, options: ToNumberOptions): !i64;
    fn toHashSync(_: auto, allocator: std.mem.Allocator, data: &[]u8, options: ToHashOptions): ![]u8;
    fn toNumberSync(_: auto, data: &[]u8, options: ToNumberOptions): !i64;
    fn loadProviders(_: auto, list: &[]HashProvider, options: LoadProvidersOptions): !void;
}

export fn mapHexHashToRange(hash: &[]u8, min_val: i64, max_val: i64): !i64;
