const std = @import("std");
import { Headers, HeaderPair, headersNew, headersDeinit, headersAppend, headersHas, headersClone, headersFromPairs } from "./headers.cp";
import { Body, BodyKind, BodyOptions, bodyEmpty, bodyFromText, bodyFromBytes, bodyDeinit, bodyClone, bodyText, bodyBuffer, bodyJson, bodyBlob, extractContentType } from "./body.cp";
import { Blob } from "./blob.cp";

pub fn defaultStatusText(status: u16): string {
    return switch (status) {
        100 => "Continue",
        101 => "Switching Protocols",
        200 => "OK",
        201 => "Created",
        202 => "Accepted",
        204 => "No Content",
        206 => "Partial Content",
        301 => "Moved Permanently",
        302 => "Found",
        303 => "See Other",
        304 => "Not Modified",
        307 => "Temporary Redirect",
        308 => "Permanent Redirect",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        408 => "Request Timeout",
        409 => "Conflict",
        410 => "Gone",
        413 => "Payload Too Large",
        415 => "Unsupported Media Type",
        429 => "Too Many Requests",
        500 => "Internal Server Error",
        501 => "Not Implemented",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        504 => "Gateway Timeout",
        else => "",
    };
}

pub struct ResponseInit {
    url: string = "",
    status: u16 = 200,
    statusText: string? = null,
    headers: []const HeaderPair = &.{},
    counter: usize = 0,
    size: usize = 0,
    timeout: u64 = 0,
}

pub struct Response {
    url: string,
    ownedUrl: bool,
    status: u16,
    statusText: string,
    headers: Headers,
    trailer: Headers,
    counter: usize,
    body: Body,
}

pub fn responseNew(allocator: std.mem.Allocator, bodyBytes: string?, init: ResponseInit): !Response {
    let body = if (raw := bodyBytes)
        try bodyFromBytes(allocator, raw, BodyOptions { size: init.size, timeout: init.timeout })
    else
        bodyEmpty(BodyOptions { size: init.size, timeout: init.timeout });
    errdefer bodyDeinit(&body, allocator);

    let headers = try headersFromPairs(allocator, init.headers);
    errdefer headersDeinit(&headers, allocator);

    if (body.kind != BodyKind.none && !(try headersHas(&headers, "Content-Type"))) {
        if (ct := extractContentType(body.kind, body.contentType)) {
            try headersAppend(&headers, allocator, "Content-Type", ct);
        }
    }

    const urlCopy = try unsafe { allocator.dupe(u8, init.url) };
    return Response {
        url: urlCopy,
        ownedUrl: true,
        status: init.status,
        statusText: init.statusText orelse defaultStatusText(init.status),
        headers: headers,
        trailer: headersNew(),
        counter: init.counter,
        body: body,
    };
}

pub fn responseFromText(allocator: std.mem.Allocator, text: string, init: ResponseInit): !Response {
    let body = try bodyFromText(allocator, text, BodyOptions { size: init.size, timeout: init.timeout });
    errdefer bodyDeinit(&body, allocator);

    let headers = try headersFromPairs(allocator, init.headers);
    errdefer headersDeinit(&headers, allocator);
    if (!(try headersHas(&headers, "Content-Type"))) {
        try headersAppend(&headers, allocator, "Content-Type", "text/plain;charset=UTF-8");
    }

    const urlCopy = try unsafe { allocator.dupe(u8, init.url) };
    return Response {
        url: urlCopy,
        ownedUrl: true,
        status: init.status,
        statusText: init.statusText orelse defaultStatusText(init.status),
        headers: headers,
        trailer: headersNew(),
        counter: init.counter,
        body: body,
    };
}

pub fn responseDeinit(res: *Response, allocator: std.mem.Allocator) {
    if (res.ownedUrl) unsafe { allocator.free(res.url); }
    headersDeinit(&res.headers, allocator);
    headersDeinit(&res.trailer, allocator);
    bodyDeinit(&res.body, allocator);
}

pub fn responseOk(res: *const Response): bool {
    return res.status >= 200 && res.status < 300;
}

pub fn responseRedirected(res: *const Response): bool {
    return res.counter > 0;
}

pub fn responseClone(allocator: std.mem.Allocator, res: *const Response): !Response {
    let body = try bodyClone(allocator, &res.body);
    errdefer bodyDeinit(&body, allocator);
    let headers = try headersClone(&res.headers, allocator);
    errdefer headersDeinit(&headers, allocator);
    let trailer = try headersClone(&res.trailer, allocator);
    errdefer headersDeinit(&trailer, allocator);
    const urlCopy = try unsafe { allocator.dupe(u8, res.url) };
    return Response {
        url: urlCopy,
        ownedUrl: true,
        status: res.status,
        statusText: res.statusText,
        headers: headers,
        trailer: trailer,
        counter: res.counter,
        body: body,
    };
}

pub fn responseText(allocator: std.mem.Allocator, res: *Response): !string {
    return bodyText(allocator, &res.body);
}

pub fn responseBuffer(allocator: std.mem.Allocator, res: *Response): ![]u8 {
    return bodyBuffer(allocator, &res.body);
}

pub fn responseJson(allocator: std.mem.Allocator, res: *Response): !std.json.Parsed(std.json.Value) {
    return bodyJson(allocator, &res.body);
}

pub fn responseBlob(allocator: std.mem.Allocator, res: *Response): !Blob {
    return bodyBlob(allocator, &res.body, null);
}
