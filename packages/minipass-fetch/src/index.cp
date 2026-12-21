// Source: npm/minipass-fetch@6.0.1 (https://github.com/npm/minipass-fetch, MIT) | Upstream LOC: 1539 -> CP LOC: 1239 (80.5%)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { trim, eqIgnoreCase } from "cap:ascii";
import { FetchErrorKind, FetchError, AbortError, AbortSignal, createFetchError, createAbortError, formatFetchError, isAbortError, isSystemError, abortSignalNew, abortSignalTrigger } from "./errors.cp";
import { BlobOptions, Blob, blobFromParts, blobFromBytes, blobDeinit, blobSize, blobType, blobSlice, blobText, blobArrayBuffer } from "./blob.cp";
import { HeaderEntry, HeaderPair, Headers, isValidHeaderName, isValidHeaderValue, validateHeaderName, validateHeaderValue, headersNew, headersDeinit, headersAppend, headersSet, headersHas, headersDelete, headersGet, headersGetRaw, headersClone, headersFromPairs, createHeadersLenient, headersCount, exportNodeCompatibleHeaders, freeHeaderPairs } from "./headers.cp";
import { BodyKind, BodyOptions, Body, extractContentType, bodyEmpty, bodyFromText, bodyFromBytes, bodyFromBlob, bodyDeinit, bodyGetTotalBytes, bodyClone, consumeBody, bodyBuffer, bodyArrayBuffer, bodyText, bodyBlob, bodyJson } from "./body.cp";
import { DEFAULT_USER_AGENT, RedirectMode, ParsedUrl, RequestInit, Request, NodeRequestOptions, parseUrl, parsedUrlDeinit, requestNew, requestDeinit, requestClone, getNodeRequestOptions, nodeRequestOptionsDeinit } from "./request.cp";
import { ResponseInit, Response, defaultStatusText, responseNew, responseFromText, responseDeinit, responseOk, responseRedirected, responseClone, responseText, responseBuffer, responseJson, responseBlob } from "./response.cp";

pub {
    FetchErrorKind, FetchError, AbortError, AbortSignal, createFetchError, createAbortError, formatFetchError, isAbortError, isSystemError, abortSignalNew, abortSignalTrigger,
    BlobOptions, Blob, blobFromParts, blobFromBytes, blobDeinit, blobSize, blobType, blobSlice, blobText, blobArrayBuffer,
    HeaderEntry, HeaderPair, Headers, isValidHeaderName, isValidHeaderValue, validateHeaderName, validateHeaderValue, headersNew, headersDeinit, headersAppend, headersSet, headersHas, headersDelete, headersGet, headersGetRaw, headersClone, headersFromPairs, createHeadersLenient, headersCount, exportNodeCompatibleHeaders, freeHeaderPairs,
    BodyKind, BodyOptions, Body, extractContentType, bodyEmpty, bodyFromText, bodyFromBytes, bodyFromBlob, bodyDeinit, bodyGetTotalBytes, bodyClone, consumeBody, bodyBuffer, bodyArrayBuffer, bodyText, bodyBlob, bodyJson,
    DEFAULT_USER_AGENT, RedirectMode, ParsedUrl, RequestInit, Request, NodeRequestOptions, parseUrl, parsedUrlDeinit, requestNew, requestDeinit, requestClone, getNodeRequestOptions, nodeRequestOptionsDeinit,
    ResponseInit, Response, defaultStatusText, responseNew, responseFromText, responseDeinit, responseOk, responseRedirected, responseClone, responseText, responseBuffer, responseJson, responseBlob
};

pub fn isRedirect(code: u16): bool {
    return code == 301 || code == 302 || code == 303 || code == 307 || code == 308;
}

pub fn acceptsEncoding(acceptHeader: string?, encoding: string): bool {
    const raw = acceptHeader orelse return false;
    let matchedExplicit = false;
    let explicitOk = false;
    let wildcardOk = false;

    let it = std.mem.splitScalar(u8, raw, ',');
    while (entry := it.next()) {
        const cleaned = trim(entry);
        if (cleaned.len == 0) continue;
        let semi = std.mem.splitScalar(u8, cleaned, ';');
        const name = trim(semi.next() orelse "");
        let qOk = true;
        if (paramRaw := semi.next()) {
            const param = trim(paramRaw);
            if (std.mem.startsWith(u8, param, "q=")) {
                const qVal = std.fmt.parseFloat(f64, param[2..]) catch -1.0;
                qOk = qVal > 0.0 && qVal <= 1.0;
            } else {
                qOk = false;
            }
        }
        if (semi.next() != null) qOk = false;

        if (eqIgnoreCase(name, encoding)) {
            matchedExplicit = true;
            explicitOk = qOk;
        } else if (std.mem.eql(u8, name, "*")) {
            wildcardOk = qOk;
        }
    }
    if (matchedExplicit) return explicitOk;
    return wildcardOk;
}

fn hexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

pub fn decodePercent(allocator: std.mem.Allocator, input: string): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            if (hi := hexVal(input[i + 1])) {
                if (lo := hexVal(input[i + 2])) {
                    try out.appendByte((hi << 4) | lo);
                    i += 3;
                    continue;
                }
            }
        }
        try out.appendByte(input[i]);
        i += 1;
    }
    return try out.toOwnedSlice();
}

pub fn fetchDataUri(allocator: std.mem.Allocator, urlStr: string, init: RequestInit): !Response {
    if (sig := init.signal) {
        if (sig.aborted) return error.RequestAborted;
    }
    let req = try requestNew(allocator, urlStr, init);
    defer requestDeinit(&req, allocator);

    const commaIdx = std.mem.indexOfScalar(u8, req.url.pathname, ',') orelse return error.InvalidDataUri;
    const mimePart = req.url.pathname[0..commaIdx];
    const isBase64 = std.mem.endsWith(u8, mimePart, ";base64");
    const contentType = if (isBase64) mimePart[0 .. mimePart.len - 7] else mimePart;

    const encodedTail = try std.fmt.allocPrint(allocator, "{s}{s}", .{ req.url.pathname[commaIdx + 1 ..], req.url.search });
    defer { unsafe { allocator.free(encodedTail); } }
    const decodedPercent = try decodePercent(allocator, encodedTail);
    defer { unsafe { allocator.free(decodedPercent); } }

    let payload: []u8 = undefined;
    if (isBase64) {
        const decLen = std.base64.standard.Decoder.calcSizeForSlice(decodedPercent) catch return error.InvalidBase64;
        payload = try unsafe { allocator.alloc(u8, decLen) };
        errdefer { unsafe { allocator.free(payload); } }
        std.base64.standard.Decoder.decode(payload, decodedPercent) catch return error.InvalidBase64;
    } else {
        payload = try unsafe { allocator.dupe(u8, decodedPercent) };
    }
    defer { unsafe { allocator.free(payload); } }

    const lenStr = try std.fmt.allocPrint(allocator, "{d}", .{payload.len});
    defer { unsafe { allocator.free(lenStr); } }

    let pairs = ManagedVec<HeaderPair>.init(allocator);
    try pairs.push(HeaderPair { name: "Content-Length", value: lenStr });
    if (contentType.len > 0) {
        try pairs.push(HeaderPair { name: "Content-Type", value: contentType });
    }

    return responseNew(allocator, payload, ResponseInit {
        url: urlStr,
        status: 200,
        headers: pairs.items,
    });
}

pub struct MockRoute {
    url: string,
    status: u16 = 200,
    body: string = "",
    headers: []const HeaderPair = &.{},
}

pub fn resolveRedirectUrl(allocator: std.mem.Allocator, base: *const ParsedUrl, location: string): !string {
    if (std.mem.startsWith(u8, location, "http://") || std.mem.startsWith(u8, location, "https://")) {
        return try unsafe { allocator.dupe(u8, location) };
    }
    if (std.mem.startsWith(u8, location, "/")) {
        return std.fmt.allocPrint(allocator, "{s}{s}", .{ base.origin, location });
    }
    return std.fmt.allocPrint(allocator, "{s}/{s}", .{ base.origin, location });
}

fn findMockRoute(routes: []const MockRoute, url: string): MockRoute? {
    for (r of routes) {
        if (std.mem.eql(u8, r.url, url)) return r;
    }
    return null;
}

pub fn fetchWithRoutes(allocator: std.mem.Allocator, urlStr: string, init: RequestInit, routes: []const MockRoute): !Response {
    if (std.mem.startsWith(u8, urlStr, "data:")) {
        return fetchDataUri(allocator, urlStr, init);
    }
    if (sig := init.signal) {
        if (sig.aborted) return error.RequestAborted;
    }

    let currentUrl: string = try unsafe { allocator.dupe(u8, urlStr) };
    defer { unsafe { allocator.free(currentUrl); } }
    let currentMethod = init.method;
    let currentBody = init.bodyText;
    let counter = init.counter;
    let currentHeaders = try headersFromPairs(allocator, init.headers);
    defer headersDeinit(&currentHeaders, allocator);

    while (true) {
        let reqPairs = try exportNodeCompatibleHeaders(&currentHeaders, allocator);
        defer freeHeaderPairs(allocator, reqPairs);

        let req = try requestNew(allocator, currentUrl, RequestInit {
            method: currentMethod,
            headers: reqPairs,
            bodyText: currentBody,
            redirect: init.redirect,
            follow: init.follow,
            counter: counter,
            compress: init.compress,
            timeout: init.timeout,
            size: init.size,
            signal: init.signal,
            rejectUnauthorized: init.rejectUnauthorized,
        });
        defer requestDeinit(&req, allocator);

        let nodeOpts = try getNodeRequestOptions(allocator, &req);
        defer nodeRequestOptionsDeinit(&nodeOpts, allocator);

        const route = findMockRoute(routes, currentUrl) orelse return error.RouteNotFound;
        let resp = try responseNew(allocator, route.body, ResponseInit {
            url: currentUrl,
            status: route.status,
            headers: route.headers,
            counter: counter,
            size: init.size,
            timeout: init.timeout,
        });

        if (isRedirect(resp.status)) {
            const locOpt = try headersGet(&resp.headers, allocator, "Location");
            if (locOpt == null) return resp;
            const loc = locOpt.?;
            defer { unsafe { allocator.free(loc); } }

            switch (req.redirect) {
                RedirectMode.err => {
                    responseDeinit(&resp, allocator);
                    return error.NoRedirect;
                },
                RedirectMode.manual => {
                    return resp;
                },
                RedirectMode.follow => {
                    if (counter >= req.follow) {
                        responseDeinit(&resp, allocator);
                        return error.MaxRedirect;
                    }
                    const nextUrl = try resolveRedirectUrl(allocator, &req.url, loc);
                    let nextParsed = try parseUrl(allocator, nextUrl);
                    defer parsedUrlDeinit(&nextParsed, allocator);

                    // Strip Authorization header on cross-origin redirect
                    if (!std.mem.eql(u8, nextParsed.origin, req.url.origin)) {
                        try headersDelete(&currentHeaders, allocator, "Authorization");
                    }
                    if (resp.status == 303 || ((resp.status == 301 || resp.status == 302) && std.mem.eql(u8, req.method, "POST"))) {
                        currentMethod = "GET";
                        currentBody = null;
                        try headersDelete(&currentHeaders, allocator, "Content-Length");
                        try headersDelete(&currentHeaders, allocator, "Content-Type");
                    }
                    responseDeinit(&resp, allocator);
                    unsafe { allocator.free(currentUrl); }
                    currentUrl = nextUrl;
                    counter += 1;
                    continue;
                },
            }
        }
        return resp;
    }
}

pub fn fetch(allocator: std.mem.Allocator, urlStr: string, init: RequestInit): !Response {
    if (std.mem.startsWith(u8, urlStr, "data:")) {
        return fetchDataUri(allocator, urlStr, init);
    }
    return error.NetworkTransportRequired;
}

pub fn fetchSync(allocator: std.mem.Allocator, urlStr: string, init: RequestInit): !Response {
    return fetch(allocator, urlStr, init);
}
