// packages/soup3/src/session_server.cp — Session, ServerMessage, Server Router & In-Process Dispatch

const std = @import("std");
import {
    HTTPVersion,
    MessageHeadersType,
    Status,
    SoupErr,
    httpVersionStr,
    statusGetPhrase,
} from "./enums_flags.cp";
import { Uri, appendSlice } from "./uri_functions.cp";
import { MessageHeaders } from "./message_headers.cp";
import { MessageBody, ContentSniffer, ContentDecoder } from "./message_body.cp";
import { CookieJar } from "./cookie.cp";
import { AuthManager, AuthDomain } from "./auth.cp";
import { HSTSEnforcer, Cache, Logger } from "./hsts_cache_logger.cp";
import { SoupMessage } from "./message.cp";

pub enum SessionFeatureKind: u8 {
    CookieJar = 0,
    AuthManager = 1,
    HstsEnforcer = 2,
    ContentSniffer = 3,
    ContentDecoder = 4,
    Cache = 5,
    Logger = 6,
}

pub struct ServerMessage {
    pub method: []const u8;
    pub uri: Uri;
    pub http_version: HTTPVersion;
    pub status_code: u32;
    pub reason_phrase: []const u8;
    pub request_headers: MessageHeaders;
    pub response_headers: MessageHeaders;
    pub request_body: MessageBody;
    pub response_body: MessageBody;
    pub remote_host: []const u8;
    pub paused: bool;

    pub static fn init(allocator: std.mem.Allocator, method: []const u8, uri: Uri): ServerMessage {
        return ServerMessage {
            method: method,
            uri: uri,
            http_version: HTTPVersion.Http11,
            status_code: 200,
            reason_phrase: "OK",
            request_headers: MessageHeaders.init(MessageHeadersType.Request),
            response_headers: MessageHeaders.init(MessageHeadersType.Response),
            request_body: MessageBody.init(allocator),
            response_body: MessageBody.init(allocator),
            remote_host: "127.0.0.1",
            paused: false,
        };
    }

    pub fn deinit(*_) {
        _.request_body.deinit();
        _.response_body.deinit();
    }

    pub fn setStatus(*_, code: u32, reason: ([]const u8)?) {
        _.status_code = code;
        _.reason_phrase = reason orelse statusGetPhrase(code);
    }

    pub fn setResponse(*_, content_type: []const u8, body: []const u8): !void {
        if (content_type.len > 0) {
            try _.response_headers.setHeader("Content-Type", content_type);
        }
        _.response_body.truncate();
        try _.response_body.append(body);
        _.response_headers.setContentLength(@intCast(body.len));
    }

    pub fn setRedirect(*_, status_code: u32, redirect_uri: []const u8): !void {
        _.setStatus(status_code, null);
        try _.response_headers.setHeader("Location", redirect_uri);
    }

    pub fn isOptionsPing(): bool {
        return std.mem.eql(u8, _.method, "OPTIONS") && std.mem.eql(u8, _.uri.path, "*");
    }

    pub fn serializeHttp1Response(allocator: std.mem.Allocator): ![]u8 {
        let out = MessageBody.init(allocator);
        let sline: [128]u8 = std.mem.zeroes([128]u8);
        const line = std.fmt.bufPrint(
            sline[0..],
            "{s} {d} {s}\r\n",
            .{ httpVersionStr(_.http_version), _.status_code, _.reason_phrase },
        ) catch "HTTP/1.1 200 OK\r\n";
        try out.append(line);
        let hbuf: [4096]u8 = std.mem.zeroes([4096]u8);
        const hstr = _.response_headers.serialize(hbuf[0..]);
        try out.append(hstr);
        try out.append("\r\n");
        if (_.response_body.len > 0) {
            try out.append(_.response_body.flatten());
        }
        let res = try allocator.alloc(u8, out.len);
        @memcpy(res, out.flatten());
        out.deinit();
        return res;
    }
}

pub const MAX_SERVER_ROUTES: usize = 64;
pub const MAX_AUTH_DOMAINS: usize = 16;

pub struct StaticRoute {
    pub path_prefix: []const u8;
    pub status_code: u32;
    pub content_type: []const u8;
    pub body: []const u8;
    pub active: bool;
}

pub struct Server {
    pub server_header: []const u8;
    pub routes: [MAX_SERVER_ROUTES]StaticRoute;
    pub route_count: usize;
    pub auth_domains: [MAX_AUTH_DOMAINS]AuthDomain;
    pub auth_domain_count: usize;
    pub https_enabled: bool;
    pub raw_paths: bool;

    pub static fn init(): Server {
        let srv = Server {
            server_header: "libsoup3-cp/0.9.0",
            routes: undefined,
            route_count: 0,
            auth_domains: undefined,
            auth_domain_count: 0,
            https_enabled: false,
            raw_paths: false,
        };
        let i: usize = 0;
        while (i < MAX_SERVER_ROUTES) {
            srv.routes[i] = StaticRoute {
                path_prefix: "",
                status_code: 200,
                content_type: "text/plain",
                body: "",
                active: false,
            };
            i = i + 1;
        }
        i = 0;
        while (i < MAX_AUTH_DOMAINS) {
            srv.auth_domains[i] = AuthDomain.basic("", "", "");
            i = i + 1;
        }
        return srv;
    }

    pub fn setServerHeader(*_, hdr: []const u8) { _.server_header = hdr; }
    pub fn getServerHeader(): []const u8 { return _.server_header; }
    pub fn isHttps(): bool { return _.https_enabled; }
    pub fn setHttps(*_, enabled: bool) { _.https_enabled = enabled; }

    pub fn addStaticHandler(*_, path_prefix: []const u8, status_code: u32, content_type: []const u8, body: []const u8): !void {
        if (_.route_count >= MAX_SERVER_ROUTES) { return SoupErr.CapacityExceeded; }
        _.routes[_.route_count] = StaticRoute {
            path_prefix: path_prefix,
            status_code: status_code,
            content_type: content_type,
            body: body,
            active: true,
        };
        _.route_count = _.route_count + 1;
    }

    pub fn removeHandler(*_, path_prefix: []const u8) {
        let i: usize = 0;
        while (i < _.route_count) {
            if (_.routes[i].active && std.mem.eql(u8, _.routes[i].path_prefix, path_prefix)) {
                _.routes[i].active = false;
            }
            i = i + 1;
        }
    }

    pub fn addAuthDomain(*_, domain: AuthDomain): !void {
        if (_.auth_domain_count >= MAX_AUTH_DOMAINS) { return SoupErr.CapacityExceeded; }
        _.auth_domains[_.auth_domain_count] = domain;
        _.auth_domain_count = _.auth_domain_count + 1;
    }

    pub fn dispatch(*_, allocator: std.mem.Allocator, msg: *SoupMessage): !void {
        let smsg = ServerMessage.init(allocator, msg.method, msg.uri);
        defer smsg.deinit();
        smsg.request_headers = msg.request_headers;
        if (_.server_header.len > 0) {
            try smsg.response_headers.setHeader("Server", _.server_header);
        }

        // Check AuthDomains first
        let a: usize = 0;
        while (a < _.auth_domain_count) {
            if (_.auth_domains[a].covers(msg.uri.path)) {
                const auth_hdr = msg.request_headers.getOne("Authorization") orelse "";
                if (!_.auth_domains[a].checkBasicHeader(auth_hdr)) {
                    smsg.setStatus(401, "Unauthorized");
                    let cbuf: [256]u8 = std.mem.zeroes([256]u8);
                    const chal = _.auth_domains[a].challengeHeader(cbuf[0..]);
                    try smsg.response_headers.setHeader("WWW-Authenticate", chal);
                    try smsg.setResponse("text/plain", "Unauthorized");
                    const raw_resp = try smsg.serializeHttp1Response(allocator);
                    defer allocator.free(raw_resp);
                    try msg.parseHttp1Response(raw_resp);
                    return;
                }
            }
            a = a + 1;
        }

        // Longest-prefix route matching (matching libsoup3 SoupServer)
        let best_idx: (usize)? = null;
        let best_len: usize = 0;
        let i: usize = 0;
        while (i < _.route_count) {
            if (_.routes[i].active && std.mem.startsWith(u8, msg.uri.path, _.routes[i].path_prefix)) {
                if (best_idx == null || _.routes[i].path_prefix.len >= best_len) {
                    best_idx = i;
                    best_len = _.routes[i].path_prefix.len;
                }
            }
            i = i + 1;
        }

        if (ridx := best_idx) {
            smsg.setStatus(_.routes[ridx].status_code, null);
            try smsg.setResponse(_.routes[ridx].content_type, _.routes[ridx].body);
        } else {
            smsg.setStatus(404, "Not Found");
            try smsg.setResponse("text/plain", "Not Found");
        }

        const raw_resp = try smsg.serializeHttp1Response(allocator);
        defer allocator.free(raw_resp);
        try msg.parseHttp1Response(raw_resp);
    }
}

pub struct Session {
    pub user_agent: []const u8;
    pub accept_language: []const u8;
    pub timeout_secs: u32;
    pub idle_timeout_secs: u32;
    pub max_conns: u32;
    pub max_conns_per_host: u32;
    pub cookie_jar: CookieJar;
    pub auth_manager: AuthManager;
    pub hsts_enforcer: HSTSEnforcer;
    pub sniffer: ContentSniffer;
    pub decoder: ContentDecoder;
    pub cache: Cache;
    pub logger: Logger;
    pub features_mask: u32;
    pub aborted: bool;

    pub static fn init(): Session {
        return Session {
            user_agent: "libsoup3-cp/0.9.0",
            accept_language: "en-US,en;q=0.9",
            timeout_secs: 60,
            idle_timeout_secs: 60,
            max_conns: 10,
            max_conns_per_host: 2,
            cookie_jar: CookieJar.init(),
            auth_manager: AuthManager.init(),
            hsts_enforcer: HSTSEnforcer.init(),
            sniffer: ContentSniffer.init(),
            decoder: ContentDecoder.init(),
            cache: Cache.init(CacheType.SingleUser, 1024 * 1024),
            logger: Logger.init(LoggerLogLevel.None, -1),
            features_mask: 0x1F, // CookieJar + Auth + HSTS + Sniffer + Decoder enabled
            aborted: false,
        };
    }

    pub fn setUserAgent(*_, ua: []const u8) { _.user_agent = ua; }
    pub fn getUserAgent(): []const u8 { return _.user_agent; }
    pub fn setAcceptLanguage(*_, lang: []const u8) { _.accept_language = lang; }
    pub fn setTimeout(*_, secs: u32) { _.timeout_secs = secs; }
    pub fn getTimeout(): u32 { return _.timeout_secs; }
    pub fn setIdleTimeout(*_, secs: u32) { _.idle_timeout_secs = secs; }
    pub fn getMaxConns(): u32 { return _.max_conns; }
    pub fn getMaxConnsPerHost(): u32 { return _.max_conns_per_host; }
    pub fn abort(*_) { _.aborted = true; }

    pub fn addFeature(*_, kind: SessionFeatureKind) {
        const bit: u32 = @as(u32, 1) << @as(u5, @intCast(@intFromEnum(kind)));
        _.features_mask = _.features_mask | bit;
    }

    pub fn removeFeature(*_, kind: SessionFeatureKind) {
        const bit: u32 = @as(u32, 1) << @as(u5, @intCast(@intFromEnum(kind)));
        _.features_mask = _.features_mask & (~bit);
    }

    pub fn hasFeature(kind: SessionFeatureKind): bool {
        const bit: u32 = @as(u32, 1) << @as(u5, @intCast(@intFromEnum(kind)));
        return (_.features_mask & bit) != 0;
    }

    pub fn sendLocal(*_, allocator: std.mem.Allocator, server: *Server, msg: *SoupMessage, now_unix: i64): !void {
        // 1. HSTS upgrade
        if (_.hasFeature(SessionFeatureKind.HstsEnforcer)) {
            msg.uri = _.hsts_enforcer.upgradeUri(msg.uri, now_unix);
        }
        // 2. Standard request headers
        if (_.user_agent.len > 0 && !msg.request_headers.contains("User-Agent")) {
            try msg.request_headers.setHeader("User-Agent", _.user_agent);
        }
        if (_.hasFeature(SessionFeatureKind.ContentDecoder) && !msg.request_headers.contains("Accept-Encoding")) {
            try msg.request_headers.setHeader("Accept-Encoding", _.decoder.acceptEncodingHeader());
        }
        // 3. Attach cookies
        let cbuf: [1024]u8 = std.mem.zeroes([1024]u8);
        if (_.hasFeature(SessionFeatureKind.CookieJar)) {
            const cstr = _.cookie_jar.getCookies(msg.uri, true, cbuf[0..]);
            if (cstr.len > 0) {
                try msg.request_headers.setHeader("Cookie", cstr);
            }
        }
        // 4. Attach cached auth credentials
        let abuf: [512]u8 = std.mem.zeroes([512]u8);
        if (_.hasFeature(SessionFeatureKind.AuthManager) && !msg.request_headers.contains("Authorization")) {
            if (auth_opt := _.auth_manager.lookupAuth(msg.uri)) {
                let auth_mut = auth_opt;
                if (auth_mut.isAuthenticated()) {
                    const hdr = try auth_mut.getAuthorization(msg.method, msg.uri.path, abuf[0..]);
                    try msg.request_headers.setHeader("Authorization", hdr);
                }
            }
        }
        // 5. Log request
        _.logger.record('>', msg.method, msg.request_body.len);
        // 6. Dispatch to server
        try server.dispatch(allocator, msg);
        // 7. Process Set-Cookie on response
        if (_.hasFeature(SessionFeatureKind.CookieJar)) {
            if (sc := msg.response_headers.getOne("Set-Cookie")) {
                _.cookie_jar.setCookie(msg.uri, sc) catch {};
            }
        }
        // 8. Log response
        _.logger.record('<', msg.getReasonPhrase(), msg.response_body.len);
    }
}
