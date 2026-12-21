// packages/mockito/src/request.cp
// HTTP request representation and HTTP/1.1 wire parser for mockito.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { MockitoError } from "./error.cp";

pub struct HeaderEntry {
    pub name: []u8,
    pub value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.value); }
    }

    pub fn clone(alloc: std.mem.Allocator): !HeaderEntry {
        const n = unsafe { alloc.dupe(u8, _.name) }?;
        errdefer { unsafe { alloc.free(n); } }
        const v = unsafe { alloc.dupe(u8, _.value) }?;
        return HeaderEntry{ .name = n, .value = v };
    }
}

/// Stores an incoming HTTP request received by a mockito `Server`.
pub struct Request {
    alloc: std.mem.Allocator,
    method_buf: []u8,
    path_and_query_buf: []u8,
    header_list: std.ArrayList(HeaderEntry),
    body_buf: ([]u8)? = null,

    /// Construct a new HTTP request with method, path (may include `?query`), and optional body.
    pub static fn init(
        alloc: std.mem.Allocator,
        method_str: []const u8,
        path_and_query_str: []const u8,
        body_bytes: ([]const u8)?,
    ): !Request {
        const m = unsafe { alloc.dupe(u8, method_str) }?;
        errdefer { unsafe { alloc.free(m); } }
        const pq = unsafe { alloc.dupe(u8, path_and_query_str) }?;
        errdefer { unsafe { alloc.free(pq); } }
        const b: ([]u8)? = if (bb := body_bytes) unsafe { alloc.dupe(u8, bb) }? else null;
        return Request{
            .alloc = alloc,
            .method_buf = m,
            .path_and_query_buf = pq,
            .header_list = .empty,
            .body_buf = b,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.method_buf); }
        unsafe { _.alloc.free(_.path_and_query_buf); }
        for (*h of _.header_list.items) {
            h.deinit(_.alloc);
        }
        _.header_list.deinit(_.alloc);
        if (b := _.body_buf) {
            unsafe { _.alloc.free(b); }
            _.body_buf = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Request {
        let req = Request.init(alloc, _.method_buf, _.path_and_query_buf, _.body_buf)?;
        errdefer req.deinit();
        for (h of _.header_list.items) {
            req.addHeader(h.name, h.value)?;
        }
        return req;
    }

    /// Add a header key/value pair (preserving multiple values for the same header name).
    pub fn addHeader(*_, name: []const u8, value: []const u8): !void {
        const n = unsafe { _.alloc.dupe(u8, name) }?;
        errdefer { unsafe { _.alloc.free(n); } }
        const v = unsafe { _.alloc.dupe(u8, value) }?;
        errdefer { unsafe { _.alloc.free(v); } }
        _.header_list.append(_.alloc, HeaderEntry{ .name = n, .value = v })?;
    }

    /// Replace or set the request body bytes.
    pub fn setBody(*_, data: []const u8): !void {
        const dup = unsafe { _.alloc.dupe(u8, data) }?;
        if (old := _.body_buf) {
            unsafe { _.alloc.free(old); }
        }
        _.body_buf = dup;
    }

    /// The HTTP method (e.g. `"GET"`, `"POST"`).
    pub fn method(): []const u8 {
        return _.method_buf;
    }

    /// The path excluding the `?query` portion.
    pub fn path(): []const u8 {
        if (idx := std.mem.indexOfScalar(u8, _.path_and_query_buf, '?')) {
            return _.path_and_query_buf[0..idx];
        }
        return _.path_and_query_buf;
    }

    /// The query string excluding the leading `?`, or `""` if none.
    pub fn query(): []const u8 {
        if (idx := std.mem.indexOfScalar(u8, _.path_and_query_buf, '?')) {
            return _.path_and_query_buf[idx + 1 ..];
        }
        return "";
    }

    /// The path including the `?query` portion.
    pub fn pathAndQuery(): []const u8 {
        return _.path_and_query_buf;
    }

    /// Retrieve all header values matching `header_name` (ASCII case-insensitive).
    pub fn header(alloc: std.mem.Allocator, header_name: []const u8): ![][]const u8 {
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(alloc);
        for (h of _.header_list.items) {
            if (std.ascii.eqlIgnoreCase(h.name, header_name)) {
                out.append(alloc, h.value)?;
            }
        }
        return out.toOwnedSlice(alloc);
    }

    /// Checks whether a header with `header_name` exists (ASCII case-insensitive).
    pub fn hasHeader(header_name: []const u8): bool {
        for (h of _.header_list.items) {
            if (std.ascii.eqlIgnoreCase(h.name, header_name)) return true;
        }
        return false;
    }

    /// Slice of all headers associated with this request.
    pub fn headers(): []const HeaderEntry {
        return _.header_list.items;
    }

    /// Returns the request body bytes, or `error.RequestBodyFailure` if not yet read.
    pub fn body(): ![]const u8 {
        if (b := _.body_buf) return b;
        return error.RequestBodyFailure;
    }

    /// Returns the request body as a UTF-8 slice (or empty slice if body is empty).
    pub fn utf8Body(): ![]const u8 {
        return _.body();
    }

    /// Format the request in canonical HTTP wire form for mismatch diff diagnostics.
    pub fn formatted(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        out.appendSlice("\r\n")?;
        out.appendSlice(_.method_buf)?;
        out.appendByte(' ')?;
        out.appendSlice(_.path_and_query_buf)?;
        out.appendSlice("\r\n")?;
        for (h of _.header_list.items) {
            out.appendSlice(h.name)?;
            out.appendSlice(": ")?;
            out.appendSlice(h.value)?;
            out.appendSlice("\r\n")?;
        }
        if (b := _.body_buf) {
            if (b.len > 0) {
                out.appendSlice(b)?;
                out.appendSlice("\r\n")?;
            }
        }
        return out.toOwnedSlice();
    }

    /// Parse a raw HTTP/1.1 request message (request line, headers, and Content-Length / chunked body).
    pub static fn parseHttp1(alloc: std.mem.Allocator, raw: []const u8): !Request {
        const hdr_end = std.mem.indexOf(u8, raw, "\r\n\r\n") orelse return error.InvalidHttpRequest;
        const head = raw[0..hdr_end];
        const rest = raw[hdr_end + 4 ..];

        const first_line_end = std.mem.indexOf(u8, head, "\r\n") orelse head.len;
        const req_line = head[0..first_line_end];
        const sp1 = std.mem.indexOfScalar(u8, req_line, ' ') orelse return error.InvalidHttpRequest;
        const after_m = req_line[sp1 + 1 ..];
        const sp2 = std.mem.indexOfScalar(u8, after_m, ' ') orelse after_m.len;

        const method_str = req_line[0..sp1];
        const target = after_m[0..sp2];

        let req = Request.init(alloc, method_str, target, "")?;
        errdefer req.deinit();

        let is_chunked = false;
        let content_len: usize? = null;

        if (first_line_end + 2 <= head.len) {
            let pos = first_line_end + 2;
            while (pos < head.len) {
                const next_nl = std.mem.indexOfPos(u8, head, pos, "\r\n") orelse head.len;
                const line = head[pos..next_nl];
                if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                    const hname = std.mem.trim(u8, line[0..colon], " \t");
                    const hval = std.mem.trim(u8, line[colon + 1 ..], " \t");
                    req.addHeader(hname, hval)?;
                    if (std.ascii.eqlIgnoreCase(hname, "transfer-encoding") and
                        std.ascii.eqlIgnoreCase(hval, "chunked"))
                    {
                        is_chunked = true;
                    } else if (std.ascii.eqlIgnoreCase(hname, "content-length")) {
                        content_len = std.fmt.parseInt(usize, hval, 10) catch null;
                    }
                }
                if (next_nl >= head.len) break;
                pos = next_nl + 2;
            }
        }

        if (is_chunked) {
            const decoded = decodeChunkedBody(alloc, rest)?;
            defer { unsafe { alloc.free(decoded); } }
            req.setBody(decoded)?;
        } else if (cl := content_len) {
            const take = @min(cl, rest.len);
            req.setBody(rest[0..take])?;
        } else {
            req.setBody(rest)?;
        }

        return req;
    }
}

fn decodeChunkedBody(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let pos: usize = 0;
    while (pos < raw.len) {
        const nl = std.mem.indexOfPos(u8, raw, pos, "\r\n") orelse break;
        const size_line = std.mem.trim(u8, raw[pos..nl], " \t");
        const semi = std.mem.indexOfScalar(u8, size_line, ';') orelse size_line.len;
        const chunk_len = std.fmt.parseInt(usize, size_line[0..semi], 16) catch return error.InvalidHttpRequest;
        pos = nl + 2;
        if (chunk_len == 0) break;
        if (pos + chunk_len > raw.len) return error.InvalidHttpRequest;
        out.appendSlice(raw[pos .. pos + chunk_len])?;
        pos += chunk_len;
        if (pos + 2 <= raw.len and raw[pos] == '\r' and raw[pos + 1] == '\n') {
            pos += 2;
        }
    }
    return out.toOwnedSlice();
}
