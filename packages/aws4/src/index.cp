// Source: npm/aws4@1.13.2 (https://github.com/mhart/aws4, MIT) | Upstream LOC: 479 -> CP LOC: 566 (118.2%)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { sha256Raw, hmacSha256Raw } from "cap:crypto";
export { LruCache, LruNode } from "./lru.cp";
import { LruCache } from "./lru.cp";

pub const EMPTY_SHA256: []const u8 = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
const HEX_LOWER: []const u8 = "0123456789abcdef";
const HEX_UPPER: []const u8 = "0123456789ABCDEF";

pub struct Credentials {
    pub access_key_id: []const u8,
    pub secret_access_key: []const u8,
    pub session_token: ([]const u8)? = null,

    pub static fn fromEnv(): Credentials {
        return Credentials {
            access_key_id: getEnv("AWS_ACCESS_KEY_ID") ?? getEnv("AWS_ACCESS_KEY") ?? "",
            secret_access_key: getEnv("AWS_SECRET_ACCESS_KEY") ?? getEnv("AWS_SECRET_KEY") ?? "",
            session_token: getEnv("AWS_SESSION_TOKEN"),
        };
    }
}

pub struct Header { pub name: []const u8, pub value: []const u8 }
pub struct QueryPair { pub key: []const u8, pub value: []const u8 }
pub struct HostMatch { pub service: []const u8 = "", pub region: []const u8 = "" }

pub struct SignOptions {
    pub method: ([]const u8)? = null,
    pub host: ([]const u8)? = null,
    pub port: u16? = null,
    pub path: []const u8 = "/",
    pub body: []const u8 = "",
    pub service: ([]const u8)? = null,
    pub region: ([]const u8)? = null,
    pub datetime: ([]const u8)? = null,
    pub headers: []const Header = [],
    pub sign_query: bool = false,
    pub do_not_modify_headers: bool = false,
    pub do_not_encode_path: bool = false,
    pub expires: u32 = 86400,
    pub extra_headers_to_ignore: []const []const u8 = [],
    pub extra_headers_to_include: []const []const u8 = [],
}

pub struct SignedRequest {
    pub alloc: std.mem.Allocator,
    pub method: []u8,
    pub host: []u8,
    pub path: []u8,
    pub service: []u8,
    pub region: []u8,
    pub datetime: []u8,
    pub canonical_request: []u8,
    pub string_to_sign: []u8,
    pub signed_headers: []u8,
    pub signature: [64]u8,
    pub authorization: []u8,
    pub headers: std.ArrayList(Header),

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.method); } unsafe { _.alloc.free(_.host); } unsafe { _.alloc.free(_.path); }
        unsafe { _.alloc.free(_.service); } unsafe { _.alloc.free(_.region); } unsafe { _.alloc.free(_.datetime); }
        unsafe { _.alloc.free(_.canonical_request); } unsafe { _.alloc.free(_.string_to_sign); }
        unsafe { _.alloc.free(_.signed_headers); } unsafe { _.alloc.free(_.authorization); }
        for (h of _.headers.items) { unsafe { _.alloc.free(h.name); } unsafe { _.alloc.free(h.value); } }
        _.headers.deinit(_.alloc);
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) { if (std.ascii.eqlIgnoreCase(h.name, name)) return h.value; }
        return null;
    }

    pub fn signatureSlice(): []const u8 { return _.signature[0..64]; }
}

fn getEnv(key: [*:0]const u8): ([]const u8)? {
    const raw = std.c.getenv(key) orelse return null;
    const s = std.mem.span(raw);
    return if (s.len > 0) s else null;
}

fn toHexLower(digest: [32]u8): [64]u8 {
    let out: [64]u8 = undefined;
    for (i of 0..32) {
        out[i * 2] = HEX_LOWER[digest[i] >> 4];
        out[i * 2 + 1] = HEX_LOWER[digest[i] & 0x0f];
    }
    return out;
}

pub fn sha256Hex(data: []const u8): [64]u8 {
    let raw: [32]u8 = undefined;
    sha256Raw(&raw, data);
    return toHexLower(raw);
}

pub fn hmacSha256Hex(key: []const u8, data: []const u8): [64]u8 {
    let raw: [32]u8 = undefined;
    hmacSha256Raw(&raw, key, data);
    return toHexLower(raw);
}

fn isUnreserved(c: u8): bool {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
        c == '-' || c == '_' || c == '.' || c == '~';
}

pub fn encodeRfc3986(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (c of input) {
        if (isUnreserved(c)) {
            try out.appendByte(c);
        } else {
            const enc: [3]u8 = ['%', HEX_UPPER[c >> 4], HEX_UPPER[c & 0x0f]];
            try out.appendSlice(&enc);
        }
    }
    return try out.toOwnedSlice();
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn percentDecode(alloc: std.mem.Allocator, input: []const u8, plus_to_space: bool): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            if (hi := hexVal(input[i + 1])) {
                if (lo := hexVal(input[i + 2])) {
                    try out.appendByte((hi << 4) | lo);
                    i += 3;
                    continue;
                }
            }
        } else if (plus_to_space && input[i] == '+') {
            try out.appendByte(' ');
            i += 1;
            continue;
        }
        try out.appendByte(input[i]);
        i += 1;
    }
    return try out.toOwnedSlice();
}

pub fn matchHost(host_in: []const u8): HostMatch {
    const colon = std.mem.indexOfScalar(u8, host_in, ':');
    const host = if (c := colon) host_in[0..c] else host_in;
    let stripped = host;
    if (std.mem.endsWith(u8, stripped, ".amazonaws.com.cn")) {
        stripped = stripped[0 .. stripped.len - 17];
    } else if (std.mem.endsWith(u8, stripped, ".amazonaws.com")) {
        stripped = stripped[0 .. stripped.len - 14];
    } else {
        return HostMatch {};
    }
    let p0: []const u8 = "";
    let p1: []const u8 = "";
    if (last_dot := std.mem.lastIndexOfScalar(u8, stripped, '.')) {
        p1 = stripped[last_dot + 1 ..];
        const before = stripped[0..last_dot];
        p0 = if (prev_dot := std.mem.lastIndexOfScalar(u8, before, '.')) before[prev_dot + 1 ..] else before;
    } else {
        p0 = stripped;
    }
    if (std.mem.eql(u8, p1, "es") || std.mem.eql(u8, p1, "aoss")) {
        const tmp = p0; p0 = p1; p1 = tmp;
    }
    if (std.mem.eql(u8, p1, "s3")) {
        p0 = "s3"; p1 = "us-east-1";
    } else if (std.mem.startsWith(u8, p0, "s3-")) {
        p1 = p0[3..]; p0 = "s3";
    } else if (std.mem.startsWith(u8, p1, "s3-")) {
        p1 = p1[3..]; p0 = "s3";
    }
    return HostMatch { service: p0, region: p1 };
}

pub fn isSingleRegion(service: []const u8, region: []const u8): bool {
    if ((std.mem.eql(u8, service, "s3") || std.mem.eql(u8, service, "sdb")) && std.mem.eql(u8, region, "us-east-1")) return true;
    const singles: [6][]const u8 = ["cloudfront", "ls", "route53", "iam", "importexport", "sts"];
    for (s of singles) { if (std.mem.eql(u8, service, s)) return true; }
    return false;
}

pub fn createHost(alloc: std.mem.Allocator, service: []const u8, region: []const u8): ![]u8 {
    const sub = if (std.mem.eql(u8, service, "ses")) "email" else service;
    if (isSingleRegion(service, region)) return try std.fmt.allocPrint(alloc, "{s}.amazonaws.com", .{sub});
    return try std.fmt.allocPrint(alloc, "{s}.{s}.amazonaws.com", .{ sub, region });
}

fn isIgnoredHeader(name_lower: []const u8, extra_ignore: []const []const u8, extra_include: []const []const u8): bool {
    for (inc of extra_include) { if (std.ascii.eqlIgnoreCase(name_lower, inc)) return false; }
    for (ign of extra_ignore) { if (std.ascii.eqlIgnoreCase(name_lower, ign)) return true; }
    const defaults: [7][]const u8 = ["authorization", "connection", "x-amzn-trace-id", "user-agent", "expect", "presigned-expires", "range"];
    for (d of defaults) { if (std.mem.eql(u8, name_lower, d)) return true; }
    return false;
}

pub fn deriveSigningKey(
    alloc: std.mem.Allocator,
    secret_access_key: []const u8,
    date_stamp: []const u8,
    region: []const u8,
    service: []const u8,
    cache: (*LruCache)?,
): ![32]u8 {
    if (c := cache) {
        const cache_key = try std.fmt.allocPrint(alloc, "{s},{s},{s},{s}", .{ secret_access_key, date_stamp, region, service });
        defer { unsafe { alloc.free(cache_key); } }
        if (hit := c.get(cache_key)) return hit;
        const derived = try deriveSigningKeyUncached(alloc, secret_access_key, date_stamp, region, service);
        * = try c.set(cache_key, derived);
        return derived;
    }
    return try deriveSigningKeyUncached(alloc, secret_access_key, date_stamp, region, service);
}

fn deriveSigningKeyUncached(alloc: std.mem.Allocator, secret: []const u8, date_stamp: []const u8, region: []const u8, service: []const u8): ![32]u8 {
    let pref = try unsafe { alloc.alloc(u8, 4 + secret.len) };
    defer { unsafe { alloc.free(pref); } }
    @memcpy(pref[0..4], "AWS4");
    @memcpy(pref[4..], secret);
    let k_date: [32]u8 = undefined;
    let k_region: [32]u8 = undefined;
    let k_service: [32]u8 = undefined;
    let k_signing: [32]u8 = undefined;
    hmacSha256Raw(&k_date, pref, date_stamp);
    hmacSha256Raw(&k_region, k_date[0..32], region);
    hmacSha256Raw(&k_service, k_region[0..32], service);
    hmacSha256Raw(&k_signing, k_service[0..32], "aws4_request");
    return k_signing;
}

fn collapseWhitespace(alloc: std.mem.Allocator, val: []const u8): ![]u8 {
    const trimmed = std.mem.trim(u8, val, " \t\r\n");
    let out = OwnedBytes.init(alloc);
    let in_ws = false;
    for (c of trimmed) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (!in_ws) { try out.appendByte(' '); in_ws = true; }
        } else {
            try out.appendByte(c);
            in_ws = false;
        }
    }
    return try out.toOwnedSlice();
}

fn headerLessThan(_ctx: void, a: Header, b: Header): bool { return std.mem.order(u8, a.name, b.name) == std.math.Order.lt; }
fn queryPairLessThan(_ctx: void, a: QueryPair, b: QueryPair): bool {
    const ko = std.mem.order(u8, a.key, b.key);
    return if (ko != std.math.Order.eq) ko == std.math.Order.lt else std.mem.order(u8, a.value, b.value) == std.math.Order.lt;
}
fn findHeader(list: []const Header, name: []const u8): ([]const u8)? {
    for (h of list) { if (std.ascii.eqlIgnoreCase(h.name, name)) return h.value; }
    return null;
}
fn appendOwnedHeader(alloc: std.mem.Allocator, list: *std.ArrayList(Header), name: []const u8, value: []const u8): !void {
    const n = try unsafe { alloc.dupe(u8, name) };
    errdefer { unsafe { alloc.free(n); } }
    const v = try unsafe { alloc.dupe(u8, value) };
    errdefer { unsafe { alloc.free(v); } }
    try list.append(alloc, Header { name: n, value: v });
}

fn canonicalizePath(alloc: std.mem.Allocator, raw_path: []const u8, is_s3: bool, do_not_encode: bool): ![]u8 {
    if (raw_path.len == 0 || std.mem.eql(u8, raw_path, "/")) return try unsafe { alloc.dupe(u8, "/") };
    const normalize = !is_s3;
    const decode = is_s3 || do_not_encode;
    let segs = ManagedVec<[]u8>.init(alloc);
    defer { for (s of segs.items) unsafe { alloc.free(s); } segs.deinit(); }
    let it = std.mem.splitScalar(u8, raw_path, '/');
    let first = true;
    while (piece := it.next()) {
        if (first) { first = false; if (piece.len == 0) continue; }
        if (normalize && (piece.len == 0 || std.mem.eql(u8, piece, "."))) continue;
        if (normalize && std.mem.eql(u8, piece, "..")) {
            if (segs.items.len > 0) unsafe { alloc.free(segs.pop().?); }
            continue;
        }
        if (decode) {
            const decoded = try percentDecode(alloc, piece, true);
            defer { unsafe { alloc.free(decoded); } }
            try segs.push(try encodeRfc3986(alloc, decoded));
        } else {
            try segs.push(try encodeRfc3986(alloc, piece));
        }
    }
    let out = OwnedBytes.init(alloc);
    if (segs.items.len == 0) {
        try out.appendByte('/');
    } else {
        for (s of segs.items) { try out.appendByte('/'); try out.appendSlice(s); }
        if (raw_path[raw_path.len - 1] == '/' && out.items[out.items.len - 1] != '/') try out.appendByte('/');
    }
    return try out.toOwnedSlice();
}

pub fn sign(alloc: std.mem.Allocator, opts: SignOptions, creds: Credentials): !SignedRequest {
    return try signWithCache(alloc, opts, creds, null);
}

pub fn signWithCache(alloc: std.mem.Allocator, opts: SignOptions, creds: Credentials, cache: (*LruCache)?): !SignedRequest {
    const init_host = opts.host ?? findHeader(opts.headers, "host") ?? "";
    const hm = matchHost(init_host);
    let svc_raw = opts.service ?? hm.service;
    if (std.mem.eql(u8, svc_raw, "email")) svc_raw = "ses";
    const reg_raw = opts.region ?? (if (hm.region.len > 0) hm.region else "us-east-1");
    const method_raw = opts.method ?? (if (opts.body.len > 0) "POST" else "GET");
    const is_s3 = std.mem.eql(u8, svc_raw, "s3");

    const host_str = if (init_host.len > 0) blk: {
        if (p := opts.port) break :blk try std.fmt.allocPrint(alloc, "{s}:{d}", .{ init_host, p });
        break :blk try unsafe { alloc.dupe(u8, init_host) };
    } else try createHost(alloc, svc_raw, reg_raw);
    errdefer { unsafe { alloc.free(host_str); } }

    let headers = std.ArrayList(Header).empty;
    errdefer { for (h of headers.items) { unsafe { alloc.free(h.name); } unsafe { alloc.free(h.value); } } headers.deinit(alloc); }
    for (h of opts.headers) {
        if (!opts.sign_query && std.ascii.eqlIgnoreCase(h.name, "authorization")) continue;
        try appendOwnedHeader(alloc, &headers, h.name, h.value);
    }
    if (findHeader(headers.items, "host") == null) try appendOwnedHeader(alloc, &headers, "Host", host_str);

    const dt_raw = opts.datetime ?? findHeader(headers.items, "x-amz-date") ?? "19700101T000000Z";
    const date_stamp = if (dt_raw.len >= 8) dt_raw[0..8] else "19700101";
    const cred_scope = try std.fmt.allocPrint(alloc, "{s}/{s}/{s}/aws4_request", .{ date_stamp, reg_raw, svc_raw });
    defer { unsafe { alloc.free(cred_scope); } }

    if (!opts.sign_query && !opts.do_not_modify_headers) {
        if (opts.body.len > 0 && findHeader(headers.items, "content-type") == null)
            try appendOwnedHeader(alloc, &headers, "Content-Type", "application/x-www-form-urlencoded; charset=utf-8");
        if (opts.body.len > 0 && findHeader(headers.items, "content-length") == null) {
            const cl = try std.fmt.allocPrint(alloc, "{d}", .{opts.body.len});
            defer { unsafe { alloc.free(cl); } }
            try appendOwnedHeader(alloc, &headers, "Content-Length", cl);
        }
        if (tok := creds.session_token) {
            if (findHeader(headers.items, "x-amz-security-token") == null) try appendOwnedHeader(alloc, &headers, "X-Amz-Security-Token", tok);
        }
        if (is_s3 && findHeader(headers.items, "x-amz-content-sha256") == null) {
            const bh = sha256Hex(opts.body);
            try appendOwnedHeader(alloc, &headers, "X-Amz-Content-Sha256", bh[0..64]);
        }
        if (findHeader(headers.items, "x-amz-date") == null) try appendOwnedHeader(alloc, &headers, "X-Amz-Date", dt_raw);
    }

    let filtered = ManagedVec<Header>.init(alloc);
    defer { for (h of filtered.items) { unsafe { alloc.free(h.name); } unsafe { alloc.free(h.value); } } filtered.deinit(); }
    for (h of headers.items) {
        let lower = try unsafe { alloc.alloc(u8, h.name.len) };
        for (i of 0..h.name.len) lower[i] = std.ascii.toLower(h.name[i]);
        if (isIgnoredHeader(lower, opts.extra_headers_to_ignore, opts.extra_headers_to_include)) { unsafe { alloc.free(lower); } continue; }
        try filtered.push(Header { name: lower, value: try collapseWhitespace(alloc, h.value) });
    }
    std.mem.sort(Header, filtered.items, {}, headerLessThan);

    let sh_buf = OwnedBytes.init(alloc);
    let ch_buf = OwnedBytes.init(alloc);
    for (i of 0..filtered.items.len) {
        if (i > 0) try sh_buf.appendByte(';');
        try sh_buf.appendSlice(filtered.items[i].name);
        try ch_buf.appendSlice(filtered.items[i].name);
        try ch_buf.appendByte(':');
        try ch_buf.appendSlice(filtered.items[i].value);
        try ch_buf.appendByte('\n');
    }
    const signed_headers = try sh_buf.toOwnedSlice();
    errdefer { unsafe { alloc.free(signed_headers); } }

    const q_ix = std.mem.indexOfScalar(u8, opts.path, '?');
    const raw_path = if (ix := q_ix) opts.path[0..ix] else opts.path;
    const raw_query = if (ix := q_ix) opts.path[ix + 1 ..] else "";
    const canon_path = try canonicalizePath(alloc, raw_path, is_s3, opts.do_not_encode_path);
    defer { unsafe { alloc.free(canon_path); } }

    let qpairs = ManagedVec<QueryPair>.init(alloc);
    defer { for (qp of qpairs.items) { unsafe { alloc.free(qp.key); } unsafe { alloc.free(qp.value); } } qpairs.deinit(); }
    if (raw_query.len > 0) {
        let qit = std.mem.splitScalar(u8, raw_query, '&');
        while (part := qit.next()) {
            if (part.len == 0) continue;
            const eq = std.mem.indexOfScalar(u8, part, '=');
            const k_raw = if (e := eq) part[0..e] else part;
            const v_raw = if (e := eq) part[e + 1 ..] else "";
            if (k_raw.len == 0) continue;
            const k_dec = try percentDecode(alloc, k_raw, true);
            defer { unsafe { alloc.free(k_dec); } }
            const v_dec = try percentDecode(alloc, v_raw, true);
            defer { unsafe { alloc.free(v_dec); } }
            try qpairs.push(QueryPair { key: try encodeRfc3986(alloc, k_dec), value: try encodeRfc3986(alloc, v_dec) });
        }
    }
    if (opts.sign_query) {
        const cred_val = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ creds.access_key_id, cred_scope });
        defer { unsafe { alloc.free(cred_val); } }
        try qpairs.push(QueryPair { key: try unsafe { alloc.dupe(u8, "X-Amz-Algorithm") }, value: try unsafe { alloc.dupe(u8, "AWS4-HMAC-SHA256") } });
        try qpairs.push(QueryPair { key: try unsafe { alloc.dupe(u8, "X-Amz-Credential") }, value: try encodeRfc3986(alloc, cred_val) });
        try qpairs.push(QueryPair { key: try unsafe { alloc.dupe(u8, "X-Amz-Date") }, value: try encodeRfc3986(alloc, dt_raw) });
        if (is_s3) {
            const exp_s = try std.fmt.allocPrint(alloc, "{d}", .{opts.expires});
            try qpairs.push(QueryPair { key: try unsafe { alloc.dupe(u8, "X-Amz-Expires") }, value: exp_s });
        }
        try qpairs.push(QueryPair { key: try unsafe { alloc.dupe(u8, "X-Amz-SignedHeaders") }, value: try encodeRfc3986(alloc, signed_headers) });
        if (tok := creds.session_token) try qpairs.push(QueryPair { key: try unsafe { alloc.dupe(u8, "X-Amz-Security-Token") }, value: try encodeRfc3986(alloc, tok) });
    }
    std.mem.sort(QueryPair, qpairs.items, {}, queryPairLessThan);

    let cq_buf = OwnedBytes.init(alloc);
    for (i of 0..qpairs.items.len) {
        if (i > 0) try cq_buf.appendByte('&');
        try cq_buf.appendSlice(qpairs.items[i].key);
        try cq_buf.appendByte('=');
        try cq_buf.appendSlice(qpairs.items[i].value);
    }

    let body_hash_buf: [64]u8 = undefined;
    let body_hash: []const u8 = "UNSIGNED-PAYLOAD";
    if (!(is_s3 && opts.sign_query)) {
        if (hdr_hash := findHeader(headers.items, "x-amz-content-sha256")) {
            body_hash = hdr_hash;
        } else {
            body_hash_buf = sha256Hex(opts.body);
            body_hash = body_hash_buf[0..64];
        }
    }

    const canonical_request = try std.fmt.allocPrint(alloc, "{s}\n{s}\n{s}\n{s}\n{s}\n{s}", .{
        method_raw, canon_path, cq_buf.items, ch_buf.items, signed_headers, body_hash,
    });
    errdefer { unsafe { alloc.free(canonical_request); } }
    const canon_hash = sha256Hex(canonical_request);
    const string_to_sign = try std.fmt.allocPrint(alloc, "AWS4-HMAC-SHA256\n{s}\n{s}\n{s}", .{ dt_raw, cred_scope, canon_hash[0..64] });
    errdefer { unsafe { alloc.free(string_to_sign); } }

    const k_signing = try deriveSigningKey(alloc, creds.secret_access_key, date_stamp, reg_raw, svc_raw, cache);
    const signature = hmacSha256Hex(k_signing[0..32], string_to_sign);
    const authorization = try std.fmt.allocPrint(alloc, "AWS4-HMAC-SHA256 Credential={s}/{s}, SignedHeaders={s}, Signature={s}", .{
        creds.access_key_id, cred_scope, signed_headers, signature[0..64],
    });
    errdefer { unsafe { alloc.free(authorization); } }

    const final_path = if (opts.sign_query)
        try std.fmt.allocPrint(alloc, "{s}?{s}&X-Amz-Signature={s}", .{ raw_path, cq_buf.items, signature[0..64] })
    else blk: {
        try appendOwnedHeader(alloc, &headers, "Authorization", authorization);
        break :blk try unsafe { alloc.dupe(u8, opts.path) };
    };
    errdefer { unsafe { alloc.free(final_path); } }

    return SignedRequest {
        alloc: alloc, method: try unsafe { alloc.dupe(u8, method_raw) }, host: host_str, path: final_path,
        service: try unsafe { alloc.dupe(u8, svc_raw) }, region: try unsafe { alloc.dupe(u8, reg_raw) },
        datetime: try unsafe { alloc.dupe(u8, dt_raw) }, canonical_request: canonical_request,
        string_to_sign: string_to_sign, signed_headers: signed_headers,
        signature: signature, authorization: authorization, headers: headers,
    };
}
