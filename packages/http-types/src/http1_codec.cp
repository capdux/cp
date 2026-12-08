// HTTP/1.1 wire-format request & response parser, serializer, and chunked transfer codec.
// Implements RFC 7230 message framing: request-line, status-line, header fields,
// Content-Length bodies, chunked transfer-coding encode/decode, and Trailers parsing.

import { eqIgnoreCase, isHexDigit } from "cap:ascii";
import { Method } from "./method.cp";
import { StatusCode } from "./status_code.cp";
import { Version } from "./version.cp";
import { Headers, CONTENT_LENGTH, TRANSFER_ENCODING, CONNECTION } from "./headers.cp";
import { Body, Trailers } from "./body.cp";
import { Request, Response } from "./request_response.cp";
import { trimOws, parseU64 } from "./parse_utils.cp";

const std = @import("std");

// ============================================================================
// Wire Line & Header Framing Helpers
// ============================================================================

/// Find the byte index of the next `\r\n` starting at `start`, or `null`.
pub fn findCrlf(data: []const u8, start: usize): usize? {
    if (start + 1 >= data.len) return null;
    let i = start;
    while (i + 1 < data.len) {
        if (data[i] == '\r' && data[i + 1] == '\n') return i;
        i += 1;
    }
    return null;
}

/// Find the end of the HTTP/1.x header block (`\r\n\r\n`), returning the index of the
/// first byte of the separator, or `null` if incomplete.
pub fn findHeaderEnd(data: []const u8): usize? {
    if (data.len < 4) return null;
    let i: usize = 0;
    while (i + 3 < data.len) {
        if (data[i] == '\r' && data[i + 1] == '\n' && data[i + 2] == '\r' && data[i + 3] == '\n') {
            return i;
        }
        i += 1;
    }
    return null;
}

/// Parse HTTP/1.x `Name: Value\r\n` header lines from `block` into `headers`.
/// Returns `false` if any line is malformed.
pub fn parseHeaderLines(block: []const u8, headers: *Headers): !bool {
    let pos: usize = 0;
    while (pos < block.len) {
        const line_end = findCrlf(block, pos) ?? block.len;
        const line = block[pos..line_end];
        if (line.len > 0) {
            let colon: usize? = null;
            let k: usize = 0;
            while (k < line.len) {
                if (line[k] == ':') {
                    colon = k;
                    break;
                }
                k += 1;
            }
            if (colon == null || colon.? == 0) return false;
            const name = line[0..colon.?];
            const val = trimOws(line[colon.? + 1 .. line.len]);
            const ok = try headers.append(name, val);
            if (!ok) return false;
        }
        if (line_end + 2 > block.len) break;
        pos = line_end + 2;
    }
    return true;
}

/// Check whether `headers` specifies `Transfer-Encoding: chunked`.
pub fn isChunkedTransfer(headers: *const Headers): bool {
    const te = headers.getStr(TRANSFER_ENCODING) orelse return false;
    return eqIgnoreCase(trimOws(te), "chunked");
}

/// Check whether a connection should be kept alive given `version` and `headers`.
pub fn shouldKeepAlive(ver: Version, headers: *const Headers): bool {
    const conn = headers.getStr(CONNECTION);
    if (conn != null) {
        if (eqIgnoreCase(trimOws(conn.?), "close")) return false;
        if (eqIgnoreCase(trimOws(conn.?), "keep-alive")) return true;
    }
    return ver.isKeepAliveDefault();
}

// ============================================================================
// Chunked Transfer-Encoding Codec (RFC 7230 Section 4.1)
// ============================================================================

/// Result of decoding an HTTP/1.1 chunked transfer-encoded body.
pub struct DecodedChunkedBody {
    pub data: []u8,
    pub trailers: Trailers,
    pub bytes_consumed: usize,
    pub allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        _.allocator.free(_.data);
        _.trailers.deinit();
    }
}

fn parseHexSize(raw: []const u8): usize? {
    const s = trimOws(raw);
    if (s.len == 0) return null;
    let acc: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (b == ';') break; // chunk-ext starts here
        if (!isHexDigit(b)) return null;
        let digit: usize = 0;
        if (b >= '0' && b <= '9') {
            digit = @as(usize, b - '0');
        } else if (b >= 'a' && b <= 'f') {
            digit = @as(usize, b - 'a' + 10);
        } else {
            digit = @as(usize, b - 'A' + 10);
        }
        acc = (acc << 4) | digit;
        i += 1;
    }
    return acc;
}

/// Decode an RFC 7230 chunked transfer-encoded byte stream (including optional trailing headers).
/// Returns `null` if the input is malformed or incomplete.
pub fn decodeChunkedBody(allocator: std.mem.Allocator, raw: []const u8): !(DecodedChunkedBody?) {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let trailers = Trailers.init(allocator);
    errdefer trailers.deinit();

    let pos: usize = 0;
    while (pos < raw.len) {
        const line_end = findCrlf(raw, pos) orelse {
            out.deinit(allocator);
            trailers.deinit();
            return null;
        };
        const size_line = raw[pos..line_end];
        const chunk_len = parseHexSize(size_line) orelse {
            out.deinit(allocator);
            trailers.deinit();
            return null;
        };
        pos = line_end + 2;

        if (chunk_len == 0) {
            // Parse optional trailer headers terminated by empty line `\r\n`
            while (pos < raw.len) {
                const tr_end = findCrlf(raw, pos) orelse {
                    out.deinit(allocator);
                    trailers.deinit();
                    return null;
                };
                if (tr_end == pos) {
                    pos = tr_end + 2;
                    const owned = try out.toOwnedSlice(allocator);
                    return DecodedChunkedBody {
                        data: owned,
                        trailers: trailers,
                        bytes_consumed: pos,
                        allocator: allocator,
                    };
                }
                const tr_line = raw[pos..tr_end];
                let colon: usize? = null;
                let k: usize = 0;
                while (k < tr_line.len) {
                    if (tr_line[k] == ':') {
                        colon = k;
                        break;
                    }
                    k += 1;
                }
                if (colon == null || colon.? == 0) {
                    out.deinit(allocator);
                    trailers.deinit();
                    return null;
                }
                * = try trailers.append(tr_line[0..colon.?], trimOws(tr_line[colon.? + 1 .. tr_line.len]));
                pos = tr_end + 2;
            }
            out.deinit(allocator);
            trailers.deinit();
            return null;
        }

        if (pos + chunk_len + 2 > raw.len) {
            out.deinit(allocator);
            trailers.deinit();
            return null;
        }
        try out.appendSlice(allocator, raw[pos .. pos + chunk_len]);
        pos += chunk_len;
        if (raw[pos] != '\r' || raw[pos + 1] != '\n') {
            out.deinit(allocator);
            trailers.deinit();
            return null;
        }
        pos += 2;
    }

    out.deinit(allocator);
    trailers.deinit();
    return null;
}

/// Encode `payload` as HTTP/1.1 chunked transfer-encoding in chunks of at most `chunk_size` bytes.
pub fn encodeChunkedBody(
    allocator: std.mem.Allocator,
    payload: []const u8,
    chunk_size: usize,
    trailers: (*const Trailers)?,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    const step = if (chunk_size == 0) 4096 else chunk_size;
    let pos: usize = 0;
    while (pos < payload.len) {
        const rem = payload.len - pos;
        const n = if (rem < step) rem else step;
        let hbuf: [20]u8 = undefined;
        const hex_str = std.fmt.bufPrint(&hbuf, "{x}\r\n", .{n}) catch return error.OutOfMemory;
        try out.appendSlice(allocator, hex_str);
        try out.appendSlice(allocator, payload[pos .. pos + n]);
        try out.appendSlice(allocator, "\r\n");
        pos += n;
    }
    try out.appendSlice(allocator, "0\r\n");
    if (trailers != null) {
        try trailers.?.headers.writeHttp1(allocator, &out);
    }
    try out.appendSlice(allocator, "\r\n");
    return out.toOwnedSlice(allocator);
}

// ============================================================================
// HTTP/1.1 Request & Response Wire Parser & Serializer
// ============================================================================

/// Parse a complete HTTP/1.1 wire-format request into a `Request`.
/// Returns `null` if the wire bytes are malformed or incomplete.
pub fn parseHttp1Request(allocator: std.mem.Allocator, wire: []const u8): !(Request?) {
    const hdr_end = findHeaderEnd(wire) orelse return null;
    const req_line_end = findCrlf(wire, 0) orelse return null;
    if (req_line_end > hdr_end) return null;

    // Parse request-line: METHOD SP request-target SP HTTP-version
    const req_line = wire[0..req_line_end];
    let sp1: usize? = null;
    let sp2: usize? = null;
    let i: usize = 0;
    while (i < req_line.len) {
        if (req_line[i] == ' ') {
            if (sp1 == null) {
                sp1 = i;
            } else if (sp2 == null) {
                sp2 = i;
                break;
            }
        }
        i += 1;
    }
    if (sp1 == null || sp2 == null) return null;
    const method = Method.fromStr(req_line[0..sp1.?]) orelse return null;
    const target = req_line[sp1.? + 1 .. sp2.?];
    const ver = Version.fromStr(req_line[sp2.? + 1 .. req_line.len]) orelse return null;

    let req = try Request.init(allocator, method, target);
    errdefer req.deinit();
    req.setVersion(ver);

    if (req_line_end + 2 <= hdr_end) {
        const hdr_block = wire[req_line_end + 2 .. hdr_end];
        const ok = try parseHeaderLines(hdr_block, &req.headers);
        if (!ok) {
            req.deinit();
            return null;
        }
    }

    const body_start = hdr_end + 4;
    if (isChunkedTransfer(&req.headers)) {
        const decoded_opt = try decodeChunkedBody(allocator, wire[body_start..wire.len]);
        if (decoded_opt == null) {
            req.deinit();
            return null;
        }
        let decoded = decoded_opt.?;
        defer decoded.deinit();
        const b = try Body.fromBytes(allocator, decoded.data);
        req.body.deinit();
        req.body = b;
    } else if (req.headers.getStr(CONTENT_LENGTH) != null) {
        const cl = parseU64(req.headers.getStr(CONTENT_LENGTH).?) orelse {
            req.deinit();
            return null;
        };
        const cl_usize: usize = @intCast(cl);
        if (body_start + cl_usize > wire.len) {
            req.deinit();
            return null;
        }
        const b = try Body.fromBytes(allocator, wire[body_start .. body_start + cl_usize]);
        req.body.deinit();
        req.body = b;
    }

    return req;
}

/// Parse a complete HTTP/1.1 wire-format response into a `Response`.
/// Returns `null` if the wire bytes are malformed or incomplete.
pub fn parseHttp1Response(allocator: std.mem.Allocator, wire: []const u8): !(Response?) {
    const hdr_end = findHeaderEnd(wire) orelse return null;
    const status_line_end = findCrlf(wire, 0) orelse return null;
    if (status_line_end > hdr_end) return null;

    // Parse status-line: HTTP-version SP status-code [SP reason-phrase]
    const status_line = wire[0..status_line_end];
    let sp1: usize? = null;
    let i: usize = 0;
    while (i < status_line.len) {
        if (status_line[i] == ' ') {
            sp1 = i;
            break;
        }
        i += 1;
    }
    if (sp1 == null) return null;
    const ver = Version.fromStr(status_line[0..sp1.?]) orelse return null;
    const after_ver = status_line[sp1.? + 1 .. status_line.len];
    if (after_ver.len < 3) return null;
    const code = StatusCode.fromStr(after_ver[0..3]) orelse return null;

    let res = Response.init(allocator, code);
    errdefer res.deinit();
    res.setVersion(ver);

    if (status_line_end + 2 <= hdr_end) {
        const hdr_block = wire[status_line_end + 2 .. hdr_end];
        const ok = try parseHeaderLines(hdr_block, &res.headers);
        if (!ok) {
            res.deinit();
            return null;
        }
    }

    const body_start = hdr_end + 4;
    if (!code.isBodyless()) {
        if (isChunkedTransfer(&res.headers)) {
            const decoded_opt = try decodeChunkedBody(allocator, wire[body_start..wire.len]);
            if (decoded_opt == null) {
                res.deinit();
                return null;
            }
            let decoded = decoded_opt.?;
            defer decoded.deinit();
            const b = try Body.fromBytes(allocator, decoded.data);
            res.body.deinit();
            res.body = b;
        } else if (res.headers.getStr(CONTENT_LENGTH) != null) {
            const cl = parseU64(res.headers.getStr(CONTENT_LENGTH).?) orelse {
                res.deinit();
                return null;
            };
            const cl_usize: usize = @intCast(cl);
            if (body_start + cl_usize > wire.len) {
                res.deinit();
                return null;
            }
            const b = try Body.fromBytes(allocator, wire[body_start .. body_start + cl_usize]);
            res.body.deinit();
            res.body = b;
        } else if (body_start < wire.len) {
            const b = try Body.fromBytes(allocator, wire[body_start..wire.len]);
            res.body.deinit();
            res.body = b;
        }
    }

    return res;
}

/// Serialize a `Request` (request line, headers, and body) into HTTP/1.1 wire bytes.
pub fn encodeHttp1Request(allocator: std.mem.Allocator, req: *const Request): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try req.writeHttp1Head(allocator, &out);
    try out.appendSlice(allocator, req.bodyBytes());
    return out.toOwnedSlice(allocator);
}

/// Serialize a `Response` (status line, headers, and body) into HTTP/1.1 wire bytes.
pub fn encodeHttp1Response(allocator: std.mem.Allocator, res: *const Response): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try res.writeHttp1Head(allocator, &out);
    if (!res.status().isBodyless()) {
        try out.appendSlice(allocator, res.bodyBytes());
    }
    return out.toOwnedSlice(allocator);
}
