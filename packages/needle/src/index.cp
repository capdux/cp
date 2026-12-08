// Source: npm/needle@3.5.0 (github.com/tomas/needle, MIT) | Upstream LOC: 1508 -> CP LOC: 1280 (84.9%)

pub import {
    DigestChallenge,
    md5Hex,
    basicAuthHeader,
    parseDigestChallenge,
    updateNc,
    generateDigestHeader,
    getAuthHeader,
} from "./auth.cp";

pub import {
    CookiePair,
    CookieMap,
    percentDecode,
    encodeCookieComponent,
    readCookies,
    writeCookies,
    isValidCookieTokenChar,
} from "./cookies.cp";

pub import {
    QueryPair,
    encodeURIComponent,
    buildQueryString,
    appendNestedParam,
    appendArrayParam,
} from "./querystring.cp";

pub import {
    MultipartError,
    MultipartPart,
    DEFAULT_BOUNDARY,
    buildMultipart,
    multipartContentType,
} from "./multipart.cp";

pub import {
    BodyKind,
    Charset,
    extractMediaType,
    extractCharset,
    classifyContentType,
    decodeCharset,
    shouldParseAsJson,
    shouldParseAsXml,
    resolveRedirectUrl,
    extractUrlPath,
    normalizeUrl,
} from "./parsers.cp";

pub import {
    NeedleError,
    AuthMode,
    ParseMode,
    HeaderKV,
    NeedleOptions,
    NeedleRequest,
    NeedleResponse,
    TransportFn,
    NeedleClient,
} from "./client.cp";

pub import {
    ParsedUrl,
    parseHttpUrl,
    shouldBypassProxy,
    formatContentLength,
} from "./utils.cp";
