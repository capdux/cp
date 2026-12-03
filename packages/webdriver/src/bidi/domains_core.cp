// Source: Pure-CP W3C WebDriver BiDi domains: session, browsingContext, input, and log.
// packages/webdriver-bidi/src/domains_core.cp

import { JsonValue } from "cap:json";
import {
    BidiError,
    BidiErrorCode,
    BidiProtocolRegistry,
    DEFAULT_USER_CONTEXT,
    bidiUserContextFromBrowserContextId,
} from "./types.cp";
import {
    JsonObjectBuilder,
    jsonNull,
    jsonBool,
    jsonUint,
    jsonStr,
    jsonArray,
    jsonEmptyArray,
    jsonAsExactUint,
    jsonAsExactInt,
    requiredString,
    requiredNonEmptyString,
    optionalString,
    optionalNullableString,
    optionalBool,
    optionalUint,
    requiredInt,
    requiredNonEmptyStringArray,
    optionalNonEmptyStringArray,
    eventMessageValue,
} from "./codec.cp";
import { BidiStackTrace, encodeStackTrace } from "./script_values.cp";

// ============================================================================
// 1. session domain (status, new, end, subscribe, unsubscribe)
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SessionStatusResult {
    ready: bool = true,
    message: []const u8 = "",
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SessionSubscribeParams {
    events: [][]const u8 = [],
    contexts: [][]const u8 = [],
    user_contexts: [][]const u8 = [],
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SessionSubscribeParseResult {
    ok: bool = false,
    params: SessionSubscribeParams = .{},
    err: BidiError = .{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SessionUnsubscribeParams {
    by_subscriptions: bool = false,
    subscriptions: [][]const u8 = [],
    events: [][]const u8 = [],
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SessionUnsubscribeParseResult {
    ok: bool = false,
    params: SessionUnsubscribeParams = .{},
    err: BidiError = .{},
}

pub fn parseSessionSubscribeParams(allocator: std.mem.Allocator, params: JsonValue): SessionSubscribeParseResult! {
    const ev_res = try requiredNonEmptyStringArray(allocator, params, "events");
    if (!ev_res.ok) return SessionSubscribeParseResult{ ok: false, err: ev_res.err };
    for (ev of ev_res.values) {
        if (!BidiProtocolRegistry.isSupportedEventName(ev)) {
            return SessionSubscribeParseResult{
                ok: false,
                err: BidiError.init(.InvalidArgument, "unknown event in session.subscribe"),
            };
        }
    }
    const ctx_res = try optionalNonEmptyStringArray(allocator, params, "contexts");
    if (!ctx_res.ok) return SessionSubscribeParseResult{ ok: false, err: ctx_res.err };
    const uctx_res = try optionalNonEmptyStringArray(allocator, params, "userContexts");
    if (!uctx_res.ok) return SessionSubscribeParseResult{ ok: false, err: uctx_res.err };
    if (ctx_res.has_value && uctx_res.has_value) {
        return SessionSubscribeParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "contexts and userContexts cannot both be specified"),
        };
    }
    return SessionSubscribeParseResult{
        ok: true,
        params: SessionSubscribeParams{
            events: ev_res.values,
            contexts: ctx_res.values,
            user_contexts: uctx_res.values,
        },
    };
}

pub fn parseSessionUnsubscribeParams(allocator: std.mem.Allocator, params: JsonValue): SessionUnsubscribeParseResult! {
    const has_events = params.get("events") != null;
    const has_subs = params.get("subscriptions") != null;
    if (!has_events && !has_subs) {
        return SessionUnsubscribeParseResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "either events or subscriptions must be specified"),
        };
    }
    if (has_subs) {
        const sub_res = try requiredNonEmptyStringArray(allocator, params, "subscriptions");
        if (!sub_res.ok) return SessionUnsubscribeParseResult{ ok: false, err: sub_res.err };
        return SessionUnsubscribeParseResult{
            ok: true,
            params: SessionUnsubscribeParams{
                by_subscriptions: true,
                subscriptions: sub_res.values,
            },
        };
    }
    const ev_res = try requiredNonEmptyStringArray(allocator, params, "events");
    if (!ev_res.ok) return SessionUnsubscribeParseResult{ ok: false, err: ev_res.err };
    for (ev of ev_res.values) {
        if (!BidiProtocolRegistry.isSupportedEventName(ev)) {
            return SessionUnsubscribeParseResult{
                ok: false,
                err: BidiError.init(.InvalidArgument, "unknown event in session.unsubscribe"),
            };
        }
    }
    return SessionUnsubscribeParseResult{
        ok: true,
        params: SessionUnsubscribeParams{
            by_subscriptions: false,
            events: ev_res.values,
        },
    };
}

// ============================================================================
// 2. browsingContext domain
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ReadinessState {
    None,
    Interactive,
    Complete,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .None => "none",
            .Interactive => "interactive",
            .Complete => "complete",
        };
    }

    pub static fn fromStr(s: []const u8): ReadinessState? {
        if (std.mem.eql(u8, s, "none")) return .None;
        if (std.mem.eql(u8, s, "interactive")) return .Interactive;
        if (std.mem.eql(u8, s, "complete")) return .Complete;
        return null;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CreateContextType {
    Tab,
    Window,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Tab => "tab",
            .Window => "window",
        };
    }

    pub static fn fromStr(s: []const u8): CreateContextType? {
        if (std.mem.eql(u8, s, "tab")) return .Tab;
        if (std.mem.eql(u8, s, "window")) return .Window;
        return null;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BrowsingContextInfo {
    context: []const u8 = "",
    url: []const u8 = "about:blank",
    client_window: []const u8 = "",
    original_opener: ([]const u8)? = null,
    parent: ([]const u8)? = null,
    include_parent: bool = true,
    user_context: []const u8 = DEFAULT_USER_CONTEXT,
    children: []JsonValue = [],
    children_null: bool = false,
}

pub fn encodeBrowsingContextInfo(allocator: std.mem.Allocator, info: BrowsingContextInfo): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    if (info.children_null) {
        try b.putNull("children");
    } else {
        try b.put("children", jsonArray(info.children));
    }
    try b.putStr("clientWindow", if (info.client_window.len > 0) info.client_window else info.context);
    try b.putStr("context", info.context);
    if (op := info.original_opener) {
        try b.putStr("originalOpener", op);
    } else {
        try b.putNull("originalOpener");
    }
    if (info.include_parent) {
        if (p := info.parent) {
            try b.putStr("parent", p);
        } else {
            try b.putNull("parent");
        }
    }
    try b.putStr("url", info.url);
    try b.putStr("userContext", bidiUserContextFromBrowserContextId(info.user_context));
    return try b.build();
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GetTreeParams {
    max_depth: u64? = null,
    root: ([]const u8)? = null,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CreateContextParams {
    create_type: CreateContextType = .Tab,
    reference_context: ([]const u8)? = null,
    background: bool = false,
    user_context: ([]const u8)? = null,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NavigateParams {
    context: []const u8 = "",
    url: []const u8 = "",
    wait: ReadinessState = .None,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReloadParams {
    context: []const u8 = "",
    ignore_cache: bool? = null,
    wait: ReadinessState = .None,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CloseContextParams {
    context: []const u8 = "",
    prompt_unload: bool = false,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ActivateContextParams {
    context: []const u8 = "",
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TraverseHistoryParams {
    context: []const u8 = "",
    delta: i64 = 0,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ViewportSize {
    width: u64 = 0,
    height: u64 = 0,
}

@[Copy, Clone, PartialEq, Debug, Hash]
pub struct SetViewportParams {
    context: ([]const u8)? = null,
    viewport: ViewportSize? = null,
    viewport_explicit_null: bool = false,
    device_pixel_ratio: f64? = null,
    user_contexts: [][]const u8 = [],
}

@[Copy, Clone, PartialEq, Debug, Hash]
pub struct CaptureScreenshotParams {
    context: []const u8 = "",
    origin: []const u8 = "viewport",
    format_type: ([]const u8)? = null,
    format_quality: f64? = null,
}

@[Copy, Clone, PartialEq, Debug, Hash]
pub struct PrintParams {
    context: []const u8 = "",
    background: bool = false,
    landscape: bool = false,
    scale: f64 = 1.0,
    shrink_to_fit: bool = true,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LocateNodesParams {
    context: []const u8 = "",
    locator_type: []const u8 = "",
    locator_value: []const u8 = "",
    max_node_count: u64? = null,
    serialization_max_dom_depth: u64? = null,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BrowsingContextValidation {
    ok: bool = false,
    err: BidiError = .{},
}

pub fn validateGetTreeParams(params: JsonValue): BrowsingContextValidation {
    const md = optionalUint(params, "maxDepth");
    if (!md.ok) return BrowsingContextValidation{ ok: false, err: md.err };
    const root = optionalString(params, "root");
    if (!root.ok) return BrowsingContextValidation{ ok: false, err: root.err };
    if (r := root.value) {
        if (r.len == 0) return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "root must be non-empty") };
    }
    return BrowsingContextValidation{ ok: true };
}

pub fn validateCreateContextParams(params: JsonValue): BrowsingContextValidation {
    const t = requiredNonEmptyString(params, "type");
    if (!t.ok) return BrowsingContextValidation{ ok: false, err: t.err };
    if (CreateContextType.fromStr(t.value) == null) {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "type must be tab or window") };
    }
    const bg = optionalBool(params, "background");
    if (!bg.ok) return BrowsingContextValidation{ ok: false, err: bg.err };
    const ref_ctx = optionalString(params, "referenceContext");
    if (!ref_ctx.ok) return BrowsingContextValidation{ ok: false, err: ref_ctx.err };
    const uctx = optionalString(params, "userContext");
    if (!uctx.ok) return BrowsingContextValidation{ ok: false, err: uctx.err };
    return BrowsingContextValidation{ ok: true };
}

pub fn validateNavigateParams(params: JsonValue): BrowsingContextValidation {
    const ctx = requiredNonEmptyString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    const url = requiredNonEmptyString(params, "url");
    if (!url.ok) return BrowsingContextValidation{ ok: false, err: url.err };
    const wait = optionalString(params, "wait");
    if (!wait.ok) return BrowsingContextValidation{ ok: false, err: wait.err };
    if (w := wait.value) {
        if (ReadinessState.fromStr(w) == null) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "wait must be none, interactive, or complete") };
        }
    }
    return BrowsingContextValidation{ ok: true };
}

pub fn validateReloadParams(params: JsonValue): BrowsingContextValidation {
    const ctx = requiredNonEmptyString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    const ic = optionalBool(params, "ignoreCache");
    if (!ic.ok) return BrowsingContextValidation{ ok: false, err: ic.err };
    const wait = optionalString(params, "wait");
    if (!wait.ok) return BrowsingContextValidation{ ok: false, err: wait.err };
    if (w := wait.value) {
        if (ReadinessState.fromStr(w) == null) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "wait must be none, interactive, or complete") };
        }
    }
    return BrowsingContextValidation{ ok: true };
}

pub fn validateCloseContextParams(params: JsonValue): BrowsingContextValidation {
    const ctx = requiredNonEmptyString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    const pu = optionalBool(params, "promptUnload");
    if (!pu.ok) return BrowsingContextValidation{ ok: false, err: pu.err };
    return BrowsingContextValidation{ ok: true };
}

pub fn validateActivateContextParams(params: JsonValue): BrowsingContextValidation {
    const ctx = requiredNonEmptyString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    return BrowsingContextValidation{ ok: true };
}

pub fn validateTraverseHistoryParams(params: JsonValue): BrowsingContextValidation {
    const ctx = requiredNonEmptyString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    const delta = requiredInt(params, "delta");
    if (!delta.ok) return BrowsingContextValidation{ ok: false, err: delta.err };
    return BrowsingContextValidation{ ok: true };
}

pub fn validateSetViewportParams(params: JsonValue): BrowsingContextValidation {
    const ctx = optionalString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    if (vp := params.get("viewport")) {
        if (!vp.isNull()) {
            if (!vp.isObject()) {
                return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "viewport must be an object or null") };
            }
            const w_val = vp.get("width") orelse {
                return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "viewport.width is required") };
            };
            const h_val = vp.get("height") orelse {
                return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "viewport.height is required") };
            };
            if (jsonAsExactUint(w_val) == null || jsonAsExactUint(h_val) == null) {
                return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "viewport dimensions must be uint") };
            }
        }
    }
    if (dpr := params.get("devicePixelRatio")) {
        if (!dpr.isNull()) {
            const n = dpr.asNumber() orelse {
                return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "devicePixelRatio must be a positive number or null") };
            };
            if (n <= 0.0 || std.math.isNan(n) || std.math.isInf(n)) {
                return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "devicePixelRatio must be > 0") };
            }
        }
    }
    return BrowsingContextValidation{ ok: true };
}

pub fn validateCaptureScreenshotParams(params: JsonValue): BrowsingContextValidation {
    const ctx = requiredNonEmptyString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    const origin = optionalString(params, "origin");
    if (!origin.ok) return BrowsingContextValidation{ ok: false, err: origin.err };
    if (o := origin.value) {
        if (!std.mem.eql(u8, o, "viewport") && !std.mem.eql(u8, o, "document")) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "origin must be viewport or document") };
        }
    }
    if (fmt := params.get("format")) {
        if (!fmt.isObject()) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "format must be an object") };
        }
        const ft = requiredNonEmptyString(fmt, "type");
        if (!ft.ok) return BrowsingContextValidation{ ok: false, err: ft.err };
        if (q := fmt.get("quality")) {
            const qn = q.asNumber() orelse {
                return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "format.quality must be a number in [0, 1]") };
            };
            if (qn < 0.0 || qn > 1.0 || std.math.isNan(qn)) {
                return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "format.quality must be in [0, 1]") };
            }
        }
    }
    return BrowsingContextValidation{ ok: true };
}

pub fn validatePrintParams(params: JsonValue): BrowsingContextValidation {
    const ctx = requiredNonEmptyString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    const bg = optionalBool(params, "background");
    if (!bg.ok) return BrowsingContextValidation{ ok: false, err: bg.err };
    const stf = optionalBool(params, "shrinkToFit");
    if (!stf.ok) return BrowsingContextValidation{ ok: false, err: stf.err };
    const orient = optionalString(params, "orientation");
    if (!orient.ok) return BrowsingContextValidation{ ok: false, err: orient.err };
    if (o := orient.value) {
        if (!std.mem.eql(u8, o, "portrait") && !std.mem.eql(u8, o, "landscape")) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "orientation must be portrait or landscape") };
        }
    }
    if (sc := params.get("scale")) {
        const sn = sc.asNumber() orelse {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "scale must be a number in [0.1, 2.0]") };
        };
        if (sn < 0.1 || sn > 2.0 || std.math.isNan(sn)) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "scale must be in [0.1, 2.0]") };
        }
    }
    return BrowsingContextValidation{ ok: true };
}

pub fn validateLocateNodesParams(params: JsonValue): BrowsingContextValidation {
    const ctx = requiredNonEmptyString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    const loc = params.get("locator") orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "locator is required") };
    };
    if (!loc.isObject()) {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "locator must be an object") };
    }
    const lt = requiredNonEmptyString(loc, "type");
    if (!lt.ok) return BrowsingContextValidation{ ok: false, err: lt.err };
    const t = lt.value;
    if (!std.mem.eql(u8, t, "css")
        && !std.mem.eql(u8, t, "xpath")
        && !std.mem.eql(u8, t, "innerText")
        && !std.mem.eql(u8, t, "accessibility")
        && !std.mem.eql(u8, t, "context"))
    {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "unsupported locator type") };
    }
    if (loc.get("value") == null) {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "locator.value is required") };
    }
    const max_c = optionalUint(params, "maxNodeCount");
    if (!max_c.ok) return BrowsingContextValidation{ ok: false, err: max_c.err };
    if (mc := max_c.value) {
        if (mc == 0) return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "maxNodeCount must be >= 1") };
    }
    return BrowsingContextValidation{ ok: true };
}

// browsingContext event builders
pub fn buildBrowsingContextCreatedEvent(allocator: std.mem.Allocator, info: BrowsingContextInfo): JsonValue! {
    const payload = try encodeBrowsingContextInfo(allocator, info);
    return try eventMessageValue(allocator, "browsingContext.contextCreated", payload);
}

pub fn buildBrowsingContextDestroyedEvent(allocator: std.mem.Allocator, info: BrowsingContextInfo): JsonValue! {
    const payload = try encodeBrowsingContextInfo(allocator, info);
    return try eventMessageValue(allocator, "browsingContext.contextDestroyed", payload);
}

pub fn buildBrowsingContextNavigationEvent(
    allocator: std.mem.Allocator,
    method: []const u8,
    context: []const u8,
    navigation: ([]const u8)?,
    url: []const u8,
    timestamp_ms: u64,
): JsonValue! {
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("context", context);
    if (nav := navigation) {
        try b.putStr("navigation", nav);
    } else {
        try b.putNull("navigation");
    }
    try b.putUint("timestamp", timestamp_ms);
    try b.putStr("url", url);
    return try eventMessageValue(allocator, method, try b.build());
}

// ============================================================================
// 3. input domain (performActions, releaseActions, setFiles)
// ============================================================================

pub fn validateInputPerformActionsParams(params: JsonValue): BrowsingContextValidation {
    const ctx = requiredNonEmptyString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    const actions = params.get("actions") orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "actions array is required") };
    };
    const arr = actions.asArray() orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "actions must be an array") };
    };
    for (src of arr) {
        if (!src.isObject()) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "each action source must be an object") };
        }
        const st = requiredNonEmptyString(src, "type");
        if (!st.ok) return BrowsingContextValidation{ ok: false, err: st.err };
        if (!std.mem.eql(u8, st.value, "none")
            && !std.mem.eql(u8, st.value, "key")
            && !std.mem.eql(u8, st.value, "pointer")
            && !std.mem.eql(u8, st.value, "wheel"))
        {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "invalid input source type") };
        }
        const id_res = requiredNonEmptyString(src, "id");
        if (!id_res.ok) return BrowsingContextValidation{ ok: false, err: id_res.err };
        const sub = src.get("actions") orelse {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "source.actions array is required") };
        };
        if (!sub.isArray()) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "source.actions must be an array") };
        }
    }
    return BrowsingContextValidation{ ok: true };
}

pub fn validateInputReleaseActionsParams(params: JsonValue): BrowsingContextValidation {
    const ctx = requiredNonEmptyString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    return BrowsingContextValidation{ ok: true };
}

pub fn validateInputSetFilesParams(params: JsonValue): BrowsingContextValidation {
    const ctx = requiredNonEmptyString(params, "context");
    if (!ctx.ok) return BrowsingContextValidation{ ok: false, err: ctx.err };
    const elem = params.get("element") orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "element SharedReference is required") };
    };
    if (!elem.isObject()) {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "element must be an object") };
    }
    const sid = requiredNonEmptyString(elem, "sharedId");
    if (!sid.ok) return BrowsingContextValidation{ ok: false, err: sid.err };
    const files = params.get("files") orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "files array is required") };
    };
    const arr = files.asArray() orelse {
        return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "files must be an array") };
    };
    for (f of arr) {
        if (!f.isString()) {
            return BrowsingContextValidation{ ok: false, err: BidiError.init(.InvalidArgument, "files entries must be strings") };
        }
    }
    return BrowsingContextValidation{ ok: true };
}

// ============================================================================
// 4. log domain (entryAdded: ConsoleLogEntry & JavascriptLogEntry)
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BidiLogLevel {
    Debug,
    Info,
    Warn,
    Error,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Debug => "debug",
            .Info => "info",
            .Warn => "warn",
            .Error => "error",
        };
    }

    pub static fn fromConsoleType(console_type: []const u8): BidiLogLevel {
        if (std.mem.eql(u8, console_type, "debug") || std.mem.eql(u8, console_type, "trace")) return .Debug;
        if (std.mem.eql(u8, console_type, "warning") || std.mem.eql(u8, console_type, "warn")) return .Warn;
        if (std.mem.eql(u8, console_type, "error") || std.mem.eql(u8, console_type, "assert")) return .Error;
        return .Info;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiLogSource {
    realm: []const u8 = "",
    context: ([]const u8)? = null,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiConsoleLogEntry {
    level: BidiLogLevel = .Info,
    source: BidiLogSource = .{},
    text: ([]const u8)? = null,
    timestamp: u64 = 0,
    method: []const u8 = "log",
    args: []JsonValue = [],
    stack_trace: BidiStackTrace? = null,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiJavascriptLogEntry {
    level: BidiLogLevel = .Error,
    source: BidiLogSource = .{},
    text: ([]const u8)? = null,
    timestamp: u64 = 0,
    stack_trace: BidiStackTrace? = null,
}

pub fn buildConsoleLogEntryEvent(allocator: std.mem.Allocator, entry: BidiConsoleLogEntry): JsonValue! {
    let src = JsonObjectBuilder.init(allocator);
    try src.putStr("realm", entry.source.realm);
    if (ctx := entry.source.context) {
        try src.putStr("context", ctx);
    }
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("type", "console");
    try b.putStr("level", entry.level.asStr());
    try b.put("source", try src.build());
    if (t := entry.text) {
        try b.putStr("text", t);
    } else {
        try b.putNull("text");
    }
    try b.putUint("timestamp", entry.timestamp);
    try b.putStr("method", entry.method);
    try b.put("args", jsonArray(entry.args));
    if (st := entry.stack_trace) {
        try b.put("stackTrace", try encodeStackTrace(allocator, st));
    }
    return try eventMessageValue(allocator, "log.entryAdded", try b.build());
}

pub fn buildJavascriptLogEntryEvent(allocator: std.mem.Allocator, entry: BidiJavascriptLogEntry): JsonValue! {
    let src = JsonObjectBuilder.init(allocator);
    try src.putStr("realm", entry.source.realm);
    if (ctx := entry.source.context) {
        try src.putStr("context", ctx);
    }
    let b = JsonObjectBuilder.init(allocator);
    try b.putStr("type", "javascript");
    try b.putStr("level", entry.level.asStr());
    try b.put("source", try src.build());
    if (t := entry.text) {
        try b.putStr("text", t);
    } else {
        try b.putNull("text");
    }
    try b.putUint("timestamp", entry.timestamp);
    if (st := entry.stack_trace) {
        try b.put("stackTrace", try encodeStackTrace(allocator, st));
    }
    return try eventMessageValue(allocator, "log.entryAdded", try b.build());
}
