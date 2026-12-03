// Source: Absorbed from /data/dev/bun/src/url/url.cp | Synced: 2026-11-22T12:49:17Z
// ============================================================================
// lib/url/index.cp — WHATWG URL, URLSearchParams & PercentEncoding Module (cap:url)
// ============================================================================

export * from "./percent";
export * from "./searchParams";
export * from "./url";
export * from "./url_";

export {
    isUnreserved,
    defaultPortForScheme,
    normalizePercentEncoding,
    removeDotSegments,
    normalizeOrigin,
} from "./normalize.cp";

export {
    DataUrl,
    DataUrlParam,
    parseDataUrl,
    percentDecode,
    encodeBase64DataUrl,
    encodePercentDataUrl,
    encodeShortestDataUrl,
    base64Encode,
    base64Decode,
} from "./dataUrl.cp";

export {
    isIpHost,
    isMultiSuffix,
    isWildcardSuffix,
    isExceptionRule,
    publicSuffixLength,
    isPublicSuffix,
    publicSuffix,
    registrableDomain,
    siteKey,
    sameSiteHosts,
    schemefulSite,
    sameSite,
    isSameSite,
    isSameSiteSchemeless,
    isCrossSite,
} from "./site.cp";

export {
    fastDecodeUriComponentOpts,
    fastDecodeUriComponent,
    fastDecodeFormComponent,
    QueryPair,
    parseQueryPair,
    findQueryParamDecoded,
} from "./fastDecode.cp";

export * from "./pattern.cp";
