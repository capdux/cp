// packages/msw/src/http_handler.cp
// `RequestHandler`, `HttpHandler`, `http.get/post/put/patch/delete/head/options/all`,
// once handlers, predicate matching, resolver execution, request/response logging,
// and `executeHandlers`.
// Mirrors npm/msw@3.0.10 src/core/handlers/request-handler.ts, src/http/http-handler.ts,
// src/http/http.ts, src/core/utils/execute-handlers.ts.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    eqIgnoreCase,
    trim,
    startsWith,
} from "cap:ascii";
import { bytesEq } from "cap:bin";
import {
    MswError,
    HttpMethods,
    MswHeaders,
    MswRequest,
    MswResponse,
    PathParams,
    MatchResult,
    CookieMap,
    CookieStore,
    getStatusCodeColor,
    formatTimestamp,
    createRequestId,
    isStringEqual,
    formatMswMessage,
    appendUint,
} from "./types.cp";
import {
    ParsedUrl,
    SimpleRegex,
    parseUrl,
    getCleanUrlString,
    toPublicUrl,
    matchRequestUrl,
    matchRequestUrlRegex,
} from "./url_matching.cp";
import {
    HttpResponse,
    isPassthroughResponse,
    formatResponseBodyPreview,
} from "./http_response.cp";

/// Options passed when constructing any MSW request handler.
pub struct RequestHandlerOptions {
    once: bool = false,
}

/// Resolution context passed into handler matching & execution.
pub struct ResponseResolutionContext {
    base_url: ([]const u8)? = null,
    quiet: bool = false,
    epoch_ms: u64 = 0,
}

/// Method matching specification for an `HttpHandler` (exact method, `ALL`, or regex).
pub enum HttpMethodMatcherKind: u8 {
    Exact,
    All,
    Regex,
}

/// Owned HTTP method matcher.
pub struct HttpMethodMatcher {
    kind: HttpMethodMatcherKind = HttpMethodMatcherKind.Exact,
    method: HttpMethods = HttpMethods.GET,
    regex: SimpleRegex? = null,

    pub static fn exact(method: HttpMethods): HttpMethodMatcher {
        if (method == HttpMethods.ALL) {
            return HttpMethodMatcher {
                kind: HttpMethodMatcherKind.All,
                method: HttpMethods.ALL,
                regex: null,
            };
        }
        return HttpMethodMatcher {
            kind: HttpMethodMatcherKind.Exact,
            method: method,
            regex: null,
        };
    }

    pub static fn all(): HttpMethodMatcher {
        return HttpMethodMatcher {
            kind: HttpMethodMatcherKind.All,
            method: HttpMethods.ALL,
            regex: null,
        };
    }

    pub static fn fromRegex(alloc: std.mem.Allocator, pattern: []const u8, ignore_case: bool): HttpMethodMatcher! {
        const rx = try SimpleRegex.compile(alloc, pattern, ignore_case);
        return HttpMethodMatcher {
            kind: HttpMethodMatcherKind.Regex,
            method: HttpMethods.ALL,
            regex: rx,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (rx := _.regex) {
            let owned = rx;
            owned.deinit(alloc);
            _.regex = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): HttpMethodMatcher! {
        if (rx := _.regex) {
            const cloned_rx = try SimpleRegex.compile(alloc, rx.pattern, rx.ignore_case);
            return HttpMethodMatcher {
                kind: _.kind,
                method: _.method,
                regex: cloned_rx,
            };
        }
        return HttpMethodMatcher {
            kind: _.kind,
            method: _.method,
            regex: null,
        };
    }

    pub fn matches(actual_method: []const u8): bool {
        return switch (_.kind) {
            HttpMethodMatcherKind.All => true,
            HttpMethodMatcherKind.Exact => isStringEqual(_.method.asStr(), actual_method),
            HttpMethodMatcherKind.Regex => if (rx := _.regex) rx.testMatch(actual_method) else false,
        };
    }

    pub fn displayStr(): []const u8 {
        return switch (_.kind) {
            HttpMethodMatcherKind.All => "ALL",
            HttpMethodMatcherKind.Exact => _.method.asStr(),
            HttpMethodMatcherKind.Regex => if (rx := _.regex) rx.pattern else "/.*/",
        };
    }
}

/// Custom predicate callback result for HTTP handlers.
pub struct CustomPredicateResult {
    matches: bool = false,
    params: PathParams = PathParams.init(),

    pub static fn matched(): CustomPredicateResult {
        return CustomPredicateResult { matches: true, params: PathParams.init() };
    }

    pub static fn matchedWithParams(params: PathParams): CustomPredicateResult {
        return CustomPredicateResult { matches: true, params: params };
    }

    pub static fn notMatched(): CustomPredicateResult {
        return CustomPredicateResult { matches: false, params: PathParams.init() };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.params.deinit(alloc);
    }
}

/// Custom predicate function signature for `HttpHandler`.
pub type HttpCustomPredicateFn = fn (
    alloc: std.mem.Allocator,
    request: *const MswRequest,
    cookies: *const CookieMap,
): anyerror!CustomPredicateResult;

/// Arguments passed to an HTTP response resolver function.
pub struct HttpResolverInfo {
    request: *const MswRequest,
    request_id: []const u8,
    params: *const PathParams,
    cookies: *const CookieMap,
}

/// HTTP response resolver callback signature.
/// Returning `null` indicates the handler did not produce a response (falls through).
pub type HttpResponseResolverFn = fn (
    alloc: std.mem.Allocator,
    info: *const HttpResolverInfo,
): anyerror!(MswResponse?);

/// Parsed result of running `HttpHandler.parse()`.
pub struct HttpRequestParsedResult {
    match: MatchResult = MatchResult.noMatch(),
    cookies: CookieMap = CookieMap.init(),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.match.deinit(alloc);
        _.cookies.deinit(alloc);
    }
}

/// Handler metadata mirroring MSW's `HttpHandlerInfo`.
pub struct HttpHandlerInfo {
    header: []u8 = "",
    method_label: []u8 = "",
    path_label: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.header.len > 0) unsafe { alloc.free(_.header); }
        if (_.method_label.len > 0) unsafe { alloc.free(_.method_label); }
        if (_.path_label.len > 0) unsafe { alloc.free(_.path_label); }
        _.header = "";
        _.method_label = "";
        _.path_label = "";
    }

    pub fn clone(alloc: std.mem.Allocator): HttpHandlerInfo! {
        let out = HttpHandlerInfo {};
        errdefer out.deinit(alloc);
        if (_.header.len > 0) out.header = try unsafe { alloc.dupe(u8, _.header) };
        if (_.method_label.len > 0) out.method_label = try unsafe { alloc.dupe(u8, _.method_label) };
        if (_.path_label.len > 0) out.path_label = try unsafe { alloc.dupe(u8, _.path_label) };
        return out;
    }
}

/// Path predicate kind for an `HttpHandler`.
pub enum HttpPathPredicateKind: u8 {
    Pattern,
    Regex,
    CustomFn,
}

/// Result of executing a single request handler (`handler.run()`).
pub struct HandlerExecutionResult {
    matched: bool = false,
    handler_header: []u8 = "",
    response: MswResponse? = null,
    is_passthrough: bool = false,
    log_entry: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.handler_header.len > 0) unsafe { alloc.free(_.handler_header); }
        if (_.log_entry.len > 0) unsafe { alloc.free(_.log_entry); }
        if (r := _.response) {
            let owned = r;
            owned.deinit(alloc);
            _.response = null;
        }
        _.handler_header = "";
        _.log_entry = "";
    }
}

/// Base handler state shared across HTTP, GraphQL, and SSE request handlers.
/// Mirrors `core/handlers/request-handler.ts` (`RequestHandler`).
pub struct RequestHandlerBase {
    id: []u8 = "",
    is_used: bool = false,
    once: bool = false,
    header: []u8 = "",
    warning_message: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        if (_.header.len > 0) unsafe { alloc.free(_.header); }
        if (_.warning_message.len > 0) unsafe { alloc.free(_.warning_message); }
        _.id = "";
        _.header = "";
        _.warning_message = "";
    }

    pub fn clone(alloc: std.mem.Allocator): RequestHandlerBase! {
        let out = RequestHandlerBase {
            is_used: _.is_used,
            once: _.once,
        };
        errdefer out.deinit(alloc);
        if (_.id.len > 0) out.id = try unsafe { alloc.dupe(u8, _.id) };
        if (_.header.len > 0) out.header = try unsafe { alloc.dupe(u8, _.header) };
        if (_.warning_message.len > 0) out.warning_message = try unsafe { alloc.dupe(u8, _.warning_message) };
        return out;
    }

    /// Returns true if this handler should be skipped (e.g. `once: true` and already used).
    pub fn shouldSkip(): bool {
        return _.once && _.is_used;
    }

    /// Marks this handler as having been used at least once.
    pub fn markUsed(*_) {
        _.is_used = true;
    }

    /// Restores a used `once` handler so it can match again (`server.restoreHandlers()`).
    pub fn restore(*_) {
        _.is_used = false;
    }
}

let g_http_handler_counter: u64 = 1;

fn nextHttpHandlerId(alloc: std.mem.Allocator): ([]u8)! {
    const id = try createRequestId(alloc, g_http_handler_counter);
    g_http_handler_counter += 1;
    return id;
}

/// HTTP request handler matching by HTTP method and URL pattern / regex / custom predicate.
/// Mirrors `src/http/http-handler.ts` (`HttpHandler`).
pub struct HttpHandler {
    base: RequestHandlerBase = RequestHandlerBase {},
    info: HttpHandlerInfo = HttpHandlerInfo {},
    method_matcher: HttpMethodMatcher = HttpMethodMatcher.exact(HttpMethods.GET),
    predicate_kind: HttpPathPredicateKind = HttpPathPredicateKind.Pattern,
    path_pattern: []u8 = "",
    path_regex: SimpleRegex? = null,
    custom_predicate: HttpCustomPredicateFn? = null,
    resolver: HttpResponseResolverFn,

    /// Creates an `HttpHandler` matching a string path pattern.
    pub static fn init(
        alloc: std.mem.Allocator,
        method: HttpMethods,
        path_pattern: []const u8,
        resolver: HttpResponseResolverFn,
        options: RequestHandlerOptions?,
    ): HttpHandler! {
        const opts = options ?? RequestHandlerOptions {};
        const id = try nextHttpHandlerId(alloc);
        errdefer { unsafe { alloc.free(id); } }

        const m_label = try unsafe { alloc.dupe(u8, method.asStr()) };
        errdefer { unsafe { alloc.free(m_label); } }
        const p_label = try unsafe { alloc.dupe(u8, path_pattern) };
        errdefer { unsafe { alloc.free(p_label); } }
        const hdr = try std.fmt.allocPrint(alloc, "{s} {s}", .{ method.asStr(), path_pattern });
        errdefer { unsafe { alloc.free(hdr); } }
        const hdr_copy = try unsafe { alloc.dupe(u8, hdr) };
        errdefer { unsafe { alloc.free(hdr_copy); } }
        const pat_dup = try unsafe { alloc.dupe(u8, path_pattern) };
        errdefer { unsafe { alloc.free(pat_dup); } }

        let warning: []u8 = "";
        const clean = try getCleanUrlString(alloc, path_pattern);
        defer { unsafe { alloc.free(clean); } }
        if (!bytesEq(clean, path_pattern)) {
            const raw_warn = try std.fmt.allocPrint(
                alloc,
                "Found a redundant usage of query parameters in the request handler URL for \"{s} {s}\".",
                .{ method.asStr(), path_pattern },
            );
            defer { unsafe { alloc.free(raw_warn); } }
            warning = try formatMswMessage(alloc, raw_warn);
        }

        return HttpHandler {
            base: RequestHandlerBase {
                id: id,
                is_used: false,
                once: opts.once,
                header: hdr_copy,
                warning_message: warning,
            },
            info: HttpHandlerInfo {
                header: hdr,
                method_label: m_label,
                path_label: p_label,
            },
            method_matcher: HttpMethodMatcher.exact(method),
            predicate_kind: HttpPathPredicateKind.Pattern,
            path_pattern: pat_dup,
            path_regex: null,
            custom_predicate: null,
            resolver: resolver,
        };
    }

    /// Creates an `HttpHandler` matching a `SimpleRegex` URL pattern.
    pub static fn initRegex(
        alloc: std.mem.Allocator,
        method: HttpMethods,
        regex_pattern: []const u8,
        ignore_case: bool,
        resolver: HttpResponseResolverFn,
        options: RequestHandlerOptions?,
    ): HttpHandler! {
        const opts = options ?? RequestHandlerOptions {};
        const id = try nextHttpHandlerId(alloc);
        errdefer { unsafe { alloc.free(id); } }

        const rx = try SimpleRegex.compile(alloc, regex_pattern, ignore_case);
        const m_label = try unsafe { alloc.dupe(u8, method.asStr()) };
        errdefer { unsafe { alloc.free(m_label); } }
        const p_label = try std.fmt.allocPrint(alloc, "/{s}/", .{ regex_pattern });
        errdefer { unsafe { alloc.free(p_label); } }
        const hdr = try std.fmt.allocPrint(alloc, "{s} /{s}/", .{ method.asStr(), regex_pattern });
        errdefer { unsafe { alloc.free(hdr); } }
        const hdr_copy = try unsafe { alloc.dupe(u8, hdr) };

        return HttpHandler {
            base: RequestHandlerBase {
                id: id,
                is_used: false,
                once: opts.once,
                header: hdr_copy,
                warning_message: "",
            },
            info: HttpHandlerInfo {
                header: hdr,
                method_label: m_label,
                path_label: p_label,
            },
            method_matcher: HttpMethodMatcher.exact(method),
            predicate_kind: HttpPathPredicateKind.Regex,
            path_pattern: "",
            path_regex: rx,
            custom_predicate: null,
            resolver: resolver,
        };
    }

    /// Creates an `HttpHandler` matching a custom predicate function.
    pub static fn initCustom(
        alloc: std.mem.Allocator,
        method: HttpMethods,
        custom_pred: HttpCustomPredicateFn,
        resolver: HttpResponseResolverFn,
        options: RequestHandlerOptions?,
    ): HttpHandler! {
        const opts = options ?? RequestHandlerOptions {};
        const id = try nextHttpHandlerId(alloc);
        errdefer { unsafe { alloc.free(id); } }

        const m_label = try unsafe { alloc.dupe(u8, method.asStr()) };
        errdefer { unsafe { alloc.free(m_label); } }
        const p_label = try unsafe { alloc.dupe(u8, "[custom predicate]") };
        errdefer { unsafe { alloc.free(p_label); } }
        const hdr = try std.fmt.allocPrint(alloc, "{s} [custom predicate]", .{ method.asStr() });
        errdefer { unsafe { alloc.free(hdr); } }
        const hdr_copy = try unsafe { alloc.dupe(u8, hdr) };

        return HttpHandler {
            base: RequestHandlerBase {
                id: id,
                is_used: false,
                once: opts.once,
                header: hdr_copy,
                warning_message: "",
            },
            info: HttpHandlerInfo {
                header: hdr,
                method_label: m_label,
                path_label: p_label,
            },
            method_matcher: HttpMethodMatcher.exact(method),
            predicate_kind: HttpPathPredicateKind.CustomFn,
            path_pattern: "",
            path_regex: null,
            custom_predicate: custom_pred,
            resolver: resolver,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.base.deinit(alloc);
        _.info.deinit(alloc);
        _.method_matcher.deinit(alloc);
        if (_.path_pattern.len > 0) unsafe { alloc.free(_.path_pattern); }
        if (rx := _.path_regex) {
            let owned = rx;
            owned.deinit(alloc);
            _.path_regex = null;
        }
        _.path_pattern = "";
    }

    pub fn clone(alloc: std.mem.Allocator): HttpHandler! {
        let out = HttpHandler {
            base: try _.base.clone(alloc),
            info: try _.info.clone(alloc),
            method_matcher: try _.method_matcher.clone(alloc),
            predicate_kind: _.predicate_kind,
            path_pattern: if (_.path_pattern.len > 0) try unsafe { alloc.dupe(u8, _.path_pattern) } else "",
            path_regex: null,
            custom_predicate: _.custom_predicate,
            resolver: _.resolver,
        };
        errdefer out.deinit(alloc);
        if (rx := _.path_regex) {
            out.path_regex = try SimpleRegex.compile(alloc, rx.pattern, rx.ignore_case);
        }
        return out;
    }

    pub fn shouldSkip(): bool {
        return _.base.shouldSkip();
    }

    pub fn restore(*_) {
        _.base.restore();
    }

    pub fn hasRedundantQueryWarning(): bool {
        return _.base.warning_message.len > 0;
    }

    /// Parses request URL, cookies, and runs URL/custom predicate matching.
    /// Mirrors `HttpHandler.parse()`.
    pub fn parse(
        alloc: std.mem.Allocator,
        request: *const MswRequest,
        context: ResponseResolutionContext,
    ): HttpRequestParsedResult! {
        // CONNECT requests target authority ("host:port"), never matched by HTTP handlers.
        if (isStringEqual(request.method, "CONNECT")) {
            return HttpRequestParsedResult {
                match: MatchResult.noMatch(),
                cookies: CookieMap.init(),
            };
        }

        let cookies = try request.getCookies(alloc);
        errdefer cookies.deinit(alloc);

        switch (_.predicate_kind) {
            HttpPathPredicateKind.CustomFn => {
                if (pred_fn := _.custom_predicate) {
                    let res = try pred_fn(alloc, request, &cookies);
                    return HttpRequestParsedResult {
                        match: MatchResult {
                            matches: res.matches,
                            params: res.params,
                        },
                        cookies: cookies,
                    };
                }
                return HttpRequestParsedResult {
                    match: MatchResult.noMatch(),
                    cookies: cookies,
                };
            },
            HttpPathPredicateKind.Regex => {
                if (rx := _.path_regex) {
                    const m = try matchRequestUrlRegex(alloc, request.url, &rx);
                    return HttpRequestParsedResult {
                        match: m,
                        cookies: cookies,
                    };
                }
                return HttpRequestParsedResult {
                    match: MatchResult.noMatch(),
                    cookies: cookies,
                };
            },
            HttpPathPredicateKind.Pattern => {
                if (_.path_pattern.len == 0) {
                    return HttpRequestParsedResult {
                        match: MatchResult.noMatch(),
                        cookies: cookies,
                    };
                }
                const m = try matchRequestUrl(alloc, request.url, _.path_pattern, context.base_url);
                return HttpRequestParsedResult {
                    match: m,
                    cookies: cookies,
                };
            },
        }
    }

    /// Evaluates whether method and parsed URL match this handler.
    pub fn predicate(request: *const MswRequest, parsed: *const HttpRequestParsedResult): bool {
        return _.method_matcher.matches(request.method) && parsed.match.matches;
    }

    /// Tests whether `request` matches this handler (respecting `once` skip state).
    pub fn testRequest(
        alloc: std.mem.Allocator,
        request: *const MswRequest,
        context: ResponseResolutionContext,
    ): bool! {
        if (_.shouldSkip()) return false;
        let parsed = try _.parse(alloc, request, context);
        defer parsed.deinit(alloc);
        return _.predicate(request, &parsed);
    }

    /// Executes parse -> predicate -> resolver -> markUsed -> log formatting.
    pub fn run(
        *_,
        alloc: std.mem.Allocator,
        request: *const MswRequest,
        request_id: []const u8,
        context: ResponseResolutionContext,
    ): HandlerExecutionResult! {
        if (_.shouldSkip()) {
            return HandlerExecutionResult { matched: false };
        }

        let parsed = try _.parse(alloc, request, context);
        defer parsed.deinit(alloc);

        if (!_.predicate(request, &parsed)) {
            return HandlerExecutionResult { matched: false };
        }

        const resolver_info = HttpResolverInfo {
            request: request,
            request_id: request_id,
            params: &parsed.match.params,
            cookies: &parsed.cookies,
        };

        const maybe_res = try _.resolver(alloc, &resolver_info);
        _.base.markUsed();

        let result = HandlerExecutionResult {
            matched: true,
            handler_header: try unsafe { alloc.dupe(u8, _.info.header) },
            response: maybe_res,
            is_passthrough: false,
            log_entry: "",
        };
        errdefer result.deinit(alloc);

        if (res := result.response) {
            if (isPassthroughResponse(&res)) {
                result.is_passthrough = true;
            }
            if (!context.quiet) {
                result.log_entry = try _.formatLog(alloc, request, &res, context);
            }
        }
        return result;
    }

    /// Formats MSW's console log entry for an intercepted HTTP request/response.
    pub fn formatLog(
        alloc: std.mem.Allocator,
        request: *const MswRequest,
        response: *const MswResponse,
        context: ResponseResolutionContext,
    ): ([]u8)! {
        const ts = try formatTimestamp(alloc, context.epoch_ms, false);
        defer { unsafe { alloc.free(ts); } }
        const pub_url = try toPublicUrl(alloc, request.url, context.base_url);
        defer { unsafe { alloc.free(pub_url); } }
        const status_color = getStatusCodeColor(response.status);
        const preview = try formatResponseBodyPreview(alloc, response, 120);
        defer { unsafe { alloc.free(preview); } }

        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice("[MSW] ");
        try buf.appendSlice(ts);
        try buf.appendByte(' ');
        try buf.appendSlice(request.method);
        try buf.appendByte(' ');
        try buf.appendSlice(pub_url);
        try buf.appendSlice(" (");
        try appendUint(alloc, *buf, response.status);
        if (response.status_text.len > 0) {
            try buf.appendByte(' ');
            try buf.appendSlice(response.status_text);
        }
        try buf.appendSlice(") [color=");
        try buf.appendSlice(status_color);
        try buf.appendByte(']');
        if (preview.len > 0) {
            try buf.appendSlice(" body=");
            try buf.appendSlice(preview);
        }
        return try buf.toOwnedSlice();
    }
}

/// Namespace mirroring MSW's `http` object (`http.get`, `http.post`, ..., `http.all`).
pub struct http {
    pub static fn all(
        alloc: std.mem.Allocator,
        path: []const u8,
        resolver: HttpResponseResolverFn,
        opts: RequestHandlerOptions?,
    ): HttpHandler! {
        return try HttpHandler.init(alloc, HttpMethods.ALL, path, resolver, opts);
    }

    pub static fn head(
        alloc: std.mem.Allocator,
        path: []const u8,
        resolver: HttpResponseResolverFn,
        opts: RequestHandlerOptions?,
    ): HttpHandler! {
        return try HttpHandler.init(alloc, HttpMethods.HEAD, path, resolver, opts);
    }

    pub static fn get(
        alloc: std.mem.Allocator,
        path: []const u8,
        resolver: HttpResponseResolverFn,
        opts: RequestHandlerOptions?,
    ): HttpHandler! {
        return try HttpHandler.init(alloc, HttpMethods.GET, path, resolver, opts);
    }

    pub static fn post(
        alloc: std.mem.Allocator,
        path: []const u8,
        resolver: HttpResponseResolverFn,
        opts: RequestHandlerOptions?,
    ): HttpHandler! {
        return try HttpHandler.init(alloc, HttpMethods.POST, path, resolver, opts);
    }

    pub static fn put(
        alloc: std.mem.Allocator,
        path: []const u8,
        resolver: HttpResponseResolverFn,
        opts: RequestHandlerOptions?,
    ): HttpHandler! {
        return try HttpHandler.init(alloc, HttpMethods.PUT, path, resolver, opts);
    }

    pub static fn delete(
        alloc: std.mem.Allocator,
        path: []const u8,
        resolver: HttpResponseResolverFn,
        opts: RequestHandlerOptions?,
    ): HttpHandler! {
        return try HttpHandler.init(alloc, HttpMethods.DELETE, path, resolver, opts);
    }

    pub static fn patch(
        alloc: std.mem.Allocator,
        path: []const u8,
        resolver: HttpResponseResolverFn,
        opts: RequestHandlerOptions?,
    ): HttpHandler! {
        return try HttpHandler.init(alloc, HttpMethods.PATCH, path, resolver, opts);
    }

    pub static fn options(
        alloc: std.mem.Allocator,
        path: []const u8,
        resolver: HttpResponseResolverFn,
        opts: RequestHandlerOptions?,
    ): HttpHandler! {
        return try HttpHandler.init(alloc, HttpMethods.OPTIONS, path, resolver, opts);
    }

    pub static fn getRegex(
        alloc: std.mem.Allocator,
        regex_pattern: []const u8,
        ignore_case: bool,
        resolver: HttpResponseResolverFn,
        opts: RequestHandlerOptions?,
    ): HttpHandler! {
        return try HttpHandler.initRegex(alloc, HttpMethods.GET, regex_pattern, ignore_case, resolver, opts);
    }

    pub static fn postRegex(
        alloc: std.mem.Allocator,
        regex_pattern: []const u8,
        ignore_case: bool,
        resolver: HttpResponseResolverFn,
        opts: RequestHandlerOptions?,
    ): HttpHandler! {
        return try HttpHandler.initRegex(alloc, HttpMethods.POST, regex_pattern, ignore_case, resolver, opts);
    }

    pub static fn custom(
        alloc: std.mem.Allocator,
        method: HttpMethods,
        pred: HttpCustomPredicateFn,
        resolver: HttpResponseResolverFn,
        opts: RequestHandlerOptions?,
    ): HttpHandler! {
        return try HttpHandler.initCustom(alloc, method, pred, resolver, opts);
    }
}

/// Iterates over a slice of `HttpHandler`s, returning the first matching execution result
/// that produces a response (or signals passthrough).
/// Mirrors `core/utils/execute-handlers.ts`.
pub fn executeHttpHandlers(
    alloc: std.mem.Allocator,
    handlers: []HttpHandler,
    request: *const MswRequest,
    request_id: []const u8,
    context: ResponseResolutionContext,
): HandlerExecutionResult! {
    let i: usize = 0;
    while (i < handlers.len) : (i += 1) {
        let res = try handlers[i].run(alloc, request, request_id, context);
        if (res.matched) {
            if (res.response != null || res.is_passthrough) {
                return res;
            }
            // Resolver returned null (fall-through): continue to next handler
            res.deinit(alloc);
        } else {
            res.deinit(alloc);
        }
    }
    return HandlerExecutionResult { matched: false };
}

/// Structured serialized request summary mirroring `core/utils/logging/serialize-request.ts`.
pub struct SerializedRequestLog {
    method: []u8 = "",
    url: []u8 = "",
    headers_wire: []u8 = "",
    body_preview: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.method.len > 0) unsafe { alloc.free(_.method); }
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        if (_.headers_wire.len > 0) unsafe { alloc.free(_.headers_wire); }
        if (_.body_preview.len > 0) unsafe { alloc.free(_.body_preview); }
        _.method = "";
        _.url = "";
        _.headers_wire = "";
        _.body_preview = "";
    }
}

/// Serializes an `MswRequest` into a `SerializedRequestLog` for MSW diagnostic output.
/// Mirrors `core/utils/logging/serialize-request.ts`.
pub fn serializeRequestForLog(
    alloc: std.mem.Allocator,
    request: *const MswRequest,
    max_body_len: usize,
): SerializedRequestLog! {
    let out = SerializedRequestLog {};
    errdefer out.deinit(alloc);

    out.method = try unsafe { alloc.dupe(u8, request.method) };
    out.url = try unsafe { alloc.dupe(u8, request.url) };
    out.headers_wire = try request.headers.formatWire(alloc);

    const limit = if (max_body_len == 0) 256 else max_body_len;
    if (request.body.len <= limit) {
        out.body_preview = if (request.body.len > 0) try unsafe { alloc.dupe(u8, request.body) } else "";
    } else {
        let preview = try unsafe { alloc.alloc(u8, limit + 3) };
        std.mem.copyForwards(u8, preview[0..limit], request.body[0..limit]);
        preview[limit] = '.';
        preview[limit + 1] = '.';
        preview[limit + 2] = '.';
        out.body_preview = preview;
    }
    return out;
}

/// Structured serialized response summary mirroring `core/utils/logging/serialize-response.ts`.
pub struct SerializedResponseLog {
    status: u16 = 200,
    status_text: []u8 = "",
    headers_wire: []u8 = "",
    body_preview: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.status_text.len > 0) unsafe { alloc.free(_.status_text); }
        if (_.headers_wire.len > 0) unsafe { alloc.free(_.headers_wire); }
        if (_.body_preview.len > 0) unsafe { alloc.free(_.body_preview); }
        _.status_text = "";
        _.headers_wire = "";
        _.body_preview = "";
    }
}

/// Serializes an `MswResponse` into a `SerializedResponseLog` for MSW diagnostic output.
/// Mirrors `core/utils/logging/serialize-response.ts`.
pub fn serializeResponseForLog(
    alloc: std.mem.Allocator,
    response: *const MswResponse,
    max_body_len: usize,
): SerializedResponseLog! {
    let out = SerializedResponseLog {
        status: response.status,
    };
    errdefer out.deinit(alloc);

    out.status_text = if (response.status_text.len > 0) try unsafe { alloc.dupe(u8, response.status_text) } else "";
    out.headers_wire = try response.headers.formatWire(alloc);
    const limit = if (max_body_len == 0) 256 else max_body_len;
    out.body_preview = try formatResponseBodyPreview(alloc, response, limit);
    return out;
}

/// Counts how many `HttpHandler`s in `handlers` are still active (not skipped by `once`).
pub fn countActiveHttpHandlers(handlers: []const HttpHandler): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < handlers.len) : (i += 1) {
        if (!handlers[i].shouldSkip()) n += 1;
    }
    return n;
}

/// Restores all `HttpHandler`s in `handlers` so used `once` handlers become matchable again.
pub fn restoreAllHttpHandlers(handlers: []HttpHandler) {
    let i: usize = 0;
    while (i < handlers.len) : (i += 1) {
        handlers[i].restore();
    }
}

/// Finds the index of the first `HttpHandler` in `handlers` matching `request`, or `null`.
pub fn findMatchingHttpHandlerIndex(
    alloc: std.mem.Allocator,
    handlers: []const HttpHandler,
    request: *const MswRequest,
    context: ResponseResolutionContext,
): usize?! {
    let i: usize = 0;
    while (i < handlers.len) : (i += 1) {
        if (try handlers[i].testRequest(alloc, request, context)) {
            return i;
        }
    }
    return null;
}

/// Convenience `once` handler constructors for common HTTP methods.
pub fn httpGetOnce(
    alloc: std.mem.Allocator,
    path: []const u8,
    resolver: HttpResponseResolverFn,
): HttpHandler! {
    return try http.get(alloc, path, resolver, RequestHandlerOptions { once: true });
}

pub fn httpPostOnce(
    alloc: std.mem.Allocator,
    path: []const u8,
    resolver: HttpResponseResolverFn,
): HttpHandler! {
    return try http.post(alloc, path, resolver, RequestHandlerOptions { once: true });
}

pub fn httpPutOnce(
    alloc: std.mem.Allocator,
    path: []const u8,
    resolver: HttpResponseResolverFn,
): HttpHandler! {
    return try http.put(alloc, path, resolver, RequestHandlerOptions { once: true });
}

pub fn httpDeleteOnce(
    alloc: std.mem.Allocator,
    path: []const u8,
    resolver: HttpResponseResolverFn,
): HttpHandler! {
    return try http.delete(alloc, path, resolver, RequestHandlerOptions { once: true });
}
