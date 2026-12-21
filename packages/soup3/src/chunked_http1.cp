// packages/soup3/src/chunked_http1.cp — HTTP/1.1 Chunked Transfer-Encoding Codec & Incremental Wire Parsers

const std = @import("std");
import { HTTPVersion, MessageHeadersType, SoupErr } from "./enums_flags.cp";
import { headersParseRequestLine, headersParseStatusLine, appendSlice } from "./uri_functions.cp";
import { MessageHeaders } from "./message_headers.cp";
import { MessageBody } from "./message_body.cp";

pub fn encodeChunked(allocator: std.mem.Allocator, payload: []const u8, chunk_size_in: usize): ![]u8 {
    const chunk_size = if (chunk_size_in == 0) @as(usize, 4096) else chunk_size_in;
    let body = MessageBody.init(allocator);
    let hdr_buf: [32]u8 = std.mem.zeroes([32]u8);
    let pos: usize = 0;
    while (pos < payload.len) {
        const rem = payload.len - pos;
        const n = if (rem < chunk_size) rem else chunk_size;
        const hstr = std.fmt.bufPrint(hdr_buf[0..], "{x}\r\n", .{n}) catch return SoupErr.InvalidHeader;
        try body.append(hstr);
        try body.append(payload[pos..(pos + n)]);
        try body.append("\r\n");
        pos = pos + n;
    }
    try body.append("0\r\n\r\n");
    let out = try unsafe { allocator.alloc(u8, body.len) };
    @memcpy(out, body.flatten());
    body.deinit();
    return out;
}

pub struct ChunkedDecodeResult {
    pub body: []u8;
    pub trailers: MessageHeaders;
    pub bytes_consumed: usize;
    pub allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        if (_.body.len > 0) {
            unsafe { _.allocator.free(_.body); }
        }
        _.body = &.{};
    }
}

pub fn decodeChunked(allocator: std.mem.Allocator, raw: []const u8): !ChunkedDecodeResult {
    let out_body = MessageBody.init(allocator);
    let trailers = MessageHeaders.init(MessageHeadersType.Response);
    let pos: usize = 0;

    while (true) {
        const crlf = std.mem.indexOfPos(u8, raw, pos, "\r\n") orelse {
            out_body.deinit();
            return SoupErr.InvalidHeader;
        };
        const size_line_full = raw[pos..crlf];
        // Strip optional chunk extensions after ';'
        const semi = std.mem.indexOfScalar(u8, size_line_full, ';') orelse size_line_full.len;
        const size_str = std.mem.trim(u8, size_line_full[0..semi], " \t");
        const chunk_len = std.fmt.parseInt(usize, size_str, 16) catch {
            out_body.deinit();
            return SoupErr.InvalidHeader;
        };
        pos = crlf + 2;
        if (chunk_len == 0) {
            // Optional trailer headers terminated by CRLF
            if (pos + 2 <= raw.len && raw[pos] == '\r' && raw[pos + 1] == '\n') {
                pos = pos + 2;
            } else if (end_tr := std.mem.indexOfPos(u8, raw, pos, "\r\n\r\n")) {
                try trailers.parseHeaderBlock(raw[pos..end_tr]);
                pos = end_tr + 4;
            }
            break;
        }
        if (pos + chunk_len + 2 > raw.len) {
            out_body.deinit();
            return SoupErr.InvalidHeader;
        }
        try out_body.append(raw[pos..(pos + chunk_len)]);
        pos = pos + chunk_len;
        if (raw[pos] != '\r' || raw[pos + 1] != '\n') {
            out_body.deinit();
            return SoupErr.InvalidHeader;
        }
        pos = pos + 2;
    }

    let result_buf = try unsafe { allocator.alloc(u8, out_body.len) };
    @memcpy(result_buf, out_body.flatten());
    out_body.deinit();
    return ChunkedDecodeResult {
        body: result_buf,
        trailers: trailers,
        bytes_consumed: pos,
        allocator: allocator,
    };
}

pub enum ParserState: u8 {
    StartLine = 0,
    Headers = 1,
    Body = 2,
    Complete = 3,
    Failed = 4,
}

pub struct ParsedHttp1Request {
    pub method: []const u8;
    pub target: []const u8;
    pub version: HTTPVersion;
    pub headers: MessageHeaders;
    pub body: []const u8;
    pub is_chunked: bool;
    pub total_bytes: usize;
}

pub fn parseHttp1Request(raw: []const u8): !ParsedHttp1Request {
    const sep = std.mem.indexOf(u8, raw, "\r\n\r\n") orelse return SoupErr.InvalidHeader;
    const head = raw[0..sep];
    const nl = std.mem.indexOfScalar(u8, head, '\n') orelse head.len;
    const req_line = try headersParseRequestLine(head[0..nl]);
    let hdrs = MessageHeaders.init(MessageHeadersType.Request);
    if (nl + 1 < head.len) {
        try hdrs.parseHeaderBlock(head[(nl + 1)..]);
    }
    const rest = raw[(sep + 4)..];
    const is_chunked = hdrs.headerContainsToken("Transfer-Encoding", "chunked");
    let body_slice = rest;
    let total = raw.len;
    if (!is_chunked) {
        const cl = hdrs.getContentLength();
        if (cl >= 0) {
            const ucl: usize = @intCast(cl);
            if (ucl <= rest.len) {
                body_slice = rest[0..ucl];
                total = sep + 4 + ucl;
            }
        }
    }
    return ParsedHttp1Request {
        method: req_line.method,
        target: req_line.path,
        version: req_line.version,
        headers: hdrs,
        body: body_slice,
        is_chunked: is_chunked,
        total_bytes: total,
    };
}

pub struct ParsedHttp1Response {
    pub version: HTTPVersion;
    pub status_code: u32;
    pub reason_phrase: []const u8;
    pub headers: MessageHeaders;
    pub body: []const u8;
    pub is_chunked: bool;
    pub total_bytes: usize;
}

pub fn parseHttp1ResponseFull(raw: []const u8): !ParsedHttp1Response {
    const sep = std.mem.indexOf(u8, raw, "\r\n\r\n") orelse return SoupErr.InvalidHeader;
    const head = raw[0..sep];
    const nl = std.mem.indexOfScalar(u8, head, '\n') orelse head.len;
    const st = try headersParseStatusLine(head[0..nl]);
    let hdrs = MessageHeaders.init(MessageHeadersType.Response);
    if (nl + 1 < head.len) {
        try hdrs.parseHeaderBlock(head[(nl + 1)..]);
    }
    const rest = raw[(sep + 4)..];
    const is_chunked = hdrs.headerContainsToken("Transfer-Encoding", "chunked");
    let body_slice = rest;
    let total = raw.len;
    if (!is_chunked) {
        const cl = hdrs.getContentLength();
        if (cl >= 0) {
            const ucl: usize = @intCast(cl);
            if (ucl <= rest.len) {
                body_slice = rest[0..ucl];
                total = sep + 4 + ucl;
            }
        }
    }
    return ParsedHttp1Response {
        version: st.version,
        status_code: st.status_code,
        reason_phrase: st.reason_phrase,
        headers: hdrs,
        body: body_slice,
        is_chunked: is_chunked,
        total_bytes: total,
    };
}

// Keep-Alive & Pipelining Connection State Machine
pub struct KeepAliveState {
    pub version: HTTPVersion;
    pub requests_served: u32;
    pub max_requests: u32;
    pub timeout_secs: u32;
    pub closed: bool;

    pub static fn init(version: HTTPVersion, max_requests: u32, timeout_secs: u32): KeepAliveState {
        return KeepAliveState {
            version: version,
            requests_served: 0,
            max_requests: max_requests,
            timeout_secs: timeout_secs,
            closed: false,
        };
    }

    pub fn shouldKeepAlive(req_hdrs: MessageHeaders, resp_hdrs: MessageHeaders): bool {
        if (_.closed) { return false; }
        if (_.max_requests > 0 && _.requests_served >= _.max_requests) {
            return false;
        }
        if (req_hdrs.headerContainsToken("Connection", "close")
            || resp_hdrs.headerContainsToken("Connection", "close"))
        {
            return false;
        }
        if (_.version == HTTPVersion.Http10) {
            return req_hdrs.headerContainsToken("Connection", "keep-alive");
        }
        return true;
    }

    pub fn onRequestCompleted(*_, req_hdrs: MessageHeaders, resp_hdrs: MessageHeaders): bool {
        _.requests_served = _.requests_served + 1;
        const keep = _.shouldKeepAlive(req_hdrs, resp_hdrs);
        if (!keep) { _.closed = true; }
        return keep;
    }

    pub fn formatKeepAliveHeader(buf: []u8): []const u8 {
        const rem: u32 = if (_.max_requests > _.requests_served) _.max_requests - _.requests_served else 0;
        return std.fmt.bufPrint(buf, "timeout={d}, max={d}", .{ _.timeout_secs, rem }) catch "";
    }
}

pub fn shouldSend100Continue(req_hdrs: MessageHeaders): bool {
    return req_hdrs.headerContainsToken("Expect", "100-continue");
}

pub fn format100ContinueResponse(): []const u8 {
    return "HTTP/1.1 100 Continue\r\n\r\n";
}

pub fn isIdempotentMethod(method: []const u8): bool {
    return std.mem.eql(u8, method, "GET")
        || std.mem.eql(u8, method, "HEAD")
        || std.mem.eql(u8, method, "PUT")
        || std.mem.eql(u8, method, "DELETE")
        || std.mem.eql(u8, method, "OPTIONS")
        || std.mem.eql(u8, method, "TRACE");
}

pub fn isSafeMethod(method: []const u8): bool {
    return std.mem.eql(u8, method, "GET")
        || std.mem.eql(u8, method, "HEAD")
        || std.mem.eql(u8, method, "OPTIONS")
        || std.mem.eql(u8, method, "TRACE");
}

pub fn statusAllowsBody(code: u32): bool {
    if (code >= 100 && code < 200) { return false; }
    return code != 204 && code != 304;
}
