// Source: crates.io/soup3@0.9.0 (https://gitlab.gnome.org/World/Rust/soup3-rs, MIT) | Upstream LOC: 11791 -> CP LOC: 9647 (81.8%)
//
// Pure CP 1:1 port of crates.io/soup3@0.9.0 (libsoup 3.x HTTP/1.1 & HTTP/2 framing, Headers, Multipart, Cookies, Auth, HSTS, Cache, Logger, ContentSniffer, Server, Session, PSL TLD & RFC 6455 WebSocket)

export {
    SOUP_MAJOR_VERSION, SOUP_MINOR_VERSION, SOUP_MICRO_VERSION,
    COOKIE_MAX_AGE_ONE_HOUR, COOKIE_MAX_AGE_ONE_DAY, COOKIE_MAX_AGE_ONE_WEEK, COOKIE_MAX_AGE_ONE_YEAR,
    FORM_MIME_TYPE_MULTIPART, FORM_MIME_TYPE_URLENCODED, HSTS_POLICY_MAX_AGE_PAST, HTTP_URI_FLAGS,
    checkVersion, CacheType, CookieJarAcceptPolicy, DateFormat, Encoding,
    HTTPVersion, httpVersionStr, parseHttpVersion, LoggerLogLevel, MemoryUse,
    MessageHeadersType, MessagePriority, SameSitePolicy, sameSitePolicyStr, parseSameSitePolicy,
    SessionError, TLDError, URIComponent, WebsocketCloseCode, WebsocketConnectionType,
    WebsocketDataType, WebsocketError, WebsocketState, Status, statusFromCode, statusGetPhrase,
    statusIsInformational, statusIsSuccessful, statusIsRedirection, statusIsClientError, statusIsServerError,
    Cacheability, Expectation, MessageFlags, ServerListenOptions, SoupErr,
} from "./enums_flags.cp";

export {
    Uri, defaultPortForScheme, uriEqual, appendSlice,
    isUnreservedUriChar, hexDigit, hexVal, formEncodeComponent, formDecodeComponent,
    FormEntry, MAX_FORM_ENTRIES, FormData, formDecode,
    headerContains, QualityItem, headerParseQualityList,
    ParsedRequestLine, headersParseRequestLine, ParsedStatusLine, headersParseStatusLine,
    HttpDateTime, computeWeekday, weekdayName, monthName,
    isIpAddressHost, isKnownMultiLabelPublicSuffix, tldDomainIsPublicSuffix, tldGetBaseDomain,
} from "./uri_functions.cp";

export {
    MAX_HEADERS, MAX_HEADER_PARAMS, MAX_RANGES, HeaderEntry, HeaderParam,
    ByteRange, ContentRangeInfo, ContentTypeInfo, ContentDispositionInfo, MessageHeaders,
} from "./message_headers.cp";

export {
    MessageBody, MessageMetrics, MAX_MULTIPART_PARTS, MultipartPart, Multipart,
    ContentSniffer, isMostlyText, ContentDecoder,
} from "./message_body.cp";

export {
    Cookie, defaultCookiePath, MAX_COOKIES, CookieJar,
} from "./cookie.cp";

export {
    AuthScheme, authSchemeName, Auth, extractQuotedParam,
    base64Encode, base64Decode, md5Hex2, md5Hex3, md5DigestResponseQop,
    MAX_AUTH_ENTRIES, AuthManagerEntry, AuthManager, MAX_DOMAIN_PATHS, AuthDomain,
} from "./auth.cp";

export {
    HSTSPolicy, MAX_HSTS_POLICIES, HSTSEnforcer,
    MAX_CACHE_ENTRIES, CacheEntry, Cache,
    MAX_LOG_RECORDS, LogRecord, Logger,
} from "./hsts_cache_logger.cp";

export {
    SoupMessage,
} from "./message.cp";

export {
    SessionFeatureKind, ServerMessage, MAX_SERVER_ROUTES, MAX_AUTH_DOMAINS,
    StaticRoute, Server, Session,
} from "./session_server.cp";

export {
    WS_GUID, WS_DEFAULT_MAX_PAYLOAD, WebsocketOpcode, websocketOpcodeFromU4,
    computeWebsocketAccept, buildClientHandshakeHeaders, verifyServerHandshakeHeaders,
    WebsocketExtensionDeflate, WebsocketFrame, WebsocketConnection,
} from "./websocket.cp";

export {
    SessionBuilder, ServerBuilder, MessageBuilder, CookieBuilder, CacheBuilder,
    LoggerBuilder, CookieJarBuilder, HSTSEnforcerBuilder, AuthDomainBuilder,
    WebsocketConnectionBuilder,
} from "./builders.cp";

export {
    encodeChunked, ChunkedDecodeResult, decodeChunked, ParserState,
    ParsedHttp1Request, parseHttp1Request, ParsedHttp1Response, parseHttp1ResponseFull,
    KeepAliveState, shouldSend100Continue, format100ContinueResponse,
    isIdempotentMethod, isSafeMethod, statusAllowsBody,
} from "./chunked_http1.cp";

export {
    CacheControl, EntityTag, PreconditionOutcome,
    etagListMatches, evaluatePreconditions, varyHeadersMatch,
} from "./cache_control_cond.cp";

export {
    ConnectionState, ConnectionKey, PooledConnection, MAX_POOL_CONNS, ConnectionPool,
    MAX_NO_PROXY, ProxyResolver, RedirectDecision, RedirectPolicy, TlsPeerInfo,
} from "./connection_pool.cp";

export {
    MediaType, negotiateMediaType, CorsPolicy, LinkEntry, parseLinkHeader,
    ForwardedEntry, parseMonthAbbr, parseHttpDate,
} from "./content_negotiation.cp";

export {
    HTTP2_CLIENT_PREFACE, HTTP2_FRAME_HEADER_SIZE, HTTP2_DEFAULT_WINDOW_SIZE, HTTP2_DEFAULT_MAX_FRAME_SIZE,
    Http2FrameType, http2FrameTypeFromU8, Http2ErrorCode,
    H2_FLAG_ACK, H2_FLAG_END_STREAM, H2_FLAG_END_HEADERS, H2_FLAG_PADDED, H2_FLAG_PRIORITY,
    Http2FrameHeader, Http2Settings, Http2StreamState, Http2FlowControl,
    HpackEntry, hpackStaticLookup, hpackEncodeInt, HpackIntDecoded, hpackDecodeInt,
} from "./http2_frames.cp";

export {
    PSL_SINGLE_TLD_COUNT, PSL_MULTI_SUFFIX_COUNT,
    pslIsSingleTld, pslIsMultiLabelSuffix, pslIsPublicSuffix,
    pslLabelCount, pslGetBaseDomain, pslIsSameSite,
} from "./psl_table.cp";

export {
    MIME_TYPE_COUNT, STANDARD_HEADER_COUNT,
    mimeTypeForExtension, mimeTypeForPath, extensionForMimeType,
    isCompressibleMimeType, isHopByHopHeader, isCorsSafelistedRequestHeader,
    isCorsSafelistedResponseHeader, isForbiddenRequestHeader, HeaderMeta, lookupStandardHeader,
} from "./mime_headers_db.cp";

export {
    MAX_SSE_EVENTS, SseEvent, parseSseStream,
    computeContentDigestSha256, verifyContentDigestSha256,
    formatBearerAuth, extractBearerToken, negotiateWebsocketProtocol,
    BoundaryGenerator, CspPolicy, ServerTimingMetric, parseServerTiming, parseRetryAfterSeconds,
} from "./sse_stream.cp";

export {
    RetryPolicy, RateLimiter, CircuitState, CircuitBreaker,
    TraceParent, MAX_ROBOTS_RULES, RobotsRule, RobotsTxt,
    QueryParam, MAX_QUERY_PARAMS, QueryString,
    UserAgentProduct, parseUserAgentFirstProduct, HttpTrafficStats,
} from "./http_client_middleware.cp";

export {
    MAX_ROUTE_PARAMS, MAX_DYNAMIC_ROUTES, RouteParam, RouteMatch,
    DynamicRoute, matchPathPattern, PathRouter, SecurityHeaders,
    signCookieValue, verifySignedCookieValue, buildBasicAuthHeader,
    isValidHttpToken, isValidHeaderValue, normalizeMethodUpper,
    isRedirectStatus, isRetryableStatus, hasRequestBodyMethod, defaultContentTypeForBody,
} from "./http_router_middleware.cp";
