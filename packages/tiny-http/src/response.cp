// packages/tiny-http/src/response.cp — HTTP/1.1 Response builder and wire serializer (`rawPrint`)

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import {
    DEFAULT_SERVER_HEADER,
    MAX_HEADERS_PER_MSG,
    TinyHttpError,
    HTTPVersion,
    StatusCode,
    Header,
    TransferEncoding,
    formatCurrentHttpDate,
} from "./common.cp";
import { ByteBuffer, encodeChunked } from "./util_readers.cp";

pub const DEFAULT_CHUNKED_THRESHOLD: usize = 32768;

/// Represents an HTTP response ready to be serialized and sent over a connection,
/// mirroring `tiny_http::Response<R>`.
pub struct Response {
    pub alloc: std.mem.Allocator;
    pub status_code: StatusCode = StatusCode.init(200);
    pub headers: [MAX_HEADERS_PER_MSG]Header = undefined;
    pub headers_len: usize = 0;
    pub body: ByteBuffer;
    pub data_length: usize? = null;
    pub chunked_threshold: usize = DEFAULT_CHUNKED_THRESHOLD;
    pub force_chunked: bool = false;

    /// Build a `Response` from an arbitrary byte slice, status code, and optional data length.
    pub static fn init(
        alloc: std.mem.Allocator,
        status: StatusCode,
        data: []const u8,
        data_length: usize?,
        chunked_threshold: usize?,
    ): !Response {
        let buf = ByteBuffer.init(alloc);
        errdefer buf.deinit();
        if (data.len > 0) try buf.appendSlice(data);
        return Response {
            alloc: alloc,
            status_code: status,
            headers_len: 0,
            body: buf,
            data_length: data_length,
            chunked_threshold: chunked_threshold orelse DEFAULT_CHUNKED_THRESHOLD,
            force_chunked: false,
        };
    }

    /// Create a `200 OK` response from raw binary data with `Content-Type: application/octet-stream`.
    pub static fn fromData(alloc: std.mem.Allocator, data: []const u8): !Response {
        let resp = try Response.init(alloc, StatusCode.init(200), data, data.len, null);
        errdefer resp.deinit();
        try resp.addHeaderBytes("Content-Type", "application/octet-stream");
        return resp;
    }

    /// Create a `200 OK` response from a UTF-8 string with `Content-Type: text/plain; charset=UTF-8`.
    pub static fn fromString(alloc: std.mem.Allocator, text: []const u8): !Response {
        let resp = try Response.init(alloc, StatusCode.init(200), text, text.len, null);
        errdefer resp.deinit();
        try resp.addHeaderBytes("Content-Type", "text/plain; charset=UTF-8");
        return resp;
    }

    /// Create a `200 OK` response from raw memory without adding a default `Content-Type`.
    pub static fn fromMemory(alloc: std.mem.Allocator, data: []const u8): !Response {
        return Response.init(alloc, StatusCode.init(200), data, data.len, null);
    }

    /// Create a `200 OK` response by reading an entire file from `file_path`.
    pub static fn fromFile(alloc: std.mem.Allocator, file_path: []const u8): !Response {
        let zbuf = unsafe { alloc.alloc(u8, file_path.len + 1) } catch return TinyHttpError.OutOfMemory;
        defer { unsafe { alloc.free(zbuf); } }
        @memcpy(zbuf[0..file_path.len], file_path);
        zbuf[file_path.len] = 0;
        const z: [*:0]const u8 = unsafe { @ptrCast(zbuf.ptr) };
        const fd = std.c.open(z, .{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
        if (fd < 0) return TinyHttpError.IoError;
        defer * = std.c.close(fd);

        let content = ByteBuffer.init(alloc);
        errdefer content.deinit();
        let tmp: [4096]u8 = undefined;
        while (true) {
            const n = std.c.read(fd, &tmp, tmp.len);
            if (n < 0) return TinyHttpError.IoError;
            if (n == 0) break;
            try content.appendSlice(tmp[0..@as(usize, @intCast(n))]);
        }

        const total = content.len;
        let resp = Response {
            alloc: alloc,
            status_code: StatusCode.init(200),
            headers_len: 0,
            body: content,
            data_length: total,
            chunked_threshold: DEFAULT_CHUNKED_THRESHOLD,
            force_chunked: false,
        };
        try resp.addHeaderBytes("Content-Type", "application/octet-stream");
        return resp;
    }

    /// Create an empty response with the given HTTP status code.
    pub static fn empty(alloc: std.mem.Allocator, status_code: u16): Response {
        return Response {
            alloc: alloc,
            status_code: StatusCode.init(status_code),
            headers_len: 0,
            body: ByteBuffer.init(alloc),
            data_length: 0,
            chunked_threshold: DEFAULT_CHUNKED_THRESHOLD,
            force_chunked: false,
        };
    }

    /// Add an owned `Header` to this response.
    /// `Content-Length` and `Transfer-Encoding` are managed automatically unless explicitly handled.
    pub fn addHeader(*_, hdr: Header): !void {
        if (_.headers_len >= MAX_HEADERS_PER_MSG) {
            return TinyHttpError.TooManyHeaders;
        }
        _.headers[_.headers_len] = hdr;
        _.headers_len += 1;
    }

    /// Construct and append a header from field/value byte slices.
    pub fn addHeaderBytes(*_, field_name: []const u8, value: []const u8): !void {
        const hdr = try Header.fromBytes(_.alloc, field_name, value);
        try _.addHeader(hdr);
    }

    /// Set the HTTP status code.
    pub fn setStatusCode(*_, code: u16) {
        _.status_code = StatusCode.init(code);
    }

    /// Set the threshold in bytes above which `Transfer-Encoding: chunked` is preferred.
    pub fn setChunkedThreshold(*_, threshold: usize) {
        _.chunked_threshold = threshold;
    }

    /// Force chunked transfer encoding on HTTP/1.1+ responses.
    pub fn setForceChunked(*_, enable: bool) {
        _.force_chunked = enable;
    }

    /// Return true if a header matching `field_name` (case-insensitive) is already present.
    pub fn hasHeader(field_name: []const u8): bool {
        for (i of 0.._.headers_len) {
            if (_.headers[i].field.equiv(field_name)) return true;
        }
        return false;
    }

    /// Look up the first header value matching `field_name` (case-insensitive).
    pub fn getHeader(field_name: []const u8): ([]const u8)? {
        for (i of 0.._.headers_len) {
            const idx: usize = @intCast(i);
            if (_.headers[idx].field.equiv(field_name)) return _.headers[idx].value;
        }
        return null;
    }

    /// Return the response body slice.
    pub fn bodySlice(): []const u8 {
        return _.body.asSlice();
    }

    /// Determine whether to serialize using `Chunked` or `Identity` transfer encoding.
    pub fn chooseTransferEncoding(
        http_version: HTTPVersion,
        do_not_send_body: bool,
    ): TransferEncoding {
        if (do_not_send_body or _.status_code.forbidsBody()) {
            return TransferEncoding.Identity;
        }
        if (!http_version.isAtLeast(1, 1)) {
            return TransferEncoding.Identity;
        }
        if (_.force_chunked) return TransferEncoding.Chunked;
        if (len := _.data_length) {
            if (len >= _.chunked_threshold) return TransferEncoding.Chunked;
            return TransferEncoding.Identity;
        }
        return TransferEncoding.Chunked;
    }

    /// Serialize the full HTTP response (status line, headers, CRLF, and body) into `dst`,
    /// mirroring `tiny_http::Response::raw_print()`.
    pub fn rawPrint(
        http_version: HTTPVersion,
        do_not_send_body: bool,
        upgrade: ([]const u8)?,
        keep_alive: bool,
        dst: *ByteBuffer,
    ): !void {
        const transfer = _.chooseTransferEncoding(http_version, do_not_send_body);
        const suppress_body = do_not_send_body or _.status_code.forbidsBody();

        // 1. Status line: `HTTP/1.1 200 OK\r\n`
        const status_line = std.fmt.allocPrint(
            _.alloc,
            "HTTP/{d}.{d} {d} {s}\r\n",
            .{
                http_version.major,
                http_version.minor,
                _.status_code.asU16(),
                _.status_code.defaultReasonPhrase(),
            },
        ) catch return TinyHttpError.OutOfMemory;
        defer { unsafe { _.alloc.free(status_line); } }
        try dst.appendSlice(status_line);

        // 2. Default Server header (if not supplied by user)
        if (!_.hasHeader("Server")) {
            try dst.appendSlice("Server: ");
            try dst.appendSlice(DEFAULT_SERVER_HEADER);
            try dst.appendSlice("\r\n");
        }

        // 3. Default Date header (if not supplied by user)
        if (!_.hasHeader("Date")) {
            const date_str = try formatCurrentHttpDate(_.alloc);
            defer { unsafe { _.alloc.free(date_str); } }
            try dst.appendSlice("Date: ");
            try dst.appendSlice(date_str);
            try dst.appendSlice("\r\n");
        }

        // 4. User-supplied headers (filtering out Transfer-Encoding / Content-Length if we emit them)
        for (i of 0.._.headers_len) {
            const idx: usize = @intCast(i);
            const h = _.headers[idx];
            if (h.field.equiv("Transfer-Encoding") or h.field.equiv("Content-Length")) {
                continue;
            }
            try dst.appendSlice(h.field.asStr());
            try dst.appendSlice(": ");
            try dst.appendSlice(h.value);
            try dst.appendSlice("\r\n");
        }

        // 5. Upgrade / Connection header
        if (upg := upgrade) {
            try dst.appendSlice("Upgrade: ");
            try dst.appendSlice(upg);
            try dst.appendSlice("\r\nConnection: Upgrade\r\n");
        } else if (!_.hasHeader("Connection")) {
            if (keep_alive and http_version.isAtLeast(1, 1)) {
                try dst.appendSlice("Connection: keep-alive\r\n");
            } else if (!keep_alive) {
                try dst.appendSlice("Connection: close\r\n");
            }
        }

        // 6. Framing header: Transfer-Encoding: chunked OR Content-Length
        if (!_.status_code.forbidsBody()) {
            if (transfer == TransferEncoding.Chunked) {
                try dst.appendSlice("Transfer-Encoding: chunked\r\n");
            } else {
                const body_len = _.data_length orelse _.body.len;
                const cl_line = std.fmt.allocPrint(_.alloc, "Content-Length: {d}\r\n", .{body_len}) catch return TinyHttpError.OutOfMemory;
                defer { unsafe { _.alloc.free(cl_line); } }
                try dst.appendSlice(cl_line);
            }
        }

        // 7. End of headers
        try dst.appendSlice("\r\n");

        // 8. Body payload
        if (!suppress_body) {
            if (transfer == TransferEncoding.Chunked) {
                try encodeChunked(_.alloc, _.body.asSlice(), 4096, dst);
            } else if (_.body.len > 0) {
                try dst.appendSlice(_.body.asSlice());
            }
        }
    }

    pub fn deinit(*_) {
        for (i of 0.._.headers_len) {
            _.headers[i].deinit(_.alloc);
        }
        _.headers_len = 0;
        _.body.deinit();
    }
}
