// packages/tiny-http/src/test_req.cp — Fluent TestRequest builder for unit-testing HTTP handlers

const std = @import("std");
import {
    MAX_HEADERS_PER_MSG,
    TinyHttpError,
    HTTPVersion,
    Method,
    Header,
} from "./common.cp";
import { ByteBuffer, encodeChunked } from "./util_readers.cp";
import { SocketAddr } from "./connection.cp";
import { Request } from "./request.cp";

/// Dummy request builder for testing HTTP handlers without opening real network sockets,
/// mirroring `tiny_http::TestRequest`.
pub struct TestRequest {
    pub alloc: std.mem.Allocator;
    pub method: Method = Method.get();
    pub path: []const u8 = "/";
    pub http_version: HTTPVersion = HTTPVersion.http11();
    pub headers: [MAX_HEADERS_PER_MSG]Header = undefined;
    pub headers_len: usize = 0;
    pub body: ByteBuffer;
    pub remote_addr: SocketAddr = SocketAddr.localhost(23456);
    pub https: bool = false;
    pub chunked: bool = false;

    pub static fn new(alloc: std.mem.Allocator): TestRequest {
        return TestRequest {
            alloc: alloc,
            method: Method.get(),
            path: "/",
            http_version: HTTPVersion.http11(),
            headers_len: 0,
            body: ByteBuffer.init(alloc),
            remote_addr: SocketAddr.localhost(23456),
            https: false,
            chunked: false,
        };
    }

    pub fn withMethod(*_, m: Method) {
        _.method = m;
    }

    pub fn withPath(*_, p: []const u8) {
        _.path = p;
    }

    pub fn withHttpVersion(*_, v: HTTPVersion) {
        _.http_version = v;
    }

    pub fn withHeader(*_, field_name: []const u8, value: []const u8): !void {
        if (_.headers_len >= MAX_HEADERS_PER_MSG) return TinyHttpError.TooManyHeaders;
        const h = try Header.fromBytes(_.alloc, field_name, value);
        _.headers[_.headers_len] = h;
        _.headers_len += 1;
    }

    pub fn withBody(*_, payload: []const u8): !void {
        _.body.clear();
        try _.body.appendSlice(payload);
    }

    pub fn withRemoteAddr(*_, addr: SocketAddr) {
        _.remote_addr = addr;
    }

    pub fn withHttps(*_) {
        _.https = true;
    }

    pub fn withChunked(*_) {
        _.chunked = true;
    }

    /// Build a `Request` directly from this `TestRequest`.
    pub fn intoRequest(*_): !Request {
        let req = try Request.init(_.alloc, _.method, _.path, _.http_version, _.remote_addr, _.https);
        errdefer req.deinit();

        for (i of 0.._.headers_len) {
            const cloned = try _.headers[i].clone(_.alloc);
            try req.addHeader(cloned);
        }
        if (_.body.len > 0) {
            try req.body.appendSlice(_.body.asSlice());
            req.body_length = _.body.len;
        } else {
            req.body_length = 0;
        }
        return req;
    }

    /// Serialize this `TestRequest` into raw HTTP/1.1 wire bytes (useful for feeding `ClientConnection`).
    pub fn intoRawHttpBytes(*_): !ByteBuffer {
        let out = ByteBuffer.init(_.alloc);
        errdefer out.deinit();

        const line = std.fmt.allocPrint(
            _.alloc,
            "{s} {s} HTTP/{d}.{d}\r\n",
            .{ _.method.asStr(), _.path, _.http_version.major, _.http_version.minor },
        ) catch return TinyHttpError.OutOfMemory;
        defer _.alloc.free(line);
        try out.appendSlice(line);

        let has_host = false;
        let has_cl = false;
        let has_te = false;
        for (i of 0.._.headers_len) {
            const h = _.headers[i];
            if (h.field.equiv("Host")) has_host = true;
            if (h.field.equiv("Content-Length")) has_cl = true;
            if (h.field.equiv("Transfer-Encoding")) has_te = true;
            try out.appendSlice(h.field.asStr());
            try out.appendSlice(": ");
            try out.appendSlice(h.value);
            try out.appendSlice("\r\n");
        }
        if (!has_host) {
            try out.appendSlice("Host: localhost\r\n");
        }
        if (_.chunked) {
            if (!has_te) try out.appendSlice("Transfer-Encoding: chunked\r\n");
        } else if (_.body.len > 0 and !has_cl) {
            const cl = std.fmt.allocPrint(_.alloc, "Content-Length: {d}\r\n", .{_.body.len}) catch return TinyHttpError.OutOfMemory;
            defer _.alloc.free(cl);
            try out.appendSlice(cl);
        }
        try out.appendSlice("\r\n");

        if (_.chunked) {
            try encodeChunked(_.alloc, _.body.asSlice(), 64, &out);
        } else if (_.body.len > 0) {
            try out.appendSlice(_.body.asSlice());
        }
        return out;
    }

    pub fn deinit(*_) {
        for (i of 0.._.headers_len) {
            _.headers[i].deinit(_.alloc);
        }
        _.headers_len = 0;
        _.body.deinit();
    }
}
