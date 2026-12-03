// Source: Absorbed and extended from /data/dev/capsurf/_ref/moli/moli-http-cache | Synced: 2026-12-03
// packages/http-cache/src/index.cp — Official CP @cap/http-cache RFC 9111 HTTP Caching Engine Entrypoint.

export {
    HTTP_CACHE_FORMAT_VERSION,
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
    extractUrlOrigin,
    urlOriginMatches,
    resolveRelativeUrl,
} from "./types.cp";

export {
    stableCacheHash,
    formatHex64,
    keyForUrlAlloc,
    unixNowMs,
    uniqueSuffixAlloc,
    parseHttpDateUnixMs,
    formatHttpDateUnixMs,
} from "./time.cp";

export {
    safeBodyFileName,
    safeEntryKey,
    shardPrefix,
} from "./path_safety.cp";

export {
    responseVaryHeaderNames,
    normalizeVaryFieldValue,
    collectNormalizedRequestHeader,
    captureVaryHeaders,
    varyHeadersMatch,
    buildVarySignature,
    freeVaryHeaders,
} from "./vary.cp";

export {
    CacheControlDirectives,
    HttpCacheResponsePolicy,
    splitOutsideQuotedStrings,
    unquoteParameterValue,
    parseCacheControl,
    parseCacheControlInto,
    parseCacheControlFromHeaders,
    cacheExpiresAtUnixMs,
    cacheExpiresAtUnixMsHeuristic,
    responseCachePolicyAt,
    responseCachePolicy,
    cacheableResponseStatus,
    cacheableResponsePartsPolicy,
    cachedResponseIsStaleAt,
    cachedResponseIsStale,
    cachedResponseIsFreshImmutableAt,
    cachedResponseIsFreshImmutable,
    cachedResponseCanServeStaleWhileRevalidateAt,
    cachedResponseCanServeStaleIfErrorAt,
    requestCacheControlForbidsStorage,
    requestCacheControlRequiresValidation,
    requestPragmaRequiresValidation,
    requestHeaderRequiresValidation,
    isUnsafeHttpMethod,
} from "./policy.cp";

export {
    validationHeadersFromHeaders,
    mergeNotModifiedHeaders,
    freeHeaderPairs,
} from "./revalidation.cp";

export {
    ByteRangeSpec,
    ResolvedByteRange,
    RangeSynthesisStatus,
    RangeResponse,
    parseByteRangeHeader,
    resolveByteRange,
    formatContentRange,
    parseContentRange,
    synthesizeRangeResponse,
    freeRangeResponse,
} from "./range.cp";

export {
    ReadMetadataStatus,
    serializeMetadata,
    deserializeMetadata,
    cloneMetadata,
    freeMetadata,
    writeMetadataFile,
    readMetadataFile,
    readPublishedBodyFile,
} from "./metadata.cp";

export {
    EvictionCandidate,
    EvictionPlan,
    planLruEviction,
} from "./eviction.cp";

export {
    HttpCacheBodyWriter,
} from "./writer.cp";

export {
    HttpCacheStore,
    freeCachedEntry,
    freeLookupResult,
    freeEntryInfos,
} from "./store.cp";
