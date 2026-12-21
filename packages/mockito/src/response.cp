// packages/mockito/src/response.cp
// Mock HTTP response model (static or request-driven status, headers, body, and HTTP/1.1 serialization).
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { Request, HeaderEntry } from "./request.cp";
import { isValidStatusCode } from "./error.cp";

pub const StatusCodeFn = *const fn (*const Request) u16;
pub const HeaderValueFn = *const fn (std.mem.Allocator, *const Request) anyerror![]u8;
pub const BodyWithRequestFn = *const fn (std.mem.Allocator, *const Request) anyerror![]u8;

pub const ResponseStatusCode = union(enum) {
    status_code: u16,
    fn_with_request: StatusCodeFn,

    pub fn resolve(req: *const Request): u16 {
        return switch (_) {
            .status_code => |c| c,
            .fn_with_request => |f| f(req),
        };
    }
};

pub const ResponseHeaderValue = union(enum) {
    static_str: []u8,
    fn_with_request: HeaderValueFn,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .static_str => |s| unsafe { alloc.free(s) },
            .fn_with_request => {},
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !ResponseHeaderValue {
        return switch (_) {
            .static_str => |s| .{ .static_str = unsafe { alloc.dupe(u8, s) }? },
            .fn_with_request => |f| .{ .fn_with_request = f },
        };
    }
};

pub struct ResponseHeaderEntry {
    pub name: []u8,
    pub value: ResponseHeaderValue,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        _.value.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !ResponseHeaderEntry {
        const n = unsafe { alloc.dupe(u8, _.name) }?;
        errdefer { unsafe { alloc.free(n); } }
        const v = _.value.clone(alloc)?;
        return ResponseHeaderEntry{ .name = n, .value = v };
    }
}

pub const ResponseBody = union(enum) {
    bytes: []u8,
    fn_with_request: BodyWithRequestFn,
    chunked: [][]u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .bytes => |b| unsafe { alloc.free(b) },
            .fn_with_request => {},
            .chunked => |chunks| {
                for (c of chunks) unsafe { alloc.free(c); }
                unsafe { alloc.free(chunks); }
            },
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !ResponseBody {
        return switch (_) {
            .bytes => |b| .{ .bytes = unsafe { alloc.dupe(u8, b) }? },
            .fn_with_request => |f| .{ .fn_with_request = f },
            .chunked => |chunks| {
                let copy = unsafe { alloc.alloc([]u8, chunks.len) }?;
                let i: usize = 0;
                errdefer {
                    let k: usize = 0;
                    while (k < i) {
                        unsafe { alloc.free(copy[k]); }
                        k += 1;
                    }
                    unsafe { alloc.free(copy); }
                }
                while (i < chunks.len) {
                    copy[i] = unsafe { alloc.dupe(u8, chunks[i]) }?;
                    i += 1;
                }
                return .{ .chunked = copy };
            },
        };
    }
};

/// Materialized HTTP response returned by `Server.handleRequest`.
pub struct ResolvedResponse {
    pub status: u16,
    pub headers: std.ArrayList(HeaderEntry),
    pub body: []u8,
    pub is_chunked: bool = false,
    alloc: std.mem.Allocator,

    pub fn deinit(*_) {
        for (*h of _.headers.items) h.deinit(_.alloc);
        _.headers.deinit(_.alloc);
        unsafe { _.alloc.free(_.body); }
    }

    pub fn headerValue(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    /// Serialize this response to an HTTP/1.1 wire buffer.
    pub fn toHttp1Bytes(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        const reason = statusReasonPhrase(_.status);
        const status_line = std.fmt.allocPrint(alloc, "HTTP/1.1 {d} {s}\r\n", .{ _.status, reason })?;
        defer { unsafe { alloc.free(status_line); } }
        out.appendSlice(status_line)?;

        let has_content_len = false;
        let has_transfer_enc = false;
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.name, "content-length")) has_content_len = true;
            if (std.ascii.eqlIgnoreCase(h.name, "transfer-encoding")) has_transfer_enc = true;
            out.appendSlice(h.name)?;
            out.appendSlice(": ")?;
            out.appendSlice(h.value)?;
            out.appendSlice("\r\n")?;
        }

        if (_.is_chunked) {
            if (!has_transfer_enc) {
                out.appendSlice("transfer-encoding: chunked\r\n")?;
            }
            out.appendSlice("\r\n")?;
            if (_.body.len > 0) {
                const sz = std.fmt.allocPrint(alloc, "{x}\r\n", .{_.body.len})?;
                defer { unsafe { alloc.free(sz); } }
                out.appendSlice(sz)?;
                out.appendSlice(_.body)?;
                out.appendSlice("\r\n")?;
            }
            out.appendSlice("0\r\n\r\n")?;
        } else {
            if (!has_content_len) {
                const cl = std.fmt.allocPrint(alloc, "content-length: {d}\r\n", .{_.body.len})?;
                defer { unsafe { alloc.free(cl); } }
                out.appendSlice(cl)?;
            }
            out.appendSlice("\r\n")?;
            out.appendSlice(_.body)?;
        }
        return out.toOwnedSlice();
    }
}

/// Template response stored on a `Mock` definition.
pub struct Response {
    pub status: ResponseStatusCode = .{ .status_code = 200 },
    pub headers: std.ArrayList(ResponseHeaderEntry) = .empty,
    pub body: ResponseBody = .{ .bytes = &.{} },
    owns_body_empty: bool = true,
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): !Response {
        const empty_body = unsafe { alloc.alloc(u8, 0) }?;
        errdefer { unsafe { alloc.free(empty_body); } }
        let resp = Response{
            .status = .{ .status_code = 200 },
            .headers = .empty,
            .body = .{ .bytes = empty_body },
            .owns_body_empty = false,
            .alloc = alloc,
        };
        resp.setHeader("connection", "close")?;
        return resp;
    }

    pub fn deinit(*_) {
        for (*h of _.headers.items) h.deinit(_.alloc);
        _.headers.deinit(_.alloc);
        _.body.deinit(_.alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Response {
        let headers = ManagedVec<ResponseHeaderEntry>.init(alloc);
        errdefer {
            for (*h of headers.items) h.deinit(alloc);
            headers.deinit();
        }
        for (h of _.headers.items) {
            headers.push(h.clone(alloc)?)?;
        }
        const body_copy = _.body.clone(alloc)?;
        return Response{
            .status = _.status,
            .headers = headers,
            .body = body_copy,
            .owns_body_empty = false,
            .alloc = alloc,
        };
    }

    pub fn setStatus(*_, code: u16): !void {
        if (!isValidStatusCode(code)) return error.InvalidStatusCode;
        _.status = .{ .status_code = code };
    }

    pub fn setStatusFromRequest(*_, f: StatusCodeFn) {
        _.status = .{ .fn_with_request = f };
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !void {
        // Replace existing header with same case-insensitive name, or append.
        for (*h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) {
                const v = unsafe { _.alloc.dupe(u8, value) }?;
                h.value.deinit(_.alloc);
                h.value = .{ .static_str = v };
                return;
            }
        }
        const n = unsafe { _.alloc.dupe(u8, name) }?;
        errdefer { unsafe { _.alloc.free(n); } }
        const v = unsafe { _.alloc.dupe(u8, value) }?;
        errdefer { unsafe { _.alloc.free(v); } }
        _.headers.append(_.alloc, ResponseHeaderEntry{
            .name = n,
            .value = .{ .static_str = v },
        })?;
    }

    pub fn setHeaderFromRequest(*_, name: []const u8, f: HeaderValueFn): !void {
        for (*h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) {
                h.value.deinit(_.alloc);
                h.value = .{ .fn_with_request = f };
                return;
            }
        }
        const n = unsafe { _.alloc.dupe(u8, name) }?;
        errdefer { unsafe { _.alloc.free(n); } }
        _.headers.append(_.alloc, ResponseHeaderEntry{
            .name = n,
            .value = .{ .fn_with_request = f },
        })?;
    }

    pub fn setBody(*_, data: []const u8): !void {
        const dup = unsafe { _.alloc.dupe(u8, data) }?;
        _.body.deinit(_.alloc);
        _.body = .{ .bytes = dup };
    }

    pub fn setBodyFromRequest(*_, f: BodyWithRequestFn) {
        _.body.deinit(_.alloc);
        _.body = .{ .fn_with_request = f };
    }

    pub fn setChunkedBody(*_, chunks: []const []const u8): !void {
        let list = unsafe { _.alloc.alloc([]u8, chunks.len) }?;
        let i: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < i) {
                unsafe { _.alloc.free(list[k]); }
                k += 1;
            }
            unsafe { _.alloc.free(list); }
        }
        while (i < chunks.len) {
            list[i] = unsafe { _.alloc.dupe(u8, chunks[i]) }?;
            i += 1;
        }
        _.body.deinit(_.alloc);
        _.body = .{ .chunked = list };
    }

    /// Materialize this template response against a concrete incoming `Request`.
    pub fn resolve(alloc: std.mem.Allocator, req: *const Request): !ResolvedResponse {
        const code = _.status.resolve(req);
        let hdrs = ManagedVec<HeaderEntry>.init(alloc);
        errdefer {
            for (*h of hdrs.items) h.deinit(alloc);
            hdrs.deinit();
        }
        for (h of _.headers.items) {
            const n = unsafe { alloc.dupe(u8, h.name) }?;
            errdefer { unsafe { alloc.free(n); } }
            const v = switch (h.value) {
                .static_str => |s| unsafe { alloc.dupe(u8, s) }?,
                .fn_with_request => |f| f(alloc, req)?,
            };
            hdrs.push(HeaderEntry{ .name = n, .value = v })?;
        }
        let is_chunked = false;
        const body_bytes = switch (_.body) {
            .bytes => |b| unsafe { alloc.dupe(u8, b) }?,
            .fn_with_request => |f| f(alloc, req)?,
            .chunked => |chunks| blk: {
                is_chunked = true;
                let joined = OwnedBytes.init(alloc);
                for (c of chunks) joined.appendSlice(c)?;
                break :blk joined.toOwnedSlice()?;
            },
        };
        return ResolvedResponse{
            .status = code,
            .headers = hdrs,
            .body = body_bytes,
            .is_chunked = is_chunked,
            .alloc = alloc,
        };
    }
}

pub fn statusReasonPhrase(code: u16): []const u8 {
    return switch (code) {
        200 => "OK",
        201 => "Created",
        202 => "Accepted",
        204 => "No Content",
        301 => "Moved Permanently",
        302 => "Found",
        304 => "Not Modified",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        409 => "Conflict",
        422 => "Unprocessable Entity",
        429 => "Too Many Requests",
        500 => "Internal Server Error",
        501 => "Not Implemented",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        else => "OK",
    };
}
