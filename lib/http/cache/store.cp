// Source: Absorbed and extended from /data/dev/capsurf/_ref/moli/moli-http-cache/src/store.rs | Synced: 2026-12-03
// packages/http-cache/src/store.cp — Full RFC 9111 HTTP cache store supporting Disk sharded persistence & Memory mode,
// multi-Vary variants, streaming body writers, 206 Range synthesis, 304 revalidation, LRU eviction, and unsafe method invalidation.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { mkdir, exists, isDirectory, readFileSync, writeFileSync, remove, rmdir, rename, statSize } from "cap:fs";
import {
    META_FILE_NAME,
    INDEX_FILE_NAME,
    CacheError,
    StorageMode,
    HeaderPair,
    HttpCacheVaryHeader,
    HttpCacheEntryMetadata,
    HttpCachedEntry,
    HttpCacheEntryInfo,
    HttpCacheStats,
    CacheLookupStatus,
    CacheLookupResult,
    eqIgnoreAsciiCase,
    strEq,
    satAddU64,
    satSubU64,
    dupeStr,
    extractUrlOrigin,
    urlOriginMatches,
    resolveRelativeUrl,
} from "./types.cp";
import { stableCacheHash, formatHex64, keyForUrlAlloc, unixNowMs, uniqueSuffixAlloc } from "./time.cp";
import { safeBodyFileName, safeEntryKey, shardPrefix } from "./path_safety.cp";
import { captureVaryHeaders, varyHeadersMatch, buildVarySignature, freeVaryHeaders } from "./vary.cp";
import {
    HttpCacheResponsePolicy,
    responseCachePolicyAt,
    cacheableResponseStatus,
    cachedResponseIsStaleAt,
    cachedResponseIsFreshImmutableAt,
    cachedResponseCanServeStaleWhileRevalidateAt,
    requestHeaderRequiresValidation,
    requestCacheControlForbidsStorage,
    isUnsafeHttpMethod,
} from "./policy.cp";
import { validationHeadersFromHeaders, mergeNotModifiedHeaders, freeHeaderPairs } from "./revalidation.cp";
import { RangeResponse, synthesizeRangeResponse } from "./range.cp";
import {
    serializeMetadata,
    cloneMetadata,
    freeMetadata,
    writeMetadataFile,
    readMetadataFile,
    readPublishedBodyFile,
} from "./metadata.cp";
import { EvictionCandidate, planLruEviction } from "./eviction.cp";
import { HttpCacheBodyWriter } from "./writer.cp";

struct StoredEntry {
    key: string,
    variant_id: string,
    entry_dir: string?,
    metadata: HttpCacheEntryMetadata,
    body_mem: ([]u8)?,
    body_len: u64,
    meta_bytes: u64,
}

struct ActiveWriterGuard {
    key: string,
    variant_id: string,
    count: usize,
}

/// RFC 9111 HTTP Cache Store supporting both Disk (sharded directory + persistent index) and Memory modes.
pub struct HttpCacheStore {
    alloc: std.mem.Allocator,
    pub mode: StorageMode,
    pub root: string?,
    pub max_bytes: u64?,
    pub is_shared_cache: bool,
    pub allow_heuristic_freshness: bool,
    entries_list: ManagedVec<StoredEntry>,
    active_writers: ManagedVec<ActiveWriterGuard>,
    unreadable_count: usize,

    /// Creates an in-memory HTTP cache store (ideal for fast unit tests or ephemeral caching).
    pub static fn initMemory(alloc: std.mem.Allocator, max_bytes: u64?): HttpCacheStore {
        return HttpCacheStore{
            alloc: alloc,
            mode: StorageMode.Memory,
            root: null,
            max_bytes: max_bytes,
            is_shared_cache: true,
            allow_heuristic_freshness: true,
            entries_list: ManagedVec<StoredEntry>.init(alloc),
            active_writers: ManagedVec<ActiveWriterGuard>.init(alloc),
            unreadable_count: 0,
        };
    }

    /// Creates a disk-backed sharded HTTP cache store rooted at `root`.
    /// Automatically loads existing published entries from `<root>/index.meta` if present.
    pub static fn initDisk(
        alloc: std.mem.Allocator,
        root: string,
        max_bytes: u64?,
    ): HttpCacheStore ! CacheError {
        const root_copy = try dupeStr(alloc, root);
        errdefer unsafe { alloc.free(root_copy); }

        if (!exists(root_copy)) {
            mkdir(root_copy);
        }

        let store = HttpCacheStore{
            alloc: alloc,
            mode: StorageMode.Disk,
            root: root_copy,
            max_bytes: max_bytes,
            is_shared_cache: true,
            allow_heuristic_freshness: true,
            entries_list: ManagedVec<StoredEntry>.init(alloc),
            active_writers: ManagedVec<ActiveWriterGuard>.init(alloc),
            unreadable_count: 0,
        };
        errdefer store.deinit();

        try store.loadIndexFromDisk();
        return store;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            _.freeStoredEntry(_.entries_list.items[i]);
            i += 1;
        }
        _.entries_list.deinit();

        unsafe {
            let j: usize = 0;
            while (j < _.active_writers.items.len) {
                _.alloc.free(_.active_writers.items[j].key);
                _.alloc.free(_.active_writers.items[j].variant_id);
                j += 1;
            }
        }
        _.active_writers.deinit();

        if (_.root != null) {
            unsafe { _.alloc.free(_.root.?); }
        }
    }

    /// Returns the stable 16-hex cache key for a URL.
    pub static fn keyForUrl(alloc: std.mem.Allocator, url: string): ([]u8) ! CacheError {
        return keyForUrlAlloc(alloc, url);
    }

    /// Computes a deterministic 16-hex variant ID from captured Vary headers.
    pub static fn variantIdForVary(
        alloc: std.mem.Allocator,
        vary_headers: []const HttpCacheVaryHeader,
    ): ([]u8) ! CacheError {
        if (vary_headers.len == 0) {
            return dupeStr(alloc, "0000000000000000");
        }
        const sig = try buildVarySignature(alloc, vary_headers);
        defer unsafe { alloc.free(sig); }
        const h = stableCacheHash(sig);
        let tmp: [16]u8 = undefined;
        const hex = formatHex64(h, &tmp);
        return dupeStr(alloc, hex);
    }

    /// Returns true if the store contains at least one published entry for `key`.
    pub fn containsEntryPath(key: string): bool {
        if (!safeEntryKey(key)) return false;
        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            if (strEq(_.entries_list.items[i].key, key)) return true;
            i += 1;
        }
        return false;
    }

    /// Starts a streaming body writer for `(key, variant_id)`.
    pub fn createBodyWriterForVariant(
        *_,
        key: string,
        variant_id: string,
    ): HttpCacheBodyWriter ! CacheError {
        if (!safeEntryKey(key) || !safeEntryKey(variant_id)) {
            return CacheError.InvalidKey;
        }

        let dir_path: ([]u8)? = null;
        defer {
            if (dir_path != null) unsafe { _.alloc.free(dir_path.?); }
        }

        if (_.mode == StorageMode.Disk && _.root != null) {
            const shard = shardPrefix(key) ?? return CacheError.InvalidKey;
            const shard_dir = std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ _.root.?, shard }) catch return CacheError.OutOfMemory;
            defer unsafe { _.alloc.free(shard_dir); }
            if (!exists(shard_dir)) {
                mkdir(shard_dir);
            }
            const ed = std.fmt.allocPrint(_.alloc, "{s}/{s}__{s}.entry", .{ shard_dir, key, variant_id }) catch return CacheError.OutOfMemory;
            if (!exists(ed)) {
                mkdir(ed);
            }
            dir_path = ed;
        }

        try _.incrementActiveWriter(key, variant_id);
        const writer = HttpCacheBodyWriter.init(
            _.alloc,
            key,
            variant_id,
            _.mode,
            if (dir_path != null) dir_path.? else null,
            _.max_bytes,
        ) catch |e| {
            _.decrementActiveWriter(key, variant_id);
            return e;
        };
        return writer;
    }

    /// Starts a streaming body writer for the default variant of `key`.
    pub fn createBodyWriter(*_, key: string): HttpCacheBodyWriter ! CacheError {
        return _.createBodyWriterForVariant(key, "0000000000000000");
    }

    /// Aborts a streaming writer and releases its active-writer protection.
    pub fn abortBodyWriter(*_, writer: *HttpCacheBodyWriter) {
        if (!writer.finished && !writer.aborted) {
            writer.abort();
            _.decrementActiveWriter(writer.key, writer.variant_id);
        }
    }

    /// Atomically publishes a completed `HttpCacheBodyWriter` and its metadata into the store,
    /// replacing any previous body for `(key, variant_id)` and running LRU eviction if needed.
    pub fn finishBodyWriter(
        *_,
        writer: *HttpCacheBodyWriter,
        metadata: HttpCacheEntryMetadata,
    ): void ! CacheError {
        if (writer.finished || writer.aborted) return CacheError.WriterAlreadyFinished;

        // 1. Flush body bytes to disk before metadata publication
        try writer.flushToDisk();

        const published_meta = metadata.withBodyFile(writer.body_name);
        let meta_size: u64 = 0;

        let prev_disk_body: ([]u8)? = null;
        defer {
            if (prev_disk_body != null) unsafe { _.alloc.free(prev_disk_body.?); }
        }

        if (_.mode == StorageMode.Disk && writer.entry_dir != null) {
            prev_disk_body = try readPublishedBodyFile(_.alloc, writer.entry_dir.?);
            meta_size = try writeMetadataFile(_.alloc, writer.entry_dir.?, published_meta);
            // Clean up replaced body file only after metadata rename succeeded
            if (prev_disk_body != null && !strEq(prev_disk_body.?, writer.body_name)) {
                const old_path = std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ writer.entry_dir.?, prev_disk_body.? }) catch null;
                if (old_path != null) {
                    if (exists(old_path.?)) remove(old_path.?);
                    unsafe { _.alloc.free(old_path.?); }
                }
            }
        } else {
            const ser = try serializeMetadata(_.alloc, published_meta);
            meta_size = @intCast(ser.len);
            unsafe { _.alloc.free(ser); }
        }

        // 2. Clone metadata and body (for Memory mode) into store index
        const cloned_meta = try cloneMetadata(_.alloc, published_meta);
        errdefer freeMetadata(_.alloc, cloned_meta);

        let body_copy: ([]u8)? = null;
        if (_.mode == StorageMode.Memory) {
            body_copy = unsafe { _.alloc.dupe(u8, writer.writtenBytes()) } catch return CacheError.OutOfMemory;
        }
        errdefer {
            if (body_copy != null) unsafe { _.alloc.free(body_copy.?); }
        }

        const key_copy = try dupeStr(_.alloc, writer.key);
        errdefer unsafe { _.alloc.free(key_copy); }
        const var_copy = try dupeStr(_.alloc, writer.variant_id);
        errdefer unsafe { _.alloc.free(var_copy); }
        let dir_copy: string? = null;
        if (writer.entry_dir != null) {
            dir_copy = try dupeStr(_.alloc, writer.entry_dir.?);
        }
        errdefer {
            if (dir_copy != null) unsafe { _.alloc.free(dir_copy.?); }
        }

        const new_entry = StoredEntry{
            key: key_copy,
            variant_id: var_copy,
            entry_dir: dir_copy,
            metadata: cloned_meta,
            body_mem: body_copy,
            body_len: writer.body_bytes_written,
            meta_bytes: meta_size,
        };

        // Replace existing slot if same (key, variant_id), else append
        let replaced = false;
        let idx: usize = 0;
        while (idx < _.entries_list.items.len) {
            if (strEq(_.entries_list.items[idx].key, writer.key) &&
                strEq(_.entries_list.items[idx].variant_id, writer.variant_id))
            {
                _.freeStoredEntry(_.entries_list.items[idx]);
                _.entries_list.items[idx] = new_entry;
                replaced = true;
                break;
            }
            idx += 1;
        }
        if (!replaced) {
            _.entries_list.push(new_entry) catch return CacheError.OutOfMemory;
        }

        writer.finished = true;
        _.decrementActiveWriter(writer.key, writer.variant_id);

        if (_.mode == StorageMode.Disk) {
            try _.saveIndexToDisk();
        }

        // Enforce LRU capacity budget (leaving 12.5% headroom on eviction)
        if (_.max_bytes != null) {
            const limit = _.max_bytes.?;
            const trim_target = limit - (limit / 8);
            const entry_bytes = satAddU64(writer.body_bytes_written, meta_size);
            const protect_key: string? = if (entry_bytes <= limit) writer.key else null;
            const protect_var: string? = if (entry_bytes <= limit) writer.variant_id else null;
            try _.pruneToLimit(limit, trim_target, protect_key, protect_var);
        }
    }

    /// Convenience helper: stores a complete body in one step under the default variant.
    pub fn storeBody(
        *_,
        key: string,
        metadata: HttpCacheEntryMetadata,
        body: []const u8,
    ): void ! CacheError {
        let writer = try _.createBodyWriter(key);
        defer writer.deinit();
        writer.writeAll(body) catch |e| {
            _.abortBodyWriter(&writer);
            return e;
        };
        try _.finishBodyWriter(&writer, metadata);
    }

    /// High-level RFC 9111 response storage:
    /// - Validates status code, redirect/Set-Cookie constraints, request `no-store`, response Cache-Control, and `Vary: *`
    /// - Captures normalized `Vary` headers and computes variant slot
    /// - Stores body & metadata atomically.
    /// Returns `true` if stored, `false` if response is non-cacheable.
    pub fn storeResponse(
        *_,
        request_url: string,
        final_url: string,
        status: u16,
        request_headers: []const HeaderPair,
        response_headers: []const HeaderPair,
        body: []const u8,
        now_ms: u64,
    ): bool ! CacheError {
        if (!cacheableResponseStatus(status) || !strEq(request_url, final_url)) {
            return false;
        }

        // Check request Cache-Control: no-store
        let ri: usize = 0;
        while (ri < request_headers.len) {
            if (eqIgnoreAsciiCase(request_headers[ri].name, "cache-control")) {
                if (try requestCacheControlForbidsStorage(_.alloc, request_headers[ri].value)) {
                    return false;
                }
            }
            ri += 1;
        }

        // Shared cache refuses responses with Set-Cookie
        if (_.is_shared_cache) {
            let hi: usize = 0;
            while (hi < response_headers.len) {
                if (eqIgnoreAsciiCase(response_headers[hi].name, "set-cookie")) {
                    return false;
                }
                hi += 1;
            }
        }

        const policy = try responseCachePolicyAt(
            _.alloc,
            response_headers,
            now_ms,
            _.is_shared_cache,
            _.allow_heuristic_freshness,
        );
        if (!policy.store) return false;

        // Capture Vary headers; Vary: * cannot be safely stored/matched
        const vary_opt = captureVaryHeaders(_.alloc, request_headers, response_headers) catch |e| return e;
        if (vary_opt == null) return false;
        const vary_headers = vary_opt.?;
        defer freeVaryHeaders(_.alloc, vary_headers);

        const key = try keyForUrlAlloc(_.alloc, request_url);
        defer unsafe { _.alloc.free(key); }
        const variant_id = try HttpCacheStore.variantIdForVary(_.alloc, vary_headers);
        defer unsafe { _.alloc.free(variant_id); }

        const meta = HttpCacheEntryMetadata.init(
            request_url,
            final_url,
            status,
            response_headers,
            now_ms,
            policy.expires_at_unix_ms,
            vary_headers,
        );

        let writer = try _.createBodyWriterForVariant(key, variant_id);
        defer writer.deinit();
        writer.writeAll(body) catch |e| {
            _.abortBodyWriter(&writer);
            if (e == CacheError.ExceedsMaxBytes) return false;
            return e;
        };
        try _.finishBodyWriter(&writer, meta);
        return true;
    }

    /// Loads a completed cache entry for `(key, variant_id)`.
    /// Caller owns the returned `HttpCachedEntry` and must call `freeCachedEntry`.
    pub fn loadEntryVariant(key: string, variant_id: string): HttpCachedEntry? ! CacheError {
        if (!safeEntryKey(key) || !safeEntryKey(variant_id)) return null;
        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            const item = _.entries_list.items[i];
            if (strEq(item.key, key) && strEq(item.variant_id, variant_id)) {
                return try _.materializeEntry(item);
            }
            i += 1;
        }
        return null;
    }

    /// Loads the default variant (or first variant) for `key`.
    pub fn loadEntry(key: string): HttpCachedEntry? ! CacheError {
        if (!safeEntryKey(key)) return null;
        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            if (strEq(_.entries_list.items[i].key, key)) {
                return try _.materializeEntry(_.entries_list.items[i]);
            }
            i += 1;
        }
        return null;
    }

    /// High-level RFC 9111 cache lookup for `(method, url, request_headers)` at `now_ms`.
    /// Handles:
    ///   - Only GET / HEAD are servable from cache
    ///   - Request `Cache-Control: no-cache` / `max-age=0` / `Pragma: no-cache` (forces validation unless fresh+immutable)
    ///   - Multi-Vary variant selection
    ///   - Fresh hit vs `stale-while-revalidate` vs `NeedsRevalidation`
    ///   - Updates `last_used_at_unix_ms` on fresh hit
    pub fn lookup(
        *_,
        method: string,
        url: string,
        request_headers: []const HeaderPair,
        now_ms: u64,
    ): CacheLookupResult ! CacheError {
        if (!eqIgnoreAsciiCase(method, "GET") && !eqIgnoreAsciiCase(method, "HEAD")) {
            return CacheLookupResult{
                status: CacheLookupStatus.Miss,
                key: "",
                variant_id: "",
                entry: null,
            };
        }

        let force_validate = false;
        let ri: usize = 0;
        while (ri < request_headers.len) {
            if (try requestHeaderRequiresValidation(_.alloc, request_headers[ri].name, request_headers[ri].value)) {
                force_validate = true;
            }
            ri += 1;
        }

        const key = try keyForUrlAlloc(_.alloc, url);
        defer unsafe { _.alloc.free(key); }

        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            if (strEq(_.entries_list.items[i].key, key)) {
                const matched = try varyHeadersMatch(_.alloc, _.entries_list.items[i].metadata.vary_headers, request_headers);
                if (matched) {
                    const entry_opt = _.materializeEntry(_.entries_list.items[i]) catch |e| return e;
                    if (entry_opt == null) {
                        i += 1;
                        continue;
                    }
                    const entry = entry_opt.?;

                    // Check fresh immutable bypass of reload validation
                    const is_fresh_imm = try cachedResponseIsFreshImmutableAt(
                        _.alloc,
                        now_ms,
                        entry.metadata.headers,
                        entry.metadata.expires_at_unix_ms,
                    );
                    const is_stale = if (is_fresh_imm)
                        false
                    else
                        cachedResponseIsStaleAt(now_ms, entry.metadata.expires_at_unix_ms, force_validate);

                    const key_out = try dupeStr(_.alloc, _.entries_list.items[i].key);
                    const var_out = dupeStr(_.alloc, _.entries_list.items[i].variant_id) catch |e| {
                        unsafe { _.alloc.free(key_out); }
                        freeCachedEntry(_.alloc, entry);
                        return e;
                    };

                    if (!is_stale) {
                        // Touch LRU timestamp on fresh hit
                        try _.touchEntryAtIndex(i, now_ms);
                        return CacheLookupResult{
                            status: CacheLookupStatus.FreshHit,
                            key: key_out,
                            variant_id: var_out,
                            entry: entry,
                        };
                    }

                    // Check stale-while-revalidate window (when not forced to validate)
                    if (!force_validate) {
                        const swr_ok = try cachedResponseCanServeStaleWhileRevalidateAt(
                            _.alloc,
                            now_ms,
                            entry.metadata.headers,
                            entry.metadata.expires_at_unix_ms,
                        );
                        if (swr_ok) {
                            try _.touchEntryAtIndex(i, now_ms);
                            return CacheLookupResult{
                                status: CacheLookupStatus.StaleWhileRevalidate,
                                key: key_out,
                                variant_id: var_out,
                                entry: entry,
                            };
                        }
                    }

                    return CacheLookupResult{
                        status: CacheLookupStatus.NeedsRevalidation,
                        key: key_out,
                        variant_id: var_out,
                        entry: entry,
                    };
                }
            }
            i += 1;
        }

        return CacheLookupResult{
            status: CacheLookupStatus.Miss,
            key: "",
            variant_id: "",
            entry: null,
        };
    }

    /// Serves a `Range: bytes=...` request directly from a fresh cached full representation,
    /// synthesizing 206 Partial Content or 416 Range Not Satisfiable.
    /// Returns `null` on cache miss or stale entry.
    pub fn lookupRange(
        *_,
        url: string,
        request_headers: []const HeaderPair,
        range_header: string,
        now_ms: u64,
    ): RangeResponse? ! CacheError {
        const res = try _.lookup("GET", url, request_headers, now_ms);
        defer freeLookupResult(_.alloc, res);

        if (res.status != CacheLookupStatus.FreshHit && res.status != CacheLookupStatus.StaleWhileRevalidate) {
            return null;
        }
        if (res.entry == null) return null;
        const cached = res.entry.?;
        const range_resp = try synthesizeRangeResponse(_.alloc, cached.metadata.headers, cached.body, range_header);
        return range_resp;
    }

    /// Generates conditional request headers (`If-None-Match` / `If-Modified-Since`) for a cached entry.
    pub fn buildValidationHeaders(entry: HttpCachedEntry): ([]HeaderPair) ! CacheError {
        return validationHeadersFromHeaders(_.alloc, entry.metadata.headers);
    }

    /// Applies a `304 Not Modified` response to an existing cached entry:
    /// merges updated response headers, recalculates expiration, updates `last_used_at_unix_ms`,
    /// and persists updated metadata while preserving the cached body.
    pub fn applyNotModified(
        *_,
        key: string,
        variant_id: string,
        not_modified_headers: []const HeaderPair,
        now_ms: u64,
    ): bool ! CacheError {
        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            if (strEq(_.entries_list.items[i].key, key) && strEq(_.entries_list.items[i].variant_id, variant_id)) {
                const merged = try mergeNotModifiedHeaders(_.alloc, _.entries_list.items[i].metadata.headers, not_modified_headers);
                defer freeHeaderPairs(_.alloc, merged);

                const policy = try responseCachePolicyAt(
                    _.alloc,
                    merged,
                    now_ms,
                    _.is_shared_cache,
                    _.allow_heuristic_freshness,
                );

                // Rebuild metadata with merged headers & refreshed expiration
                let updated = _.entries_list.items[i].metadata;
                updated.headers = merged;
                updated.last_used_at_unix_ms = now_ms;
                updated.expires_at_unix_ms = policy.expires_at_unix_ms;

                const cloned = try cloneMetadata(_.alloc, updated);
                freeMetadata(_.alloc, _.entries_list.items[i].metadata);
                _.entries_list.items[i].metadata = cloned;

                if (_.mode == StorageMode.Disk && _.entries_list.items[i].entry_dir != null) {
                    const meta_bytes = try writeMetadataFile(_.alloc, _.entries_list.items[i].entry_dir.?, cloned);
                    _.entries_list.items[i].meta_bytes = meta_bytes;
                }
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Refreshes metadata for a loaded entry only if it still points at the same `body_file`.
    pub fn refreshLoadedEntryMetadata(
        *_,
        key: string,
        variant_id: string,
        metadata: HttpCacheEntryMetadata,
    ): bool ! CacheError {
        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            if (strEq(_.entries_list.items[i].key, key) && strEq(_.entries_list.items[i].variant_id, variant_id)) {
                if (!strEq(_.entries_list.items[i].metadata.body_file, metadata.body_file)) {
                    return false;
                }
                const cloned = try cloneMetadata(_.alloc, metadata);
                freeMetadata(_.alloc, _.entries_list.items[i].metadata);
                _.entries_list.items[i].metadata = cloned;

                if (_.mode == StorageMode.Disk && _.entries_list.items[i].entry_dir != null) {
                    const meta_bytes = try writeMetadataFile(_.alloc, _.entries_list.items[i].entry_dir.?, cloned);
                    _.entries_list.items[i].meta_bytes = meta_bytes;
                }
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Updates `last_used_at_unix_ms` for an entry if its `body_file` still matches.
    pub fn touchLoadedEntry(
        *_,
        key: string,
        variant_id: string,
        expected_body_file: string,
        now_ms: u64,
    ): bool ! CacheError {
        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            if (strEq(_.entries_list.items[i].key, key) && strEq(_.entries_list.items[i].variant_id, variant_id)) {
                if (!strEq(_.entries_list.items[i].metadata.body_file, expected_body_file)) {
                    return false;
                }
                try _.touchEntryAtIndex(i, now_ms);
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// RFC 9111 §4.4 Unsafe Method Invalidation:
    /// When a non-safe method (POST, PUT, DELETE, PATCH, etc.) succeeds against `target_url`,
    /// invalidates all cached variants for `target_url`, plus any same-origin `Location` and
    /// `Content-Location` URLs present in `response_headers`.
    /// Returns the number of invalidated cache entries.
    pub fn invalidateForUnsafeMethod(
        *_,
        method: string,
        target_url: string,
        response_headers: []const HeaderPair,
    ): usize ! CacheError {
        if (!isUnsafeHttpMethod(method)) return 0;

        let removed: usize = 0;
        const target_key = try keyForUrlAlloc(_.alloc, target_url);
        defer unsafe { _.alloc.free(target_key); }
        removed += try _.removeEntry(target_key);

        const target_origin_opt = extractUrlOrigin(target_url);
        let i: usize = 0;
        while (i < response_headers.len) {
            if (eqIgnoreAsciiCase(response_headers[i].name, "location") ||
                eqIgnoreAsciiCase(response_headers[i].name, "content-location"))
            {
                const resolved = try resolveRelativeUrl(_.alloc, target_url, response_headers[i].value);
                defer unsafe { _.alloc.free(resolved); }

                // RFC 9111 §4.4: only invalidate Location/Content-Location if same origin as target_url
                let same_origin = true;
                if (target_origin_opt != null) {
                    same_origin = urlOriginMatches(resolved, target_origin_opt.?);
                }
                if (same_origin) {
                    const loc_key = try keyForUrlAlloc(_.alloc, resolved);
                    defer unsafe { _.alloc.free(loc_key); }
                    removed += try _.removeEntry(loc_key);
                }
            }
            i += 1;
        }
        return removed;
    }

    /// Removes all variants for `key`. Returns number of variants removed.
    pub fn removeEntry(*_, key: string): usize ! CacheError {
        if (!safeEntryKey(key)) return 0;
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            if (strEq(_.entries_list.items[i].key, key)) {
                _.removeEntryAtIndex(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        if (removed > 0 && _.mode == StorageMode.Disk) {
            try _.saveIndexToDisk();
        }
        return removed;
    }

    /// Removes all entries whose `request_url` or `final_url` matches `origin_url`'s origin.
    pub fn removeEntriesForOrigin(*_, origin_url: string): usize ! CacheError {
        const origin_opt = extractUrlOrigin(origin_url);
        if (origin_opt == null) return 0;
        const origin = origin_opt.?;

        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            const meta = _.entries_list.items[i].metadata;
            if (urlOriginMatches(meta.request_url, origin) || urlOriginMatches(meta.final_url, origin)) {
                _.removeEntryAtIndex(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        if (removed > 0 && _.mode == StorageMode.Disk) {
            try _.saveIndexToDisk();
        }
        return removed;
    }

    /// Clears all entries managed by this store.
    pub fn clear(*_): void ! CacheError {
        while (_.entries_list.items.len > 0) {
            _.removeEntryAtIndex(0);
        }
        _.unreadable_count = 0;
        if (_.mode == StorageMode.Disk) {
            try _.saveIndexToDisk();
        }
    }

    /// Returns lightweight info snapshots for all readable entries.
    pub fn entries(alloc: std.mem.Allocator): ([]HttpCacheEntryInfo) ! CacheError {
        let out = ManagedVec<HttpCacheEntryInfo>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) {
                unsafe {
                    alloc.free(out.items[k].key);
                    alloc.free(out.items[k].variant_id);
                }
                freeMetadata(alloc, out.items[k].metadata);
                k += 1;
            }
        }

        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            const item = _.entries_list.items[i];
            const k_copy = try dupeStr(alloc, item.key);
            const v_copy = dupeStr(alloc, item.variant_id) catch |e| {
                unsafe { alloc.free(k_copy); }
                return e;
            };
            const m_copy = cloneMetadata(alloc, item.metadata) catch |e| {
                unsafe {
                    alloc.free(k_copy);
                    alloc.free(v_copy);
                }
                return e;
            };
            out.push(HttpCacheEntryInfo{
                key: k_copy,
                variant_id: v_copy,
                metadata: m_copy,
                body_len: item.body_len,
                entry_size_bytes: satAddU64(item.body_len, item.meta_bytes),
            }) catch {
                unsafe {
                    alloc.free(k_copy);
                    alloc.free(v_copy);
                }
                freeMetadata(alloc, m_copy);
                return CacheError.OutOfMemory;
            };
            i += 1;
        }
        return unsafe { alloc.dupe(HttpCacheEntryInfo, out.asSlice()) } catch return CacheError.OutOfMemory;
    }

    /// Returns aggregate cache statistics.
    pub fn stats(): HttpCacheStats {
        let s = HttpCacheStats.zero();
        s.unreadable_entry_count = _.unreadable_count;
        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            const item = _.entries_list.items[i];
            s.entry_count += 1;
            s.readable_body_bytes = satAddU64(s.readable_body_bytes, item.body_len);
            s.total_bytes = satAddU64(s.total_bytes, satAddU64(item.body_len, item.meta_bytes));
            i += 1;
        }
        return s;
    }

    /// Explicitly trims the cache down to `max_bytes` using LRU order.
    pub fn trimToMaxBytes(*_): void ! CacheError {
        if (_.max_bytes != null) {
            try _.pruneToLimit(_.max_bytes.?, _.max_bytes.?, null, null);
        }
    }

    // -----------------------------------------------------------------------
    // Internal helpers
    // -----------------------------------------------------------------------

    fn materializeEntry(item: StoredEntry): HttpCachedEntry? ! CacheError {
        if (_.mode == StorageMode.Memory) {
            if (item.body_mem == null) return null;
            const meta_copy = try cloneMetadata(_.alloc, item.metadata);
            errdefer freeMetadata(_.alloc, meta_copy);
            const body_copy = unsafe { _.alloc.dupe(u8, item.body_mem.?) } catch return CacheError.OutOfMemory;
            return HttpCachedEntry{
                metadata: meta_copy,
                body: body_copy,
            };
        }

        // Disk mode: verify safe body filename & read body file
        if (item.entry_dir == null || !safeBodyFileName(item.metadata.body_file)) {
            return null;
        }
        const body_path = std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ item.entry_dir.?, item.metadata.body_file }) catch return CacheError.OutOfMemory;
        defer unsafe { _.alloc.free(body_path); }
        if (!exists(body_path)) {
            return null;
        }
        const raw_body = readFileSync(body_path);
        const meta_copy = try cloneMetadata(_.alloc, item.metadata);
        errdefer freeMetadata(_.alloc, meta_copy);
        const body_copy = unsafe { _.alloc.dupe(u8, raw_body) } catch return CacheError.OutOfMemory;
        return HttpCachedEntry{
            metadata: meta_copy,
            body: body_copy,
        };
    }

    fn touchEntryAtIndex(*_, idx: usize, now_ms: u64): void ! CacheError {
        _.entries_list.items[idx].metadata.last_used_at_unix_ms = now_ms;
        if (_.mode == StorageMode.Disk && _.entries_list.items[idx].entry_dir != null) {
            const meta_bytes = try writeMetadataFile(_.alloc, _.entries_list.items[idx].entry_dir.?, _.entries_list.items[idx].metadata);
            _.entries_list.items[idx].meta_bytes = meta_bytes;
        }
    }

    fn removeEntryAtIndex(*_, idx: usize) {
        const item = _.entries_list.items[idx];
        if (_.mode == StorageMode.Disk && item.entry_dir != null) {
            _.removeDiskEntryDir(item.entry_dir.?, item.metadata.body_file);
        }
        _.freeStoredEntry(item);
        * = _.entries_list.orderedRemove(idx);
    }

    fn removeDiskEntryDir(entry_dir: string, body_file: string) {
        const meta_path = std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ entry_dir, META_FILE_NAME }) catch null;
        if (meta_path != null) {
            if (exists(meta_path.?)) remove(meta_path.?);
            unsafe { _.alloc.free(meta_path.?); }
        }
        if (safeBodyFileName(body_file)) {
            const bp = std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ entry_dir, body_file }) catch null;
            if (bp != null) {
                if (exists(bp.?)) remove(bp.?);
                unsafe { _.alloc.free(bp.?); }
            }
        }
        if (exists(entry_dir)) {
            rmdir(entry_dir);
        }
    }

    fn freeStoredEntry(item: StoredEntry) {
        unsafe {
            _.alloc.free(item.key);
            _.alloc.free(item.variant_id);
            if (item.entry_dir != null) _.alloc.free(item.entry_dir.?);
        }
        freeMetadata(_.alloc, item.metadata);
        if (item.body_mem != null) unsafe { _.alloc.free(item.body_mem.?); }
    }

    fn isEntryProtected(key: string, variant_id: string, protect_key: string?, protect_var: string?): bool {
        if (protect_key != null && protect_var != null) {
            if (strEq(key, protect_key.?) && strEq(variant_id, protect_var.?)) return true;
        }
        let i: usize = 0;
        while (i < _.active_writers.items.len) {
            if (strEq(_.active_writers.items[i].key, key) &&
                strEq(_.active_writers.items[i].variant_id, variant_id) &&
                _.active_writers.items[i].count > 0)
            {
                return true;
            }
            i += 1;
        }
        return false;
    }

    fn pruneToLimit(
        *_,
        max_bytes: u64,
        trim_target: u64,
        protect_key: string?,
        protect_var: string?,
    ): void ! CacheError {
        if (_.entries_list.items.len == 0) return;

        let candidates_vec = ManagedVec<EvictionCandidate>.init(_.alloc);
        candidates_vec.reserve(_.entries_list.items.len) catch return CacheError.OutOfMemory;

        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            const item = _.entries_list.items[i];
            candidates_vec.appendAssumeCapacity(EvictionCandidate{
                index: i,
                last_used_at_unix_ms: item.metadata.last_used_at_unix_ms,
                size_bytes: satAddU64(item.body_len, item.meta_bytes),
                protected: _.isEntryProtected(item.key, item.variant_id, protect_key, protect_var),
            });
            i += 1;
        }

        const plan = try planLruEviction(_.alloc, candidates_vec.asSlice(), max_bytes, trim_target);
        defer unsafe { _.alloc.free(plan.evict_indices); }

        if (plan.evict_indices.len == 0) return;

        // Sort evict_indices descending so removals don't invalidate lower indices
        let desc_vec = ManagedVec<usize>.init(_.alloc);
        desc_vec.reserve(plan.evict_indices.len) catch return CacheError.OutOfMemory;
        let k: usize = 0;
        while (k < plan.evict_indices.len) {
            desc_vec.appendAssumeCapacity(plan.evict_indices[k]);
            k += 1;
        }
        let desc = desc_vec.asMutSlice();
        let a: usize = 1;
        while (a < desc.len) {
            const val = desc[a];
            let b: usize = a;
            while (b > 0 && desc[b - 1] < val) {
                desc[b] = desc[b - 1];
                b -= 1;
            }
            desc[b] = val;
            a += 1;
        }

        let r: usize = 0;
        while (r < desc.len) {
            _.removeEntryAtIndex(desc[r]);
            r += 1;
        }

        if (_.mode == StorageMode.Disk) {
            try _.saveIndexToDisk();
        }
    }

    fn incrementActiveWriter(*_, key: string, variant_id: string): void ! CacheError {
        let i: usize = 0;
        while (i < _.active_writers.items.len) {
            if (strEq(_.active_writers.items[i].key, key) && strEq(_.active_writers.items[i].variant_id, variant_id)) {
                _.active_writers.items[i].count += 1;
                return;
            }
            i += 1;
        }
        const k = try dupeStr(_.alloc, key);
        const v = dupeStr(_.alloc, variant_id) catch |e| {
            unsafe { _.alloc.free(k); }
            return e;
        };
        _.active_writers.push(ActiveWriterGuard{
            key: k,
            variant_id: v,
            count: 1,
        }) catch {
            unsafe {
                _.alloc.free(k);
                _.alloc.free(v);
            }
            return CacheError.OutOfMemory;
        };
    }

    fn decrementActiveWriter(*_, key: string, variant_id: string) {
        let i: usize = 0;
        while (i < _.active_writers.items.len) {
            if (strEq(_.active_writers.items[i].key, key) && strEq(_.active_writers.items[i].variant_id, variant_id)) {
                if (_.active_writers.items[i].count > 0) {
                    _.active_writers.items[i].count -= 1;
                }
                if (_.active_writers.items[i].count == 0) {
                    unsafe {
                        _.alloc.free(_.active_writers.items[i].key);
                        _.alloc.free(_.active_writers.items[i].variant_id);
                    }
                    * = _.active_writers.orderedRemove(i);
                }
                return;
            }
            i += 1;
        }
    }

    fn saveIndexToDisk(): void ! CacheError {
        if (_.root == null) return;
        let buf = OwnedBytes.init(_.alloc);

        let i: usize = 0;
        while (i < _.entries_list.items.len) {
            const item = _.entries_list.items[i];
            buf.appendSlice(item.key) catch return CacheError.OutOfMemory;
            buf.appendByte('\t') catch return CacheError.OutOfMemory;
            buf.appendSlice(item.variant_id) catch return CacheError.OutOfMemory;
            buf.appendByte('\n') catch return CacheError.OutOfMemory;
            i += 1;
        }

        const suffix = try uniqueSuffixAlloc(_.alloc);
        defer unsafe { _.alloc.free(suffix); }
        const tmp_idx = std.fmt.allocPrint(_.alloc, "{s}/index.{s}.tmp", .{ _.root.?, suffix }) catch return CacheError.OutOfMemory;
        defer unsafe { _.alloc.free(tmp_idx); }
        const idx_path = std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ _.root.?, INDEX_FILE_NAME }) catch return CacheError.OutOfMemory;
        defer unsafe { _.alloc.free(idx_path); }

        writeFileSync(tmp_idx, buf.asSlice());
        rename(tmp_idx, idx_path);
    }

    fn loadIndexFromDisk(*_): void ! CacheError {
        if (_.root == null) return;
        const idx_path = std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ _.root.?, INDEX_FILE_NAME }) catch return CacheError.OutOfMemory;
        defer unsafe { _.alloc.free(idx_path); }

        if (!exists(idx_path)) return;
        const raw = readFileSync(idx_path);
        if (raw.len == 0) return;

        let line_start: usize = 0;
        let pos: usize = 0;
        while (pos <= raw.len) {
            if (pos == raw.len || raw[pos] == '\n') {
                let line = raw[line_start..pos];
                if (line.len > 0 && line[line.len - 1] == '\r') {
                    line = line[0 .. line.len - 1];
                }
                if (line.len > 0) {
                    let tab_idx: usize? = null;
                    let k: usize = 0;
                    while (k < line.len) {
                        if (line[k] == '\t') {
                            tab_idx = k;
                            break;
                        }
                        k += 1;
                    }
                    if (tab_idx != null) {
                        const key = line[0..tab_idx.?];
                        const variant_id = line[tab_idx.? + 1 .. line.len];
                        if (safeEntryKey(key) && safeEntryKey(variant_id)) {
                            const shard = shardPrefix(key);
                            if (shard != null) {
                                const entry_dir = std.fmt.allocPrint(
                                    _.alloc,
                                    "{s}/{s}/{s}__{s}.entry",
                                    .{ _.root.?, shard.?, key, variant_id },
                                ) catch return CacheError.OutOfMemory;
                                const meta_opt = readMetadataFile(_.alloc, entry_dir) catch |e| return e;
                                if (meta_opt == null) {
                                    _.unreadable_count += 1;
                                    unsafe { _.alloc.free(entry_dir); }
                                } else {
                                    const meta = meta_opt.?;
                                    if (!safeBodyFileName(meta.body_file)) {
                                        _.unreadable_count += 1;
                                        freeMetadata(_.alloc, meta);
                                        unsafe { _.alloc.free(entry_dir); }
                                    } else {
                                        const bp = std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ entry_dir, meta.body_file }) catch {
                                            freeMetadata(_.alloc, meta);
                                            unsafe { _.alloc.free(entry_dir); }
                                            return CacheError.OutOfMemory;
                                        };
                                        defer unsafe { _.alloc.free(bp); }
                                        if (!exists(bp)) {
                                            _.unreadable_count += 1;
                                            freeMetadata(_.alloc, meta);
                                            unsafe { _.alloc.free(entry_dir); }
                                        } else {
                                            const bsize_i32 = statSize(bp);
                                            const blen: u64 = if (bsize_i32 > 0) @intCast(bsize_i32) else 0;
                                            const mp = std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ entry_dir, META_FILE_NAME }) catch null;
                                            let mlen: u64 = 0;
                                            if (mp != null) {
                                                const ms = statSize(mp.?);
                                                if (ms > 0) mlen = @intCast(ms);
                                                unsafe { _.alloc.free(mp.?); }
                                            }
                                            const k_copy = try dupeStr(_.alloc, key);
                                            const v_copy = dupeStr(_.alloc, variant_id) catch |e| {
                                                unsafe { _.alloc.free(k_copy); }
                                                freeMetadata(_.alloc, meta);
                                                unsafe { _.alloc.free(entry_dir); }
                                                return e;
                                            };
                                            _.entries_list.push(StoredEntry{
                                                key: k_copy,
                                                variant_id: v_copy,
                                                entry_dir: entry_dir,
                                                metadata: meta,
                                                body_mem: null,
                                                body_len: blen,
                                                meta_bytes: mlen,
                                            }) catch {
                                                unsafe {
                                                    _.alloc.free(k_copy);
                                                    _.alloc.free(v_copy);
                                                }
                                                freeMetadata(_.alloc, meta);
                                                unsafe { _.alloc.free(entry_dir); }
                                                return CacheError.OutOfMemory;
                                            };
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                line_start = pos + 1;
            }
            pos += 1;
        }
    }
}

pub fn freeCachedEntry(alloc: std.mem.Allocator, entry: HttpCachedEntry) {
    freeMetadata(alloc, entry.metadata);
    unsafe { alloc.free(entry.body); }
}

pub fn freeLookupResult(alloc: std.mem.Allocator, res: CacheLookupResult) {
    unsafe {
        if (res.key.len > 0) alloc.free(res.key);
        if (res.variant_id.len > 0) alloc.free(res.variant_id);
    }
    if (res.entry != null) freeCachedEntry(alloc, res.entry.?);
}

pub fn freeEntryInfos(alloc: std.mem.Allocator, infos: []const HttpCacheEntryInfo) {
    let i: usize = 0;
    while (i < infos.len) {
        unsafe {
            alloc.free(infos[i].key);
            alloc.free(infos[i].variant_id);
        }
        freeMetadata(alloc, infos[i].metadata);
        i += 1;
    }
    unsafe { alloc.free(infos); }
}
