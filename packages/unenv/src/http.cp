// packages/unenv/src/http.cp
// Node.js HTTP constants, IncomingMessage, ServerResponse, and unenv
// createCall / createFetch in-memory request/response bridge.

const std = @import("std");

import { ManagedVec } from "cap:col";

pub const HTTP_METHODS: [33][]const u8 = [
    "ACL", "BIND", "CHECKOUT", "CONNECT", "COPY", "DELETE", "GET", "HEAD",
    "LINK", "LOCK", "M-SEARCH", "MERGE", "MKACTIVITY", "MKCALENDAR", "MKCOL",
    "MOVE", "NOTIFY", "OPTIONS", "PATCH", "POST", "PROPFIND", "PROPPATCH",
    "PURGE", "PUT", "REBIND", "REPORT", "SEARCH", "SOURCE", "SUBSCRIBE",
    "TRACE", "UNBIND", "UNLINK", "UNLOCK",
];

pub fn httpStatusText(code: u16): []const u8 {
    return switch (code) {
        100 => "Continue",
        101 => "Switching Protocols",
        102 => "Processing",
        103 => "Early Hints",
        200 => "OK",
        201 => "Created",
        202 => "Accepted",
        203 => "Non-Authoritative Information",
        204 => "No Content",
        205 => "Reset Content",
        206 => "Partial Content",
        207 => "Multi-Status",
        300 => "Multiple Choices",
        301 => "Moved Permanently",
        302 => "Found",
        303 => "See Other",
        304 => "Not Modified",
        307 => "Temporary Redirect",
        308 => "Permanent Redirect",
        400 => "Bad Request",
        401 => "Unauthorized",
        402 => "Payment Required",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        406 => "Not Acceptable",
        408 => "Request Timeout",
        409 => "Conflict",
        410 => "Gone",
        411 => "Length Required",
        412 => "Precondition Failed",
        413 => "Payload Too Large",
        414 => "URI Too Long",
        415 => "Unsupported Media Type",
        416 => "Range Not Satisfiable",
        418 => "I'm a Teapot",
        422 => "Unprocessable Entity",
        426 => "Upgrade Required",
        429 => "Too Many Requests",
        431 => "Request Header Fields Too Large",
        451 => "Unavailable For Legal Reasons",
        500 => "Internal Server Error",
        501 => "Not Implemented",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        504 => "Gateway Timeout",
        505 => "HTTP Version Not Supported",
        else => "Unknown",
    };
}

pub const HttpHeader = struct {
    name: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.value); }
    }
};

pub struct IncomingMessage {
    alloc: std.mem.Allocator,
    httpVersion: []const u8 = "1.1",
    httpVersionMajor: u8 = 1,
    httpVersionMinor: u8 = 1,
    method: []u8,
    url: []u8,
    headers: std.ArrayList(HttpHeader),
    body: std.ArrayList(u8),
    complete: bool = false,
    aborted: bool = false,
    destroyed: bool = false,

    pub static fn init(alloc: std.mem.Allocator, method: []const u8, url: []const u8): !IncomingMessage {
        const m = try unsafe { alloc.dupe(u8, method) };
        errdefer { unsafe { alloc.free(m); } }
        const u = try unsafe { alloc.dupe(u8, url) };
        return .{
            alloc: alloc,
            httpVersion: "1.1",
            httpVersionMajor: 1,
            httpVersionMinor: 1,
            method: m,
            url: u,
            headers: .empty,
            body: .empty,
            complete: false,
            aborted: false,
            destroyed: false,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.method); }
        unsafe { _.alloc.free(_.url); }
        for (*h of _.headers.items) h.deinit(_.alloc);
        _.headers.deinit(_.alloc);
        _.body.deinit(_.alloc);
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !void {
        const k = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        try _.headers.append(_.alloc, .{ name: k, value: v });
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    pub fn pushBody(*_, chunk: []const u8): !void {
        try _.body.appendSlice(_.alloc, chunk);
    }

    pub fn finish(*_) {
        _.complete = true;
    }

    pub fn destroy(*_) {
        _.destroyed = true;
    }
}

pub struct ServerResponse {
    alloc: std.mem.Allocator,
    statusCode: u16 = 200,
    statusMessage: []const u8 = "OK",
    headers: std.ArrayList(HttpHeader),
    body: std.ArrayList(u8),
    headersSent: bool = false,
    writableEnded: bool = false,
    writableFinished: bool = false,
    sendDate: bool = true,

    pub static fn init(alloc: std.mem.Allocator): ServerResponse {
        return .{
            alloc: alloc,
            statusCode: 200,
            statusMessage: "OK",
            headers: .empty,
            body: .empty,
            headersSent: false,
            writableEnded: false,
            writableFinished: false,
            sendDate: true,
        };
    }

    pub fn deinit(*_) {
        for (*h of _.headers.items) h.deinit(_.alloc);
        _.headers.deinit(_.alloc);
        _.body.deinit(_.alloc);
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !void {
        for (*h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) {
                unsafe { _.alloc.free(h.value); }
                h.value = try unsafe { _.alloc.dupe(u8, value) };
                return;
            }
        }
        const k = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        try _.headers.append(_.alloc, .{ name: k, value: v });
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    pub fn hasHeader(name: []const u8): bool {
        return _.getHeader(name) != null;
    }

    pub fn removeHeader(*_, name: []const u8): bool {
        let i: usize = 0;
        while (i < _.headers.items.len) {
            if (std.ascii.eqlIgnoreCase(_.headers.items[i].name, name)) {
                _.headers.items[i].deinit(_.alloc);
                * = _.headers.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn writeHead(*_, status: u16, reason: ([]const u8)?) {
        _.statusCode = status;
        _.statusMessage = reason orelse httpStatusText(status);
        _.headersSent = true;
    }

    pub fn write(*_, chunk: []const u8): !void {
        if (_.writableEnded) return error.WriteAfterEnd;
        _.headersSent = true;
        try _.body.appendSlice(_.alloc, chunk);
    }

    pub fn end(*_, chunk: ([]const u8)?): !void {
        if (_.writableEnded) return;
        if (c := chunk) {
            if (c.len > 0) try _.body.appendSlice(_.alloc, c);
        }
        _.headersSent = true;
        _.writableEnded = true;
        _.writableFinished = true;
    }

    pub fn bodyText(): []const u8 {
        return _.body.items;
    }
}

pub const FetchCallResult = struct {
    status: u16,
    statusText: []const u8,
    body: []u8,
    headers: std.ArrayList(HttpHeader),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.body); }
        for (*h of _.headers.items) h.deinit(alloc);
        _.headers.deinit(alloc);
    }
};

pub fn responseToFetchResult(alloc: std.mem.Allocator, res: *const ServerResponse): !FetchCallResult {
    let hdrs = ManagedVec<HttpHeader>.init(alloc);
    errdefer {
        for (*h of hdrs.items) h.deinit(alloc);
        hdrs.deinit();
    }
    for (h of res.headers.items) {
        try hdrs.push(.{
            name: try unsafe { alloc.dupe(u8, h.name) },
            value: try unsafe { alloc.dupe(u8, h.value) },
        });
    }
    return .{
        status: res.statusCode,
        statusText: res.statusMessage,
        body: try unsafe { alloc.dupe(u8, res.body.items) },
        headers: hdrs,
    };
}
