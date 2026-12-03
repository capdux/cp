// Source: Pure-CP W3C WebDriver BiDi session registry, capability negotiation & connection state machine.
// packages/webdriver-bidi/src/session.cp

import { JSON, JsonValue, JsonField } from "cap:json";
import {
    BidiError,
    BidiErrorCode,
    BidiCommand,
    BidiDomain,
    BidiProtocolRegistry,
    DEFAULT_USER_CONTEXT,
} from "./types.cp";
import {
    JsonObjectBuilder,
    jsonEmptyObject,
    jsonAsExactUint,
    parseBidiCommandValue,
    parseBidiCommandJson,
    successResponseValue,
    errorResponseValue,
    bidiMessageWithChannel,
} from "./codec.cp";
import {
    parseSessionSubscribeParams,
    parseSessionUnsubscribeParams,
    validateGetTreeParams,
    validateCreateContextParams,
    validateNavigateParams,
    validateReloadParams,
    validateCloseContextParams,
    validateActivateContextParams,
    validateTraverseHistoryParams,
    validateSetViewportParams,
    validateCaptureScreenshotParams,
    validatePrintParams,
    validateLocateNodesParams,
    validateInputPerformActionsParams,
    validateInputReleaseActionsParams,
    validateInputSetFilesParams,
    BrowsingContextValidation,
} from "./domains_core.cp";
import {
    validateScriptEvaluateParams,
    validateScriptCallFunctionParams,
    validateScriptDisownParams,
    validateScriptAddPreloadParams,
    validateScriptRemovePreloadParams,
    validateScriptGetRealmsParams,
    validateNetworkAddInterceptParams,
    validateNetworkRemoveInterceptParams,
    validateNetworkContinueRequestParams,
    validateNetworkContinueResponseParams,
    validateNetworkFailRequestParams,
    validateNetworkProvideResponseParams,
    validateStorageGetCookiesParams,
    validateStorageDeleteCookiesParams,
    validateStorageSetCookieParams,
} from "./domains_script_net_storage.cp";
import { BidiFrameIndex, BidiSubscriptionManager } from "./subscription.cp";

/// Global session registry tracking active WebDriver BiDi sessions.
pub struct BidiSessionRegistry {
    allocator: std.mem.Allocator,
    next_session_number: u64 = 1,
    active_sessions: std.ArrayListUnmanaged([]const u8) = .empty,

    pub static fn init(allocator: std.mem.Allocator): BidiSessionRegistry {
        return BidiSessionRegistry{
            allocator: allocator,
            next_session_number: 1,
            active_sessions: .empty,
        };
    }

    pub fn deinit(*_) {
        _.active_sessions.deinit(_.allocator);
    }

    pub fn activeCount(): usize {
        return _.active_sessions.items.len;
    }

    pub fn contains(session_id: []const u8): bool {
        for (s of _.active_sessions.items) {
            if (std.mem.eql(u8, s, session_id)) return true;
        }
        return false;
    }

    pub fn registerSession(*_, session_id: []const u8): bool! {
        if (_.contains(session_id)) return false;
        try _.active_sessions.append(_.allocator, session_id);
        return true;
    }

    pub fn createSession(*_): ([]const u8)! {
        const id = try std.fmt.allocPrint(_.allocator, "bidi-session-{d}", .{_.next_session_number});
        _.next_session_number += 1;
        try _.active_sessions.append(_.allocator, id);
        return id;
    }

    pub fn releaseSession(*_, session_id: []const u8) {
        let i: usize = 0;
        while (i < _.active_sessions.items.len) {
            if (std.mem.eql(u8, _.active_sessions.items[i], session_id)) {
                * = _.active_sessions.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }
}

/// Dispatch classification for a handled BiDi command.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BidiDispatchTarget {
    HandledLocally,
    AutomationBackend,
    InputBackend,
    Error,
}

/// Result of dispatching a BiDi command through `BidiConnectionState`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiCommandOutcome {
    response: JsonValue = .{},
    session_id: ([]const u8)? = null,
    channel: ([]const u8)? = null,
    close_connection: bool = false,
    target: BidiDispatchTarget = .HandledLocally,
    domain: BidiDomain = .Unknown,
    method: []const u8 = "",
    command_id: u64 = 0,
}

/// Unhandled prompt behavior policy parsed from `session.new` capabilities.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiUnhandledPromptBehavior {
    default_handler: []const u8 = "dismiss",
    alert: ([]const u8)? = null,
    before_unload: ([]const u8)? = null,
    confirm: ([]const u8)? = null,
    file: ([]const u8)? = "ignore",
    prompt: ([]const u8)? = null,

    pub fn handlerFor(prompt_type: []const u8): []const u8 {
        if (std.mem.eql(u8, prompt_type, "alert")) {
            return _.alert orelse _.default_handler;
        }
        if (std.mem.eql(u8, prompt_type, "beforeunload") || std.mem.eql(u8, prompt_type, "beforeUnload")) {
            return _.before_unload orelse _.default_handler;
        }
        if (std.mem.eql(u8, prompt_type, "confirm")) {
            return _.confirm orelse _.default_handler;
        }
        if (std.mem.eql(u8, prompt_type, "file")) {
            return _.file orelse _.default_handler;
        }
        if (std.mem.eql(u8, prompt_type, "prompt")) {
            return _.prompt orelse _.default_handler;
        }
        return _.default_handler;
    }
}

fn normalizePromptHandler(val: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, val, "accept") || std.mem.eql(u8, val, "accept and notify")) return "accept";
    if (std.mem.eql(u8, val, "dismiss") || std.mem.eql(u8, val, "dismiss and notify")) return "dismiss";
    if (std.mem.eql(u8, val, "ignore")) return "ignore";
    return null;
}

struct PromptBehaviorResult {
    ok: bool = false,
    behavior: BidiUnhandledPromptBehavior = .{},
    err: BidiError = .{},
}

fn parseUnhandledPromptBehavior(val_opt: JsonValue?): PromptBehaviorResult {
    const val = val_opt orelse return PromptBehaviorResult{ ok: true, behavior: BidiUnhandledPromptBehavior{} };
    if (s := val.asString()) {
        const norm = normalizePromptHandler(s) orelse {
            return PromptBehaviorResult{
                ok: false,
                err: BidiError.init(.InvalidArgument, "unhandledPromptBehavior handler value is not supported"),
            };
        };
        return PromptBehaviorResult{
            ok: true,
            behavior: BidiUnhandledPromptBehavior{ default_handler: norm, file: null },
        };
    }
    const fields = val.asObject() orelse {
        return PromptBehaviorResult{
            ok: false,
            err: BidiError.init(.InvalidArgument, "unhandledPromptBehavior must be a string or object"),
        };
    };
    let res = BidiUnhandledPromptBehavior{};
    let has_default = false;
    let has_file = false;
    for (f of fields) {
        const s = f.value.asString() orelse {
            return PromptBehaviorResult{
                ok: false,
                err: BidiError.init(.InvalidArgument, "unhandledPromptBehavior handler must be a string"),
            };
        };
        const norm = normalizePromptHandler(s) orelse {
            return PromptBehaviorResult{
                ok: false,
                err: BidiError.init(.InvalidArgument, "unhandledPromptBehavior handler value is not supported"),
            };
        };
        if (std.mem.eql(u8, f.key, "default")) {
            res.default_handler = norm;
            has_default = true;
        } else if (std.mem.eql(u8, f.key, "alert")) {
            res.alert = norm;
        } else if (std.mem.eql(u8, f.key, "beforeUnload")) {
            res.before_unload = norm;
        } else if (std.mem.eql(u8, f.key, "confirm")) {
            res.confirm = norm;
        } else if (std.mem.eql(u8, f.key, "file")) {
            res.file = norm;
            has_file = true;
        } else if (std.mem.eql(u8, f.key, "prompt")) {
            res.prompt = norm;
        }
    }
    if (has_default && !has_file) {
        res.file = null;
    }
    return PromptBehaviorResult{ ok: true, behavior: res };
}

/// Validates domain-specific parameters for all 7 core WebDriver BiDi domains.
pub fn validateDomainCommandParams(
    allocator: std.mem.Allocator,
    method: []const u8,
    params: JsonValue,
): BrowsingContextValidation! {
    // browsingContext
    if (std.mem.eql(u8, method, "browsingContext.getTree")) return validateGetTreeParams(params);
    if (std.mem.eql(u8, method, "browsingContext.create")) return validateCreateContextParams(params);
    if (std.mem.eql(u8, method, "browsingContext.navigate")) return validateNavigateParams(params);
    if (std.mem.eql(u8, method, "browsingContext.reload")) return validateReloadParams(params);
    if (std.mem.eql(u8, method, "browsingContext.close")) return validateCloseContextParams(params);
    if (std.mem.eql(u8, method, "browsingContext.activate")) return validateActivateContextParams(params);
    if (std.mem.eql(u8, method, "browsingContext.traverseHistory")) return validateTraverseHistoryParams(params);
    if (std.mem.eql(u8, method, "browsingContext.setViewport")) return validateSetViewportParams(params);
    if (std.mem.eql(u8, method, "browsingContext.captureScreenshot")) return validateCaptureScreenshotParams(params);
    if (std.mem.eql(u8, method, "browsingContext.print")) return validatePrintParams(params);
    if (std.mem.eql(u8, method, "browsingContext.locateNodes")) return validateLocateNodesParams(params);
    // script
    if (std.mem.eql(u8, method, "script.evaluate")) return validateScriptEvaluateParams(params);
    if (std.mem.eql(u8, method, "script.callFunction")) return validateScriptCallFunctionParams(params);
    if (std.mem.eql(u8, method, "script.disown")) return try validateScriptDisownParams(allocator, params);
    if (std.mem.eql(u8, method, "script.addPreloadScript")) return try validateScriptAddPreloadParams(allocator, params);
    if (std.mem.eql(u8, method, "script.removePreloadScript")) return validateScriptRemovePreloadParams(params);
    if (std.mem.eql(u8, method, "script.getRealms")) return validateScriptGetRealmsParams(params);
    // network
    if (std.mem.eql(u8, method, "network.addIntercept")) return try validateNetworkAddInterceptParams(allocator, params);
    if (std.mem.eql(u8, method, "network.removeIntercept")) return validateNetworkRemoveInterceptParams(params);
    if (std.mem.eql(u8, method, "network.continueRequest")) return validateNetworkContinueRequestParams(params);
    if (std.mem.eql(u8, method, "network.continueResponse")) return validateNetworkContinueResponseParams(params);
    if (std.mem.eql(u8, method, "network.failRequest")) return validateNetworkFailRequestParams(params);
    if (std.mem.eql(u8, method, "network.provideResponse")) return validateNetworkProvideResponseParams(params);
    // input
    if (std.mem.eql(u8, method, "input.performActions")) return validateInputPerformActionsParams(params);
    if (std.mem.eql(u8, method, "input.releaseActions")) return validateInputReleaseActionsParams(params);
    if (std.mem.eql(u8, method, "input.setFiles")) return validateInputSetFilesParams(params);
    // storage
    if (std.mem.eql(u8, method, "storage.getCookies")) return validateStorageGetCookiesParams(params);
    if (std.mem.eql(u8, method, "storage.setCookie")) return validateStorageSetCookieParams(params);
    if (std.mem.eql(u8, method, "storage.deleteCookies")) return validateStorageDeleteCookiesParams(params);
    return BrowsingContextValidation{ ok: true };
}

/// Connection-local WebDriver BiDi protocol state machine.
pub struct BidiConnectionState {
    allocator: std.mem.Allocator,
    session_id: ([]const u8)? = null,
    web_socket_url: ([]const u8)? = null,
    subscriptions: BidiSubscriptionManager,
    frame_index: BidiFrameIndex,
    known_user_contexts: std.ArrayListUnmanaged([]const u8) = .empty,
    unhandled_prompt_behavior: BidiUnhandledPromptBehavior = .{},

    pub static fn init(allocator: std.mem.Allocator): BidiConnectionState! {
        let st = BidiConnectionState{
            allocator: allocator,
            subscriptions: BidiSubscriptionManager.init(allocator),
            frame_index: BidiFrameIndex.init(allocator),
            known_user_contexts: .empty,
        };
        try st.known_user_contexts.append(allocator, DEFAULT_USER_CONTEXT);
        return st;
    }

    pub static fn initWithWebSocketUrl(allocator: std.mem.Allocator, ws_url: []const u8): BidiConnectionState! {
        let st = try BidiConnectionState.init(allocator);
        st.web_socket_url = ws_url;
        return st;
    }

    pub fn deinit(*_) {
        _.subscriptions.deinit();
        _.frame_index.deinit();
        _.known_user_contexts.deinit(_.allocator);
    }

    pub fn sessionId(): ([]const u8)? {
        return _.session_id;
    }

    pub fn recordKnownContext(
        *_,
        context: []const u8,
        parent: ([]const u8)?,
        top_level_context: []const u8,
        user_context: ([]const u8)?,
    ): void! {
        try _.frame_index.upsert(context, parent, top_level_context, user_context);
        if (u := user_context) {
            try _.recordKnownUserContext(u);
        }
    }

    pub fn recordKnownUserContext(*_, user_context: []const u8): void! {
        for (u of _.known_user_contexts.items) {
            if (std.mem.eql(u8, u, user_context)) return;
        }
        try _.known_user_contexts.append(_.allocator, user_context);
    }

    fn isKnownUserContext(user_context: []const u8): bool {
        for (u of _.known_user_contexts.items) {
            if (std.mem.eql(u8, u, user_context)) return true;
        }
        return false;
    }

    pub fn releaseSession(*_, registry: *BidiSessionRegistry): void! {
        if (sid := _.session_id) {
            registry.releaseSession(sid);
            _.session_id = null;
        }
        _.subscriptions.clear();
        _.frame_index.clear();
        _.known_user_contexts.clearRetainingCapacity();
        try _.known_user_contexts.append(_.allocator, DEFAULT_USER_CONTEXT);
        _.unhandled_prompt_behavior = BidiUnhandledPromptBehavior{};
    }

    /// Parses and dispatches a raw JSON command frame.
    pub fn handleRawJson(*_, raw: []const u8, registry: *BidiSessionRegistry): BidiCommandOutcome! {
        const val = JSON.parse(_.allocator, raw) catch {
            return BidiCommandOutcome{
                response: try errorResponseValue(_.allocator, null, .InvalidArgument, "invalid JSON payload"),
                session_id: _.session_id,
                target: .Error,
            };
        };
        return try _.handleValue(val, registry);
    }

    /// Dispatches a parsed `JsonValue` command frame.
    pub fn handleValue(*_, val: JsonValue, registry: *BidiSessionRegistry): BidiCommandOutcome! {
        let req_id: u64? = null;
        if (val.isObject()) {
            if (idv := val.get("id")) {
                req_id = jsonAsExactUint(idv);
            }
        }
        const parsed = parseBidiCommandValue(val);
        if (!parsed.ok) {
            return BidiCommandOutcome{
                response: try errorResponseValue(_.allocator, req_id, parsed.err.code, parsed.err.message),
                session_id: _.session_id,
                target: .Error,
            };
        }
        return try _.dispatchCommand(parsed.command, registry);
    }

    /// Dispatches a validated `BidiCommand` through session/subscription/domain routing.
    pub fn dispatchCommand(*_, cmd: BidiCommand, registry: *BidiSessionRegistry): BidiCommandOutcome! {
        const domain = BidiDomain.fromMethod(cmd.method);
        let outcome = BidiCommandOutcome{
            session_id: _.session_id,
            channel: cmd.channel,
            domain: domain,
            method: cmd.method,
            command_id: cmd.id,
        };

        if (std.mem.eql(u8, cmd.method, "session.status")) {
            const ready = _.session_id == null;
            let res = JsonObjectBuilder.init(_.allocator);
            try res.putBool("ready", ready);
            try res.putStr("message", if (ready) "Ready for new sessions." else "already connected");
            outcome.response = try successResponseValue(_.allocator, cmd.id, try res.build());
            outcome.target = .HandledLocally;
        } else if (std.mem.eql(u8, cmd.method, "session.new")) {
            outcome.response = try _.handleSessionNew(cmd.id, cmd.params, registry);
            outcome.session_id = _.session_id;
            outcome.target = .HandledLocally;
        } else if (std.mem.eql(u8, cmd.method, "session.end") || std.mem.eql(u8, cmd.method, "browser.close")) {
            if (_.session_id == null) {
                outcome.response = try errorResponseValue(_.allocator, cmd.id, .InvalidSessionId, "session not found");
                outcome.target = .Error;
            } else {
                try _.releaseSession(registry);
                outcome.response = try successResponseValue(_.allocator, cmd.id, jsonEmptyObject());
                outcome.session_id = null;
                outcome.close_connection = true;
                outcome.target = .HandledLocally;
            }
        } else if (_.session_id == null && BidiProtocolRegistry.isKnownSessionCommand(cmd.method)) {
            outcome.response = try errorResponseValue(_.allocator, cmd.id, .InvalidSessionId, "session not found");
            outcome.target = .Error;
        } else if (std.mem.eql(u8, cmd.method, "session.subscribe")) {
            outcome.response = try _.handleSessionSubscribe(cmd.id, cmd.params, cmd.channel);
            outcome.target = .HandledLocally;
        } else if (std.mem.eql(u8, cmd.method, "session.unsubscribe")) {
            outcome.response = try _.handleSessionUnsubscribe(cmd.id, cmd.params, cmd.channel);
            outcome.target = .HandledLocally;
        } else if (BidiProtocolRegistry.isInputCommand(cmd.method)) {
            const v = try validateDomainCommandParams(_.allocator, cmd.method, cmd.params);
            if (!v.ok) {
                outcome.response = try errorResponseValue(_.allocator, cmd.id, v.err.code, v.err.message);
                outcome.target = .Error;
            } else {
                outcome.response = try successResponseValue(_.allocator, cmd.id, jsonEmptyObject());
                outcome.target = .InputBackend;
            }
        } else if (BidiProtocolRegistry.isAutomationCommand(cmd.method)) {
            const v = try validateDomainCommandParams(_.allocator, cmd.method, cmd.params);
            if (!v.ok) {
                outcome.response = try errorResponseValue(_.allocator, cmd.id, v.err.code, v.err.message);
                outcome.target = .Error;
            } else {
                outcome.response = try successResponseValue(_.allocator, cmd.id, jsonEmptyObject());
                outcome.target = .AutomationBackend;
            }
        } else {
            outcome.response = try errorResponseValue(_.allocator, cmd.id, .UnknownCommand, cmd.method);
            outcome.target = .Error;
        }

        outcome.response = try bidiMessageWithChannel(_.allocator, outcome.response, cmd.channel);
        return outcome;
    }

    fn handleSessionNew(*_, id: u64, params: JsonValue, registry: *BidiSessionRegistry): JsonValue! {
        if (_.session_id != null) {
            return try errorResponseValue(_.allocator, id, .SessionNotCreated, "session already exists");
        }
        let caps = jsonEmptyObject();
        if (c := params.get("capabilities")) {
            if (!c.isObject()) {
                return try errorResponseValue(_.allocator, id, .InvalidArgument, "session.new capabilities must be an object");
            }
            caps = c;
        }
        let matched_caps = caps;
        if (caps.get("alwaysMatch") != null || caps.get("firstMatch") != null) {
            // Validate alwaysMatch & firstMatch
            let always_fields: []JsonField = [];
            if (am := caps.get("alwaysMatch")) {
                const af = am.asObject() orelse return try errorResponseValue(_.allocator, id, .InvalidArgument, "alwaysMatch must be an object");
                const pb = parseUnhandledPromptBehavior(am.get("unhandledPromptBehavior"));
                if (!pb.ok) return try errorResponseValue(_.allocator, id, pb.err.code, pb.err.message);
                always_fields = af;
            }
            let b = JsonObjectBuilder.init(_.allocator);
            for (f of always_fields) {
                try b.put(f.key, f.value);
            }
            if (fm := caps.get("firstMatch")) {
                const fm_arr = fm.asArray() orelse {
                    return try errorResponseValue(_.allocator, id, .InvalidArgument, "firstMatch must be a non-empty array");
                };
                if (fm_arr.len == 0) {
                    return try errorResponseValue(_.allocator, id, .InvalidArgument, "firstMatch must be a non-empty array");
                }
                const first_obj = fm_arr[0].asObject() orelse {
                    return try errorResponseValue(_.allocator, id, .InvalidArgument, "firstMatch entries must be objects");
                };
                for (f of first_obj) {
                    for (af of always_fields) {
                        if (std.mem.eql(u8, af.key, f.key)) {
                            return try errorResponseValue(_.allocator, id, .InvalidArgument, "alwaysMatch and firstMatch contain the same capability");
                        }
                    }
                    try b.put(f.key, f.value);
                }
            }
            matched_caps = try b.build();
        }

        const pb_res = parseUnhandledPromptBehavior(matched_caps.get("unhandledPromptBehavior"));
        if (!pb_res.ok) {
            return try errorResponseValue(_.allocator, id, pb_res.err.code, pb_res.err.message);
        }
        _.unhandled_prompt_behavior = pb_res.behavior;

        const sid = try registry.createSession();
        _.session_id = sid;

        let out_caps = matched_caps;
        if (ws_url := _.web_socket_url) {
            let cb = JsonObjectBuilder.init(_.allocator);
            if (fields := matched_caps.asObject()) {
                for (f of fields) {
                    try cb.put(f.key, f.value);
                }
            }
            try cb.putStr("webSocketUrl", ws_url);
            out_caps = try cb.build();
        }

        let res = JsonObjectBuilder.init(_.allocator);
        try res.putStr("sessionId", sid);
        try res.put("capabilities", out_caps);
        return try successResponseValue(_.allocator, id, try res.build());
    }

    fn handleSessionSubscribe(*_, id: u64, params: JsonValue, channel: ([]const u8)?): JsonValue! {
        const parsed = try parseSessionSubscribeParams(_.allocator, params);
        if (!parsed.ok) {
            return try errorResponseValue(_.allocator, id, parsed.err.code, parsed.err.message);
        }
        for (ctx of parsed.params.contexts) {
            if (_.frame_index.records.items.len > 0 && !_.frame_index.contains(ctx)) {
                return try errorResponseValue(_.allocator, id, .NoSuchFrame, "unknown browsing context");
            }
        }
        for (uctx of parsed.params.user_contexts) {
            if (!_.isKnownUserContext(uctx)) {
                return try errorResponseValue(_.allocator, id, .NoSuchUserContext, "unknown user context");
            }
        }
        const sub_out = try _.subscriptions.subscribe(
            parsed.params.events,
            parsed.params.contexts,
            parsed.params.user_contexts,
            channel,
        );
        if (!sub_out.ok) {
            return try errorResponseValue(_.allocator, id, sub_out.err.code, sub_out.err.message);
        }
        let res = JsonObjectBuilder.init(_.allocator);
        try res.putStr("subscription", sub_out.subscription_id);
        return try successResponseValue(_.allocator, id, try res.build());
    }

    fn handleSessionUnsubscribe(*_, id: u64, params: JsonValue, channel: ([]const u8)?): JsonValue! {
        const parsed = try parseSessionUnsubscribeParams(_.allocator, params);
        if (!parsed.ok) {
            return try errorResponseValue(_.allocator, id, parsed.err.code, parsed.err.message);
        }
        const out = if (parsed.params.by_subscriptions)
            _.subscriptions.unsubscribeByIds(parsed.params.subscriptions)
        else
            try _.subscriptions.unsubscribeByEvents(parsed.params.events, channel);
        if (!out.ok) {
            return try errorResponseValue(_.allocator, id, out.err.code, out.err.message);
        }
        return try successResponseValue(_.allocator, id, jsonEmptyObject());
    }

    /// Routes an outgoing protocol event through active subscriptions.
    pub fn routeEvent(event: JsonValue): ([]JsonValue)! {
        return try _.subscriptions.routeEvent(_.allocator, event, _.frame_index);
    }
}
