// packages/chromium-bidi/src/network_request_fsm.cp
// Deep pure-CP port of `src/bidiMapper/modules/network/NetworkRequest.js` (1,285L upstream)
// and `NetworkUtils.js`: full HTTP request/response lifecycle FSM, FetchTimingInfo,
// redirect chains, header/cookie parsing, auth challenges, and BiDi network event formatting.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase, trim } from "cap:ascii";
import { InterceptPhase, NetworkHeader } from "./network_core.cp";

/// W3C WebDriver BiDi `network.Initiator.type`.
pub enum InitiatorKind {
    Parser = 0,
    Script = 1,
    Preflight = 2,
    Other = 3,
}

pub fn initiatorKindStr(k: InitiatorKind): string {
    return switch (k) {
        InitiatorKind.Parser => "parser",
        InitiatorKind.Script => "script",
        InitiatorKind.Preflight => "preflight",
        InitiatorKind.Other => "other",
    };
}

pub fn parseCdpInitiatorType(raw: string): InitiatorKind {
    if (eqIgnoreCase(raw, "parser")) return InitiatorKind.Parser;
    if (eqIgnoreCase(raw, "script")) return InitiatorKind.Script;
    if (eqIgnoreCase(raw, "preflight")) return InitiatorKind.Preflight;
    return InitiatorKind.Other;
}

/// W3C WebDriver BiDi `network.Initiator`.
pub struct RequestInitiator {
    pub kind: InitiatorKind = InitiatorKind.Other;
    pub columnNumber: u32? = null;
    pub lineNumber: u32? = null;
    pub requestId: string = "";
}

/// W3C WebDriver BiDi `network.FetchTimingInfo` (all values in milliseconds relative to `timeOrigin`).
pub struct FetchTimingInfo {
    pub timeOrigin: f64 = 0.0;
    pub requestTime: f64 = 0.0;
    pub redirectStart: f64 = 0.0;
    pub redirectEnd: f64 = 0.0;
    pub fetchStart: f64 = 0.0;
    pub dnsStart: f64 = 0.0;
    pub dnsEnd: f64 = 0.0;
    pub connectStart: f64 = 0.0;
    pub connectEnd: f64 = 0.0;
    pub tlsStart: f64 = 0.0;
    pub requestStart: f64 = 0.0;
    pub responseStart: f64 = 0.0;
    pub responseEnd: f64 = 0.0;

    /// Convert CDP `ResourceTiming` millisecond offsets relative to `requestTime` into BiDi `FetchTimingInfo`.
    pub static fn fromCdpTiming(
        timeOriginMs: f64,
        requestTimeSec: f64,
        dnsStartMs: f64,
        dnsEndMs: f64,
        connectStartMs: f64,
        connectEndMs: f64,
        sslStartMs: f64,
        sendStartMs: f64,
        receiveHeadersEndMs: f64,
    ): FetchTimingInfo {
        const base = requestTimeSec * 1000.0;
        return FetchTimingInfo{
            timeOrigin: timeOriginMs,
            requestTime: base,
            fetchStart: base,
            dnsStart: if (dnsStartMs >= 0.0) base + dnsStartMs else 0.0,
            dnsEnd: if (dnsEndMs >= 0.0) base + dnsEndMs else 0.0,
            connectStart: if (connectStartMs >= 0.0) base + connectStartMs else 0.0,
            connectEnd: if (connectEndMs >= 0.0) base + connectEndMs else 0.0,
            tlsStart: if (sslStartMs >= 0.0) base + sslStartMs else 0.0,
            requestStart: if (sendStartMs >= 0.0) base + sendStartMs else base,
            responseStart: if (receiveHeadersEndMs >= 0.0) base + receiveHeadersEndMs else base,
            responseEnd: if (receiveHeadersEndMs >= 0.0) base + receiveHeadersEndMs else base,
        };
    }

    pub fn totalDurationMs(): f64 {
        if (_.responseEnd >= _.requestTime) return _.responseEnd - _.requestTime;
        return 0.0;
    }

    pub fn dnsDurationMs(): f64 {
        if (_.dnsEnd >= _.dnsStart) return _.dnsEnd - _.dnsStart;
        return 0.0;
    }

    pub fn connectDurationMs(): f64 {
        if (_.connectEnd >= _.connectStart) return _.connectEnd - _.connectStart;
        return 0.0;
    }
}

/// W3C WebDriver BiDi `network.AuthChallenge` (`scheme`, `realm`).
pub struct AuthChallengeInfo {
    pub scheme: string = "Basic";
    pub realm: string = "";
    pub isProxy: bool = false;
    pub origin: string = "";
}

/// Case-insensitive HTTP header bag with wire byte-size computation (`computeHeadersSize` in `NetworkUtils.js`).
pub struct HeaderBag {
    pub items: ManagedVec<NetworkHeader>;

    pub static fn init(): HeaderBag {
        return HeaderBag{ items: ManagedVec<NetworkHeader>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.items.deinit();
    }

    pub fn append(*_, alloc: std.mem.Allocator, name: string, value: string): void! {
        if (_.items.capacity() == 0) _.items.alloc = alloc;
        try _.items.push(NetworkHeader{ name: name, value: value });
    }

    pub fn set(*_, alloc: std.mem.Allocator, name: string, value: string): void! {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (eqIgnoreCase(_.items.items[i].name, name)) {
                _.items.items[i].value = value;
                return;
            }
            i += 1;
        }
        try _.append(alloc, name, value);
    }

    pub fn get(name: string): string? {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (eqIgnoreCase(_.items.items[i].name, name)) return _.items.items[i].value;
            i += 1;
        }
        return null;
    }

    pub fn remove(*_, name: string): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (eqIgnoreCase(_.items.items[i].name, name)) {
                * = _.items.orderedRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    /// Compute RFC-style header block size (`sum(name.len + value.len + 4)` for `": "` + `"\r\n"`).
    pub fn computeHeadersSize(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.items.items.len) {
            total += _.items.items[i].name.len + _.items.items[i].value.len + 4;
            i += 1;
        }
        return total;
    }

    /// Merge override headers onto this bag (used by `network.setExtraHeaders` / `continueRequest`).
    pub fn mergeOverrides(*_, alloc: std.mem.Allocator, overrides: []const NetworkHeader): void! {
        let i: usize = 0;
        while (i < overrides.len) {
            try _.set(alloc, overrides[i].name, overrides[i].value);
            i += 1;
        }
    }
}

/// Parse HTTP `Cookie: a=1; b=2` request header into name-value pairs (`NetworkUtils.js` `parseCookieHeader`).
pub fn parseCookieRequestHeader(alloc: std.mem.Allocator, cookieHeader: string): ManagedVec<NetworkHeader>! {
    let out = ManagedVec<NetworkHeader>.init(alloc);
    errdefer out.deinit();
    if (cookieHeader.len == 0) return out;

    let it = std.mem.splitScalar(u8, cookieHeader, ';');
    while (pairRaw := it.next()) {
        const pair = trim(pairRaw);
        if (pair.len == 0) continue;
        if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
            const name = trim(pair[0..eq]);
            const val = trim(pair[eq + 1 ..]);
            if (name.len > 0) {
                try out.push(NetworkHeader{ name: name, value: val });
            }
        }
    }
    return out;
}

/// Lifecycle state of an individual `NetworkRequestFsm` (`NetworkRequest.js`).
pub enum RequestFsmPhase {
    Init = 0,
    BeforeRequestSent = 1,
    AuthRequired = 2,
    ResponseStarted = 3,
    ResponseCompleted = 4,
    FetchError = 5,
}

/// Full per-request CDP-to-BiDi correlation & event state machine (`NetworkRequest.js`).
pub struct NetworkRequestFsm {
    pub requestId: string;
    pub fetchId: string;
    pub contextId: string;
    pub navigationId: string;
    pub url: string;
    pub method: string;
    pub destination: string;
    pub protocol: string;
    pub mimeType: string;
    pub statusCode: u16;
    pub statusText: string;
    pub fromCache: bool;
    pub isBlocked: bool;
    pub blockedPhase: InterceptPhase?;
    pub phase: RequestFsmPhase;
    pub redirectCount: u32;
    pub bodySize: usize;
    pub encodedBodySize: usize;
    pub initiator: RequestInitiator;
    pub timings: FetchTimingInfo;
    pub authChallenge: AuthChallengeInfo?;
    pub requestHeaders: HeaderBag;
    pub responseHeaders: HeaderBag;
    pub emittedEvents: ManagedVec<string>;
    pub matchedIntercepts: ManagedVec<string>;
    pub errorText: string;

    pub static fn init(requestId: string, contextId: string, url: string, method: string): NetworkRequestFsm {
        return NetworkRequestFsm{
            requestId: requestId,
            fetchId: "",
            contextId: contextId,
            navigationId: "",
            url: url,
            method: method,
            destination: "",
            protocol: "http/1.1",
            mimeType: "",
            statusCode: 0,
            statusText: "",
            fromCache: false,
            isBlocked: false,
            blockedPhase: null,
            phase: RequestFsmPhase.Init,
            redirectCount: 0,
            bodySize: 0,
            encodedBodySize: 0,
            initiator: RequestInitiator{},
            timings: FetchTimingInfo{},
            authChallenge: null,
            requestHeaders: HeaderBag.init(),
            responseHeaders: HeaderBag.init(),
            emittedEvents: ManagedVec<string>.init(std.heap.page_allocator),
            matchedIntercepts: ManagedVec<string>.init(std.heap.page_allocator),
            errorText: "",
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.requestHeaders.deinit(alloc);
        _.responseHeaders.deinit(alloc);
        _.emittedEvents.deinit();
        _.matchedIntercepts.deinit();
    }

    /// Handle CDP `Network.requestWillBeSent` -> transitions to `BeforeRequestSent`.
    pub fn onRequestWillBeSent(*_, alloc: std.mem.Allocator, isRedirect: bool, newUrl: string, timestampMs: f64): void! {
        if (isRedirect) {
            _.redirectCount += 1;
            _.url = newUrl;
        }
        _.timings.requestTime = timestampMs;
        _.phase = RequestFsmPhase.BeforeRequestSent;
        if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
        try _.emittedEvents.push("network.beforeRequestSent");
    }

    /// Handle CDP `Fetch.requestPaused` at `beforeRequestSent` or `responseStarted`.
    pub fn onFetchPaused(*_, alloc: std.mem.Allocator, fetchId: string, phase: InterceptPhase, interceptIds: []const string): void! {
        _.fetchId = fetchId;
        _.isBlocked = true;
        _.blockedPhase = phase;
        _.matchedIntercepts.clearRetainingCapacity();
        if (_.matchedIntercepts.capacity() == 0) _.matchedIntercepts.alloc = alloc;
        try _.matchedIntercepts.appendSlice(interceptIds);
    }

    /// Handle CDP `Fetch.authRequired` -> transitions to `AuthRequired` and blocks.
    pub fn onAuthRequired(*_, alloc: std.mem.Allocator, fetchId: string, challenge: AuthChallengeInfo): void! {
        _.fetchId = fetchId;
        _.authChallenge = challenge;
        _.isBlocked = true;
        _.blockedPhase = InterceptPhase.AuthRequired;
        _.phase = RequestFsmPhase.AuthRequired;
        if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
        try _.emittedEvents.push("network.authRequired");
    }

    /// Handle CDP `Network.responseReceived` -> transitions to `ResponseStarted`.
    pub fn onResponseReceived(
        *_,
        alloc: std.mem.Allocator,
        statusCode: u16,
        statusText: string,
        protocol: string,
        mimeType: string,
        fromCache: bool,
    ): void! {
        _.statusCode = statusCode;
        _.statusText = statusText;
        _.protocol = protocol;
        _.mimeType = mimeType;
        _.fromCache = fromCache;
        _.phase = RequestFsmPhase.ResponseStarted;
        if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
        try _.emittedEvents.push("network.responseStarted");
    }

    /// Handle CDP `Network.loadingFinished` -> transitions to `ResponseCompleted`.
    pub fn onLoadingFinished(*_, alloc: std.mem.Allocator, encodedBytes: usize, endTimeMs: f64): void! {
        _.encodedBodySize = encodedBytes;
        _.timings.responseEnd = endTimeMs;
        _.isBlocked = false;
        _.blockedPhase = null;
        _.phase = RequestFsmPhase.ResponseCompleted;
        if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
        try _.emittedEvents.push("network.responseCompleted");
    }

    /// Handle CDP `Network.loadingFailed` -> transitions to `FetchError`.
    pub fn onLoadingFailed(*_, alloc: std.mem.Allocator, errText: string): void! {
        _.errorText = errText;
        _.isBlocked = false;
        _.blockedPhase = null;
        _.phase = RequestFsmPhase.FetchError;
        if (_.emittedEvents.capacity() == 0) _.emittedEvents.alloc = alloc;
        try _.emittedEvents.push("network.fetchError");
    }

    /// Continue a blocked request with optional URL/method/header overrides (`network.continueRequest`).
    pub fn continueRequest(*_, alloc: std.mem.Allocator, newUrl: string, newMethod: string, extraHeaders: []const NetworkHeader): bool! {
        if (!_.isBlocked) return false;
        if (newUrl.len > 0) _.url = newUrl;
        if (newMethod.len > 0) _.method = newMethod;
        if (extraHeaders.len > 0) {
            try _.requestHeaders.mergeOverrides(alloc, extraHeaders);
        }
        _.isBlocked = false;
        _.blockedPhase = null;
        return true;
    }

    /// Format BiDi `network.ResponseData` summary JSON.
    pub fn formatResponseSummaryJson(alloc: std.mem.Allocator): []u8! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"url\":\"{s}\",\"protocol\":\"{s}\",\"status\":{d},\"statusText\":\"{s}\",\"fromCache\":{s},\"headersSize\":{d},\"bytesReceived\":{d}}}",
            .{
                _.url,
                _.protocol,
                _.statusCode,
                _.statusText,
                if (_.fromCache) "true" else "false",
                _.responseHeaders.computeHeadersSize(),
                _.encodedBodySize,
            },
        );
    }
}

/// Standard HTTP status reason phrase fallback (`NetworkUtils.js` `getStatusText`).
pub fn defaultHttpStatusText(code: u16): string {
    return switch (code) {
        200 => "OK",
        201 => "Created",
        204 => "No Content",
        301 => "Moved Permanently",
        302 => "Found",
        304 => "Not Modified",
        307 => "Temporary Redirect",
        308 => "Permanent Redirect",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        409 => "Conflict",
        429 => "Too Many Requests",
        500 => "Internal Server Error",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        504 => "Gateway Timeout",
        else => "",
    };
}
