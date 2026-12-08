// Type definitions for CP

import { trim, eqIgnoreCase } from "cap:ascii";
import { FetchErrorKind, FetchError, AbortError, AbortSignal, createFetchError, createAbortError, formatFetchError, isAbortError, isSystemError, abortSignalNew, abortSignalTrigger } from "./errors.cp";
import { BlobOptions, Blob, blobFromParts, blobFromBytes, blobDeinit, blobSize, blobType, blobSlice, blobText, blobArrayBuffer } from "./blob.cp";
import { HeaderEntry, HeaderPair, Headers, isValidHeaderName, isValidHeaderValue, validateHeaderName, validateHeaderValue, headersNew, headersDeinit, headersAppend, headersSet, headersHas, headersDelete, headersGet, headersGetRaw, headersClone, headersFromPairs, createHeadersLenient, headersCount, exportNodeCompatibleHeaders, freeHeaderPairs } from "./headers.cp";
import { BodyKind, BodyOptions, Body, extractContentType, bodyEmpty, bodyFromText, bodyFromBytes, bodyFromBlob, bodyDeinit, bodyGetTotalBytes, bodyClone, consumeBody, bodyBuffer, bodyArrayBuffer, bodyText, bodyBlob, bodyJson } from "./body.cp";
import { DEFAULT_USER_AGENT, RedirectMode, ParsedUrl, RequestInit, Request, NodeRequestOptions, parseUrl, parsedUrlDeinit, requestNew, requestDeinit, requestClone, getNodeRequestOptions, nodeRequestOptionsDeinit } from "./request.cp";
import { ResponseInit, Response, defaultStatusText, responseNew, responseFromText, responseDeinit, responseOk, responseRedirected, responseClone, responseText, responseBuffer, responseJson, responseBlob } from "./response.cp";
export fn isRedirect(code: u16): bool;
export fn acceptsEncoding(acceptHeader: string?, encoding: string): bool;
export fn hexVal(ch: u8): u8?;
export fn decodePercent(allocator: std.mem.Allocator, input: string): ![]u8;
export fn fetchDataUri(allocator: std.mem.Allocator, urlStr: string, init: RequestInit): !Response;
export class MockRoute {
    url: string,
    status: u16,
    body: string,
    headers: &[]HeaderPair,
}

export fn resolveRedirectUrl(allocator: std.mem.Allocator, base: &ParsedUrl, location: string): !string;
export fn findMockRoute(routes: &[]MockRoute, url: string): MockRoute?;
export fn fetchWithRoutes(allocator: std.mem.Allocator, urlStr: string, init: RequestInit, routes: &[]MockRoute): !Response;
export fn fetch(allocator: std.mem.Allocator, urlStr: string, init: RequestInit): !Response;
export fn fetchSync(allocator: std.mem.Allocator, urlStr: string, init: RequestInit): !Response;
