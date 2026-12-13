// HTTP/1.1 probe request/response codec and composite wait strategy engine (src/core/wait/http_strategy.rs).

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
import { TcErr } from "./error.cp";
import { HttpHeaderKV, HttpProbeResponse, HttpWaitStrategy, WaitFor } from "./wait.cp";

/// Parsed HTTP/1.1 probe response with owned headers and body.
pub struct ParsedHttpResponse {
    status_code: u16 = 0,
    reason: []u8 = [],
    headers: std.ArrayList(HttpHeaderKV) = std.ArrayList(HttpHeaderKV).empty,
    body: []u8 = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.reason.len > 0) { alloc.free(_.reason); _.reason = []; }
        for (*h of _.headers.items) h.deinit(alloc);
        _.headers.deinit(alloc);
        if (_.body.len > 0) { alloc.free(_.body); _.body = []; }
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    pub fn asProbeResponse(): HttpProbeResponse {
        return HttpProbeResponse{
            status_code: _.status_code,
            body: _.body,
            headers: _.headers.items,
        };
    }
}

/// Builds raw HTTP/1.1 probe requests for `HttpWaitStrategy` and parses raw HTTP/1.1 responses.
pub struct HttpProbeCodec {
    /// Format an HTTP/1.1 request wire buffer for `strat` against `host:port`.
    pub static fn encodeRequest(alloc: std.mem.Allocator, strat: *HttpWaitStrategy, host: []const u8, port: u16): ([]u8)! {
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);

        const req_line = std.fmt.allocPrint(alloc, "{s} {s} HTTP/1.1\r\nHost: {s}:{d}\r\nConnection: close\r\nUser-Agent: testcontainers-cp/0.29.2\r\n", .{
            strat.method, strat.path, host, port,
        })?;
        defer alloc.free(req_line);
        buf.appendSlice(alloc, req_line)?;

        for (h of strat.request_headers.items) {
            const hl = std.fmt.allocPrint(alloc, "{s}: {s}\r\n", .{ h.name, h.value })?;
            defer alloc.free(hl);
            buf.appendSlice(alloc, hl)?;
        }
        buf.appendSlice(alloc, "\r\n")?;
        return buf.toOwnedSlice(alloc);
    }

    /// Encode HTTP Basic Authorization header value (`Basic <base64(user:pass)>`).
    pub static fn encodeBasicAuth(alloc: std.mem.Allocator, user: []const u8, pass: []const u8): ([]u8)! {
        const raw = std.fmt.allocPrint(alloc, "{s}:{s}", .{ user, pass })?;
        defer alloc.free(raw);
        const enc_len = std.base64.standard.Encoder.calcSize(raw.len);
        const b64_buf = alloc.alloc(u8, enc_len)?;
        defer alloc.free(b64_buf);
        const encoded = std.base64.standard.Encoder.encode(b64_buf, raw);
        return std.fmt.allocPrint(alloc, "Basic {s}", .{encoded});
    }

    /// Parse a raw HTTP/1.1 response wire buffer into `ParsedHttpResponse`.
    pub static fn decodeResponse(alloc: std.mem.Allocator, raw: []const u8): ParsedHttpResponse! {
        const hdr_end = std.mem.indexOf(u8, raw, "\r\n\r\n") orelse return TcErr.HttpWaitFailed;
        const header_block = raw[0..hdr_end];
        const body_raw = raw[hdr_end + 4 ..];

        const first_crlf = std.mem.indexOf(u8, header_block, "\r\n") orelse header_block.len;
        const status_line = header_block[0..first_crlf];
        const sp1 = std.mem.indexOfScalar(u8, status_line, ' ') orelse return TcErr.HttpWaitFailed;
        const after_ver = std.mem.trimStart(u8, status_line[sp1 + 1 ..], " ");
        const sp2 = std.mem.indexOfScalar(u8, after_ver, ' ') orelse after_ver.len;
        const code_str = after_ver[0..sp2];
        const reason_str = if (sp2 < after_ver.len) std.mem.trimStart(u8, after_ver[sp2 + 1 ..], " ") else "";

        const status_code = std.fmt.parseInt(u16, code_str, 10) catch return TcErr.HttpWaitFailed;

        let out = ParsedHttpResponse{
            status_code: status_code,
            reason: alloc.dupe(u8, reason_str)?,
        };
        errdefer out.deinit(alloc);

        // Parse header lines
        let pos: usize = if (first_crlf + 2 <= header_block.len) first_crlf + 2 else header_block.len;
        while (pos < header_block.len) {
            let next_crlf = header_block.len;
            if (rel := std.mem.indexOf(u8, header_block[pos..], "\r\n")) {
                next_crlf = pos + rel;
            }
            const line = header_block[pos..next_crlf];
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                const k = std.mem.trim(u8, line[0..colon], " \t");
                const v = std.mem.trim(u8, line[colon + 1 ..], " \t");
                if (k.len > 0) {
                    out.headers.append(alloc, HttpHeaderKV.init(alloc, k, v)?)?;
                }
            }
            pos = if (next_crlf + 2 <= header_block.len) next_crlf + 2 else header_block.len;
        }

        // Handle chunked transfer encoding if present
        let is_chunked = false;
        if (te := out.getHeader("Transfer-Encoding")) {
            if (std.mem.indexOf(u8, te, "chunked") != null) is_chunked = true;
        }
        if (is_chunked) {
            out.body = decodeChunkedBody(alloc, body_raw)?;
        } else {
            out.body = alloc.dupe(u8, body_raw)?;
        }
        return out;
    }
}

fn decodeChunkedBody(alloc: std.mem.Allocator, raw: []const u8): ([]u8)! {
    let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let pos: usize = 0;
    while (pos < raw.len) {
        const crlf = std.mem.indexOf(u8, raw[pos..], "\r\n") orelse return TcErr.HttpWaitFailed;
        const size_line = std.mem.trim(u8, raw[pos .. pos + crlf], " \t");
        const chunk_size = std.fmt.parseInt(usize, size_line, 16) catch return TcErr.HttpWaitFailed;
        pos += crlf + 2;
        if (chunk_size == 0) break;
        if (pos + chunk_size > raw.len) return TcErr.UnexpectedEof;
        out.appendSlice(alloc, raw[pos .. pos + chunk_size])?;
        pos += chunk_size;
        if (pos + 2 <= raw.len && raw[pos] == '\r' && raw[pos + 1] == '\n') {
            pos += 2;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Retry and exponential backoff budget controller for container startup polling.
pub struct WaitBudget {
    timeout_ms: u64 = 60_000,
    initial_interval_ms: u64 = 100,
    max_interval_ms: u64 = 2000,
    elapsed_ms: u64 = 0,
    attempts: u32 = 0,

    pub static fn init(timeout_ms: u64): WaitBudget {
        return WaitBudget{ timeout_ms: timeout_ms };
    }

    pub fn isExpired(): bool {
        return _.elapsed_ms >= _.timeout_ms;
    }

    pub fn remainingMs(): u64 {
        if (_.elapsed_ms >= _.timeout_ms) return 0;
        return _.timeout_ms - _.elapsed_ms;
    }

    /// Compute the next backoff interval and advance simulated elapsed time.
    pub fn nextStepMs(*_): u64? {
        if (_.isExpired()) return null;
        let step = _.initial_interval_ms;
        const shift: u6 = if (_.attempts > 10) 10 else @intCast(_.attempts);
        step = step << shift;
        if (step > _.max_interval_ms) step = _.max_interval_ms;
        const rem = _.remainingMs();
        if (step > rem) step = rem;
        _.elapsed_ms += step;
        _.attempts += 1;
        return step;
    }
}
