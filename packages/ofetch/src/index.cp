// Source: npm/ofetch@1.5.1 (https://github.com/unjs/ofetch, MIT) | Upstream LOC: 408 -> CP LOC: 446 (109.3%)
const std = @import("std");
import { eqIgnoreCase, startsWith, trim } from "cap:ascii";
import { destr, DestrOptions, DestrValue } from "../../destr/src/index.cp";
import { hasProtocol, joinUrl } from "../../ufo/src/index.cp";

pub enum ResponseType {
    auto,
    json,
    text,
    blob,
    array_buffer,
    stream,
}

pub struct HeaderEntry {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct QueryEntry {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct HeadersMap {
    pub entries: std.ArrayList(HeaderEntry),

    pub static fn init(): HeadersMap {
        return HeadersMap{ entries: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (i of 0.._.entries.items.len) {
            if (eqIgnoreCase(_.entries.items[i].key, name)) {
                return _.entries.items[i].value;
            }
        }
        return null;
    }

    pub fn has(name: []const u8): bool {
        return _.get(name) != null;
    }

    pub fn set(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        for (i of 0.._.entries.items.len) {
            if (eqIgnoreCase(_.entries.items[i].key, name)) {
                _.entries.items[i].value = value;
                return;
            }
        }
        try _.entries.append(allocator, HeaderEntry{ key: name, value: value });
    }

    pub fn delete(*_, name: []const u8): bool {
        for (i of 0.._.entries.items.len) {
            if (eqIgnoreCase(_.entries.items[i].key, name)) {
                * = _.entries.orderedRemove(i);
                return true;
            }
        }
        return false;
    }
}

pub fn mergeHeaders(allocator: std.mem.Allocator, input: []const HeaderEntry, defaults: []const HeaderEntry): !HeadersMap {
    let headers = HeadersMap.init();
    errdefer headers.deinit(allocator);
    for (i of 0..defaults.len) {
        try headers.set(allocator, defaults[i].key, defaults[i].value);
    }
    for (i of 0..input.len) {
        try headers.set(allocator, input[i].key, input[i].value);
    }
    return headers;
}

pub fn isPayloadMethod(method: []const u8): bool {
    return eqIgnoreCase(method, "PATCH") ||
        eqIgnoreCase(method, "POST") ||
        eqIgnoreCase(method, "PUT") ||
        eqIgnoreCase(method, "DELETE");
}

pub fn isRetryStatusCode(code: u16, custom: ([]const u16)?): bool {
    if (list := custom) {
        for (i of 0..list.len) {
            if (list[i] == code) return true;
        }
        return false;
    }
    return code == 408 || code == 409 || code == 425 || code == 429 ||
        code == 500 || code == 502 || code == 503 || code == 504;
}

pub fn isNullBodyStatus(code: u16): bool {
    return code == 101 || code == 204 || code == 205 || code == 304;
}

fn isJsonContentType(ct: []const u8): bool {
    if (!startsWith(ct, "application/") && !startsWith(ct, "APPLICATION/")) {
        if (ct.len < 12) return false;
        if (!eqIgnoreCase(ct[0..12], "application/")) return false;
    }
    const sub = ct[12..];
    if (eqIgnoreCase(sub, "json")) return true;
    if (plus := std.mem.lastIndexOfScalar(u8, sub, '+')) {
        return eqIgnoreCase(sub[(plus + 1)..], "json");
    }
    return false;
}

pub fn detectResponseType(raw_content_type: []const u8): ResponseType {
    if (raw_content_type.len == 0) return .json;
    const semi = std.mem.indexOfScalar(u8, raw_content_type, ';') orelse raw_content_type.len;
    const ct = trim(raw_content_type[0..semi]);
    if (ct.len == 0) return .json;
    if (isJsonContentType(ct)) return .json;
    if (eqIgnoreCase(ct, "text/event-stream")) return .stream;
    if (eqIgnoreCase(ct, "image/svg") ||
        eqIgnoreCase(ct, "application/xml") ||
        eqIgnoreCase(ct, "application/xhtml") ||
        eqIgnoreCase(ct, "application/html"))
    {
        return .text;
    }
    if (ct.len >= 5 && eqIgnoreCase(ct[0..5], "text/")) return .text;
    return .blob;
}

pub fn withBaseUrl(allocator: std.mem.Allocator, request_url: []const u8, base_url: []const u8): ![]u8 {
    if (base_url.len == 0 || hasProtocol(request_url)) {
        return try unsafe { allocator.dupe(u8, request_url) };
    }
    let buf: [4096]u8 = undefined;
    const n = joinUrl(base_url, request_url, buf[0..]);
    return try unsafe { allocator.dupe(u8, buf[0..n]) };
}

pub fn withQueryParams(allocator: std.mem.Allocator, url: []const u8, params: []const QueryEntry): ![]u8 {
    if (params.len == 0) return try unsafe { allocator.dupe(u8, url) };
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, url);
    let has_q = std.mem.indexOfScalar(u8, url, '?') != null;
    for (i of 0..params.len) {
        try out.append(allocator, if (has_q) '&' else '?');
        has_q = true;
        try appendUrlEncoded(&out, allocator, params[i].key);
        try out.append(allocator, '=');
        try appendUrlEncoded(&out, allocator, params[i].value);
    }
    return try out.toOwnedSlice(allocator);
}

fn appendUrlEncoded(out: *std.ArrayList(u8), allocator: std.mem.Allocator, s: []const u8): !void {
    const hex = "0123456789ABCDEF";
    for (i of 0..s.len) {
        const c = s[i];
        const safe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
        if (safe) {
            try out.append(allocator, c);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, hex[(c >> 4) & 0x0F]);
            try out.append(allocator, hex[c & 0x0F]);
        }
    }
}

pub struct FetchResponse {
    pub status: u16 = 200,
    pub status_text: []const u8 = "OK",
    pub headers: HeadersMap,
    pub raw_body: ([]const u8)? = null,
    pub data_text: ([]const u8)? = null,
    pub parsed: DestrValue? = null,
    pub response_type: ResponseType = .text,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.headers.deinit(allocator);
    }
}

pub struct FetchErrorInfo {
    pub name: []const u8 = "FetchError",
    pub message: []u8,
    pub status: u16? = null,
    pub status_text: ([]const u8)? = null,
    pub request_url: []const u8 = "/",
    pub request_method: []const u8 = "GET",
    pub cause: ([]const u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.message); }
    }
}

pub fn createFetchError(
    allocator: std.mem.Allocator,
    method: []const u8,
    url: []const u8,
    response: FetchResponse?,
    err_msg: ([]const u8)?
): !FetchErrorInfo {
    const m = if (method.len > 0) method else "GET";
    const u = if (url.len > 0) url else "/";
    const msg = if (resp := response)
        (if (em := err_msg)
            try std.fmt.allocPrint(allocator, "[{s}] \"{s}\": {d} {s} {s}", .{ m, u, resp.status, resp.status_text, em })
        else
            try std.fmt.allocPrint(allocator, "[{s}] \"{s}\": {d} {s}", .{ m, u, resp.status, resp.status_text }))
    else
        (if (em := err_msg)
            try std.fmt.allocPrint(allocator, "[{s}] \"{s}\": <no response> {s}", .{ m, u, em })
        else
            try std.fmt.allocPrint(allocator, "[{s}] \"{s}\": <no response>", .{ m, u }));

    return FetchErrorInfo{
        message: msg,
        status: if (r := response) r.status else null,
        status_text: if (r := response) r.status_text else null,
        request_url: u,
        request_method: m,
        cause: err_msg,
    };
}

pub struct FetchContext {
    pub request_url: []const u8,
    pub method: []const u8,
    pub headers: *HeadersMap,
    pub body: ([]const u8)? = null,
    pub response: FetchResponse? = null,
    pub err_msg: ([]const u8)? = null,
    pub attempt: usize = 0,
}

pub type HookFn = fn (*FetchContext) void;
pub type TransportFn = fn (std.mem.Allocator, []const u8, []const u8, *HeadersMap, ([]const u8)?) TransportResult;

pub struct TransportResult {
    pub response: FetchResponse? = null,
    pub err_msg: ([]const u8)? = null,
    pub is_abort: bool = false,
}

pub struct FetchOptions {
    pub base_url: ([]const u8)? = null,
    pub method: ([]const u8)? = null,
    pub headers: []const HeaderEntry = [],
    pub query: []const QueryEntry = [],
    pub params: []const QueryEntry = [],
    pub body: ([]const u8)? = null,
    pub body_is_json: bool = false,
    pub retry: usize? = null,
    pub retry_disabled: bool = false,
    pub retry_delay_ms: u64 = 0,
    pub retry_status_codes: ([]const u16)? = null,
    pub timeout_ms: u64? = null,
    pub response_type: ResponseType = .auto,
    pub ignore_response_error: bool = false,
    pub on_request: HookFn? = null,
    pub on_request_error: HookFn? = null,
    pub on_response: HookFn? = null,
    pub on_response_error: HookFn? = null,
}

pub struct FetchOutcome {
    pub response: FetchResponse? = null,
    pub fetch_error: FetchErrorInfo? = null,
    pub resolved_url: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.response != null) {
            _.response.?.deinit(allocator);
        }
        if (_.fetch_error != null) {
            _.fetch_error.?.deinit(allocator);
        }
        unsafe { allocator.free(_.resolved_url); }
    }

    pub fn isOk(): bool {
        return _.fetch_error == null && _.response != null;
    }
}

pub fn defaultUnsupportedTransport(_: std.mem.Allocator, _: []const u8, _: []const u8, _: *HeadersMap, _: ([]const u8)?): TransportResult {
    return TransportResult{ err_msg: "[ofetch] no transport configured" };
}

pub struct OFetch {
    pub transport: TransportFn,
    pub defaults: FetchOptions,

    pub static fn init(transport: TransportFn, defaults: FetchOptions): OFetch {
        return OFetch{ transport: transport, defaults: defaults };
    }

    pub fn create(override_defaults: FetchOptions): OFetch {
        const merged = FetchOptions{
            base_url: override_defaults.base_url orelse _.defaults.base_url,
            method: override_defaults.method orelse _.defaults.method,
            headers: if (override_defaults.headers.len > 0) override_defaults.headers else _.defaults.headers,
            query: if (override_defaults.query.len > 0) override_defaults.query else _.defaults.query,
            params: if (override_defaults.params.len > 0) override_defaults.params else _.defaults.params,
            body: override_defaults.body orelse _.defaults.body,
            body_is_json: override_defaults.body_is_json || _.defaults.body_is_json,
            retry: override_defaults.retry orelse _.defaults.retry,
            retry_disabled: override_defaults.retry_disabled || _.defaults.retry_disabled,
            retry_delay_ms: if (override_defaults.retry_delay_ms > 0) override_defaults.retry_delay_ms else _.defaults.retry_delay_ms,
            retry_status_codes: override_defaults.retry_status_codes orelse _.defaults.retry_status_codes,
            timeout_ms: override_defaults.timeout_ms orelse _.defaults.timeout_ms,
            response_type: if (override_defaults.response_type != .auto) override_defaults.response_type else _.defaults.response_type,
            ignore_response_error: override_defaults.ignore_response_error || _.defaults.ignore_response_error,
            on_request: override_defaults.on_request orelse _.defaults.on_request,
            on_request_error: override_defaults.on_request_error orelse _.defaults.on_request_error,
            on_response: override_defaults.on_response orelse _.defaults.on_response,
            on_response_error: override_defaults.on_response_error orelse _.defaults.on_response_error,
        };
        return OFetch{ transport: _.transport, defaults: merged };
    }

    pub fn raw(allocator: std.mem.Allocator, request_url: []const u8, opts: FetchOptions): !FetchOutcome {
        const method_raw = opts.method orelse _.defaults.method orelse "GET";
        let method_buf: [16]u8 = undefined;
        const m_len = if (method_raw.len < 16) method_raw.len else 16;
        for (i of 0..m_len) {
            const c = method_raw[i];
            method_buf[i] = if (c >= 'a' && c <= 'z') c - 32 else c;
        }
        const method = method_buf[0..m_len];

        let headers = try mergeHeaders(allocator, opts.headers, _.defaults.headers);
        errdefer headers.deinit(allocator);

        const base = opts.base_url orelse _.defaults.base_url orelse "";
        let url_with_base = try withBaseUrl(allocator, request_url, base);

        let all_query: std.ArrayList(QueryEntry) = .empty;
        defer all_query.deinit(allocator);
        try all_query.appendSlice(allocator, _.defaults.params);
        try all_query.appendSlice(allocator, _.defaults.query);
        try all_query.appendSlice(allocator, opts.params);
        try all_query.appendSlice(allocator, opts.query);

        let final_url = try withQueryParams(allocator, url_with_base, all_query.items);
        unsafe { allocator.free(url_with_base); }
        errdefer { unsafe { allocator.free(final_url); } }

        const body = opts.body orelse _.defaults.body;
        const body_is_json = opts.body_is_json || _.defaults.body_is_json;
        if (body != null && isPayloadMethod(method) && body_is_json) {
            if (!headers.has("content-type")) {
                try headers.set(allocator, "content-type", "application/json");
            }
            if (!headers.has("accept")) {
                try headers.set(allocator, "accept", "application/json");
            }
        }

        const retry_disabled = opts.retry_disabled || _.defaults.retry_disabled;
        let max_retries: usize = 0;
        if (!retry_disabled) {
            if (r := (opts.retry orelse _.defaults.retry)) {
                max_retries = r;
            } else {
                max_retries = if (isPayloadMethod(method)) 0 else 1;
            }
        }
        const retry_codes = opts.retry_status_codes orelse _.defaults.retry_status_codes;
        const on_req = opts.on_request orelse _.defaults.on_request;
        const on_req_err = opts.on_request_error orelse _.defaults.on_request_error;
        const on_resp = opts.on_response orelse _.defaults.on_response;
        const on_resp_err = opts.on_response_error orelse _.defaults.on_response_error;
        const ignore_err = opts.ignore_response_error || _.defaults.ignore_response_error;
        const wanted_rt = if (opts.response_type != .auto) opts.response_type else _.defaults.response_type;

        let attempt: usize = 0;
        while (true) {
            let ctx = FetchContext{
                request_url: final_url,
                method: method,
                headers: &headers,
                body: body,
                attempt: attempt,
            };
            if (hook := on_req) hook(&ctx);

            const res = _.transport(allocator, final_url, method, &headers, body);
            if (res.response == null) {
                ctx.err_msg = res.err_msg;
                if (hook := on_req_err) hook(&ctx);
                const can_retry = !res.is_abort && attempt < max_retries && isRetryStatusCode(500, retry_codes);
                if (can_retry) {
                    attempt += 1;
                    continue;
                }
                headers.deinit(allocator);
                const ferr = try createFetchError(allocator, method, final_url, null, res.err_msg);
                return FetchOutcome{ fetch_error: ferr, resolved_url: final_url };
            }

            let resp = res.response.?;
            const has_body = resp.raw_body != null && !isNullBodyStatus(resp.status) && !eqIgnoreCase(method, "HEAD");
            if (has_body) {
                const ct = resp.headers.get("content-type") orelse "";
                const rt = if (wanted_rt != .auto) wanted_rt else detectResponseType(ct);
                resp.response_type = rt;
                resp.data_text = resp.raw_body;
                if (rt == .json) {
                    const parsed_val = destr(allocator, resp.raw_body.?, DestrOptions{}) catch null;
                    resp.parsed = parsed_val;
                }
            }
            ctx.response = resp;
            if (hook := on_resp) hook(&ctx);

            if (!ignore_err && resp.status >= 400 && resp.status < 600) {
                if (hook := on_resp_err) hook(&ctx);
                if (attempt < max_retries && isRetryStatusCode(resp.status, retry_codes)) {
                    resp.deinit(allocator);
                    attempt += 1;
                    continue;
                }
                headers.deinit(allocator);
                const ferr = try createFetchError(allocator, method, final_url, resp, null);
                return FetchOutcome{ response: resp, fetch_error: ferr, resolved_url: final_url };
            }

            headers.deinit(allocator);
            return FetchOutcome{ response: resp, resolved_url: final_url };
        }
    }
}

pub fn createFetch(transport: TransportFn, defaults: FetchOptions): OFetch {
    return OFetch.init(transport, defaults);
}
