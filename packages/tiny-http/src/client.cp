// packages/tiny-http/src/client.cp — Buffered HTTP/1.1 ClientConnection parser (keep-alive + chunked)

const std = @import("std");
import { trim } from "cap:ascii";
import {
    MAX_HEADERS_PER_MSG,
    TinyHttpError,
    HTTPVersion,
    Method,
    Header,
    parseUsizeStrict,
} from "./common.cp";
import { ByteBuffer, decodeChunked } from "./util_readers.cp";
import { Connection, SocketAddr } from "./connection.cp";
import { Request } from "./request.cp";

pub const MAX_HEADER_BYTES: usize = 65536;

/// Parsed request-line components (`METHOD SP URL SP HTTP/x.y`).
pub struct RequestLine {
    pub method: Method;
    pub url: []const u8;
    pub version: HTTPVersion;
}

/// Parse an HTTP/1.1 request line `"GET /index.html HTTP/1.1"`.
pub fn parseRequestLine(line: []const u8): !RequestLine {
    const first_sp = std.mem.indexOfScalar(u8, line, ' ') orelse return TinyHttpError.InvalidRequestLine;
    const method_str = line[0..first_sp];
    const rest = line[(first_sp + 1)..];
    const second_sp = std.mem.indexOfScalar(u8, rest, ' ') orelse return TinyHttpError.InvalidRequestLine;
    const url_str = rest[0..second_sp];
    const ver_str = rest[(second_sp + 1)..];

    if (url_str.len == 0) return TinyHttpError.InvalidRequestLine;
    const method = try Method.fromStr(method_str);
    const version = try HTTPVersion.parse(ver_str);
    return RequestLine { method: method, url: url_str, version: version };
}

/// Result of parsing a single HTTP request from a byte buffer, including bytes consumed.
pub struct ParsedRequestOutcome {
    pub request: Request;
    pub bytes_consumed: usize;
}

/// Parse a complete HTTP/1.1 request (request line, headers, and Content-Length or chunked body)
/// from `raw_bytes`. Returns `UnexpectedEof` if more bytes are needed.
pub fn parseRequestFromBytes(
    alloc: std.mem.Allocator,
    raw_bytes: []const u8,
    remote_addr: SocketAddr?,
    secure: bool,
): !ParsedRequestOutcome {
    const header_end_opt = std.mem.indexOf(u8, raw_bytes, "\r\n\r\n");
    if (header_end_opt == null) {
        if (raw_bytes.len > MAX_HEADER_BYTES) return TinyHttpError.HeaderTooLarge;
        return TinyHttpError.UnexpectedEof;
    }
    const header_end_idx: usize = header_end_opt.?;
    const header_block = raw_bytes[0..header_end_idx];
    const body_start = header_end_idx + 4;

    // 1. Parse request line
    const first_crlf = std.mem.indexOf(u8, header_block, "\r\n") orelse header_block.len;
    const req_line = try parseRequestLine(header_block[0..first_crlf]);

    let req = try Request.init(alloc, req_line.method, req_line.url, req_line.version, remote_addr, secure);
    errdefer req.deinit();

    // 2. Parse header lines
    let pos: usize = if (first_crlf < header_block.len) (first_crlf + 2) else header_block.len;
    while (pos < header_block.len) {
        const next_rel = std.mem.indexOf(u8, header_block[pos..], "\r\n") orelse (header_block.len - pos);
        const line = header_block[pos..(pos + next_rel)];
        if (line.len > 0) {
            const hdr = try Header.fromStr(alloc, line);
            try req.addHeader(hdr);
        }
        pos += next_rel + 2;
    }

    // 3. Parse body (Transfer-Encoding: chunked takes precedence over Content-Length per RFC 7230)
    const remaining = raw_bytes[body_start..];
    if (req.isChunked()) {
        let decoded_res = try decodeChunked(alloc, remaining);
        defer decoded_res.deinit();
        try req.body.appendSlice(decoded_res.decoded.asSlice());
        req.body_length = req.body.len;
        return ParsedRequestOutcome {
            request: req,
            bytes_consumed: body_start + decoded_res.consumed_bytes,
        };
    }

    if (cl := try req.contentLength()) {
        if (remaining.len < cl) return TinyHttpError.UnexpectedEof;
        if (cl > 0) {
            try req.body.appendSlice(remaining[0..cl]);
        }
        req.body_length = cl;
        return ParsedRequestOutcome {
            request: req,
            bytes_consumed: body_start + cl,
        };
    }

    req.body_length = 0;
    return ParsedRequestOutcome {
        request: req,
        bytes_consumed: body_start,
    };
}

/// Manages a persistent HTTP/1.1 client connection with read buffering, keep-alive, and pipelining,
/// mirroring `tiny_http::ClientConnection`.
pub struct ClientConnection {
    pub alloc: std.mem.Allocator;
    pub conn: Connection;
    pub read_buf: ByteBuffer;
    pub secure: bool = false;
    pub closed: bool = false;
    pub requests_served: usize = 0;

    pub static fn init(alloc: std.mem.Allocator, conn: Connection, secure: bool): ClientConnection {
        return ClientConnection {
            alloc: alloc,
            conn: conn,
            read_buf: ByteBuffer.init(alloc),
            secure: secure,
            closed: false,
            requests_served: 0,
        };
    }

    /// Read and parse the next HTTP request from this connection, returning `null` on clean EOF.
    pub fn readNextRequest(*_): !(Request?) {
        if (_.closed) return null;

        let tmp: [4096]u8 = undefined;
        while (true) {
            if (_.read_buf.len > 0) {
                const parsed_opt: ParsedRequestOutcome? = parseRequestFromBytes(
                    _.alloc,
                    _.read_buf.asSlice(),
                    _.conn.remote_addr,
                    _.secure,
                ) catch (e) {
                    if (e == TinyHttpError.UnexpectedEof) {
                        // Need more bytes from socket
                        if (_.read_buf.len > MAX_HEADER_BYTES * 16) return TinyHttpError.HeaderTooLarge;
                        const nr = try _.conn.read(tmp[0..4096]);
                        if (nr == 0) {
                            _.closed = true;
                            return TinyHttpError.UnexpectedEof;
                        }
                        try _.read_buf.appendSlice(tmp[0..nr]);
                        continue;
                    }
                    return e;
                };

                if (outcome := parsed_opt) {
                    _.read_buf.consumeFront(outcome.bytes_consumed);
                    _.requests_served += 1;
                    let req = outcome.request;
                    req.attachConnection(&_.conn);
                    if (!req.wantsKeepAlive()) {
                        _.closed = true;
                    }
                    return req;
                }
            }

            const nr = try _.conn.read(tmp[0..4096]);
            if (nr == 0) {
                _.closed = true;
                return null;
            }
            try _.read_buf.appendSlice(tmp[0..nr]);
        }
    }

    pub fn deinit(*_) {
        _.read_buf.deinit();
        _.conn.deinit();
        _.closed = true;
    }
}
