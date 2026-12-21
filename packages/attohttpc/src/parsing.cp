// attohttpc/src/parsing.cp
// HTTP/1.1 response parser, chunked transfer-encoding decoder, body/text readers, and `Response`
// matching crates.io/attohttpc@0.32.0 (src/parsing/).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase, isSpace } from "cap:ascii";
import { InvalidResponseKind, AttoError, AttoErrorSet } from "./error.cp";
import { Charset, extractCharsetFromContentType, decodeToUtf8Alloc } from "./charsets.cp";
import { StatusCode, HeaderMap, HEADER_CONTENT_TYPE, HEADER_CONTENT_ENCODING } from "./headers.cp";

/// Streaming/buffered HTTP/1.1 chunked transfer-encoding decoder (`ChunkedReader`).
pub struct ChunkedDecoder {
    pub pos: usize,
    pub done: bool,
    pub last_error: AttoError,

    pub static fn init(): ChunkedDecoder {
        return ChunkedDecoder {
            pos: 0,
            done: false,
            last_error: AttoError.ok(),
        };
    }

    /// Decodes a complete HTTP/1.1 chunked body (with optional chunk extensions and trailer headers).
    pub fn decodeAlloc(*_, allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
        let out = OwnedBytes.init(allocator);
        _.pos = 0;
        _.done = false;

        while (true) {
            const line_end_opt = std.mem.indexOfPos(u8, raw, _.pos, "\r\n");
            if (line_end_opt == null) {
                _.last_error = AttoError.invalidResponse(InvalidResponseKind.ChunkSize);
                return AttoErrorSet.InvalidResponse;
            }
            const line_end = line_end_opt.?;
            let size_line = raw[_.pos..line_end];
            _.pos = line_end + 2;

            // Strip optional chunk extension (`;ext=val`)
            if (semi := std.mem.indexOfScalar(u8, size_line, ';')) {
                size_line = size_line[0..semi];
            }
            size_line = std.mem.trim(u8, size_line, " \t");
            if (size_line.len == 0) {
                _.last_error = AttoError.invalidResponse(InvalidResponseKind.ChunkSize);
                return AttoErrorSet.InvalidResponse;
            }
            const chunk_size = std.fmt.parseInt(usize, size_line, 16) catch {
                _.last_error = AttoError.invalidResponse(InvalidResponseKind.ChunkSize);
                return AttoErrorSet.InvalidResponse;
            };

            if (chunk_size == 0) {
                // Consume optional trailer lines until empty line
                while (_.pos < raw.len) {
                    const tend = std.mem.indexOfPos(u8, raw, _.pos, "\r\n") ?? break;
                    const tline = raw[_.pos..tend];
                    _.pos = tend + 2;
                    if (tline.len == 0) break;
                }
                _.done = true;
                break;
            }

            if (_.pos + chunk_size + 2 > raw.len) {
                _.last_error = AttoError.invalidResponse(InvalidResponseKind.Chunk);
                return AttoErrorSet.InvalidResponse;
            }
            try out.appendSlice(raw[_.pos .. _.pos + chunk_size]);
            _.pos += chunk_size;
            if (raw[_.pos] != '\r' or raw[_.pos + 1] != '\n') {
                _.last_error = AttoError.invalidResponse(InvalidResponseKind.Chunk);
                return AttoErrorSet.InvalidResponse;
            }
            _.pos += 2;
        }
        return out.toOwnedSlice();
    }
}

/// Encodes raw bytes as HTTP/1.1 chunked transfer-encoding (useful for testing & streaming).
pub fn encodeChunkedAlloc(allocator: std.mem.Allocator, data: []const u8, chunk_size: usize): ![]u8 {
    let out = OwnedBytes.init(allocator);
    const step = if (chunk_size == 0) data.len else chunk_size;
    let off: usize = 0;
    while (off < data.len) {
        const end = if (off + step < data.len) off + step else data.len;
        const n = end - off;
        const hdr = try std.fmt.allocPrint(allocator, "{x}\r\n", .{n});
        defer { unsafe { allocator.free(hdr); } }
        try out.appendSlice(hdr);
        try out.appendSlice(data[off..end]);
        try out.appendSlice("\r\n");
        off = end;
    }
    try out.appendSlice("0\r\n\r\n");
    return out.toOwnedSlice();
}

/// Streaming cursor over a response body (`attohttpc::ResponseReader`).
pub struct ResponseReader {
    pub data: []const u8,
    pub pos: usize,

    pub static fn init(data: []const u8): ResponseReader {
        return ResponseReader { data: data, pos: 0 };
    }

    pub fn read(*_, dst: []u8): usize {
        if (_.pos >= _.data.len) return 0;
        const avail = _.data.len - _.pos;
        const n = if (avail < dst.len) avail else dst.len;
        @memcpy(dst[0..n], _.data[_.pos .. _.pos + n]);
        _.pos += n;
        return n;
    }

    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }

    pub fn isEof(): bool {
        return _.pos >= _.data.len;
    }
}

/// Charset-aware text reader over a response body (`attohttpc::TextReader`).
pub struct TextReader {
    pub raw: []const u8,
    pub charset: Charset,

    pub static fn init(raw: []const u8, charset: Charset): TextReader {
        return TextReader { raw: raw, charset: charset };
    }

    pub fn readToStringAlloc(allocator: std.mem.Allocator): ![]u8 {
        return decodeToUtf8Alloc(allocator, _.raw, _.charset);
    }
}

/// Parsed HTTP/1.1 response (`attohttpc::Response`).
pub struct Response {
    pub allocator: std.mem.Allocator,
    pub http_version: []u8,
    pub status_code: StatusCode,
    pub reason: []u8,
    pub headers: HeaderMap,
    pub body_bytes: []u8,
    pub default_charset: Charset,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.http_version); }
        unsafe { _.allocator.free(_.reason); }
        _.headers.deinit();
        unsafe { _.allocator.free(_.body_bytes); }
    }

    pub fn status(): StatusCode { return _.status_code; }
    pub fn isSuccess(): bool { return _.status_code.isSuccess(); }
    pub fn isRedirection(): bool { return _.status_code.isRedirection(); }
    pub fn isClientError(): bool { return _.status_code.isClientError(); }
    pub fn isServerError(): bool { return _.status_code.isServerError(); }

    /// Returns `AttoErrorSet.StatusCode` if the status code is not 2xx.
    pub fn errorForStatus(): !void {
        if (!_.isSuccess()) return AttoErrorSet.StatusCode;
    }

    /// Returns the raw response body byte slice.
    pub fn bytes(): []const u8 {
        return _.body_bytes;
    }

    /// Returns a `ResponseReader` cursor over the body bytes.
    pub fn reader(): ResponseReader {
        return ResponseReader.init(_.body_bytes);
    }

    /// Detects the effective response charset (from `Content-Type` header or default).
    pub fn effectiveCharset(): Charset {
        if (ct := _.headers.get(HEADER_CONTENT_TYPE)) {
            if (cs := extractCharsetFromContentType(ct)) return cs;
        }
        return _.default_charset;
    }

    /// Returns a `TextReader` configured with the detected charset.
    pub fn textReader(): TextReader {
        return TextReader.init(_.body_bytes, _.effectiveCharset());
    }

    /// Decodes the response body as UTF-8 text (respecting `Content-Type` charset & BOM).
    pub fn textAlloc(allocator: std.mem.Allocator): ![]u8 {
        return decodeToUtf8Alloc(allocator, _.body_bytes, _.effectiveCharset());
    }

    /// Decodes the response body using an explicit `charset`.
    pub fn textUtf8WithCharsetAlloc(allocator: std.mem.Allocator, charset: Charset): ![]u8 {
        return decodeToUtf8Alloc(allocator, _.body_bytes, charset);
    }

    /// Returns the `Content-Encoding` header value if present.
    pub fn contentEncoding(): ([]const u8)? {
        return _.headers.get(HEADER_CONTENT_ENCODING);
    }

    /// Parses a complete raw HTTP/1.1 wire response (status line, headers, and fixed/chunked/EOF body).
    pub static fn parseFromBytes(
        allocator: std.mem.Allocator,
        raw: []const u8,
        is_head_request: bool,
        default_charset: Charset,
        err_out: *AttoError,
    ): !Response {
        // Locate end of header block (\r\n\r\n)
        const hdr_end_opt = std.mem.indexOf(u8, raw, "\r\n\r\n");
        if (hdr_end_opt == null) {
            err_out.* = AttoError.invalidResponse(InvalidResponseKind.StatusLine);
            return AttoErrorSet.InvalidResponse;
        }
        const hdr_end = hdr_end_opt.?;
        const head_block = raw[0..hdr_end];
        const body_raw = raw[hdr_end + 4 ..];

        // Parse status line: HTTP/1.1 200 OK
        const first_crlf = std.mem.indexOf(u8, head_block, "\r\n") ?? head_block.len;
        const status_line = head_block[0..first_crlf];
        const sp1_opt = std.mem.indexOfScalar(u8, status_line, ' ');
        if (sp1_opt == null) {
            err_out.* = AttoError.invalidResponse(InvalidResponseKind.StatusLine);
            return AttoErrorSet.InvalidResponse;
        }
        const sp1 = sp1_opt.?;
        const version_slice = status_line[0..sp1];
        if (!std.mem.startsWith(u8, version_slice, "HTTP/")) {
            err_out.* = AttoError.invalidResponse(InvalidResponseKind.StatusLine);
            return AttoErrorSet.InvalidResponse;
        }
        let rest = status_line[sp1 + 1 ..];
        while (rest.len > 0 and isSpace(rest[0])) rest = rest[1..];
        if (rest.len < 3) {
            err_out.* = AttoError.invalidResponse(InvalidResponseKind.StatusCode);
            return AttoErrorSet.InvalidResponse;
        }
        const code_num = std.fmt.parseInt(u16, rest[0..3], 10) catch {
            err_out.* = AttoError.invalidResponse(InvalidResponseKind.StatusCode);
            return AttoErrorSet.InvalidResponse;
        };
        const status_opt = StatusCode.fromU16(code_num);
        if (status_opt == null) {
            err_out.* = AttoError.invalidResponse(InvalidResponseKind.StatusCode);
            return AttoErrorSet.InvalidResponse;
        }
        const parsed_status = status_opt.?;
        const reason_slice = if (rest.len > 3) std.mem.trim(u8, rest[3..], " \t") else parsed_status.canonicalReason();

        // Parse headers
        let headers = HeaderMap.init(allocator);
        errdefer headers.deinit();
        let pos: usize = if (first_crlf < head_block.len) first_crlf + 2 else head_block.len;
        while (pos < head_block.len) {
            const next_crlf = std.mem.indexOfPos(u8, head_block, pos, "\r\n") ?? head_block.len;
            const hline = head_block[pos..next_crlf];
            pos = if (next_crlf < head_block.len) next_crlf + 2 else head_block.len;
            if (hline.len == 0) continue;
            const colon_opt = std.mem.indexOfScalar(u8, hline, ':');
            if (colon_opt == null) {
                err_out.* = AttoError.invalidResponse(InvalidResponseKind.Header);
                return AttoErrorSet.InvalidResponse;
            }
            const colon = colon_opt.?;
            const hname = std.mem.trim(u8, hline[0..colon], " \t");
            const hval = std.mem.trim(u8, hline[colon + 1 ..], " \t");
            if (hname.len == 0) {
                err_out.* = AttoError.invalidResponse(InvalidResponseKind.Header);
                return AttoErrorSet.InvalidResponse;
            }
            try headers.append(hname, hval);
        }

        // Decode body according to RFC 9112 framing rules
        let decoded_body: []u8 = undefined;
        const no_body = is_head_request or parsed_status.isInformational() or code_num == 204 or code_num == 304;
        if (no_body) {
            decoded_body = try unsafe { allocator.dupe(u8, "") };
        } else if (headers.isChunked()) {
            let decoder = ChunkedDecoder.init();
            decoded_body = decoder.decodeAlloc(allocator, body_raw) catch |e| {
                err_out.* = decoder.last_error;
                return e;
            };
        } else if (cl_raw := headers.get("content-length")) {
            const cl_trim = std.mem.trim(u8, cl_raw, " \t");
            const cl = std.fmt.parseInt(usize, cl_trim, 10) catch {
                err_out.* = AttoError.invalidResponse(InvalidResponseKind.ContentLength);
                return AttoErrorSet.InvalidResponse;
            };
            const take = if (cl < body_raw.len) cl else body_raw.len;
            decoded_body = try unsafe { allocator.dupe(u8, body_raw[0..take]) };
        } else {
            decoded_body = try unsafe { allocator.dupe(u8, body_raw) };
        }
        errdefer { unsafe { allocator.free(decoded_body); } }

        return Response {
            allocator: allocator,
            http_version: try unsafe { allocator.dupe(u8, version_slice) },
            status_code: parsed_status,
            reason: try unsafe { allocator.dupe(u8, reason_slice) },
            headers: headers,
            body_bytes: decoded_body,
            default_charset: default_charset,
        };
    }
}

export {
    ChunkedDecoder,
    encodeChunkedAlloc,
    ResponseReader,
    TextReader,
    Response,
};
