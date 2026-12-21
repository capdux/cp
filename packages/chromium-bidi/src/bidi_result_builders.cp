// packages/chromium-bidi/src/bidi_result_builders.cp
// Complete W3C WebDriver BiDi JSON `result` builders for every BiDi command response across all domains.

const std = @import("std");
import { appendJsonQuoted } from "./bidi_event_serializers.cp";
import { ClientWindowInfo, clientWindowStateStr, UserContextInfo } from "./browser_context.cp";
import { RealmInfo, realmTypeStr } from "./script_realm.cp";
import { BidiCookie, sameSiteStr } from "./storage_cookies.cp";

/// Build `session.status` result JSON.
pub fn buildSessionStatusResult(alloc: std.mem.Allocator, ready: bool, message: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, if (ready) "{\"ready\":true,\"message\":" else "{\"ready\":false,\"message\":");
    try appendJsonQuoted(alloc, &out, message);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Build `session.new` result JSON.
pub fn buildSessionNewResult(
    alloc: std.mem.Allocator,
    sessionId: string,
    browserName: string,
    browserVersion: string,
    platformName: string,
    acceptInsecureCerts: bool,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"sessionId\":");
    try appendJsonQuoted(alloc, &out, sessionId);
    try out.appendSlice(alloc, ",\"capabilities\":{\"browserName\":");
    try appendJsonQuoted(alloc, &out, browserName);
    try out.appendSlice(alloc, ",\"browserVersion\":");
    try appendJsonQuoted(alloc, &out, browserVersion);
    try out.appendSlice(alloc, ",\"platformName\":");
    try appendJsonQuoted(alloc, &out, platformName);
    try out.appendSlice(alloc, if (acceptInsecureCerts) ",\"acceptInsecureCerts\":true}}" else ",\"acceptInsecureCerts\":false}}");
    return out.toOwnedSlice(alloc);
}

/// Build `session.subscribe` result JSON (`{"subscription":"<id>"}`).
pub fn buildSubscribeResult(alloc: std.mem.Allocator, subscriptionId: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"subscription\":");
    try appendJsonQuoted(alloc, &out, subscriptionId);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Build `browsingContext.create` result JSON (`{"context":"<id>"}`).
pub fn buildCreateContextResult(alloc: std.mem.Allocator, contextId: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Build `browsingContext.navigate` / `reload` result JSON (`{"navigation":"<id>","url":"<url>"}`).
pub fn buildNavigateResult(alloc: std.mem.Allocator, navigationId: string, url: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"navigation\":");
    if (navigationId.len > 0) {
        try appendJsonQuoted(alloc, &out, navigationId);
    } else {
        try out.appendSlice(alloc, "null");
    }
    try out.appendSlice(alloc, ",\"url\":");
    try appendJsonQuoted(alloc, &out, url);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Build `browsingContext.captureScreenshot` / `print` base64 data result JSON (`{"data":"<b64>"}`).
pub fn buildBase64DataResult(alloc: std.mem.Allocator, base64Data: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"data\":");
    try appendJsonQuoted(alloc, &out, base64Data);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Build `browser.getUserContexts` result JSON.
pub fn buildGetUserContextsResult(alloc: std.mem.Allocator, contexts: []const UserContextInfo): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"userContexts\":[");
    let written: usize = 0;
    let i: usize = 0;
    while (i < contexts.len) {
        if (!contexts[i].removed) {
            if (written > 0) try out.append(alloc, ',');
            try out.appendSlice(alloc, "{\"userContext\":");
            try appendJsonQuoted(alloc, &out, contexts[i].userContextId);
            try out.append(alloc, '}');
            written += 1;
        }
        i += 1;
    }
    try out.appendSlice(alloc, "]}");
    return out.toOwnedSlice(alloc);
}

/// Build `browser.getClientWindows` result JSON.
pub fn buildGetClientWindowsResult(alloc: std.mem.Allocator, windows: []const ClientWindowInfo): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"clientWindows\":[");
    let i: usize = 0;
    while (i < windows.len) {
        if (i > 0) try out.append(alloc, ',');
        const w = windows[i];
        try out.appendSlice(alloc, "{\"clientWindow\":");
        try appendJsonQuoted(alloc, &out, w.clientWindow);
        const tail = try std.fmt.allocPrint(
            alloc,
            ",\"active\":{s},\"state\":\"{s}\",\"x\":{d},\"y\":{d},\"width\":{d},\"height\":{d}}}",
            .{ if (w.active) "true" else "false", clientWindowStateStr(w.state), w.x, w.y, w.width, w.height },
        );
        defer { unsafe { alloc.free(tail); } }
        try out.appendSlice(alloc, tail);
        i += 1;
    }
    try out.appendSlice(alloc, "]}");
    return out.toOwnedSlice(alloc);
}

/// Build `script.getRealms` result JSON.
pub fn buildGetRealmsResult(alloc: std.mem.Allocator, realms: []const RealmInfo): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"realms\":[");
    let written: usize = 0;
    let i: usize = 0;
    while (i < realms.len) {
        const r = realms[i];
        if (!r.destroyed) {
            if (written > 0) try out.append(alloc, ',');
            try out.appendSlice(alloc, "{\"realm\":");
            try appendJsonQuoted(alloc, &out, r.realmId);
            try out.appendSlice(alloc, ",\"origin\":");
            try appendJsonQuoted(alloc, &out, r.origin);
            try out.appendSlice(alloc, ",\"type\":");
            try appendJsonQuoted(alloc, &out, realmTypeStr(r.realmType));
            if (r.browsingContextId.len > 0) {
                try out.appendSlice(alloc, ",\"context\":");
                try appendJsonQuoted(alloc, &out, r.browsingContextId);
            }
            if (r.sandbox.len > 0) {
                try out.appendSlice(alloc, ",\"sandbox\":");
                try appendJsonQuoted(alloc, &out, r.sandbox);
            }
            try out.append(alloc, '}');
            written += 1;
        }
        i += 1;
    }
    try out.appendSlice(alloc, "]}");
    return out.toOwnedSlice(alloc);
}

/// Build `script.addPreloadScript` result JSON (`{"script":"<id>"}`).
pub fn buildAddPreloadScriptResult(alloc: std.mem.Allocator, scriptId: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"script\":");
    try appendJsonQuoted(alloc, &out, scriptId);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Build `network.addIntercept` result JSON (`{"intercept":"<id>"}`).
pub fn buildAddInterceptResult(alloc: std.mem.Allocator, interceptId: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"intercept\":");
    try appendJsonQuoted(alloc, &out, interceptId);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Build `network.addDataCollector` result JSON (`{"collector":"<id>"}`).
pub fn buildAddDataCollectorResult(alloc: std.mem.Allocator, collectorId: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"collector\":");
    try appendJsonQuoted(alloc, &out, collectorId);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Build `storage.getCookies` result JSON.
pub fn buildGetCookiesResult(alloc: std.mem.Allocator, cookies: []const BidiCookie, userContextId: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"cookies\":[");
    let i: usize = 0;
    while (i < cookies.len) {
        if (i > 0) try out.append(alloc, ',');
        const c = cookies[i];
        try out.appendSlice(alloc, "{\"name\":");
        try appendJsonQuoted(alloc, &out, c.name);
        try out.appendSlice(alloc, ",\"value\":{\"type\":\"string\",\"value\":");
        try appendJsonQuoted(alloc, &out, c.value);
        try out.appendSlice(alloc, "},\"domain\":");
        try appendJsonQuoted(alloc, &out, c.domain);
        try out.appendSlice(alloc, ",\"path\":");
        try appendJsonQuoted(alloc, &out, c.path);
        const flags = try std.fmt.allocPrint(
            alloc,
            ",\"size\":{d},\"httpOnly\":{s},\"secure\":{s},\"sameSite\":\"{s}\"}}",
            .{ c.byteSize(), if (c.httpOnly) "true" else "false", if (c.secure) "true" else "false", sameSiteStr(c.sameSite) },
        );
        defer { unsafe { alloc.free(flags); } }
        try out.appendSlice(alloc, flags);
        i += 1;
    }
    try out.appendSlice(alloc, "],\"partitionKey\":{\"userContext\":");
    try appendJsonQuoted(alloc, &out, userContextId);
    try out.appendSlice(alloc, "}}");
    return out.toOwnedSlice(alloc);
}

/// Build `webExtension.install` result JSON (`{"extension":"<id>"}`).
pub fn buildInstallExtensionResult(alloc: std.mem.Allocator, extId: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"extension\":");
    try appendJsonQuoted(alloc, &out, extId);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}
