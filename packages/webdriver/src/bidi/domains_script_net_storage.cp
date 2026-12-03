// Source: Pure-CP W3C WebDriver BiDi domains: script, network, and storage.
// packages/webdriver-bidi/src/domains_script_net_storage.cp

import { JsonValue } from "cap:json";
import { BidiError, BidiErrorCode, DEFAULT_USER_CONTEXT, bidiUserContextFromBrowserContextId } from "./types.cp";
import {
    JsonObjectBuilder,
    jsonNull,
    jsonBool,
    jsonUint,
    jsonStr,
    jsonArray,
    jsonEmptyArray,
    jsonAsExactUint,
    requiredString,
    requiredNonEmptyString,
    optionalString,
    optionalBool,
    optionalUint,
    optionalNonEmptyStringArray,
    optionalStringArray,
    BidiBytesValue,
    parseBytesValue,
    encodeBytesValue,
    eventMessageValue,
} from "./codec.cp";
import {
    validateLocalOrRemoteArgument,
    isValidRealmType,
    BidiRealmInfo,
    encodeRealmInfo,
} from "./script_values.cp";
import { BrowsingContextValidation } from "./domains_core.cp";

// ============================================================================
// 5. script domain (evaluate, callFunction, disown, addPreloadScript, removePreloadScript, getRealms)
// ============================================================================

pub fn validateScriptTarget(target_opt: JsonValue?): BrowsingContextValidation {
    const target = target_opt orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "script target must be an object") };
    };
    if (!target.isObject()) {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "script target must be an object") };
    }
    if (sb := target.get("sandbox")) {
        if (!sb.isString()) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "script target sandbox must be a string") };
        }
    }
    const ctx_val = target.get("context");
    const realm_val = target.get("realm");
    const has_ctx = ctx_val != null && ctx_val.?.isString() && ctx_val.?.str_val.len > 0;
    const has_realm = realm_val != null && realm_val.?.isString() && realm_val.?.str_val.len > 0;
    const has_sandbox = target.get("sandbox") != null && target.get("sandbox").?.isString() && target.get("sandbox").?.str_val.len > 0;

    if (has_ctx && !has_realm) return BrowsingContextValidation{ ok: true };
    if (!has_ctx && has_realm && !has_sandbox) return BrowsingContextValidation{ ok: true };
    return BrowsingContextValidation{
        ok: false,
        err: BidiError.init(.InvalidArgument, "script target must contain exactly one of context or realm; sandbox requires context"),
    };
}

pub fn validateResultOwnership(val_opt: JsonValue?): BrowsingContextValidation {
    const v = val_opt orelse return BrowsingContextValidation{ ok: true };
    const s = v.asString() orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "resultOwnership must be root or none") };
    };
    if (!std.mem.eql(u8, s, "root") && !std.mem.eql(u8, s, "none")) {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "resultOwnership must be root or none") };
    }
    return BrowsingContextValidation{ ok: true };
}

pub fn validateScriptEvaluateParams(params: JsonValue): BrowsingContextValidation {
    const expr = requiredString(params, "expression");
    if (!expr.ok) return BrowsingContextValidation{ ok: false, err: expr.err };
    const tgt = validateScriptTarget(params.get("target"));
    if (!tgt.ok) return tgt;
    const ap = optionalBool(params, "awaitPromise");
    if (!ap.ok) return BrowsingContextValidation{ ok: false, err: ap.err };
    const ua = optionalBool(params, "userActivation");
    if (!ua.ok) return BrowsingContextValidation{ ok: false, err: ua.err };
    const ro = validateResultOwnership(params.get("resultOwnership"));
    if (!ro.ok) return ro;
    return BrowsingContextValidation{ ok: true };
}

pub fn validateScriptCallFunctionParams(params: JsonValue): BrowsingContextValidation {
    const fn_decl = requiredString(params, "functionDeclaration");
    if (!fn_decl.ok) return BrowsingContextValidation{ ok: false, err: fn_decl.err };
    const tgt = validateScriptTarget(params.get("target"));
    if (!tgt.ok) return tgt;
    if (this_arg := params.get("this")) {
        const tr = validateLocalOrRemoteArgument(this_arg, 0);
        if (!tr.ok) return BrowsingContextValidation{ ok: false, err: tr.err };
    }
    if (args_val := params.get("arguments")) {
        const arr = args_val.asArray() orelse {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "arguments must be an array") };
        };
        for (item of arr) {
            const ar = validateLocalOrRemoteArgument(item, 0);
            if (!ar.ok) return BrowsingContextValidation{ ok: false, err: ar.err };
        }
    }
    const ap = optionalBool(params, "awaitPromise");
    if (!ap.ok) return BrowsingContextValidation{ ok: false, err: ap.err };
    const ua = optionalBool(params, "userActivation");
    if (!ua.ok) return BrowsingContextValidation{ ok: false, err: ua.err };
    const ro = validateResultOwnership(params.get("resultOwnership"));
    if (!ro.ok) return ro;
    return BrowsingContextValidation{ ok: true };
}

pub fn validateScriptDisownParams(allocator: std.mem.Allocator, params: JsonValue): BrowsingContextValidation! {
    const tgt = validateScriptTarget(params.get("target"));
    if (!tgt.ok) return tgt;
    const handles = try optionalStringArray(allocator, params, "handles");
    if (!handles.ok || !handles.has_value) {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "handles must be an array of strings") };
    }
    return BrowsingContextValidation{ ok: true };
}

pub fn validateScriptAddPreloadParams(allocator: std.mem.Allocator, params: JsonValue): BrowsingContextValidation! {
    const fn_decl = requiredString(params, "functionDeclaration");
    if (!fn_decl.ok) return BrowsingContextValidation{ ok: false, err: fn_decl.err };
    if (params.get("contexts") != null && params.get("userContexts") != null) {
        return BrowsingContextValidation{
            ok: false,
            err: BidiError.init(.InvalidArgument, "script.addPreloadScript cannot specify both contexts and userContexts"),
        };
    }
    const ctxs = try optionalNonEmptyStringArray(allocator, params, "contexts");
    if (!ctxs.ok) return BrowsingContextValidation{ ok: false, err: ctxs.err };
    const uctxs = try optionalNonEmptyStringArray(allocator, params, "userContexts");
    if (!uctxs.ok) return BrowsingContextValidation{ ok: false, err: uctxs.err };
    const sb = optionalString(params, "sandbox");
    if (!sb.ok) return BrowsingContextValidation{ ok: false, err: sb.err };
    return BrowsingContextValidation{ ok: true };
}

pub fn validateScriptRemovePreloadParams(params: JsonValue): BrowsingContextValidation {
    const sc = requiredNonEmptyString(params, "script");
    if (!sc.ok) return BrowsingContextValidation{ ok: false, err: sc.err };
    return BrowsingContextValidation{ ok: true };
}

pub fn validateScriptGetRealmsParams(params: JsonValue): BrowsingContextValidation {
    const ctx = optionalString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    const rt = optionalString(params, "type");
    if (!rt.ok) return BrowsingContextValidation{ ok: false, err: rt.err };
    if (t := rt.value) {
        if (!isValidRealmType(t)) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "script.getRealms type must be a valid realm type") };
        }
    }
    return BrowsingContextValidation{ ok: true };
}

// script event builders
pub fn buildScriptMessageEvent(
    allocator: std.mem.Allocator,
    channel: []const u8,
    data: JsonValue,
    realm: []const u8,
    context: ([]const u8)?,
): JsonValue! {
    let src = JsonObjectBuilder.init(allocator);
    try src.putStr("realm", realm);
    if (ctx := context) { try src.putStr("context", ctx); }
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("channel", channel);
    try b.put("data", data);
    try b.put("source", try src.build());
    return try eventMessageValue(allocator, "script.message", try b.build());
}

pub fn buildScriptRealmCreatedEvent(allocator: std.mem.Allocator, info: BidiRealmInfo): JsonValue! {
    const payload = try encodeRealmInfo(allocator, info);
    return try eventMessageValue(allocator, "script.realmCreated", payload);
}

pub fn buildScriptRealmDestroyedEvent(allocator: std.mem.Allocator, realm: []const u8): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("realm", realm);
    return try eventMessageValue(allocator, "script.realmDestroyed", try b.build());
}

// ============================================================================
// 6. network domain (addIntercept, removeIntercept, continueRequest, continueResponse, failRequest, provideResponse)
// ============================================================================

pub fn isValidInterceptPhase(phase: []const u8): bool {
    return std.mem.eql(u8, phase, "beforeRequestSent")
        || std.mem.eql(u8, phase, "responseStarted")
        || std.mem.eql(u8, phase, "authRequired");
}

pub fn validateNetworkHeaders(val_opt: JsonValue?): BrowsingContextValidation {
    const val = val_opt orelse return BrowsingContextValidation{ ok: true };
    const arr = val.asArray() orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "headers must be an array") };
    };
    for (item of arr) {
        if (!item.isObject()) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "header entry must be an object") };
        }
        const name = requiredNonEmptyString(item, "name");
        if (!name.ok) return BrowsingContextValidation{ ok: false, err: name.err };
        const hv = item.get("value") orelse {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "header.value is required") };
        };
        const bv = parseBytesValue(hv);
        if (!bv.ok) return BrowsingContextValidation{ ok: false, err: bv.err };
    }
    return BrowsingContextValidation{ ok: true };
}

pub fn validateNetworkAddInterceptParams(allocator: std.mem.Allocator, params: JsonValue): BrowsingContextValidation! {
    const phases_val = params.get("phases") orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "phases array is required") };
    };
    const phases = phases_val.asArray() orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "phases must be an array") };
    };
    if (phases.len == 0) {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "phases must not be empty") };
    }
    for (p of phases) {
        const ps = p.asString() orelse {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "phase must be a string") };
        };
        if (!isValidInterceptPhase(ps)) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "invalid intercept phase") };
        }
    }
    const ctxs = try optionalNonEmptyStringArray(allocator, params, "contexts");
    if (!ctxs.ok) return BrowsingContextValidation{ ok: false, err: ctxs.err };
    if (pats := params.get("urlPatterns")) {
        const parr = pats.asArray() orelse {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "urlPatterns must be an array") };
        };
        for (pat of parr) {
            if (!pat.isObject()) {
                return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "urlPattern must be an object") };
            }
            const pt = requiredNonEmptyString(pat, "type");
            if (!pt.ok) return BrowsingContextValidation{ ok: false, err: pt.err };
            if (!std.mem.eql(u8, pt.value, "string") && !std.mem.eql(u8, pt.value, "pattern")) {
                return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "urlPattern type must be string or pattern") };
            }
        }
    }
    return BrowsingContextValidation{ ok: true };
}

pub fn validateNetworkRemoveInterceptParams(params: JsonValue): BrowsingContextValidation {
    const id = requiredNonEmptyString(params, "intercept");
    if (!id.ok) return BrowsingContextValidation{ ok: false, err: id.err };
    return BrowsingContextValidation{ ok: true };
}

pub fn validateNetworkContinueRequestParams(params: JsonValue): BrowsingContextValidation {
    const req = requiredNonEmptyString(params, "request");
    if (!req.ok) return BrowsingContextValidation{ ok: false, err: req.err };
    const method = optionalString(params, "method");
    if (!method.ok) return BrowsingContextValidation{ ok: false, err: method.err };
    const url = optionalString(params, "url");
    if (!url.ok) return BrowsingContextValidation{ ok: false, err: url.err };
    const hdrs = validateNetworkHeaders(params.get("headers"));
    if (!hdrs.ok) return hdrs;
    if (body := params.get("body")) {
        const bv = parseBytesValue(body);
        if (!bv.ok) return BrowsingContextValidation{ ok: false, err: bv.err };
    }
    return BrowsingContextValidation{ ok: true };
}

pub fn validateNetworkContinueResponseParams(params: JsonValue): BrowsingContextValidation {
    const req = requiredNonEmptyString(params, "request");
    if (!req.ok) return BrowsingContextValidation{ ok: false, err: req.err };
    const hdrs = validateNetworkHeaders(params.get("headers"));
    if (!hdrs.ok) return hdrs;
    const sc = optionalUint(params, "statusCode");
    if (!sc.ok) return BrowsingContextValidation{ ok: false, err: sc.err };
    const rp = optionalString(params, "reasonPhrase");
    if (!rp.ok) return BrowsingContextValidation{ ok: false, err: rp.err };
    return BrowsingContextValidation{ ok: true };
}

pub fn validateNetworkFailRequestParams(params: JsonValue): BrowsingContextValidation {
    const req = requiredNonEmptyString(params, "request");
    if (!req.ok) return BrowsingContextValidation{ ok: false, err: req.err };
    return BrowsingContextValidation{ ok: true };
}

pub fn validateNetworkProvideResponseParams(params: JsonValue): BrowsingContextValidation {
    const req = requiredNonEmptyString(params, "request");
    if (!req.ok) return BrowsingContextValidation{ ok: false, err: req.err };
    const hdrs = validateNetworkHeaders(params.get("headers"));
    if (!hdrs.ok) return hdrs;
    const sc = optionalUint(params, "statusCode");
    if (!sc.ok) return BrowsingContextValidation{ ok: false, err: sc.err };
    const rp = optionalString(params, "reasonPhrase");
    if (!rp.ok) return BrowsingContextValidation{ ok: false, err: rp.err };
    if (body := params.get("body")) {
        const bv = parseBytesValue(body);
        if (!bv.ok) return BrowsingContextValidation{ ok: false, err: bv.err };
    }
    return BrowsingContextValidation{ ok: true };
}

// network event builders
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiNetworkRequestData {
    request: []const u8 = "",
    url: []const u8 = "",
    method: []const u8 = "GET",
    headers_size: u64 = 0,
    body_size: u64 = 0,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiNetworkResponseData {
    url: []const u8 = "",
    protocol: []const u8 = "http/1.1",
    status: u64 = 200,
    status_text: []const u8 = "OK",
    from_cache: bool = false,
    mime_type: []const u8 = "text/html",
    bytes_received: u64 = 0,
    headers_size: u64 = 0,
    body_size: u64 = 0,
}

pub fn encodeNetworkRequestData(allocator: std.mem.Allocator, req: BidiNetworkRequestData): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("request", req.request);
    try b.putStr("url", req.url);
    try b.putStr("method", req.method);
    try b.put("headers", jsonEmptyArray());
    try b.put("cookies", jsonEmptyArray());
    try b.putUint("headersSize", req.headers_size);
    try b.putUint("bodySize", req.body_size);
    return try b.build();
}

pub fn encodeNetworkResponseData(allocator: std.mem.Allocator, resp: BidiNetworkResponseData): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("url", resp.url);
    try b.putStr("protocol", resp.protocol);
    try b.putUint("status", resp.status);
    try b.putStr("statusText", resp.status_text);
    try b.putBool("fromCache", resp.from_cache);
    try b.put("headers", jsonEmptyArray());
    try b.putStr("mimeType", resp.mime_type);
    try b.putUint("bytesReceived", resp.bytes_received);
    try b.putUint("headersSize", resp.headers_size);
    try b.putUint("bodySize", resp.body_size);
    return try b.build();
}

pub fn buildNetworkEvent(
    allocator: std.mem.Allocator,
    method: []const u8,
    context: ([]const u8)?,
    is_blocked: bool,
    navigation: ([]const u8)?,
    redirect_count: u64,
    request: BidiNetworkRequestData,
    response: BidiNetworkResponseData?,
    error_text: ([]const u8)?,
    timestamp_ms: u64,
): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    if (ctx := context) {
        try b.putStr("context", ctx);
    } else {
        try b.putNull("context");
    }
    try b.putBool("isBlocked", is_blocked);
    if (nav := navigation) {
        try b.putStr("navigation", nav);
    } else {
        try b.putNull("navigation");
    }
    try b.putUint("redirectCount", redirect_count);
    try b.put("request", try encodeNetworkRequestData(allocator, request));
    try b.putUint("timestamp", timestamp_ms);
    if (resp := response) {
        try b.put("response", try encodeNetworkResponseData(allocator, resp));
    }
    if (et := error_text) {
        try b.putStr("errorText", et);
    }
    return try eventMessageValue(allocator, method, try b.build());
}

// ============================================================================
// 7. storage domain (getCookies, setCookie, deleteCookies + PartitionDescriptor)
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PartitionDescriptorKind {
    Default,
    Context,
    StorageKey,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiPartitionDescriptor {
    kind: PartitionDescriptorKind = .Default,
    context: ([]const u8)? = null,
    user_context: ([]const u8)? = null,
    source_origin: ([]const u8)? = null,
    has_cross_site_ancestor: bool? = null,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PartitionParseResult {
    ok: bool = false,
    partition: BidiPartitionDescriptor = .{},
    err: BidiError = .{},
}

pub fn isValidSameSite(s: []const u8): bool {
    return std.mem.eql(u8, s, "none")
        || std.mem.eql(u8, s, "lax")
        || std.mem.eql(u8, s, "strict")
        || std.mem.eql(u8, s, "default");
}

pub fn parsePartitionDescriptor(val_opt: JsonValue?): PartitionParseResult {
    const val = val_opt orelse {
        return PartitionParseResult{ ok: true, partition: BidiPartitionDescriptor{ kind: .Default } };
    };
    if (!val.isObject()) {
        return PartitionParseResult{ ok: false, err: BidiError.init(.InvalidArgument, "partition must be an object") };
    }
    const t_res = requiredNonEmptyString(val, "type");
    if (!t_res.ok) return PartitionParseResult{ ok: false, err: t_res.err };
    if (std.mem.eql(u8, t_res.value, "context")) {
        const ctx = requiredNonEmptyString(val, "context");
        if (!ctx.ok) return PartitionParseResult{ ok: false, err: ctx.err };
        return PartitionParseResult{
            ok: true,
            partition: BidiPartitionDescriptor{
                kind: .Context,
                context: ctx.value,
            },
        };
    }
    if (std.mem.eql(u8, t_res.value, "storageKey")) {
        const uctx = optionalString(val, "userContext");
        if (!uctx.ok) return PartitionParseResult{ ok: false, err: uctx.err };
        const origin = optionalString(val, "sourceOrigin");
        if (!origin.ok) return PartitionParseResult{ ok: false, err: origin.err };
        if (orig := origin.value) {
            if (std.mem.indexOf(u8, orig, "://") == null) {
                return PartitionParseResult{
                    ok: false,
                    err: BidiError.init(.InvalidArgument, "sourceOrigin must be a valid absolute URL"),
                };
            }
        }
        const xsite = optionalBool(val, "goog:hasCrossSiteAncestor");
        if (!xsite.ok) return PartitionParseResult{ ok: false, err: xsite.err };
        return PartitionParseResult{
            ok: true,
            partition: BidiPartitionDescriptor{
                kind: .StorageKey,
                user_context: uctx.value,
                source_origin: origin.value,
                has_cross_site_ancestor: xsite.value,
            },
        };
    }
    return PartitionParseResult{
        ok: false,
        err: BidiError.init(.InvalidArgument, "partition type must be context or storageKey"),
    };
}

pub fn validateCookieFilter(val_opt: JsonValue?): BrowsingContextValidation {
    const val = val_opt orelse return BrowsingContextValidation{ ok: true };
    if (!val.isObject()) {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "filter must be an object") };
    }
    const name = optionalString(val, "name");
    if (!name.ok) return BrowsingContextValidation{ ok: false, err: name.err };
    if (v := val.get("value")) {
        const bv = parseBytesValue(v);
        if (!bv.ok) return BrowsingContextValidation{ ok: false, err: bv.err };
    }
    const domain = optionalString(val, "domain");
    if (!domain.ok) return BrowsingContextValidation{ ok: false, err: domain.err };
    const path = optionalString(val, "path");
    if (!path.ok) return BrowsingContextValidation{ ok: false, err: path.err };
    const secure = optionalBool(val, "secure");
    if (!secure.ok) return BrowsingContextValidation{ ok: false, err: secure.err };
    const http_only = optionalBool(val, "httpOnly");
    if (!http_only.ok) return BrowsingContextValidation{ ok: false, err: http_only.err };
    const ss = optionalString(val, "sameSite");
    if (!ss.ok) return BrowsingContextValidation{ ok: false, err: ss.err };
    if (s := ss.value) {
        if (!isValidSameSite(s)) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "sameSite must be none, lax, strict, or default") };
        }
    }
    const sz = optionalUint(val, "size");
    if (!sz.ok) return BrowsingContextValidation{ ok: false, err: sz.err };
    const exp = optionalUint(val, "expiry");
    if (!exp.ok) return BrowsingContextValidation{ ok: false, err: exp.err };
    return BrowsingContextValidation{ ok: true };
}

pub fn validateStorageGetCookiesParams(params: JsonValue): BrowsingContextValidation {
    const part = parsePartitionDescriptor(params.get("partition"));
    if (!part.ok) return BrowsingContextValidation{ ok: false, err: part.err };
    return validateCookieFilter(params.get("filter"));
}

pub fn validateStorageDeleteCookiesParams(params: JsonValue): BrowsingContextValidation {
    const part = parsePartitionDescriptor(params.get("partition"));
    if (!part.ok) return BrowsingContextValidation{ ok: false, err: part.err };
    return validateCookieFilter(params.get("filter"));
}

pub fn validateStorageSetCookieParams(params: JsonValue): BrowsingContextValidation {
    const part = parsePartitionDescriptor(params.get("partition"));
    if (!part.ok) return BrowsingContextValidation{ ok: false, err: part.err };
    if (part.partition.kind == .StorageKey
        && part.partition.source_origin == null
        && part.partition.has_cross_site_ancestor != null)
    {
        return BrowsingContextValidation{
            ok: false,
            err: BidiError.init(.UnableToSetCookie, "Cannot set goog:hasCrossSiteAncestor without sourceOrigin"),
        };
    }
    const cookie = params.get("cookie") orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "cookie must be an object") };
    };
    if (!cookie.isObject()) {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "cookie must be an object") };
    }
    const name = requiredString(cookie, "name");
    if (!name.ok) return BrowsingContextValidation{ ok: false, err: name.err };
    const val = cookie.get("value") orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "cookie.value is required") };
    };
    const bv = parseBytesValue(val);
    if (!bv.ok) return BrowsingContextValidation{ ok: false, err: bv.err };
    const domain = requiredNonEmptyString(cookie, "domain");
    if (!domain.ok) return BrowsingContextValidation{ ok: false, err: domain.err };
    const path = optionalString(cookie, "path");
    if (!path.ok) return BrowsingContextValidation{ ok: false, err: path.err };
    const secure = optionalBool(cookie, "secure");
    if (!secure.ok) return BrowsingContextValidation{ ok: false, err: secure.err };
    const http_only = optionalBool(cookie, "httpOnly");
    if (!http_only.ok) return BrowsingContextValidation{ ok: false, err: http_only.err };
    const ss = optionalString(cookie, "sameSite");
    if (!ss.ok) return BrowsingContextValidation{ ok: false, err: ss.err };
    if (s := ss.value) {
        if (!isValidSameSite(s)) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "sameSite must be none, lax, strict, or default") };
        }
    }
    const exp = optionalUint(cookie, "expiry");
    if (!exp.ok) return BrowsingContextValidation{ ok: false, err: exp.err };
    return BrowsingContextValidation{ ok: true };
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiCookie {
    name: []const u8 = "",
    value: BidiBytesValue = .{},
    domain: []const u8 = "",
    path: []const u8 = "/",
    size: u64 = 0,
    http_only: bool = false,
    secure: bool = false,
    same_site: []const u8 = "none",
    expiry: u64? = null,
}

pub fn encodeBidiCookie(allocator: std.mem.Allocator, c: BidiCookie): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("name", c.name);
    try b.put("value", try encodeBytesValue(allocator, c.value));
    try b.putStr("domain", c.domain);
    try b.putStr("path", c.path);
    const sz = if (c.size > 0) c.size else ((c.name.len + c.value.value.len) as u64);
    try b.putUint("size", sz);
    try b.putBool("httpOnly", c.http_only);
    try b.putBool("secure", c.secure);
    try b.putStr("sameSite", c.same_site);
    if (exp := c.expiry) {
        try b.putUint("expiry", exp);
    }
    return try b.build();
}

pub fn encodePartitionKey(allocator: std.mem.Allocator, part: BidiPartitionDescriptor): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("userContext", bidiUserContextFromBrowserContextId(part.user_context));
    if (orig := part.source_origin) {
        try b.putStr("sourceOrigin", orig);
    }
    if (xa := part.has_cross_site_ancestor) {
        try b.putBool("goog:hasCrossSiteAncestor", xa);
    }
    return try b.build();
}
