// HTTP `Request` and `Response` types with full header, body, MIME, URL, and extension APIs.
// Ported 1:1 from crates.io/http-types@2.12.0 src/request.rs & src/response.rs.

import { Method } from "./method.cp";
import { StatusCode } from "./status_code.cp";
import { Version } from "./version.cp";
import {
    Headers,
    HeaderValues,
    CONTENT_TYPE,
    CONTENT_LENGTH,
    HOST,
    LOCATION,
} from "./headers.cp";
import { Mime } from "./mime.cp";
import { Body } from "./body.cp";
import { Extensions } from "./extensions.cp";
import { HttpError } from "./error.cp";
import { appendU64 } from "./parse_utils.cp";

const std = @import("std");

// ============================================================================
// Request (from src/request.rs)
// ============================================================================

/// An HTTP Request (`http_types::Request`).
pub struct Request {
    pub method_val: Method,
    pub url_str: []u8,
    pub version_val: Version?,
    pub headers: Headers,
    pub body: Body,
    pub extensions: Extensions,
    pub peer_addr_str: ([]u8)?,
    pub local_addr_str: ([]u8)?,
    pub allocator: std.mem.Allocator,

    /// Create a new `Request` with the given `Method` and URL string (`Request::new`).
    pub static fn init(allocator: std.mem.Allocator, m: Method, url_in: []const u8): !Request {
        const u = try unsafe { allocator.dupe(u8, url_in) };
        return Request {
            method_val: m,
            url_str: u,
            version_val: null,
            headers: Headers.init(allocator),
            body: Body.empty(allocator),
            extensions: Extensions.init(allocator),
            peer_addr_str: null,
            local_addr_str: null,
            allocator: allocator,
        };
    }

    pub static fn get(allocator: std.mem.Allocator, url_in: []const u8): !Request {
        return Request.init(allocator, Method.Get, url_in);
    }

    pub static fn head(allocator: std.mem.Allocator, url_in: []const u8): !Request {
        return Request.init(allocator, Method.Head, url_in);
    }

    pub static fn post(allocator: std.mem.Allocator, url_in: []const u8): !Request {
        return Request.init(allocator, Method.Post, url_in);
    }

    pub static fn put(allocator: std.mem.Allocator, url_in: []const u8): !Request {
        return Request.init(allocator, Method.Put, url_in);
    }

    pub static fn delete(allocator: std.mem.Allocator, url_in: []const u8): !Request {
        return Request.init(allocator, Method.Delete, url_in);
    }

    pub static fn patch(allocator: std.mem.Allocator, url_in: []const u8): !Request {
        return Request.init(allocator, Method.Patch, url_in);
    }

    pub static fn options(allocator: std.mem.Allocator, url_in: []const u8): !Request {
        return Request.init(allocator, Method.Options, url_in);
    }

    pub static fn connect(allocator: std.mem.Allocator, url_in: []const u8): !Request {
        return Request.init(allocator, Method.Connect, url_in);
    }

    pub static fn trace(allocator: std.mem.Allocator, url_in: []const u8): !Request {
        return Request.init(allocator, Method.Trace, url_in);
    }

    /// Release all memory owned by this `Request`.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.url_str); }
        _.headers.deinit();
        _.body.deinit();
        _.extensions.deinit();
        if (_.peer_addr_str != null) unsafe { _.allocator.free(_.peer_addr_str.?); }
        if (_.local_addr_str != null) unsafe { _.allocator.free(_.local_addr_str.?); }
    }

    pub fn method(): Method {
        return _.method_val;
    }

    pub fn setMethod(*_, m: Method) {
        _.method_val = m;
    }

    pub fn url(): []const u8 {
        return _.url_str;
    }

    pub fn setUrl(*_, new_url: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, new_url) };
        unsafe { _.allocator.free(_.url_str); }
        _.url_str = dup;
    }

    pub fn version(): Version? {
        return _.version_val;
    }

    pub fn setVersion(*_, v: Version?) {
        _.version_val = v;
    }

    /// Get the last value of header `name` (case-insensitive).
    pub fn headerStr(name: []const u8): ([]const u8)? {
        return _.headers.getStr(name);
    }

    /// Get all values of header `name` (case-insensitive).
    pub fn header(*_, name: []const u8): (*const HeaderValues)? {
        return _.headers.get(name);
    }

    /// Insert or replace a header value.
    pub fn insertHeader(*_, name: []const u8, value: []const u8): !bool {
        return _.headers.insert(name, value);
    }

    /// Append a header value without overwriting existing values.
    pub fn appendHeader(*_, name: []const u8, value: []const u8): !bool {
        return _.headers.append(name, value);
    }

    /// Remove a header by name.
    pub fn removeHeader(*_, name: []const u8): bool {
        return _.headers.remove(name);
    }

    /// Parse the `Content-Type` header as a `Mime`, or `null`.
    pub fn contentType(allocator: std.mem.Allocator): Mime? {
        const val = _.headers.getStr(CONTENT_TYPE) orelse return null;
        return Mime.parse(allocator, val);
    }

    /// Set the `Content-Type` header from a `Mime`.
    pub fn setContentType(*_, mime: Mime): !void {
        const s = try mime.toString(_.allocator);
        defer { unsafe { _.allocator.free(s); } }
        * = try _.headers.insert(CONTENT_TYPE, s);
    }

    /// Get the `Host` header value, if present.
    pub fn host(): ([]const u8)? {
        return _.headers.getStr(HOST);
    }

    /// Replace the request body, automatically updating `Content-Type` (if body has a MIME)
    /// and `Content-Length`.
    pub fn setBody(*_, new_body: Body): !void {
        _.body.deinit();
        _.body = new_body;
        if (_.body.mime_type != null) {
            const ms = try _.body.mime_type.?.toString(_.allocator);
            defer { unsafe { _.allocator.free(ms); } }
            * = try _.headers.insert(CONTENT_TYPE, ms);
        }
        if (_.body.known_len != null) {
            let lbuf = std.ArrayList(u8).empty;
            defer lbuf.deinit(_.allocator);
            try appendU64(_.allocator, &lbuf, @as(u64, _.body.known_len.?));
            * = try _.headers.insert(CONTENT_LENGTH, lbuf.items);
        }
    }

    /// Convenience: set a UTF-8 string body.
    pub fn setBodyString(*_, text: []const u8): !void {
        const b = try Body.fromString(_.allocator, text);
        try _.setBody(b);
    }

    /// Convenience: set a raw byte slice body.
    pub fn setBodyBytes(*_, bytes: []const u8): !void {
        const b = try Body.fromBytes(_.allocator, bytes);
        try _.setBody(b);
    }

    /// Convenience: set a JSON string body (`application/json`).
    pub fn setBodyJsonStr(*_, json_text: []const u8): !void {
        const b = try Body.fromJsonStr(_.allocator, json_text);
        try _.setBody(b);
    }

    /// Borrow the request body bytes.
    pub fn bodyBytes(): []const u8 {
        return _.body.asBytes();
    }

    /// Take the current `Body`, replacing it with `Body.empty`.
    pub fn takeBody(*_): Body {
        const b = _.body;
        _.body = Body.empty(_.allocator);
        return b;
    }

    /// Known length of the request body in bytes.
    pub fn len(): usize? {
        return _.body.len();
    }

    /// Returns `true` if the request body is empty.
    pub fn isEmpty(): bool {
        return _.body.isEmpty();
    }

    pub fn peerAddr(): ([]const u8)? {
        if (_.peer_addr_str != null) return _.peer_addr_str.?;
        return null;
    }

    pub fn setPeerAddr(*_, addr: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, addr) };
        if (_.peer_addr_str != null) unsafe { _.allocator.free(_.peer_addr_str.?); }
        _.peer_addr_str = dup;
    }

    pub fn localAddr(): ([]const u8)? {
        if (_.local_addr_str != null) return _.local_addr_str.?;
        return null;
    }

    pub fn setLocalAddr(*_, addr: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, addr) };
        if (_.local_addr_str != null) unsafe { _.allocator.free(_.local_addr_str.?); }
        _.local_addr_str = dup;
    }

    /// Extract the query string portion of the URL (everything after `?` and before `#`), or `null`.
    pub fn query(): ([]const u8)? {
        let q_pos: usize? = null;
        let end_pos: usize = _.url_str.len;
        let i: usize = 0;
        while (i < _.url_str.len) {
            if (_.url_str[i] == '?' && q_pos == null) {
                q_pos = i + 1;
            } else if (_.url_str[i] == '#') {
                end_pos = i;
                break;
            }
            i += 1;
        }
        if (q_pos == null || q_pos.? > end_pos) return null;
        return _.url_str[q_pos.?..end_pos];
    }

    /// Format the HTTP/1.1 request line and headers into `out`.
    pub fn writeHttp1Head(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try out.appendSlice(allocator, _.method_val.asStr());
        try out.append(allocator, ' ');
        try out.appendSlice(allocator, _.url_str);
        try out.append(allocator, ' ');
        const ver = _.version_val ?? Version.Http1_1;
        try out.appendSlice(allocator, ver.asStr());
        try out.appendSlice(allocator, "\r\n");
        try _.headers.writeHttp1(allocator, out);
        try out.appendSlice(allocator, "\r\n");
    }
}

// ============================================================================
// Response (from src/response.rs)
// ============================================================================

/// An HTTP Response (`http_types::Response`).
pub struct Response {
    pub status_val: StatusCode,
    pub version_val: Version?,
    pub headers: Headers,
    pub body: Body,
    pub extensions: Extensions,
    pub err_val: HttpError?,
    pub allocator: std.mem.Allocator,

    /// Create a new `Response` with the given `StatusCode` (`Response::new`).
    pub static fn init(allocator: std.mem.Allocator, st: StatusCode): Response {
        return Response {
            status_val: st,
            version_val: null,
            headers: Headers.init(allocator),
            body: Body.empty(allocator),
            extensions: Extensions.init(allocator),
            err_val: null,
            allocator: allocator,
        };
    }

    pub static fn ok(allocator: std.mem.Allocator): Response {
        return Response.init(allocator, StatusCode.Ok);
    }

    pub static fn created(allocator: std.mem.Allocator): Response {
        return Response.init(allocator, StatusCode.Created);
    }

    pub static fn noContent(allocator: std.mem.Allocator): Response {
        return Response.init(allocator, StatusCode.NoContent);
    }

    pub static fn badRequest(allocator: std.mem.Allocator): Response {
        return Response.init(allocator, StatusCode.BadRequest);
    }

    pub static fn unauthorized(allocator: std.mem.Allocator): Response {
        return Response.init(allocator, StatusCode.Unauthorized);
    }

    pub static fn forbidden(allocator: std.mem.Allocator): Response {
        return Response.init(allocator, StatusCode.Forbidden);
    }

    pub static fn notFound(allocator: std.mem.Allocator): Response {
        return Response.init(allocator, StatusCode.NotFound);
    }

    pub static fn internalServerError(allocator: std.mem.Allocator): Response {
        return Response.init(allocator, StatusCode.InternalServerError);
    }

    /// Create a redirect `Response` with `status` (e.g. `Found`/`MovedPermanently`) and `Location`.
    pub static fn redirect(allocator: std.mem.Allocator, st: StatusCode, location: []const u8): !Response {
        let res = Response.init(allocator, st);
        errdefer res.deinit();
        * = try res.insertHeader(LOCATION, location);
        return res;
    }

    /// Release all memory owned by this `Response`.
    pub fn deinit(*_) {
        _.headers.deinit();
        _.body.deinit();
        _.extensions.deinit();
        if (_.err_val != null) {
            _.err_val.?.deinit();
            _.err_val = null;
        }
    }

    pub fn status(): StatusCode {
        return _.status_val;
    }

    pub fn setStatus(*_, s: StatusCode) {
        _.status_val = s;
    }

    pub fn version(): Version? {
        return _.version_val;
    }

    pub fn setVersion(*_, v: Version?) {
        _.version_val = v;
    }

    pub fn headerStr(name: []const u8): ([]const u8)? {
        return _.headers.getStr(name);
    }

    pub fn header(*_, name: []const u8): (*const HeaderValues)? {
        return _.headers.get(name);
    }

    pub fn insertHeader(*_, name: []const u8, value: []const u8): !bool {
        return _.headers.insert(name, value);
    }

    pub fn appendHeader(*_, name: []const u8, value: []const u8): !bool {
        return _.headers.append(name, value);
    }

    pub fn removeHeader(*_, name: []const u8): bool {
        return _.headers.remove(name);
    }

    pub fn contentType(allocator: std.mem.Allocator): Mime? {
        const val = _.headers.getStr(CONTENT_TYPE) orelse return null;
        return Mime.parse(allocator, val);
    }

    pub fn setContentType(*_, mime: Mime): !void {
        const s = try mime.toString(_.allocator);
        defer { unsafe { _.allocator.free(s); } }
        * = try _.headers.insert(CONTENT_TYPE, s);
    }

    pub fn setBody(*_, new_body: Body): !void {
        _.body.deinit();
        _.body = new_body;
        if (_.body.mime_type != null) {
            const ms = try _.body.mime_type.?.toString(_.allocator);
            defer { unsafe { _.allocator.free(ms); } }
            * = try _.headers.insert(CONTENT_TYPE, ms);
        }
        if (_.body.known_len != null) {
            let lbuf = std.ArrayList(u8).empty;
            defer lbuf.deinit(_.allocator);
            try appendU64(_.allocator, &lbuf, @as(u64, _.body.known_len.?));
            * = try _.headers.insert(CONTENT_LENGTH, lbuf.items);
        }
    }

    pub fn setBodyString(*_, text: []const u8): !void {
        const b = try Body.fromString(_.allocator, text);
        try _.setBody(b);
    }

    pub fn setBodyBytes(*_, bytes: []const u8): !void {
        const b = try Body.fromBytes(_.allocator, bytes);
        try _.setBody(b);
    }

    pub fn setBodyJsonStr(*_, json_text: []const u8): !void {
        const b = try Body.fromJsonStr(_.allocator, json_text);
        try _.setBody(b);
    }

    pub fn bodyBytes(): []const u8 {
        return _.body.asBytes();
    }

    pub fn takeBody(*_): Body {
        const b = _.body;
        _.body = Body.empty(_.allocator);
        return b;
    }

    pub fn len(): usize? {
        return _.body.len();
    }

    pub fn isEmpty(): bool {
        return _.body.isEmpty();
    }

    pub fn getError(*_): (*const HttpError)? {
        if (_.err_val == null) return null;
        return &_.err_val.?;
    }

    pub fn setError(*_, e: HttpError) {
        if (_.err_val != null) {
            _.err_val.?.deinit();
        }
        _.err_val = e;
    }

    /// Format the HTTP/1.1 status line and headers into `out`.
    pub fn writeHttp1Head(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        const ver = _.version_val ?? Version.Http1_1;
        try out.appendSlice(allocator, ver.asStr());
        try out.append(allocator, ' ');
        let dbuf: [3]u8 = undefined;
        try out.appendSlice(allocator, _.status_val.asDigits(&dbuf));
        try out.append(allocator, ' ');
        try out.appendSlice(allocator, _.status_val.canonicalReason());
        try out.appendSlice(allocator, "\r\n");
        try _.headers.writeHttp1(allocator, out);
        try out.appendSlice(allocator, "\r\n");
    }
}
