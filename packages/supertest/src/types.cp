// Core HTTP request, response, header, and assertion result types for supertest.
import { eqIgnoreCase } from "cap:ascii";
const std = @import("std");

pub const SupertestError = error{
    StatusMismatch,
    HeaderMissing,
    HeaderMismatch,
    BodyMismatch,
    CookieAssertionFailed,
    CustomAssertionFailed,
    HandlerNotSet,
    InvalidMethod,
    InvalidSignature,
    TooManyRedirects,
};

pub enum HttpMethod {
    GET,
    POST,
    PUT,
    PATCH,
    DELETE,
    HEAD,
    OPTIONS,
    TRACE,

    pub fn asStr(): []const u8 {
        return switch (_) {
            HttpMethod.GET => "GET",
            HttpMethod.POST => "POST",
            HttpMethod.PUT => "PUT",
            HttpMethod.PATCH => "PATCH",
            HttpMethod.DELETE => "DELETE",
            HttpMethod.HEAD => "HEAD",
            HttpMethod.OPTIONS => "OPTIONS",
            HttpMethod.TRACE => "TRACE",
        };
    }

    pub static fn fromStr(s: []const u8): HttpMethod? {
        if (eqIgnoreCase(s, "GET")) return HttpMethod.GET;
        if (eqIgnoreCase(s, "POST")) return HttpMethod.POST;
        if (eqIgnoreCase(s, "PUT")) return HttpMethod.PUT;
        if (eqIgnoreCase(s, "PATCH")) return HttpMethod.PATCH;
        if (eqIgnoreCase(s, "DELETE") or eqIgnoreCase(s, "DEL")) return HttpMethod.DELETE;
        if (eqIgnoreCase(s, "HEAD")) return HttpMethod.HEAD;
        if (eqIgnoreCase(s, "OPTIONS")) return HttpMethod.OPTIONS;
        if (eqIgnoreCase(s, "TRACE")) return HttpMethod.TRACE;
        return null;
    }
}

pub struct HeaderEntry {
    name: []u8,
    value: []u8,
}

pub struct RequestData {
    allocator: std.mem.Allocator,
    method: HttpMethod = HttpMethod.GET,
    url: []u8 = &.{},
    headers: std.ArrayListUnmanaged(HeaderEntry) = .empty,
    body: std.ArrayListUnmanaged(u8) = .empty,
    is_http2: bool = false,

    pub static fn init(allocator: std.mem.Allocator, method: HttpMethod, url: []const u8): !RequestData {
        return RequestData{
            .allocator = allocator,
            .method = method,
            .url = try unsafe { allocator.dupe(u8, url) },
            .headers = .empty,
            .body = .empty,
            .is_http2 = false,
        };
    }

    pub fn deinit(*_) {
        if (_.url.len > 0) unsafe { _.allocator.free(_.url); }
        for (h of _.headers.items) {
            unsafe { _.allocator.free(h.name); }
            unsafe { _.allocator.free(h.value); }
        }
        _.headers.deinit(_.allocator);
        _.body.deinit(_.allocator);
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !void {
        for (i of 0.._.headers.items.len) {
            if (eqIgnoreCase(_.headers.items[i].name, name)) {
                unsafe { _.allocator.free(_.headers.items[i].value); }
                _.headers.items[i].value = try unsafe { _.allocator.dupe(u8, value) };
                return;
            }
        }
        try _.headers.append(_.allocator, HeaderEntry{
            .name = try unsafe { _.allocator.dupe(u8, name) },
            .value = try unsafe { _.allocator.dupe(u8, value) },
        });
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    pub fn setBody(*_, data: []const u8): !void {
        _.body.clearRetainingCapacity();
        try _.body.appendSlice(_.allocator, data);
    }

    pub fn appendQuery(*_, key: []const u8, value: []const u8): !void {
        const sep = if (std.mem.indexOfScalar(u8, _.url, '?') != null) "&" else "?";
        const next_url = try std.fmt.allocPrint(_.allocator, "{s}{s}{s}={s}", .{ _.url, sep, key, value });
        unsafe { _.allocator.free(_.url); }
        _.url = next_url;
    }
}

pub struct ResponseData {
    allocator: std.mem.Allocator,
    status: u16 = 200,
    headers: std.ArrayListUnmanaged(HeaderEntry) = .empty,
    body: std.ArrayListUnmanaged(u8) = .empty,

    pub static fn init(allocator: std.mem.Allocator, status: u16): ResponseData {
        return ResponseData{
            .allocator = allocator,
            .status = status,
            .headers = .empty,
            .body = .empty,
        };
    }

    pub fn deinit(*_) {
        for (h of _.headers.items) {
            unsafe { _.allocator.free(h.name); }
            unsafe { _.allocator.free(h.value); }
        }
        _.headers.deinit(_.allocator);
        _.body.deinit(_.allocator);
    }

    pub fn addHeader(*_, name: []const u8, value: []const u8): !void {
        try _.headers.append(_.allocator, HeaderEntry{
            .name = try unsafe { _.allocator.dupe(u8, name) },
            .value = try unsafe { _.allocator.dupe(u8, value) },
        });
    }

    pub fn setBody(*_, data: []const u8): !void {
        _.body.clearRetainingCapacity();
        try _.body.appendSlice(_.allocator, data);
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    pub fn getHeaders(allocator: std.mem.Allocator, name: []const u8): !std.ArrayListUnmanaged([]const u8) {
        let out: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer out.deinit(allocator);
        for (h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) {
                try out.append(allocator, h.value);
            }
        }
        return out;
    }

    pub fn text(): []const u8 {
        return _.body.items;
    }

    pub fn statusType(): u8 {
        return @intCast(_.status / 100);
    }

    pub fn isOk(): bool {
        return _.status >= 200 and _.status < 300;
    }

    pub fn isRedirect(): bool {
        return _.status == 301 or _.status == 302 or _.status == 303 or _.status == 307 or _.status == 308;
    }
}

pub const AppHandler = *const fn (allocator: std.mem.Allocator, req: *const RequestData, res: *ResponseData, ctx: usize) anyerror!void;

pub struct AssertionFailure {
    kind: SupertestError,
    detail: []u8,
    allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.detail); }
    }
}

pub fn statusText(code: u16): []const u8 {
    return switch (code) {
        200 => "OK",
        201 => "Created",
        202 => "Accepted",
        204 => "No Content",
        301 => "Moved Permanently",
        302 => "Found",
        304 => "Not Modified",
        307 => "Temporary Redirect",
        308 => "Permanent Redirect",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        409 => "Conflict",
        422 => "Unprocessable Entity",
        429 => "Too Many Requests",
        500 => "Internal Server Error",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        else => "Unknown",
    };
}
