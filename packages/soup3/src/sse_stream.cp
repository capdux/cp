// packages/soup3/src/sse_stream.cp — Server-Sent Events (SSE), RFC 9530 Content-Digest, Bearer Auth & WS Subprotocol Negotiation

const std = @import("std");
import { SoupErr } from "./enums_flags.cp";
import { appendSlice } from "./uri_functions.cp";
import { base64Encode } from "./auth.cp";

pub const MAX_SSE_EVENTS: usize = 64;

pub struct SseEvent {
    pub event_type: []const u8;
    pub data: []const u8;
    pub id: []const u8;
    pub retry_ms: (u64)?;

    pub static fn init(event_type: []const u8, data: []const u8): SseEvent {
        return SseEvent {
            event_type: if (event_type.len > 0) event_type else "message",
            data: data,
            id: "",
            retry_ms: null,
        };
    }

    pub static fn withId(event_type: []const u8, data: []const u8, id: []const u8): SseEvent {
        return SseEvent {
            event_type: if (event_type.len > 0) event_type else "message",
            data: data,
            id: id,
            retry_ms: null,
        };
    }

    pub fn serialize(buf: []u8): []const u8 {
        let w: usize = 0;
        if (_.id.len > 0) {
            w = appendSlice(buf, w, "id: ");
            w = appendSlice(buf, w, _.id);
            w = appendSlice(buf, w, "\n");
        }
        if (_.event_type.len > 0 && !std.mem.eql(u8, _.event_type, "message")) {
            w = appendSlice(buf, w, "event: ");
            w = appendSlice(buf, w, _.event_type);
            w = appendSlice(buf, w, "\n");
        }
        if (rt := _.retry_ms) {
            w = appendSlice(buf, w, "retry: ");
            const rstr = std.fmt.bufPrint(buf[w..], "{d}", .{rt}) catch "";
            w = w + rstr.len;
            w = appendSlice(buf, w, "\n");
        }
        // Split data lines on '\n'
        let pos: usize = 0;
        while (pos <= _.data.len) {
            const nl = std.mem.indexOfScalarPos(u8, _.data, pos, '\n') orelse _.data.len;
            w = appendSlice(buf, w, "data: ");
            w = appendSlice(buf, w, _.data[pos..nl]);
            w = appendSlice(buf, w, "\n");
            if (nl >= _.data.len) { break; }
            pos = nl + 1;
        }
        w = appendSlice(buf, w, "\n");
        return buf[0..w];
    }
}

pub fn parseSseStream(raw: []const u8, out_events: []SseEvent): usize {
    let count: usize = 0;
    let cur_type: []const u8 = "message";
    let cur_data: []const u8 = "";
    let cur_id: []const u8 = "";
    let cur_retry: (u64)? = null;
    let has_data = false;

    let pos: usize = 0;
    while (pos <= raw.len && count < out_events.len) {
        const nl = std.mem.indexOfScalarPos(u8, raw, pos, '\n') orelse raw.len;
        const line = std.mem.trimEnd(u8, raw[pos..nl], "\r");
        if (line.len == 0) {
            if (has_data) {
                out_events[count] = SseEvent {
                    event_type: cur_type,
                    data: cur_data,
                    id: cur_id,
                    retry_ms: cur_retry,
                };
                count = count + 1;
                cur_type = "message";
                cur_data = "";
                has_data = false;
                cur_retry = null;
            }
        } else if (line[0] != ':') {
            let field = line;
            let val: []const u8 = "";
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                field = line[0..colon];
                val = line[(colon + 1)..];
                if (val.len > 0 && val[0] == ' ') { val = val[1..]; }
            }
            if (std.mem.eql(u8, field, "event")) {
                cur_type = val;
            } else if (std.mem.eql(u8, field, "data")) {
                cur_data = val;
                has_data = true;
            } else if (std.mem.eql(u8, field, "id")) {
                cur_id = val;
            } else if (std.mem.eql(u8, field, "retry")) {
                cur_retry = std.fmt.parseInt(u64, val, 10) catch null;
            }
        }
        if (nl >= raw.len) { break; }
        pos = nl + 1;
    }
    if (has_data && count < out_events.len) {
        out_events[count] = SseEvent {
            event_type: cur_type,
            data: cur_data,
            id: cur_id,
            retry_ms: cur_retry,
        };
        count = count + 1;
    }
    return count;
}

// RFC 9530 Content-Digest (SHA-256 & SHA-512)
pub fn computeContentDigestSha256(payload: []const u8, out_buf: []u8): []const u8 {
    let h = std.crypto.hash.sha2.Sha256.init(.{});
    h.update(payload);
    let digest: [32]u8 = std.mem.zeroes([32]u8);
    h.final(&digest);
    let b64_buf: [64]u8 = std.mem.zeroes([64]u8);
    const b64 = base64Encode(digest[0..], b64_buf[0..]);
    let w: usize = 0;
    w = appendSlice(out_buf, w, "sha-256=:");
    w = appendSlice(out_buf, w, b64);
    w = appendSlice(out_buf, w, ":");
    return out_buf[0..w];
}

pub fn verifyContentDigestSha256(payload: []const u8, header_val: []const u8): bool {
    let expected_buf: [128]u8 = std.mem.zeroes([128]u8);
    const expected = computeContentDigestSha256(payload, expected_buf[0..]);
    return std.mem.indexOf(u8, header_val, expected) != null;
}

// Bearer Token Extraction & Formatting
pub fn formatBearerAuth(token: []const u8, buf: []u8): []const u8 {
    let w: usize = 0;
    w = appendSlice(buf, w, "Bearer ");
    w = appendSlice(buf, w, token);
    return buf[0..w];
}

pub fn extractBearerToken(auth_header: []const u8): ([]const u8)? {
    const s = std.mem.trim(u8, auth_header, " \t");
    if (s.len <= 7) { return null; }
    if (!std.ascii.startsWithIgnoreCase(s, "Bearer ")) { return null; }
    const tok = std.mem.trim(u8, s[7..], " \t");
    if (tok.len == 0) { return null; }
    return tok;
}

// WebSocket Subprotocol Negotiation (RFC 6455 Sec-WebSocket-Protocol)
pub fn negotiateWebsocketProtocol(client_header: []const u8, supported: []const []const u8): ([]const u8)? {
    let pos: usize = 0;
    while (pos < client_header.len) {
        const comma = std.mem.indexOfScalarPos(u8, client_header, pos, ',') orelse client_header.len;
        const offered = std.mem.trim(u8, client_header[pos..comma], " \t");
        if (offered.len > 0) {
            let i: usize = 0;
            while (i < supported.len) {
                if (std.mem.eql(u8, offered, supported[i])) {
                    return supported[i];
                }
                i = i + 1;
            }
        }
        if (comma >= client_header.len) { break; }
        pos = comma + 1;
    }
    return null;
}

// Multipart Boundary Generator (deterministic / counter-based)
pub struct BoundaryGenerator {
    pub seq: u64;

    pub static fn init(seed: u64): BoundaryGenerator {
        return BoundaryGenerator { seq: seed };
    }

    pub fn next(*_, buf: []u8): []const u8 {
        _.seq = _.seq *% 6364136223846793005 +% 1442695040888963407;
        return std.fmt.bufPrint(buf, "----Soup3FormBoundary{x:0>16}", .{_.seq}) catch "----Soup3FormBoundary";
    }
}

// Content-Security-Policy (CSP) Directive Parser
pub struct CspPolicy {
    pub default_src: []const u8;
    pub script_src: []const u8;
    pub style_src: []const u8;
    pub img_src: []const u8;
    pub connect_src: []const u8;
    pub frame_ancestors: []const u8;
    pub upgrade_insecure_requests: bool;

    pub static fn parse(header: []const u8): CspPolicy {
        let p = CspPolicy {
            default_src: "",
            script_src: "",
            style_src: "",
            img_src: "",
            connect_src: "",
            frame_ancestors: "",
            upgrade_insecure_requests: false,
        };
        let pos: usize = 0;
        while (pos < header.len) {
            const semi = std.mem.indexOfScalarPos(u8, header, pos, ';') orelse header.len;
            const part = std.mem.trim(u8, header[pos..semi], " \t");
            if (part.len > 0) {
                if (sp := std.mem.indexOfScalar(u8, part, ' ')) {
                    const dir = part[0..sp];
                    const val = std.mem.trim(u8, part[(sp + 1)..], " \t");
                    if (std.ascii.eqlIgnoreCase(dir, "default-src")) { p.default_src = val; }
                    else if (std.ascii.eqlIgnoreCase(dir, "script-src")) { p.script_src = val; }
                    else if (std.ascii.eqlIgnoreCase(dir, "style-src")) { p.style_src = val; }
                    else if (std.ascii.eqlIgnoreCase(dir, "img-src")) { p.img_src = val; }
                    else if (std.ascii.eqlIgnoreCase(dir, "connect-src")) { p.connect_src = val; }
                    else if (std.ascii.eqlIgnoreCase(dir, "frame-ancestors")) { p.frame_ancestors = val; }
                } else if (std.ascii.eqlIgnoreCase(part, "upgrade-insecure-requests")) {
                    p.upgrade_insecure_requests = true;
                }
            }
            if (semi >= header.len) { break; }
            pos = semi + 1;
        }
        return p;
    }

    pub fn allowsInlineScripts(): bool {
        const src = if (_.script_src.len > 0) _.script_src else _.default_src;
        return std.mem.indexOf(u8, src, "'unsafe-inline'") != null;
    }
}

// Server-Timing Header Parser (W3C Server-Timing)
pub struct ServerTimingMetric {
    pub name: []const u8;
    pub dur_ms: f64;
    pub desc: []const u8;
}

pub fn parseServerTiming(header: []const u8, out_buf: []ServerTimingMetric): usize {
    let cnt: usize = 0;
    let pos: usize = 0;
    while (pos < header.len && cnt < out_buf.len) {
        const comma = std.mem.indexOfScalarPos(u8, header, pos, ',') orelse header.len;
        const item = std.mem.trim(u8, header[pos..comma], " \t");
        if (item.len > 0) {
            const first_semi = std.mem.indexOfScalar(u8, item, ';') orelse item.len;
            const mname = std.mem.trim(u8, item[0..first_semi], " \t");
            let dur: f64 = 0.0;
            let desc: []const u8 = "";
            if (first_semi < item.len) {
                let ppos = first_semi + 1;
                while (ppos < item.len) {
                    const ns = std.mem.indexOfScalarPos(u8, item, ppos, ';') orelse item.len;
                    const p = std.mem.trim(u8, item[ppos..ns], " \t");
                    if (eq := std.mem.indexOfScalar(u8, p, '=')) {
                        const k = std.mem.trim(u8, p[0..eq], " \t");
                        const v = std.mem.trim(u8, p[(eq + 1)..], " \t\"");
                        if (std.ascii.eqlIgnoreCase(k, "dur")) {
                            dur = std.fmt.parseFloat(f64, v) catch 0.0;
                        } else if (std.ascii.eqlIgnoreCase(k, "desc")) {
                            desc = v;
                        }
                    }
                    if (ns >= item.len) { break; }
                    ppos = ns + 1;
                }
            }
            out_buf[cnt] = ServerTimingMetric { name: mname, dur_ms: dur, desc: desc };
            cnt = cnt + 1;
        }
        if (comma >= header.len) { break; }
        pos = comma + 1;
    }
    return cnt;
}

// Retry-After Header Parser (delta-seconds)
pub fn parseRetryAfterSeconds(header_val: []const u8): (u64)? {
    const s = std.mem.trim(u8, header_val, " \t");
    return std.fmt.parseInt(u64, s, 10) catch null;
}
