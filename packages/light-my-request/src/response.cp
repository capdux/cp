// light-my-request Response writer & CompletedResponse (lib/response.js 1:1 port)
const std = @import("std");
import { HeaderPair, HeaderMap, InjectRequest } from "./request.cp";
import { ResponseCookie, parseSetCookieHeaders } from "./cookies.cp";

/// Standard HTTP reason phrases (`http.STATUS_CODES`).
pub fn defaultStatusMessage(code: u16): []const u8 {
    return switch (code) {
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
        409 => "Conflict",
        410 => "Gone",
        413 => "Payload Too Large",
        415 => "Unsupported Media Type",
        422 => "Unprocessable Entity",
        429 => "Too Many Requests",
        500 => "Internal Server Error",
        501 => "Not Implemented",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        504 => "Gateway Timeout",
        else => "Unknown",
    };
}

/// Server-side writable HTTP response passed to the dispatch function (`Response`).
pub struct InjectResponse {
    pub alloc: std.mem.Allocator,
    pub status_code: u16,
    pub status_message: ([]const u8)?,
    pub headers: HeaderMap,
    pub trailers: HeaderMap,
    pub body_buf: std.ArrayListUnmanaged(u8),
    pub headers_sent: bool,
    pub finished: bool,
    pub destroyed: bool,
    pub destroy_error: ([]const u8)?,
    pub is_head_request: bool,
    pub is_light_my_request: bool,

    pub static fn init(alloc: std.mem.Allocator, req: *const InjectRequest): InjectResponse {
        return InjectResponse {
            alloc: alloc,
            status_code: 200,
            status_message: null,
            headers: HeaderMap.init(alloc),
            trailers: HeaderMap.init(alloc),
            body_buf: std.ArrayListUnmanaged(u8).empty,
            headers_sent: false,
            finished: false,
            destroyed: false,
            destroy_error: null,
            is_head_request: std.mem.eql(u8, req.method, "HEAD"),
            is_light_my_request: true,
        };
    }

    pub fn deinit(*_) {
        _.headers.deinit();
        _.trailers.deinit();
        _.body_buf.deinit(_.alloc);
    }

    pub fn hasBody(): bool {
        if (_.is_head_request) return false;
        if (_.status_code == 204 || _.status_code == 304) return false;
        return true;
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !void {
        try _.headers.set(name, value);
    }

    pub fn appendHeader(*_, name: []const u8, value: []const u8): !void {
        try _.headers.append(name, value);
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        return _.headers.get(name);
    }

    pub fn removeHeader(*_, name: []const u8): !void {
        try _.headers.remove(name);
    }

    /// Write status code, optional reason phrase, and optional headers (`res.writeHead`).
    pub fn writeHead(*_, status_code: u16, reason: ([]const u8)?, hdrs: []const HeaderPair): !void {
        _.status_code = status_code;
        if (r := reason) {
            _.status_message = r;
        }
        for (h of hdrs) {
            if (std.mem.eql(u8, h.name, "set-cookie") || std.mem.eql(u8, h.name, "Set-Cookie")) {
                try _.headers.append(h.name, h.value);
            } else {
                try _.headers.set(h.name, h.value);
            }
        }
        _.headers_sent = true;
    }

    /// Write a chunk of response body bytes (`res.write`). Respects HEAD / 204 / 304 no-body rules.
    pub fn write(*_, data: []const u8): !bool {
        if (!_.headers_sent) {
            _.headers_sent = true;
        }
        if (!_.hasBody()) {
            return true;
        }
        try _.body_buf.appendSlice(_.alloc, data);
        return true;
    }

    /// Finalize the response with optional trailing chunk (`res.end`).
    pub fn end(*_, data: ([]const u8)?): !void {
        if (d := data) {
            let * = try _.write(d);
        } else if (!_.headers_sent) {
            _.headers_sent = true;
        }
        _.finished = true;
    }

    /// Attach HTTP trailing headers (`res.addTrailers`).
    pub fn addTrailers(*_, pairs: []const HeaderPair): !void {
        for (p of pairs) {
            try _.trailers.set(p.name, p.value);
        }
    }

    /// Destroy the response prematurely (triggers `LIGHT_ECONNRESET` if unfinished).
    pub fn destroy(*_, err_msg: ([]const u8)?) {
        _.destroyed = true;
        _.destroy_error = err_msg orelse "response destroyed before completion";
    }
}

/// Client-facing immutable response snapshot returned by `inject` (`generatePayload`).
pub struct CompletedResponse {
    pub alloc: std.mem.Allocator,
    pub status_code: u16,
    pub status_message: []const u8,
    pub headers: HeaderMap,
    pub trailers: HeaderMap,
    pub raw_payload: []u8,
    pub cookies: []ResponseCookie,
    pub is_light_my_request: bool,

    pub static fn fromInjectResponse(alloc: std.mem.Allocator, res: *const InjectResponse): !CompletedResponse {
        let hdrs_copy = try res.headers.clone(alloc);
        errdefer hdrs_copy.deinit();

        // Populate default content-length if not set and body is present
        if (!hdrs_copy.has("content-length") && !hdrs_copy.has("transfer-encoding")) {
            const cl_str = try std.fmt.allocPrint(alloc, "{d}", .{res.body_buf.items.len});
            defer { unsafe { alloc.free(cl_str); } }
            try hdrs_copy.set("content-length", cl_str);
        }

        let trailers_copy = try res.trailers.clone(alloc);
        errdefer trailers_copy.deinit();

        const raw = try unsafe { alloc.dupe(u8, res.body_buf.items) };
        errdefer { unsafe { alloc.free(raw); } }

        const set_cookie_vals = try hdrs_copy.getAll(alloc, "set-cookie");
        defer { unsafe { alloc.free(set_cookie_vals); } }
        const parsed_cookies = try parseSetCookieHeaders(alloc, set_cookie_vals);

        const msg = res.status_message orelse defaultStatusMessage(res.status_code);
        return CompletedResponse {
            alloc: alloc,
            status_code: res.status_code,
            status_message: msg,
            headers: hdrs_copy,
            trailers: trailers_copy,
            raw_payload: raw,
            cookies: parsed_cookies,
            is_light_my_request: true,
        };
    }

    pub fn deinit(*_) {
        _.headers.deinit();
        _.trailers.deinit();
        unsafe { _.alloc.free(_.raw_payload); }
        for (i of 0.._.cookies.len) {
            _.cookies[i].deinit(_.alloc);
        }
        unsafe { _.alloc.free(_.cookies); }
    }

    /// Return response body as UTF-8 string (`res.payload`).
    pub fn payload(): []const u8 {
        return _.raw_payload;
    }

    /// Alias for `payload()` (`res.body`).
    pub fn body(): []const u8 {
        return _.raw_payload;
    }

    /// Look up a response header by case-insensitive name.
    pub fn header(name: []const u8): ([]const u8)? {
        return _.headers.get(name);
    }

    /// Look up a parsed `Set-Cookie` entry by cookie name.
    pub fn cookie(name: []const u8): ResponseCookie? {
        for (c of _.cookies) {
            if (std.mem.eql(u8, c.name, name)) return c;
        }
        return null;
    }
}
