// Origin: Pure-CP Stdlib (Strict-RAII OwnedBytes Large-Body HTTP/1.1 Reader & Server: cap:web)
// ============================================================================
// Dynamic Strict-RAII HTTP/1.1 Large-Body Support (up to 32 MiB by default):
//   - Shared zero-dangling offset-based HTTP/1.1 request head parser (`parseHttp1RequestHead`)
//   - Strict RFC 9112 `Transfer-Encoding: chunked` decoder (`decodeChunkedBodyInto` / `decodeChunkedBody`)
//   - `Expect: 100-continue`, `413 Payload Too Large`, and `431 Request Header Fields Too Large` guards
//   - Reusable Strict-RAII `OwnedBytes`-backed `LargeHttpServer` & `serveLargeHttp1` drop-in helper
// ============================================================================

const std = @import("std");
import { App, AppMethod, Context, Request, RequestArena, Response } from "./app.cp";
import { ComptimeRouteTable } from "./comptimeRouter.cp";
import { OwnedBytes } from "cap:col";

pub const DEFAULT_MAX_HEADER_BYTES: usize = 32 * 1024;
pub const DEFAULT_MAX_BODY_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_LARGE_REQ_ARENA_BYTES: usize = 256 * 1024;

const AF_INET: i32 = 2;
const SOCK_STREAM: i32 = 1;
const SOL_SOCKET: i32 = 1;
const SO_REUSEADDR: i32 = 2;
const SO_REUSEPORT: i32 = 15;
const SO_RCVTIMEO: i32 = 20;
const SO_SNDTIMEO: i32 = 21;
const IPPROTO_TCP: i32 = 6;
const TCP_NODELAY: i32 = 1;

@c struct LargeSockAddrIn {
    sin_family: u16,
    sin_port: u16,
    sin_addr: u32,
    sin_zero: [8]u8,
}

@c struct LargeTimeValC {
    tv_sec: i64,
    tv_usec: i64,
}

extern fn socket(domain: i32, sock_type: i32, protocol: i32): i32;
extern fn setsockopt(fd: i32, level: i32, optname: i32, optval: *const u8, optlen: u32): i32;
extern fn bind(fd: i32, addr: *const LargeSockAddrIn, addrlen: u32): i32;
extern fn listen(fd: i32, backlog: i32): i32;
extern fn accept(fd: i32, addr: *u8?, addrlen: *u32?): i32;
extern fn read(fd: i32, buf: *u8, count: usize): isize;
extern fn write(fd: i32, buf: [*]const u8, count: usize): isize;
extern fn shutdown(fd: i32, how: i32): i32;
extern fn close(fd: i32): i32;
extern fn __errno_location(): *i32;
extern fn sched_yield(): i32;

pub enum Http1HeadStatus {
    NeedMore,
    Ok,
    BadRequest,
    MethodNotAllowed,
    PayloadTooLarge,
    HeadersTooLarge,
}

pub struct Http1RequestHead {
    pub status: Http1HeadStatus = Http1HeadStatus.NeedMore;
    pub method: AppMethod = AppMethod.GET;
    pub header_end: usize = 0;
    pub target_start: usize = 0;
    pub target_end: usize = 0;
    pub first_header_pos: usize = 0;
    pub content_length: usize = 0;
    pub has_content_length: bool = false;
    pub is_chunked: bool = false;
    pub keep_alive: bool = true;
    pub expect_continue: bool = false;

    pub fn httpStatusCode(): u16 {
        return switch (_.status) {
            Http1HeadStatus.Ok => 200,
            Http1HeadStatus.NeedMore => 200,
            Http1HeadStatus.BadRequest => 400,
            Http1HeadStatus.MethodNotAllowed => 405,
            Http1HeadStatus.PayloadTooLarge => 413,
            Http1HeadStatus.HeadersTooLarge => 431,
        };
    }
}

pub enum ChunkedDecodeStatus {
    NeedMore,
    Complete,
    Invalid,
    PayloadTooLarge,
}

pub struct ChunkedDecodeResult {
    pub status: ChunkedDecodeStatus = ChunkedDecodeStatus.NeedMore;
    pub consumed_bytes: usize = 0;
}

fn lbHtons(v: u16): u16 {
    return ((v & 0x00FF) << 8) | ((v >> 8) & 0x00FF);
}

fn lbAsciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn lbEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (lbAsciiLower(a[i]) != lbAsciiLower(b[i])) return false;
    }
    return true;
}

fn lbContainsIgnoreCase(hay: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (hay.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= hay.len) : (i += 1) {
        if (lbEqlIgnoreCase(hay[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn lbTrimOws(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t')) : (start += 1) {}
    let end = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t')) : (end -= 1) {}
    return s[start..end];
}

enum ParseDecStatus {
    Ok,
    Invalid,
    Overflow,
}

struct ParseDecResult {
    status: ParseDecStatus = ParseDecStatus.Invalid;
    value: usize = 0;
}

fn lbParseUsizeDecChecked(raw_s: []const u8): ParseDecResult {
    const s = lbTrimOws(raw_s);
    if (s.len == 0) return ParseDecResult{ status: ParseDecStatus.Invalid, value: 0 };
    let acc: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < '0' || c > '9') {
            return ParseDecResult{ status: ParseDecStatus.Invalid, value: 0 };
        }
        const mul_res = std.math.mul(usize, acc, 10) catch {
            return ParseDecResult{ status: ParseDecStatus.Overflow, value: 0 };
        };
        acc = std.math.add(usize, mul_res, (c - '0') as usize) catch {
            return ParseDecResult{ status: ParseDecStatus.Overflow, value: 0 };
        };
    }
    return ParseDecResult{ status: ParseDecStatus.Ok, value: acc };
}

fn lbParseUsizeHexChecked(raw_s: []const u8): ParseDecResult {
    const s = lbTrimOws(raw_s);
    let i: usize = 0;
    let acc: usize = 0;
    let saw = false;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == ';' || c == ' ' || c == '\t') break;
        let digit: usize = 0;
        if (c >= '0' && c <= '9') {
            digit = (c - '0') as usize;
        } else if (c >= 'a' && c <= 'f') {
            digit = (c - 'a' + 10) as usize;
        } else if (c >= 'A' && c <= 'F') {
            digit = (c - 'A' + 10) as usize;
        } else {
            return ParseDecResult{ status: ParseDecStatus.Invalid, value: 0 };
        }
        const mul_res = std.math.mul(usize, acc, 16) catch {
            return ParseDecResult{ status: ParseDecStatus.Overflow, value: 0 };
        };
        acc = std.math.add(usize, mul_res, digit) catch {
            return ParseDecResult{ status: ParseDecStatus.Overflow, value: 0 };
        };
        saw = true;
    }
    if (!saw) return ParseDecResult{ status: ParseDecStatus.Invalid, value: 0 };
    return ParseDecResult{ status: ParseDecStatus.Ok, value: acc };
}

fn lbFindCrlf(buf: []const u8, start: usize): usize? {
    if (start + 1 >= buf.len) return null;
    let i = start;
    while (i + 1 < buf.len) : (i += 1) {
        if (buf[i] == '\r' && buf[i + 1] == '\n') return i;
    }
    return null;
}

/// Locate the end of HTTP/1.1 headers (`\r\n\r\n`), returning the byte offset immediately after it.
pub fn findHttpHeaderEnd(buf: []const u8): usize? {
    if (buf.len < 4) return null;
    let i: usize = 0;
    while (i + 3 < buf.len) : (i += 1) {
        if (buf[i] == '\r' && buf[i + 1] == '\n' && buf[i + 2] == '\r' && buf[i + 3] == '\n') {
            return i + 4;
        }
    }
    return null;
}

/// Parse HTTP/1.1 request line and framing headers into offset-based `Http1RequestHead`.
/// All positions are byte offsets into `raw`, so they remain valid across `OwnedBytes` reallocations.
pub fn parseHttp1RequestHead(raw: []const u8, max_header_bytes: usize, max_body_bytes: usize): Http1RequestHead {
    const hdr_limit = if (max_header_bytes == 0) DEFAULT_MAX_HEADER_BYTES else max_header_bytes;
    const body_limit = if (max_body_bytes == 0) DEFAULT_MAX_BODY_BYTES else max_body_bytes;

    const hdr_end_opt = findHttpHeaderEnd(raw);
    if (hdr_end_opt == null) {
        if (raw.len > hdr_limit) {
            return Http1RequestHead{ status: Http1HeadStatus.HeadersTooLarge };
        }
        return Http1RequestHead{ status: Http1HeadStatus.NeedMore };
    }
    const hdr_end = hdr_end_opt.?;
    if (hdr_end > hdr_limit) {
        return Http1RequestHead{ status: Http1HeadStatus.HeadersTooLarge, header_end: hdr_end };
    }

    const hdr_slice = raw[0..hdr_end];
    const first_crlf = lbFindCrlf(hdr_slice, 0) ?? return Http1RequestHead{ status: Http1HeadStatus.BadRequest };
    const req_line = hdr_slice[0..first_crlf];

    let sp1: usize = 0;
    while (sp1 < req_line.len && req_line[sp1] != ' ') : (sp1 += 1) {}
    if (sp1 == 0 || sp1 >= req_line.len) {
        return Http1RequestHead{ status: Http1HeadStatus.BadRequest };
    }
    const method_str = req_line[0..sp1];

    let sp2 = sp1 + 1;
    while (sp2 < req_line.len && req_line[sp2] != ' ') : (sp2 += 1) {}
    if (sp2 <= sp1 + 1 || sp2 >= req_line.len) {
        return Http1RequestHead{ status: Http1HeadStatus.BadRequest };
    }
    const version_str = req_line[sp2 + 1 ..];
    if (version_str.len < 8 || version_str[0] != 'H' || version_str[1] != 'T' || version_str[2] != 'T' || version_str[3] != 'P' || version_str[4] != '/') {
        return Http1RequestHead{ status: Http1HeadStatus.BadRequest };
    }

    const method = AppMethod.fromString(method_str) ?? return Http1RequestHead{ status: Http1HeadStatus.MethodNotAllowed };

    let keep_alive = true;
    if (version_str.len >= 8 && version_str[5] == '1' && version_str[6] == '.' && version_str[7] == '0') {
        keep_alive = false;
    }

    let content_length: usize = 0;
    let has_content_length = false;
    let is_chunked = false;
    let expect_continue = false;

    let pos = first_crlf + 2;
    while (pos + 2 <= hdr_end) {
        const crlf = lbFindCrlf(hdr_slice, pos) ?? break;
        if (crlf == pos) break;
        const hline = hdr_slice[pos..crlf];
        let colon: usize = 0;
        while (colon < hline.len && hline[colon] != ':') : (colon += 1) {}
        if (colon == 0 || colon >= hline.len) {
            return Http1RequestHead{ status: Http1HeadStatus.BadRequest };
        }
        const hname = hline[0..colon];
        const hval = lbTrimOws(hline[colon + 1 ..]);
        if (lbEqlIgnoreCase(hname, "Content-Length")) {
            const parsed = lbParseUsizeDecChecked(hval);
            if (parsed.status == ParseDecStatus.Overflow) {
                return Http1RequestHead{ status: Http1HeadStatus.PayloadTooLarge, method: method, header_end: hdr_end };
            }
            if (parsed.status != ParseDecStatus.Ok) {
                return Http1RequestHead{ status: Http1HeadStatus.BadRequest };
            }
            if (has_content_length && content_length != parsed.value) {
                return Http1RequestHead{ status: Http1HeadStatus.BadRequest };
            }
            content_length = parsed.value;
            has_content_length = true;
        } else if (lbEqlIgnoreCase(hname, "Transfer-Encoding")) {
            if (lbContainsIgnoreCase(hval, "chunked")) {
                is_chunked = true;
            }
        } else if (lbEqlIgnoreCase(hname, "Connection")) {
            if (lbContainsIgnoreCase(hval, "close")) {
                keep_alive = false;
            } else if (lbContainsIgnoreCase(hval, "keep-alive")) {
                keep_alive = true;
            }
        } else if (lbEqlIgnoreCase(hname, "Expect")) {
            if (lbContainsIgnoreCase(hval, "100-continue")) {
                expect_continue = true;
            }
        }
        pos = crlf + 2;
    }

    if (!is_chunked && content_length > body_limit) {
        return Http1RequestHead{
            status: Http1HeadStatus.PayloadTooLarge,
            method: method,
            header_end: hdr_end,
            target_start: sp1 + 1,
            target_end: sp2,
            first_header_pos: first_crlf + 2,
            content_length: content_length,
            has_content_length: has_content_length,
            is_chunked: false,
            keep_alive: false,
            expect_continue: expect_continue,
        };
    }

    return Http1RequestHead{
        status: Http1HeadStatus.Ok,
        method: method,
        header_end: hdr_end,
        target_start: sp1 + 1,
        target_end: sp2,
        first_header_pos: first_crlf + 2,
        content_length: content_length,
        has_content_length: has_content_length,
        is_chunked: is_chunked,
        keep_alive: keep_alive,
        expect_continue: expect_continue,
    };
}

/// Decode an RFC 9112 `Transfer-Encoding: chunked` body into a caller-provided Strict-RAII `OwnedBytes`.
/// Enforces `max_body_bytes` (returns `ChunkedDecodeStatus.PayloadTooLarge` if exceeded) and reports
/// exact `consumed_bytes` including optional trailers and final `\r\n` for Keep-Alive framing.
pub fn decodeChunkedBodyInto(raw: []const u8, max_body_bytes: usize, out: *OwnedBytes): ChunkedDecodeResult {
    const limit = if (max_body_bytes == 0) DEFAULT_MAX_BODY_BYTES else max_body_bytes;
    out.clear();
    let pos: usize = 0;

    while (pos < raw.len) {
        const crlf_opt = lbFindCrlf(raw, pos);
        if (crlf_opt == null) {
            if (raw.len - pos > 4096) {
                out.clear();
                return ChunkedDecodeResult{ status: ChunkedDecodeStatus.Invalid, consumed_bytes: 0 };
            }
            out.clear();
            return ChunkedDecodeResult{ status: ChunkedDecodeStatus.NeedMore, consumed_bytes: 0 };
        }
        const crlf = crlf_opt.?;
        const size_line = raw[pos..crlf];
        const parsed = lbParseUsizeHexChecked(size_line);
        if (parsed.status == ParseDecStatus.Overflow) {
            out.clear();
            return ChunkedDecodeResult{ status: ChunkedDecodeStatus.PayloadTooLarge, consumed_bytes: 0 };
        }
        if (parsed.status != ParseDecStatus.Ok) {
            out.clear();
            return ChunkedDecodeResult{ status: ChunkedDecodeStatus.Invalid, consumed_bytes: 0 };
        }
        const chunk_len = parsed.value;
        pos = crlf + 2;

        if (chunk_len == 0) {
            // Consume optional trailer header lines until the empty CRLF terminator
            while (pos < raw.len) {
                const t_crlf_opt = lbFindCrlf(raw, pos);
                if (t_crlf_opt == null) {
                    out.clear();
                    return ChunkedDecodeResult{ status: ChunkedDecodeStatus.NeedMore, consumed_bytes: 0 };
                }
                const t_crlf = t_crlf_opt.?;
                if (t_crlf == pos) {
                    return ChunkedDecodeResult{
                        status: ChunkedDecodeStatus.Complete,
                        consumed_bytes: pos + 2,
                    };
                }
                pos = t_crlf + 2;
            }
            out.clear();
            return ChunkedDecodeResult{ status: ChunkedDecodeStatus.NeedMore, consumed_bytes: 0 };
        }

        if (chunk_len > limit || out.len > limit - chunk_len) {
            out.clear();
            return ChunkedDecodeResult{ status: ChunkedDecodeStatus.PayloadTooLarge, consumed_bytes: 0 };
        }

        if (raw.len - pos < chunk_len + 2) {
            out.clear();
            return ChunkedDecodeResult{ status: ChunkedDecodeStatus.NeedMore, consumed_bytes: 0 };
        }
        if (raw[pos + chunk_len] != '\r' || raw[pos + chunk_len + 1] != '\n') {
            out.clear();
            return ChunkedDecodeResult{ status: ChunkedDecodeStatus.Invalid, consumed_bytes: 0 };
        }

        out.appendSlice(raw[pos .. pos + chunk_len]) catch {
            out.clear();
            return ChunkedDecodeResult{ status: ChunkedDecodeStatus.Invalid, consumed_bytes: 0 };
        };
        pos += chunk_len + 2;
    }

    out.clear();
    return ChunkedDecodeResult{ status: ChunkedDecodeStatus.NeedMore, consumed_bytes: 0 };
}

/// Convenience Strict-RAII wrapper: decode a complete chunked HTTP/1.1 body into a new `OwnedBytes`.
/// Returns `null` if incomplete, malformed, or exceeding `max_body_bytes` (zero leaks on all paths).
pub fn decodeChunkedBody(alloc: std.mem.Allocator, raw: []const u8, max_body_bytes: usize): OwnedBytes? {
    let out = OwnedBytes.init(alloc);
    const res = decodeChunkedBodyInto(raw, max_body_bytes, *out);
    if (res.status == ChunkedDecodeStatus.Complete) {
        return out;
    }
    out.deinit();
    return null;
}

/// Populate a `cap:web` `Request` from a finalized raw header buffer and decoded/sliced body.
/// Must be called after all reallocations on `raw` have completed so slices never dangle.
pub fn populateHttp1Request(raw: []const u8, head: Http1RequestHead, body_slice: []const u8, out_req: *Request): bool {
    if (head.header_end > raw.len || head.target_start > head.target_end || head.target_end > head.header_end) {
        return false;
    }
    const target = raw[head.target_start..head.target_end];
    let qpos: usize = target.len;
    let qi: usize = 0;
    while (qi < target.len) : (qi += 1) {
        if (target[qi] == '?') {
            qpos = qi;
            break;
        }
    }

    out_req.method = head.method;
    out_req.path = if (qpos == 0) "/" else target[0..qpos];
    out_req.raw_query = if (qpos + 1 < target.len) target[qpos + 1 ..] else "";
    out_req.body = body_slice;
    out_req.header_len = 0;

    const hdr_slice = raw[0..head.header_end];
    let hpos = head.first_header_pos;
    while (hpos + 2 <= head.header_end) {
        const crlf = lbFindCrlf(hdr_slice, hpos) ?? break;
        if (crlf == hpos) break;
        const hline = hdr_slice[hpos..crlf];
        let colon: usize = 0;
        while (colon < hline.len && hline[colon] != ':') : (colon += 1) {}
        if (colon > 0 && colon < hline.len) {
            const hname = hline[0..colon];
            const hval = lbTrimOws(hline[colon + 1 ..]);
            * = out_req.withHeader(hname, hval);
        }
        hpos = crlf + 2;
    }
    return true;
}

pub fn http1StatusText(code: u16): []const u8 {
    return switch (code) {
        200 => "OK",
        201 => "Created",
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
        413 => "Payload Too Large",
        422 => "Unprocessable Entity",
        429 => "Too Many Requests",
        431 => "Request Header Fields Too Large",
        500 => "Internal Server Error",
        503 => "Service Unavailable",
        else => "OK",
    };
}

/// Format a complete HTTP/1.1 JSON error response (e.g. 413 Payload Too Large) into `out_buf`.
pub fn formatHttp1ErrorResponse(code: u16, json_body: []const u8, out_buf: []u8): usize {
    const s = std.fmt.bufPrint(
        out_buf,
        "HTTP/1.1 {d} {s}\r\nContent-Type: application/json; charset=utf-8\r\nContent-Length: {d}\r\nConnection: close\r\n\r\n{s}",
        .{ code, http1StatusText(code), json_body.len, json_body },
    ) catch return 0;
    return s.len;
}

fn lbWriteAllFd(fd: i32, data: []const u8): bool {
    let sent: usize = 0;
    let retries: usize = 0;
    while (sent < data.len) {
        const n = write(fd, data.ptr + sent, data.len - sent);
        if (n > 0) {
            sent += n as usize;
            retries = 0;
        } else if (n < 0) {
            const err = __errno_location().*;
            if (err == 4) continue; // EINTR
            if (err == 11) {        // EAGAIN on non-blocking fd
                retries += 1;
                if (retries > 8192) return false;
                * = sched_yield();
                continue;
            }
            return false;
        } else {
            return false;
        }
    }
    return true;
}

/// Send an HTTP/1.1 JSON error on a non-blocking socket, half-close write side, and drain queued
/// unread bytes so subsequent `close()` delivers the 413/431/400 response instead of TCP RST.
pub fn sendNonBlockingErrorFd(fd: i32, code: u16, json_body: []const u8) {
    let err_buf: [512]u8 = undefined;
    const n = formatHttp1ErrorResponse(code, json_body, err_buf[0..]);
    if (n > 0) {
        * = lbWriteAllFd(fd, err_buf[0..n]);
    }
    * = shutdown(fd, 1);
    let drain_buf: [4096]u8 = undefined;
    let drained: usize = 0;
    while (drained < 262144) {
        const dn = read(fd, &drain_buf[0], drain_buf.len);
        if (dn <= 0) break;
        drained += dn as usize;
    }
}

fn lbSendResponseWithConn(fd: i32, resp: *const Response, keep_alive: bool, alloc: std.mem.Allocator): bool {
    const body = if (resp.body_buf_len > 0) resp.body_buf[0..resp.body_buf_len] else resp.body;
    let hdr = OwnedBytes.init(alloc);
    defer hdr.deinit();

    let line_buf: [256]u8 = undefined;
    const status_line = std.fmt.bufPrint(&line_buf, "HTTP/1.1 {d} {s}\r\n", .{ resp.status, http1StatusText(resp.status) }) catch return false;
    hdr.appendSlice(status_line) catch return false;

    const ct = if (resp.content_type.len > 0) resp.content_type else "application/json; charset=utf-8";
    hdr.appendSlice("Content-Type: ") catch return false;
    hdr.appendSlice(ct) catch return false;
    hdr.appendSlice("\r\n") catch return false;

    let hi: usize = 0;
    while (hi < resp.header_len) : (hi += 1) {
        const kv = resp.headers[hi];
        if (kv.name.len == 0) continue;
        if (lbEqlIgnoreCase(kv.name, "Content-Type") || lbEqlIgnoreCase(kv.name, "Content-Length") || lbEqlIgnoreCase(kv.name, "Connection")) {
            continue;
        }
        hdr.appendSlice(kv.name) catch return false;
        hdr.appendSlice(": ") catch return false;
        hdr.appendSlice(kv.value) catch return false;
        hdr.appendSlice("\r\n") catch return false;
    }

    const conn_val: []const u8 = if (keep_alive) "keep-alive" else "close";
    const cl_line = std.fmt.bufPrint(&line_buf, "Content-Length: {d}\r\nConnection: {s}\r\n\r\n", .{ body.len, conn_val }) catch return false;
    hdr.appendSlice(cl_line) catch return false;

    if (!lbWriteAllFd(fd, hdr.asSlice())) return false;
    if (body.len > 0) {
        return lbWriteAllFd(fd, body);
    }
    return true;
}

/// Process a non-blocking epoll HTTP/1.1 connection promoted to the Strict-RAII `OwnedBytes`
/// large-body / chunked path. Returns `true` to keep open in epoll, `false` to close.
pub fn processNonBlockingLargeHttp1(
    fd: i32,
    app: *App,
    comptime_table: *const ComptimeRouteTable?,
    max_header_bytes: usize,
    max_body_bytes: usize,
    using_large: *bool,
    sent_continue: *bool,
    large_buf: *OwnedBytes,
    chunked_buf: *OwnedBytes,
    reusable_req: *Request,
    reusable_ctx: *Context,
    reusable_arena: *RequestArena,
    reusable_resp: *Response,
): bool {
    let tmp: [16384]u8 = undefined;
    let reads_this_tick: usize = 0;

    while (true) {
        let need_read = false;
        let head = Http1RequestHead{};
        let ready = false;
        let has_chunked = false;
        let consumed: usize = 0;

        if (large_buf.len == 0) {
            need_read = true;
        } else {
            head = parseHttp1RequestHead(large_buf.asSlice(), max_header_bytes, max_body_bytes);
            if (head.status == Http1HeadStatus.HeadersTooLarge) {
                sendNonBlockingErrorFd(fd, 431, "{\"ok\":false,\"error\":\"headers_too_large\"}");
                return false;
            } else if (head.status == Http1HeadStatus.PayloadTooLarge) {
                sendNonBlockingErrorFd(fd, 413, "{\"ok\":false,\"error\":\"payload_too_large\"}");
                return false;
            } else if (head.status == Http1HeadStatus.MethodNotAllowed) {
                sendNonBlockingErrorFd(fd, 405, "{\"ok\":false,\"error\":\"method_not_allowed\"}");
                return false;
            } else if (head.status == Http1HeadStatus.BadRequest) {
                sendNonBlockingErrorFd(fd, 400, "{\"ok\":false,\"error\":\"bad_request\"}");
                return false;
            } else if (head.status == Http1HeadStatus.NeedMore) {
                need_read = true;
            } else {
                if (head.expect_continue && !sent_continue.*) {
                    if (!lbWriteAllFd(fd, "HTTP/1.1 100 Continue\r\n\r\n")) return false;
                    sent_continue.* = true;
                }
                if (head.is_chunked) {
                    const raw_wire_cap = head.header_end + max_body_bytes + 65536 + (max_body_bytes / 4);
                    const chunk_res = decodeChunkedBodyInto(large_buf.asSlice()[head.header_end..], max_body_bytes, chunked_buf);
                    if (chunk_res.status == ChunkedDecodeStatus.Complete) {
                        ready = true;
                        has_chunked = true;
                        consumed = head.header_end + chunk_res.consumed_bytes;
                    } else if (chunk_res.status == ChunkedDecodeStatus.PayloadTooLarge) {
                        sendNonBlockingErrorFd(fd, 413, "{\"ok\":false,\"error\":\"payload_too_large\"}");
                        return false;
                    } else if (chunk_res.status == ChunkedDecodeStatus.Invalid) {
                        sendNonBlockingErrorFd(fd, 400, "{\"ok\":false,\"error\":\"invalid_chunked_body\"}");
                        return false;
                    } else {
                        if (large_buf.len > raw_wire_cap) {
                            sendNonBlockingErrorFd(fd, 413, "{\"ok\":false,\"error\":\"payload_too_large\"}");
                            return false;
                        }
                        need_read = true;
                    }
                } else {
                    const needed = head.header_end + head.content_length;
                    if (large_buf.len >= needed) {
                        ready = true;
                        consumed = needed;
                    } else {
                        need_read = true;
                    }
                }
            }
        }

        if (ready) {
            const final_raw = large_buf.asSlice();
            const body_slice: []const u8 = if (has_chunked)
                chunked_buf.asSlice()
            else if (head.content_length > 0 && head.header_end + head.content_length <= final_raw.len)
                final_raw[head.header_end .. head.header_end + head.content_length]
            else
                "";

            if (!populateHttp1Request(final_raw, head, body_slice, reusable_req)) {
                sendNonBlockingErrorFd(fd, 400, "{\"ok\":false,\"error\":\"bad_request\"}");
                return false;
            }
            if (reusable_arena.pos != 0) {
                reusable_arena.reset();
            }
            reusable_ctx.arena = reusable_arena;

            let dispatched = false;
            if (ct := comptime_table) {
                dispatched = ct.dispatchInto(reusable_req, reusable_ctx, reusable_resp);
            }
            if (!dispatched) {
                app.dispatchInto(reusable_req, reusable_ctx, reusable_resp);
            }

            const sent_ok = lbSendResponseWithConn(fd, reusable_resp, head.keep_alive, large_buf.alloc);
            if (chunked_buf.capacity() > 65536) {
                chunked_buf.deinit();
            } else {
                chunked_buf.clear();
            }
            sent_continue.* = false;
            if (!sent_ok || !head.keep_alive) {
                return false;
            }

            const leftover = large_buf.len - consumed;
            if (leftover == 0) {
                large_buf.deinit();
                using_large.* = false;
                return true;
            }
            let mslice = large_buf.asMutSlice();
            let k: usize = 0;
            while (k < leftover) : (k += 1) {
                mslice[k] = mslice[consumed + k];
            }
            large_buf.truncate(leftover);
            continue;
        }

        if (need_read) {
            if (reads_this_tick >= 64) return true;
            const nread = read(fd, &tmp[0], tmp.len);
            if (nread < 0) {
                const err = __errno_location().*;
                if (err == 11) return true; // EAGAIN
                if (err == 4) continue;     // EINTR
                return false;
            }
            if (nread == 0) {
                return false;
            }
            reads_this_tick += 1;
            large_buf.appendSlice(tmp[0 .. (nread as usize)]) catch {
                sendNonBlockingErrorFd(fd, 500, "{\"ok\":false,\"error\":\"oom\"}");
                return false;
            };
        }
    }
    return true;
}

fn lbSendError(fd: i32, code: u16, json_body: []const u8) {
    let buf: [512]u8 = undefined;
    const n = formatHttp1ErrorResponse(code, json_body, buf[0..]);
    if (n > 0) {
        * = lbWriteAllFd(fd, buf[0..n]);
    }
    // Half-close write side cleanly so client receives 413/431/400 response before teardown
    * = shutdown(fd, 1);
}

fn lbSendResponse(fd: i32, resp: *const Response, alloc: std.mem.Allocator) {
    const body = if (resp.body_buf_len > 0) resp.body_buf[0..resp.body_buf_len] else resp.body;
    let hdr = OwnedBytes.init(alloc);
    defer hdr.deinit();

    let line_buf: [256]u8 = undefined;
    const status_line = std.fmt.bufPrint(&line_buf, "HTTP/1.1 {d} {s}\r\n", .{ resp.status, http1StatusText(resp.status) }) catch return;
    hdr.appendSlice(status_line) catch return;

    const ct = if (resp.content_type.len > 0) resp.content_type else "application/json; charset=utf-8";
    hdr.appendSlice("Content-Type: ") catch return;
    hdr.appendSlice(ct) catch return;
    hdr.appendSlice("\r\n") catch return;

    let hi: usize = 0;
    while (hi < resp.header_len) : (hi += 1) {
        const kv = resp.headers[hi];
        if (kv.name.len == 0) continue;
        if (lbEqlIgnoreCase(kv.name, "Content-Type") || lbEqlIgnoreCase(kv.name, "Content-Length") || lbEqlIgnoreCase(kv.name, "Connection")) {
            continue;
        }
        hdr.appendSlice(kv.name) catch return;
        hdr.appendSlice(": ") catch return;
        hdr.appendSlice(kv.value) catch return;
        hdr.appendSlice("\r\n") catch return;
    }

    const cl_line = std.fmt.bufPrint(&line_buf, "Content-Length: {d}\r\nConnection: close\r\n\r\n", .{ body.len }) catch return;
    hdr.appendSlice(cl_line) catch return;

    if (!lbWriteAllFd(fd, hdr.asSlice())) return;
    if (body.len > 0) {
        * = lbWriteAllFd(fd, body);
    }
}

pub struct LargeHttpServerConfig {
    pub port: u16 = 3000;
    pub backlog: i32 = 1024;
    pub max_header_bytes: usize = DEFAULT_MAX_HEADER_BYTES;
    pub max_body_bytes: usize = DEFAULT_MAX_BODY_BYTES;
    pub req_arena_bytes: usize = DEFAULT_LARGE_REQ_ARENA_BYTES;
    pub recv_timeout_sec: i64 = 30;
    pub send_timeout_sec: i64 = 120;
}

/// Strict-RAII `OwnedBytes`-backed HTTP/1.1 server supporting large Content-Length & chunked bodies
/// up to `config.max_body_bytes` (default 32 MiB) and dispatching directly into `cap:web` `App`.
pub struct LargeHttpServer {
    pub config: LargeHttpServerConfig = LargeHttpServerConfig{},
    pub stop_flag: i32 = 0;

    pub static fn init(config: LargeHttpServerConfig): LargeHttpServer {
        return LargeHttpServer{
            config: config,
            stop_flag: 0,
        };
    }

    pub fn stop(*_) {
        @atomicStore(i32, *_.stop_flag, 1, .release);
    }

    /// Read one complete HTTP/1.1 request (Content-Length or chunked) from `fd` into Strict-RAII
    /// `OwnedBytes`, dispatch into `app.dispatchInto(...)`, and write the HTTP/1.1 response.
    pub fn handleConnection(fd: i32, app: *App, alloc: std.mem.Allocator, arena_storage: []u8): bool {
        const hdr_limit = if (_.config.max_header_bytes == 0) DEFAULT_MAX_HEADER_BYTES else _.config.max_header_bytes;
        const body_limit = if (_.config.max_body_bytes == 0) DEFAULT_MAX_BODY_BYTES else _.config.max_body_bytes;

        let rtv = LargeTimeValC{ tv_sec: _.config.recv_timeout_sec, tv_usec: 0 };
        let stv = LargeTimeValC{ tv_sec: _.config.send_timeout_sec, tv_usec: 0 };
        unsafe {
            * = setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, @ptrCast(&rtv), @sizeOf(LargeTimeValC));
            * = setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, @ptrCast(&stv), @sizeOf(LargeTimeValC));
        }

        let raw = OwnedBytes.init(alloc);
        defer raw.deinit();

        let tmp: [16384]u8 = undefined;
        let head = Http1RequestHead{};

        // 1. Read HTTP/1.1 headers up to hdr_limit
        while (true) {
            const n = read(fd, &tmp[0], tmp.len);
            if (n < 0) {
                const err = __errno_location().*;
                if (err == 4) continue;
                return false;
            }
            if (n == 0) return false;
            raw.appendSlice(tmp[0 .. (n as usize)]) catch {
                lbSendError(fd, 500, "{\"ok\":false,\"error\":\"oom\"}");
                return false;
            };
            head = parseHttp1RequestHead(raw.asSlice(), hdr_limit, body_limit);
            if (head.status == Http1HeadStatus.NeedMore) continue;
            if (head.status == Http1HeadStatus.HeadersTooLarge) {
                lbSendError(fd, 431, "{\"ok\":false,\"error\":\"headers_too_large\"}");
                return false;
            }
            if (head.status == Http1HeadStatus.PayloadTooLarge) {
                lbSendError(fd, 413, "{\"ok\":false,\"error\":\"payload_too_large\"}");
                return false;
            }
            if (head.status == Http1HeadStatus.MethodNotAllowed) {
                lbSendError(fd, 405, "{\"ok\":false,\"error\":\"method_not_allowed\"}");
                return false;
            }
            if (head.status != Http1HeadStatus.Ok) {
                lbSendError(fd, 400, "{\"ok\":false,\"error\":\"bad_request\"}");
                return false;
            }
            break;
        }

        if (head.expect_continue) {
            * = lbWriteAllFd(fd, "HTTP/1.1 100 Continue\r\n\r\n");
        }

        // 2. Read full body (Content-Length or chunked) into Strict-RAII OwnedBytes
        let chunked_body = OwnedBytes.init(alloc);
        defer chunked_body.deinit();
        let has_chunked_body = false;

        if (head.is_chunked) {
            const raw_wire_cap = head.header_end + body_limit + 65536 + (body_limit / 4);
            while (true) {
                const chunk_res = decodeChunkedBodyInto(raw.asSlice()[head.header_end..], body_limit, *chunked_body);
                if (chunk_res.status == ChunkedDecodeStatus.Complete) {
                    has_chunked_body = true;
                    break;
                }
                if (chunk_res.status == ChunkedDecodeStatus.PayloadTooLarge) {
                    lbSendError(fd, 413, "{\"ok\":false,\"error\":\"payload_too_large\"}");
                    return false;
                }
                if (chunk_res.status == ChunkedDecodeStatus.Invalid) {
                    lbSendError(fd, 400, "{\"ok\":false,\"error\":\"invalid_chunked_body\"}");
                    return false;
                }
                const n = read(fd, &tmp[0], tmp.len);
                if (n < 0) {
                    const err = __errno_location().*;
                    if (err == 4) continue;
                    return false;
                }
                if (n == 0) {
                    lbSendError(fd, 400, "{\"ok\":false,\"error\":\"truncated_chunked_body\"}");
                    return false;
                }
                if (raw.len + (n as usize) > raw_wire_cap) {
                    lbSendError(fd, 413, "{\"ok\":false,\"error\":\"payload_too_large\"}");
                    return false;
                }
                raw.appendSlice(tmp[0 .. (n as usize)]) catch {
                    lbSendError(fd, 500, "{\"ok\":false,\"error\":\"oom\"}");
                    return false;
                };
            }
        } else if (head.content_length > 0) {
            const needed = head.header_end + head.content_length;
            while (raw.len < needed) {
                const n = read(fd, &tmp[0], tmp.len);
                if (n < 0) {
                    const err = __errno_location().*;
                    if (err == 4) continue;
                    return false;
                }
                if (n == 0) return false;
                raw.appendSlice(tmp[0 .. (n as usize)]) catch {
                    lbSendError(fd, 500, "{\"ok\":false,\"error\":\"oom\"}");
                    return false;
                };
            }
        }

        // 3. Populate Request after all OwnedBytes reallocs have completed (0 dangling slices)
        const final_raw = raw.asSlice();
        const body_slice: []const u8 = if (has_chunked_body)
            chunked_body.asSlice()
        else if (head.content_length > 0 && head.header_end + head.content_length <= final_raw.len)
            final_raw[head.header_end .. head.header_end + head.content_length]
        else
            "";

        let req = Request{};
        if (!populateHttp1Request(final_raw, head, body_slice, *req)) {
            lbSendError(fd, 400, "{\"ok\":false,\"error\":\"bad_request\"}");
            return false;
        }

        let req_arena = RequestArena.initSlice(arena_storage);
        let req_ctx = Context{};
        req_ctx.arena = *req_arena;
        let resp = Response{};
        app.dispatchInto(&req, *req_ctx, *resp);
        lbSendResponse(fd, *resp, alloc);
        return true;
    }

    /// Bind `0.0.0.0:config.port` and serve HTTP/1.1 requests with Strict-RAII large-body support.
    pub fn serve(*_, app: *App, alloc: std.mem.Allocator): bool {
        const lfd = socket(AF_INET, SOCK_STREAM, 0);
        if (lfd < 0) return false;
        defer { * = close(lfd); }

        let one: i32 = 1;
        unsafe {
            * = setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, @ptrCast(&one), @sizeOf(i32));
            * = setsockopt(lfd, SOL_SOCKET, SO_REUSEPORT, @ptrCast(&one), @sizeOf(i32));
        }

        let addr = LargeSockAddrIn{
            sin_family: AF_INET as u16,
            sin_port: lbHtons(_.config.port),
            sin_addr: 0,
            sin_zero: [0; 8],
        };
        if (bind(lfd, &addr, @sizeOf(LargeSockAddrIn)) < 0) return false;
        if (listen(lfd, _.config.backlog) < 0) return false;

        const arena_bytes = if (_.config.req_arena_bytes == 0) DEFAULT_LARGE_REQ_ARENA_BYTES else _.config.req_arena_bytes;
        let arena_buf = OwnedBytes.init(alloc);
        defer arena_buf.deinit();
        const zeros: [4096]u8 = [0; 4096];
        while (arena_buf.len < arena_bytes) {
            const chunk = if (arena_bytes - arena_buf.len < zeros.len) (arena_bytes - arena_buf.len) else zeros.len;
            arena_buf.appendSlice(zeros[0..chunk]) catch return false;
        }

        while (@atomicLoad(i32, *_.stop_flag, .acquire) == 0) {
            const cfd = accept(lfd, null, null);
            if (cfd < 0) continue;
            unsafe {
                * = setsockopt(cfd, IPPROTO_TCP, TCP_NODELAY, @ptrCast(&one), @sizeOf(i32));
            }
            * = _.handleConnection(cfd, app, alloc, arena_buf.asMutSlice());
            * = close(cfd);
        }
        return true;
    }
}

/// Bind `0.0.0.0:port` and serve HTTP/1.1 requests with up to 32 MiB Strict-RAII body support.
pub fn serveLargeHttp1(app: *App, alloc: std.mem.Allocator, port: u16): bool {
    let srv = LargeHttpServer.init(LargeHttpServerConfig{ port: port });
    return srv.serve(app, alloc);
}
