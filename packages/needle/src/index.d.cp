// Type definitions for CP

import { DigestChallenge, md5Hex, basicAuthHeader, parseDigestChallenge, updateNc, generateDigestHeader, getAuthHeader } from "./auth.cp";
import { CookiePair, CookieMap, percentDecode, encodeCookieComponent, readCookies, writeCookies, isValidCookieTokenChar } from "./cookies.cp";
import { QueryPair, encodeURIComponent, buildQueryString, appendNestedParam, appendArrayParam } from "./querystring.cp";
import { MultipartError, MultipartPart, DEFAULT_BOUNDARY, buildMultipart, multipartContentType } from "./multipart.cp";
import { BodyKind, Charset, extractMediaType, extractCharset, classifyContentType, decodeCharset, shouldParseAsJson, shouldParseAsXml, resolveRedirectUrl, extractUrlPath, normalizeUrl } from "./parsers.cp";
import { NeedleError, AuthMode, ParseMode, HeaderKV, NeedleOptions, NeedleRequest, NeedleResponse, TransportFn, NeedleClient } from "./client.cp";
import { ParsedUrl, parseHttpUrl, shouldBypassProxy, formatContentLength } from "./utils.cp";
