// Source: npm/aws4fetch@1.0.20 (https://github.com/mhart/aws4fetch, MIT) | Upstream LOC: 292 -> CP LOC: 349 (119.5%)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

const Sha256 = std.crypto.hash.sha2.Sha256;
const HmacSha256 = std.crypto.auth.hmac.sha2.HmacSha256;

pub struct Header { key: []const u8, value: []const u8 }
pub struct QueryParam { key: []const u8, value: []const u8 }
pub struct ServiceRegion { service: []const u8, region: []const u8 }
pub struct SignOptions {
    method: []const u8 = "", url: []const u8, headers: []const Header = &.{}, body: []const u8 = "",
    access_key_id: []const u8, secret_access_key: []const u8, session_token: ([]const u8)? = null,
    service: ([]const u8)? = null, region: ([]const u8)? = null, datetime: []const u8 = "20240101T000000Z",
    sign_query: bool = false, append_session_token: bool = false, all_headers: bool = false, single_encode: bool = false,
}
pub struct SignedRequest {
    alloc: std.mem.Allocator, method: []u8, url: []u8, headers: std.ArrayList(Header),
    authorization: ([]u8)?, signature: []u8,

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.method); }
        unsafe { _.alloc.free(_.url); }
        for (h in _.headers.items) { unsafe { _.alloc.free(h.key); } unsafe { _.alloc.free(h.value); } }
        _.headers.deinit(_.alloc);
        if (a := _.authorization) unsafe { _.alloc.free(a); }
        unsafe { _.alloc.free(_.signature); }
    }
    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h in _.headers.items) { if (std.ascii.eqlIgnoreCase(h.key, name)) return h.value; }
        return null;
    }
}

fn mapHostService(svc: []const u8): []const u8 {
    if (std.mem.eql(u8, svc, "appstream2")) return "appstream";
    if (std.mem.eql(u8, svc, "cloudhsmv2")) return "cloudhsm";
    if (std.mem.eql(u8, svc, "email")) return "ses";
    if (std.mem.eql(u8, svc, "marketplace")) return "aws-marketplace";
    if (std.mem.eql(u8, svc, "mobile")) return "AWSMobileHubService";
    if (std.mem.eql(u8, svc, "pinpoint")) return "mobiletargeting";
    if (std.mem.eql(u8, svc, "queue")) return "sqs";
    if (std.mem.eql(u8, svc, "git-codecommit")) return "codecommit";
    if (std.mem.eql(u8, svc, "mturk-requester-sandbox")) return "mturk-requester";
    if (std.mem.eql(u8, svc, "personalize-runtime")) return "personalize";
    return svc;
}

fn isUnsignableHeader(lower: []const u8): bool {
    return std.mem.eql(u8, lower, "authorization") || std.mem.eql(u8, lower, "content-type") ||
        std.mem.eql(u8, lower, "content-length") || std.mem.eql(u8, lower, "user-agent") ||
        std.mem.eql(u8, lower, "presigned-expires") || std.mem.eql(u8, lower, "expect") ||
        std.mem.eql(u8, lower, "x-amzn-trace-id") || std.mem.eql(u8, lower, "range") ||
        std.mem.eql(u8, lower, "connection");
}

pub fn hmacSha256(key: []const u8, msg: []const u8): [32]u8 {
    let out: [32]u8 = undefined;
    HmacSha256.create(&out, msg, key);
    return out;
}
pub fn sha256Hex(data: []const u8): [64]u8 {
    let digest: [32]u8 = undefined;
    Sha256.hash(data, &digest, .{});
    return buf2hex(&digest);
}
pub fn buf2hex(bytes: *const [32]u8): [64]u8 {
    const hex = "0123456789abcdef";
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        const b = bytes[i];
        out[i * 2] = hex[(b >> 4) & 0x0f];
        out[i * 2 + 1] = hex[b & 0x0f];
        i += 1;
    }
    return out;
}

fn isUnreserved(c: u8): bool { return std.ascii.isAlphanumeric(c) || c == '-' || c == '_' || c == '.' || c == '~'; }
pub fn encodeRfc3986(alloc: std.mem.Allocator, input: []const u8, keep_slash: bool): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out = OwnedBytes.init(alloc);
    for (c in input) {
        if (isUnreserved(c) || (keep_slash && c == '/')) { try out.appendByte(c); }
        else { try out.appendByte('%'); try out.appendByte(hex[(c >> 4) & 0x0f]); try out.appendByte(hex[c & 0x0f]); }
    }
    return out.toOwnedSlice();
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}
fn percentDecode(alloc: std.mem.Allocator, input: []const u8, plus_as_space: bool): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (plus_as_space && input[i] == '+') { try out.appendByte(' '); i += 1; }
        else if (input[i] == '%' && i + 2 < input.len) {
            if (hi := hexVal(input[i + 1])) {
                if (lo := hexVal(input[i + 2])) { try out.appendByte((hi << 4) | lo); i += 3; continue; }
            }
            try out.appendByte(input[i]);
            i += 1;
        } else { try out.appendByte(input[i]); i += 1; }
    }
    return out.toOwnedSlice();
}

fn endsWithDashDigit(s: []const u8): bool { return s.len >= 2 && s[s.len - 2] == '-' && std.ascii.isDigit(s[s.len - 1]); }
pub fn guessServiceRegion(hostname: []const u8, pathname: []const u8, amz_target: ([]const u8)?): ServiceRegion {
    if (std.mem.endsWith(u8, hostname, ".on.aws")) {
        if (idx := std.mem.indexOf(u8, hostname, ".lambda-url.")) {
            const rest = hostname[idx + 12 ..];
            if (dot := std.mem.indexOfScalar(u8, rest, '.')) return .{ .service = "lambda", .region = rest[0..dot] };
        }
        return .{ .service = "", .region = "" };
    }
    if (std.mem.endsWith(u8, hostname, ".r2.cloudflarestorage.com")) return .{ .service = "s3", .region = "auto" };
    if (std.mem.endsWith(u8, hostname, ".backblazeb2.com")) {
        if (idx := std.mem.indexOf(u8, hostname, "s3.")) {
            const rest = hostname[idx + 3 ..];
            if (dot := std.mem.indexOfScalar(u8, rest, '.')) return .{ .service = "s3", .region = rest[0..dot] };
        }
        return .{ .service = "", .region = "" };
    }
    const clean = if (std.mem.endsWith(u8, hostname, ".amazonaws.com.cn")) hostname[0 .. hostname.len - 17]
        else if (std.mem.endsWith(u8, hostname, ".amazonaws.com")) hostname[0 .. hostname.len - 14]
        else return .{ .service = "", .region = "" };
    let parts: [8][]const u8 = undefined;
    let n: usize = 0;
    let it = std.mem.splitScalar(u8, clean, '.');
    while (p := it.next()) {
        if (std.mem.eql(u8, p, "dualstack") || p.len == 0) continue;
        if (n < 8) { parts[n] = p; n += 1; }
    }
    let service: []const u8 = if (n >= 2) parts[n - 2] else if (n == 1) parts[0] else "";
    let region: []const u8 = if (n >= 2) parts[n - 1] else "";
    if (std.mem.eql(u8, region, "us-gov")) { region = "us-gov-west-1"; }
    else if (std.mem.eql(u8, region, "s3") || std.mem.eql(u8, region, "s3-accelerate")) { region = "us-east-1"; service = "s3"; }
    else if (std.mem.eql(u8, service, "iot")) {
        if (std.mem.startsWith(u8, hostname, "iot.")) { service = "execute-api"; }
        else if (std.mem.startsWith(u8, hostname, "data.jobs.iot.")) { service = "iot-jobs-data"; }
        else { service = if (std.mem.eql(u8, pathname, "/mqtt")) "iotdevicegateway" else "iotdata"; }
    } else if (std.mem.eql(u8, service, "autoscaling")) {
        if (tgt := amz_target) {
            if (std.mem.startsWith(u8, tgt, "AnyScaleFrontendService.")) { service = "application-autoscaling"; }
            else if (std.mem.startsWith(u8, tgt, "AnyScaleScalingPlannerFrontendService.")) { service = "autoscaling-plans"; }
        }
    } else if (region.len == 0 && std.mem.startsWith(u8, service, "s3-")) {
        let r = service[3..];
        if (std.mem.startsWith(u8, r, "fips-")) r = r[5..];
        if (std.mem.startsWith(u8, r, "external-1")) r = r[10..];
        region = r;
        service = "s3";
    } else if (std.mem.endsWith(u8, service, "-fips")) { service = service[0 .. service.len - 5]; }
    else if (region.len > 0 && endsWithDashDigit(service) && !endsWithDashDigit(region)) { const tmp = service; service = region; region = tmp; }
    return .{ .service = mapHostService(service), .region = region };
}

struct ParsedUrl { scheme: []const u8, host: []const u8, hostname: []const u8, pathname: []const u8, query: []const u8 }
fn parseUrl(raw: []const u8): ParsedUrl {
    let scheme: []const u8 = "https";
    let rest = raw;
    if (idx := std.mem.indexOf(u8, raw, "://")) { scheme = raw[0..idx]; rest = raw[idx + 3 ..]; }
    const q_idx = std.mem.indexOfScalar(u8, rest, '?');
    const query = if (qi := q_idx) rest[qi + 1 ..] else "";
    const before_q = if (qi := q_idx) rest[0..qi] else rest;
    const s_idx = std.mem.indexOfScalar(u8, before_q, '/');
    const host = if (si := s_idx) before_q[0..si] else before_q;
    const pathname = if (si := s_idx) before_q[si..] else "/";
    const hostname = if (colon := std.mem.indexOfScalar(u8, host, ':')) host[0..colon] else host;
    return .{ .scheme = scheme, .host = host, .hostname = hostname, .pathname = pathname, .query = query };
}

fn headerLess(_: void, a: Header, b: Header): bool { return std.mem.order(u8, a.key, b.key) == .lt; }
fn queryLess(_: void, a: QueryParam, b: QueryParam): bool {
    const ko = std.mem.order(u8, a.key, b.key);
    return if (ko != .eq) ko == .lt else std.mem.order(u8, a.value, b.value) == .lt;
}
fn collapseSpaces(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let in_sp = false;
    for (c in std.mem.trim(u8, s, " \t\r\n")) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { if (!in_sp) { try out.appendByte(' '); in_sp = true; } }
        else { try out.appendByte(c); in_sp = false; }
    }
    return out.toOwnedSlice();
}

pub struct AwsV4Signer {
    alloc: std.mem.Allocator, opts: SignOptions, cache: *std.StringHashMap([32]u8),
    pub static fn init(alloc: std.mem.Allocator, opts: SignOptions, cache: *std.StringHashMap([32]u8)): AwsV4Signer {
        return .{ .alloc = alloc, .opts = opts, .cache = cache };
    }
    pub fn sign(): !SignedRequest {
        const parsed = parseUrl(_.opts.url);
        const method_raw = if (_.opts.method.len > 0) _.opts.method else if (_.opts.body.len > 0) "POST" else "GET";
        const method = try std.ascii.allocUpperString(_.alloc, method_raw);
        errdefer { unsafe { _.alloc.free(method); } }
        let amz_target: ([]const u8)? = null;
        let content_sha: ([]const u8)? = null;
        for (h in _.opts.headers) {
            if (std.ascii.eqlIgnoreCase(h.key, "x-amz-target")) amz_target = h.value;
            if (std.ascii.eqlIgnoreCase(h.key, "x-amz-content-sha256")) content_sha = h.value;
        }
        const guessed = guessServiceRegion(parsed.hostname, parsed.pathname, amz_target);
        const service = _.opts.service ?? (if (guessed.service.len > 0) guessed.service else "");
        const region = _.opts.region ?? (if (guessed.region.len > 0) guessed.region else "us-east-1");
        const append_tok = _.opts.append_session_token || std.mem.eql(u8, service, "iotdevicegateway");

        let headers = ManagedVec<Header>.init(_.alloc);
        errdefer { for (h in headers.items) { unsafe { _.alloc.free(h.key); } unsafe { _.alloc.free(h.value); } } headers.deinit(); }
        for (h in _.opts.headers) {
            if (std.ascii.eqlIgnoreCase(h.key, "host")) continue;
            try headers.push(.{ .key = try std.ascii.allocLowerString(_.alloc, h.key), .value = try unsafe { _.alloc.dupe(u8, h.value) } });
        }
        if (std.mem.eql(u8, service, "s3") && !_.opts.sign_query && content_sha == null) {
            try headers.push(.{ .key = try unsafe { _.alloc.dupe(u8, "x-amz-content-sha256") }, .value = try unsafe { _.alloc.dupe(u8, "UNSIGNED-PAYLOAD") } });
            content_sha = "UNSIGNED-PAYLOAD";
        }
        if (!_.opts.sign_query) {
            try headers.push(.{ .key = try unsafe { _.alloc.dupe(u8, "x-amz-date") }, .value = try unsafe { _.alloc.dupe(u8, _.opts.datetime) } });
            if (tok := _.opts.session_token) { if (!append_tok) try headers.push(.{ .key = try unsafe { _.alloc.dupe(u8, "x-amz-security-token") }, .value = try unsafe { _.alloc.dupe(u8, tok) } }); }
        }
        let signable = ManagedVec<Header>.init(_.alloc);
        try signable.push(.{ .key = "host", .value = parsed.host });
        for (h in headers.items) { if (_.opts.all_headers || !isUnsignableHeader(h.key)) try signable.push(h); }
        std.mem.sort(Header, signable.items, {}, headerLess);

        let signed_hdrs = OwnedBytes.init(_.alloc);
        let canon_hdrs = OwnedBytes.init(_.alloc);
        let hi: usize = 0;
        for (h in signable.items) {
            if (hi > 0) try signed_hdrs.appendByte(';');
            hi += 1;
            try signed_hdrs.appendSlice(h.key);
            const val = try collapseSpaces(_.alloc, h.value);
            defer { unsafe { _.alloc.free(val); } }
            try canon_hdrs.appendSlice(h.key);
            try canon_hdrs.appendByte(':');
            try canon_hdrs.appendSlice(val);
            try canon_hdrs.appendByte('\n');
        }
        const date8 = _.opts.datetime[0..@min(8, _.opts.datetime.len)];
        const cred_scope = try std.fmt.allocPrint(_.alloc, "{s}/{s}/{s}/aws4_request", .{ date8, region, service });
        defer { unsafe { _.alloc.free(cred_scope); } }

        let qparams = ManagedVec<QueryParam>.init(_.alloc);
        defer { for (q in qparams.items) { unsafe { _.alloc.free(q.key); } unsafe { _.alloc.free(q.value); } } qparams.deinit(); }
        if (parsed.query.len > 0) {
            let qit = std.mem.splitScalar(u8, parsed.query, '&');
            while (seg := qit.next()) {
                if (seg.len == 0) continue;
                const eq = std.mem.indexOfScalar(u8, seg, '=');
                const dk = try percentDecode(_.alloc, if (e := eq) seg[0..e] else seg, true);
                defer { unsafe { _.alloc.free(dk); } }
                const dv = try percentDecode(_.alloc, if (e := eq) seg[e + 1 ..] else "", true);
                defer { unsafe { _.alloc.free(dv); } }
                try qparams.push(.{ .key = try encodeRfc3986(_.alloc, dk, false), .value = try encodeRfc3986(_.alloc, dv, false) });
            }
        }
        if (_.opts.sign_query) {
            const cred_full = try std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ _.opts.access_key_id, cred_scope });
            defer { unsafe { _.alloc.free(cred_full); } }
            try qparams.push(.{ .key = try unsafe { _.alloc.dupe(u8, "X-Amz-Algorithm") }, .value = try unsafe { _.alloc.dupe(u8, "AWS4-HMAC-SHA256") } });
            try qparams.push(.{ .key = try unsafe { _.alloc.dupe(u8, "X-Amz-Credential") }, .value = try encodeRfc3986(_.alloc, cred_full, false) });
            try qparams.push(.{ .key = try unsafe { _.alloc.dupe(u8, "X-Amz-Date") }, .value = try unsafe { _.alloc.dupe(u8, _.opts.datetime) } });
            if (std.mem.eql(u8, service, "s3")) try qparams.push(.{ .key = try unsafe { _.alloc.dupe(u8, "X-Amz-Expires") }, .value = try unsafe { _.alloc.dupe(u8, "86400") } });
            try qparams.push(.{ .key = try unsafe { _.alloc.dupe(u8, "X-Amz-SignedHeaders") }, .value = try encodeRfc3986(_.alloc, signed_hdrs.items, false) });
            if (tok := _.opts.session_token) { if (!append_tok) try qparams.push(.{ .key = try unsafe { _.alloc.dupe(u8, "X-Amz-Security-Token") }, .value = try encodeRfc3986(_.alloc, tok, false) }); }
        }
        std.mem.sort(QueryParam, qparams.items, {}, queryLess);
        let canon_qs = OwnedBytes.init(_.alloc);
        let qi: usize = 0;
        for (q in qparams.items) {
            if (qi > 0) try canon_qs.appendByte('&');
            qi += 1;
            try canon_qs.appendSlice(q.key);
            try canon_qs.appendByte('=');
            try canon_qs.appendSlice(q.value);
        }
        const decoded_path = if (std.mem.eql(u8, service, "s3")) try percentDecode(_.alloc, parsed.pathname, true) else try unsafe { _.alloc.dupe(u8, parsed.pathname) };
        defer { unsafe { _.alloc.free(decoded_path); } }
        const enc_path = if (_.opts.single_encode) try unsafe { _.alloc.dupe(u8, decoded_path) } else try encodeRfc3986(_.alloc, decoded_path, true);
        defer { unsafe { _.alloc.free(enc_path); } }
        const body_hash_buf = sha256Hex(_.opts.body);
        const body_hash: []const u8 = content_sha ?? (if (std.mem.eql(u8, service, "s3") && _.opts.sign_query) "UNSIGNED-PAYLOAD" else &body_hash_buf);
        const canonical_req = try std.fmt.allocPrint(_.alloc, "{s}\n{s}\n{s}\n{s}\n{s}\n{s}", .{ method, enc_path, canon_qs.items, canon_hdrs.items, signed_hdrs.items, body_hash });
        defer { unsafe { _.alloc.free(canonical_req); } }
        const canon_hash = sha256Hex(canonical_req);
        const string_to_sign = try std.fmt.allocPrint(_.alloc, "AWS4-HMAC-SHA256\n{s}\n{s}\n{s}", .{ _.opts.datetime, cred_scope, &canon_hash });
        defer { unsafe { _.alloc.free(string_to_sign); } }

        const cache_key = try std.fmt.allocPrint(_.alloc, "{s},{s},{s},{s}", .{ _.opts.secret_access_key, date8, region, service });
        defer { unsafe { _.alloc.free(cache_key); } }
        let k_creds: [32]u8 = undefined;
        if (cached := _.cache.get(cache_key)) { k_creds = cached; } else {
            const aws4_secret = try std.mem.concat(_.alloc, u8, &.{ "AWS4", _.opts.secret_access_key });
            defer { unsafe { _.alloc.free(aws4_secret); } }
            const k_date = hmacSha256(aws4_secret, date8);
            const k_region = hmacSha256(&k_date, region);
            const k_service = hmacSha256(&k_region, service);
            k_creds = hmacSha256(&k_service, "aws4_request");
            try _.cache.put(try unsafe { _.alloc.dupe(u8, cache_key) }, k_creds);
        }
        const sig_raw = hmacSha256(&k_creds, string_to_sign);
        const sig_hex = buf2hex(&sig_raw);
        const sig_owned = try unsafe { _.alloc.dupe(u8, &sig_hex) };
        errdefer { unsafe { _.alloc.free(sig_owned); } }

        let final_url: []u8 = undefined;
        let auth_hdr: ([]u8)? = null;
        if (_.opts.sign_query) {
            final_url = try std.fmt.allocPrint(_.alloc, "{s}://{s}{s}?{s}&X-Amz-Signature={s}", .{ parsed.scheme, parsed.host, parsed.pathname, canon_qs.items, sig_owned });
        } else {
            const ah = try std.fmt.allocPrint(_.alloc, "AWS4-HMAC-SHA256 Credential={s}/{s}, SignedHeaders={s}, Signature={s}", .{ _.opts.access_key_id, cred_scope, signed_hdrs.items, sig_owned });
            auth_hdr = ah;
            try headers.push(.{ .key = try unsafe { _.alloc.dupe(u8, "authorization") }, .value = try unsafe { _.alloc.dupe(u8, ah) } });
            final_url = try unsafe { _.alloc.dupe(u8, _.opts.url) };
        }
        return .{ .alloc = _.alloc, .method = method, .url = final_url, .headers = headers, .authorization = auth_hdr, .signature = sig_owned };
    }
}

pub struct AwsClient {
    alloc: std.mem.Allocator, access_key_id: []const u8, secret_access_key: []const u8,
    session_token: ([]const u8)?, service: ([]const u8)?, region: ([]const u8)?, cache: std.StringHashMap([32]u8),
    pub static fn init(alloc: std.mem.Allocator, access_key_id: []const u8, secret_access_key: []const u8, service: ([]const u8)?, region: ([]const u8)?): AwsClient {
        return .{ .alloc = alloc, .access_key_id = access_key_id, .secret_access_key = secret_access_key, .session_token = null, .service = service, .region = region, .cache = std.StringHashMap([32]u8).init(alloc) };
    }
    pub fn deinit(*_) {
        let it = _.cache.keyIterator();
        while (k := it.next()) unsafe { _.alloc.free(k.*); }
        _.cache.deinit();
    }
    pub fn sign(*_, url: []const u8, method: []const u8, headers: []const Header, body: []const u8, datetime: []const u8, sign_query: bool): !SignedRequest {
        const signer = AwsV4Signer.init(_.alloc, .{ .method = method, .url = url, .headers = headers, .body = body, .access_key_id = _.access_key_id, .secret_access_key = _.secret_access_key, .session_token = _.session_token, .service = _.service, .region = _.region, .datetime = datetime, .sign_query = sign_query }, &_.cache);
        return signer.sign();
    }
}
