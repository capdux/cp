// packages/soup3/src/message.cp — HTTP SoupMessage, HTTP/1.1 Wire Codec & MessageBuilder (auto/message.rs)

const std = @import("std");
import {
    HTTPVersion,
    MessageFlags,
    MessageHeadersType,
    MessagePriority,
    Status,
    SoupErr,
    httpVersionStr,
    statusFromCode,
    statusGetPhrase,
    FORM_MIME_TYPE_URLENCODED,
} from "./enums_flags.cp";
import { Uri, FormData, appendSlice, headersParseStatusLine } from "./uri_functions.cp";
import { MessageHeaders } from "./message_headers.cp";
import { MessageBody, MessageMetrics, Multipart } from "./message_body.cp";

pub struct SoupMessage {
    pub method: []const u8;
    pub uri: Uri;
    pub http_version: HTTPVersion;
    pub status_code: u32;
    pub reason_phrase: []const u8;
    pub flags: MessageFlags;
    pub priority: MessagePriority;
    pub request_headers: MessageHeaders;
    pub response_headers: MessageHeaders;
    pub request_body: MessageBody;
    pub response_body: MessageBody;
    pub metrics: MessageMetrics;
    pub first_party: (Uri)?;
    pub site_for_cookies: (Uri)?;
    pub is_top_level_navigation: bool;
    pub tls_ciphersuite: []const u8;

    pub static fn init(allocator: std.mem.Allocator, method: []const u8, uri_str: []const u8): !SoupMessage {
        const parsed_uri = try Uri.parse(uri_str);
        return SoupMessage.initFromUri(allocator, method, parsed_uri);
    }

    pub static fn initFromUri(allocator: std.mem.Allocator, method: []const u8, uri: Uri): SoupMessage {
        let msg = SoupMessage {
            method: method,
            uri: uri,
            http_version: HTTPVersion.Http11,
            status_code: 0,
            reason_phrase: "",
            flags: MessageFlags.empty(),
            priority: MessagePriority.Normal,
            request_headers: MessageHeaders.init(MessageHeadersType.Request),
            response_headers: MessageHeaders.init(MessageHeadersType.Response),
            request_body: MessageBody.init(allocator),
            response_body: MessageBody.init(allocator),
            metrics: MessageMetrics.init(),
            first_party: null,
            site_for_cookies: null,
            is_top_level_navigation: false,
            tls_ciphersuite: "",
        };
        if (uri.host.len > 0) {
            msg.request_headers.setHeader("Host", uri.host) catch {};
        }
        return msg;
    }

    pub static fn initFromEncodedForm(
        allocator: std.mem.Allocator,
        method: []const u8,
        uri_str: []const u8,
        form: FormData,
    ): !SoupMessage {
        let msg = try SoupMessage.init(allocator, method, uri_str);
        const encoded = try form.encode(allocator);
        defer { unsafe { allocator.free(encoded); } }
        try msg.request_headers.setHeader("Content-Type", FORM_MIME_TYPE_URLENCODED);
        try msg.request_body.append(encoded);
        msg.request_headers.setContentLength(@intCast(encoded.len));
        return msg;
    }

    pub static fn initFromMultipart(
        allocator: std.mem.Allocator,
        uri_str: []const u8,
        mp: Multipart,
        ct_buf: []u8,
    ): !SoupMessage {
        let msg = try SoupMessage.init(allocator, "POST", uri_str);
        const payload = try mp.serialize(allocator);
        defer { unsafe { allocator.free(payload); } }
        const ct = std.fmt.bufPrint(ct_buf, "{s}; boundary={s}", .{ mp.mime_type, mp.boundary }) catch "multipart/form-data";
        try msg.request_headers.setHeader("Content-Type", ct);
        try msg.request_body.append(payload);
        msg.request_headers.setContentLength(@intCast(payload.len));
        return msg;
    }

    pub static fn initOptionsPing(allocator: std.mem.Allocator, base_uri: Uri): SoupMessage {
        let msg = SoupMessage.initFromUri(allocator, "OPTIONS", base_uri.withPath("*"));
        return msg;
    }

    pub fn deinit(*_) {
        _.request_body.deinit();
        _.response_body.deinit();
    }

    pub fn getMethod(): []const u8 { return _.method; }
    pub fn setMethod(*_, m: []const u8) { _.method = m; }
    pub fn getUri(): Uri { return _.uri; }
    pub fn setUri(*_, u: Uri) { _.uri = u; }
    pub fn getStatus(): Status { return statusFromCode(_.status_code); }
    pub fn getStatusCode(): u32 { return _.status_code; }
    pub fn getReasonPhrase(): []const u8 {
        if (_.reason_phrase.len > 0) { return _.reason_phrase; }
        return statusGetPhrase(_.status_code);
    }

    pub fn setStatus(*_, code: u32, reason: ([]const u8)?) {
        _.status_code = code;
        _.reason_phrase = reason orelse statusGetPhrase(code);
    }

    pub fn getHttpVersion(): HTTPVersion { return _.http_version; }
    pub fn setHttpVersion(*_, v: HTTPVersion) { _.http_version = v; }
    pub fn getPriority(): MessagePriority { return _.priority; }
    pub fn setPriority(*_, p: MessagePriority) { _.priority = p; }
    pub fn getFlags(): MessageFlags { return _.flags; }
    pub fn setFlags(*_, f: MessageFlags) { _.flags = f; }
    pub fn addFlags(*_, flag_bits: u32) { _.flags = _.flags.withFlag(flag_bits); }
    pub fn removeFlags(*_, flag_bits: u32) { _.flags = _.flags.withoutFlag(flag_bits); }
    pub fn queryFlags(flag_bits: u32): bool { return _.flags.contains(flag_bits); }

    pub fn setFirstParty(*_, u: Uri) { _.first_party = u; }
    pub fn setSiteForCookies(*_, u: Uri) { _.site_for_cookies = u; }
    pub fn setIsTopLevelNavigation(*_, top: bool) { _.is_top_level_navigation = top; }

    pub fn setRequestBodyBytes(*_, content_type: []const u8, data: []const u8): !void {
        _.request_body.truncate();
        try _.request_body.append(data);
        if (content_type.len > 0) {
            try _.request_headers.setHeader("Content-Type", content_type);
        }
        _.request_headers.setContentLength(@intCast(data.len));
    }

    pub fn isKeepalive(): bool {
        if (_.http_version == HTTPVersion.Http10) {
            return _.request_headers.headerContainsToken("Connection", "keep-alive");
        }
        return !_.request_headers.headerContainsToken("Connection", "close")
            && !_.response_headers.headerContainsToken("Connection", "close");
    }

    pub fn serializeHttp1Request(allocator: std.mem.Allocator): ![]u8 {
        let out = MessageBody.init(allocator);
        let tbuf: [512]u8 = std.mem.zeroes([512]u8);
        const target = _.uri.requestTarget(tbuf[0..]);
        try out.append(_.method);
        try out.append(" ");
        try out.append(target);
        try out.append(" ");
        try out.append(httpVersionStr(_.http_version));
        try out.append("\r\n");
        let hbuf: [4096]u8 = std.mem.zeroes([4096]u8);
        const hstr = _.request_headers.serialize(hbuf[0..]);
        try out.append(hstr);
        try out.append("\r\n");
        if (_.request_body.len > 0) {
            try out.append(_.request_body.flatten());
        }
        let res = try unsafe { allocator.alloc(u8, out.len) };
        @memcpy(res, out.flatten());
        out.deinit();
        return res;
    }

    pub fn parseHttp1Response(*_, raw: []const u8): !void {
        const sep = std.mem.indexOf(u8, raw, "\r\n\r\n") orelse return SoupErr.InvalidHeader;
        const head = raw[0..sep];
        const body_slice = raw[(sep + 4)..];
        const nl = std.mem.indexOfScalar(u8, head, '\n') orelse head.len;
        const status_line = try headersParseStatusLine(head[0..nl]);
        _.http_version = status_line.version;
        _.status_code = status_line.status_code;
        _.reason_phrase = status_line.reason_phrase;
        _.response_headers.clear();
        if (nl + 1 < head.len) {
            try _.response_headers.parseHeaderBlock(head[(nl + 1)..]);
        }
        _.response_body.truncate();
        try _.response_body.append(body_slice);
        _.response_body.complete();
        _.metrics.response_header_bytes_received = @intCast(sep + 4);
        _.metrics.response_body_bytes_received = @intCast(body_slice.len);
        _.metrics.response_body_size = @intCast(body_slice.len);
    }
}
