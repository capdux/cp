// packages/tiny-http/src/request.cp — HTTP Request representation, reader access, and response dispatch

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import {
    MAX_HEADERS_PER_MSG,
    TinyHttpError,
    HTTPVersion,
    Method,
    MethodKind,
    Header,
    parseUsizeStrict,
} from "./common.cp";
import { ByteBuffer, EqualReader } from "./util_readers.cp";
import { SocketAddr, Connection } from "./connection.cp";
import { Response } from "./response.cp";

/// Represents an incoming HTTP request received by a `Server` or constructed by `TestRequest`,
/// mirroring `tiny_http::Request`.
pub struct Request {
    pub alloc: std.mem.Allocator;
    pub method: Method = Method.get();
    pub custom_method_buf: ([]u8)? = null;
    pub url: []u8;
    pub http_version: HTTPVersion = HTTPVersion.http11();
    pub headers: [MAX_HEADERS_PER_MSG]Header = undefined;
    pub headers_len: usize = 0;
    pub body: ByteBuffer;
    pub body_length: usize? = null;
    pub remote_addr: SocketAddr? = null;
    pub secure: bool = false;
    pub expect_100_continue: bool = false;
    pub responded: bool = false;
    pub conn: (*Connection)? = null;

    pub static fn init(
        alloc: std.mem.Allocator,
        method: Method,
        url: []const u8,
        http_version: HTTPVersion,
        remote_addr: SocketAddr?,
        secure: bool,
    ): !Request {
        const dup_url = unsafe { alloc.dupe(u8, url) } catch return TinyHttpError.OutOfMemory;
        errdefer { unsafe { alloc.free(dup_url); } }

        let actual_method = method;
        let custom_buf: ([]u8)? = null;
        if (method.kind == MethodKind.NonStandard) {
            const dup_m = unsafe { alloc.dupe(u8, method.custom) } catch return TinyHttpError.OutOfMemory;
            custom_buf = dup_m;
            actual_method = Method.nonStandard(dup_m);
        }

        return Request {
            alloc: alloc,
            method: actual_method,
            custom_method_buf: custom_buf,
            url: dup_url,
            http_version: http_version,
            headers_len: 0,
            body: ByteBuffer.init(alloc),
            body_length: null,
            remote_addr: remote_addr,
            secure: secure,
            expect_100_continue: false,
            responded: false,
            conn: null,
        };
    }

    /// Attach a transport connection so `respond()` can write directly to the peer.
    pub fn attachConnection(*_, conn: *Connection) {
        _.conn = conn;
    }

    /// Append a validated `Header` to this request.
    pub fn addHeader(*_, hdr: Header): !void {
        if (_.headers_len >= MAX_HEADERS_PER_MSG) {
            return TinyHttpError.TooManyHeaders;
        }
        if (hdr.field.equiv("Expect") and eqIgnoreCase(hdr.value, "100-continue")) {
            _.expect_100_continue = true;
        }
        _.headers[_.headers_len] = hdr;
        _.headers_len += 1;
    }

    /// Return the HTTP method.
    pub fn getMethod(): Method {
        return _.method;
    }

    /// Return the raw request target / URL path (e.g. `"/api/items?page=1"`).
    pub fn getUrl(): []const u8 {
        return _.url;
    }

    /// Return the HTTP protocol version.
    pub fn getHttpVersion(): HTTPVersion {
        return _.http_version;
    }

    /// Return the number of headers in this request.
    pub fn headerCount(): usize {
        return _.headers_len;
    }

    /// Return the header at `index`, or `null` if out of bounds.
    pub fn getHeaderAt(index: usize): Header? {
        if (index >= _.headers_len) return null;
        return _.headers[index];
    }

    /// Look up the first header value matching `field_name` (case-insensitive).
    pub fn getHeader(field_name: []const u8): ([]const u8)? {
        for (i of 0.._.headers_len) {
            const idx: usize = @intCast(i);
            if (_.headers[idx].field.equiv(field_name)) return _.headers[idx].value;
        }
        return null;
    }

    /// Return true if a header matching `field_name` (case-insensitive) exists.
    pub fn hasHeader(field_name: []const u8): bool {
        return _.getHeader(field_name) != null;
    }

    /// Return the parsed `Content-Length` if present, or `null`.
    pub fn contentLength(): !(usize?) {
        if (val := _.getHeader("Content-Length")) {
            return try parseUsizeStrict(val);
        }
        return null;
    }

    /// Return true if `Transfer-Encoding` contains `chunked` (case-insensitive).
    pub fn isChunked(): bool {
        if (val := _.getHeader("Transfer-Encoding")) {
            return std.mem.indexOf(u8, val, "chunked") != null or eqIgnoreCase(val, "chunked");
        }
        return false;
    }

    /// Determine whether the client expects HTTP keep-alive per RFC 7230 Section 6.3.
    pub fn wantsKeepAlive(): bool {
        if (conn_hdr := _.getHeader("Connection")) {
            if (eqIgnoreCase(conn_hdr, "close")) return false;
            if (eqIgnoreCase(conn_hdr, "keep-alive")) return true;
        }
        return _.http_version.isAtLeast(1, 1);
    }

    /// Return the known body length if available.
    pub fn getBodyLength(): usize? {
        return _.body_length;
    }

    /// Return the remote peer socket address if known.
    pub fn getRemoteAddr(): SocketAddr? {
        return _.remote_addr;
    }

    /// Return true if the request arrived over HTTPS/TLS.
    pub fn isSecure(): bool {
        return _.secure;
    }

    /// Return an `EqualReader` over the request body bytes.
    pub fn asReader(): EqualReader {
        return EqualReader.init(_.body.asSlice(), _.body.len);
    }

    /// Return the raw request body bytes slice.
    pub fn bodyBytes(): []const u8 {
        return _.body.asSlice();
    }

    /// Send `100 Continue` interim response if the client sent `Expect: 100-continue`.
    pub fn sendContinueIfNeeded(*_): !void {
        if (!_.expect_100_continue) return;
        _.expect_100_continue = false;
        if (c := _.conn) {
            try c.writeAll("HTTP/1.1 100 Continue\r\n\r\n");
        }
    }

    /// Serialize `response` into `out_buf` according to this request's HTTP version, HEAD semantics, and keep-alive.
    pub fn respondToBuffer(*_, response: *const Response, out_buf: *ByteBuffer): !void {
        if (_.responded) return TinyHttpError.AlreadyResponded;
        const do_not_send_body = _.method.kind == MethodKind.Head;
        const keep_alive = _.wantsKeepAlive();
        try response.rawPrint(_.http_version, do_not_send_body, null, keep_alive, out_buf);
        _.responded = true;
    }

    /// Send `response` over the attached `Connection` (or serialize & discard if detached).
    pub fn respond(*_, response: *const Response): !void {
        let wire = ByteBuffer.init(_.alloc);
        defer wire.deinit();
        try _.respondToBuffer(response, &wire);
        if (c := _.conn) {
            try c.writeAll(wire.asSlice());
        }
    }

    /// Upgrade the connection (e.g. WebSocket) by sending a `101 Switching Protocols` response with `protocol`.
    pub fn upgrade(*_, protocol: []const u8, response: *const Response): !void {
        if (_.responded) return TinyHttpError.AlreadyResponded;
        let wire = ByteBuffer.init(_.alloc);
        defer wire.deinit();
        try response.rawPrint(_.http_version, false, protocol, false, &wire);
        _.responded = true;
        if (c := _.conn) {
            try c.writeAll(wire.asSlice());
        }
    }

    pub fn deinit(*_) {
        if (_.url.len > 0) {
            unsafe { _.alloc.free(_.url); }
            let empty: [0]u8 = [];
            _.url = empty[0..0];
        }
        if (cm := _.custom_method_buf) {
            unsafe { _.alloc.free(cm); }
            _.custom_method_buf = null;
        }
        for (i of 0.._.headers_len) {
            _.headers[i].deinit(_.alloc);
        }
        _.headers_len = 0;
        _.body.deinit();
    }
}
