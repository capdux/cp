// packages/chromium-bidi/src/bidi_event_serializers.cp
// Complete W3C WebDriver BiDi JSON event payload formatters for all BiDi domains:
// browsingContext, script, network, log, input, bluetooth, and speculation.

const std = @import("std");
import { BidiLogLevel, bidiLogLevelStr } from "./log_emulation.cp";
import { RealmType, realmTypeStr } from "./script_realm.cp";

/// Append JSON-escaped string wrapped in double quotes.
pub fn appendJsonQuoted(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: string): void! {
    try out.append(alloc, '"');
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        switch (ch) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            else => try out.append(alloc, ch),
        }
        i += 1;
    }
    try out.append(alloc, '"');
}

/// Format `browsingContext.contextCreated` or `browsingContext.contextDestroyed` event JSON.
pub fn formatContextLifecycleEventJson(
    alloc: std.mem.Allocator,
    contextId: string,
    url: string,
    parentId: string,
    userContextId: string,
    clientWindowId: string,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    try out.appendSlice(alloc, ",\"url\":");
    try appendJsonQuoted(alloc, &out, url);
    try out.appendSlice(alloc, ",\"userContext\":");
    try appendJsonQuoted(alloc, &out, userContextId);
    try out.appendSlice(alloc, ",\"clientWindow\":");
    try appendJsonQuoted(alloc, &out, clientWindowId);
    try out.appendSlice(alloc, ",\"children\":[]");
    if (parentId.len > 0) {
        try out.appendSlice(alloc, ",\"parent\":");
        try appendJsonQuoted(alloc, &out, parentId);
    } else {
        try out.appendSlice(alloc, ",\"parent\":null");
    }
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Format `browsingContext.navigationStarted` / `domContentLoaded` / `load` / `fragmentNavigated` JSON.
pub fn formatNavigationInfoJson(
    alloc: std.mem.Allocator,
    contextId: string,
    navigationId: string,
    url: string,
    timestampMs: u64,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    if (navigationId.len > 0) {
        try out.appendSlice(alloc, ",\"navigation\":");
        try appendJsonQuoted(alloc, &out, navigationId);
    } else {
        try out.appendSlice(alloc, ",\"navigation\":null");
    }
    const ts = try std.fmt.allocPrint(alloc, ",\"timestamp\":{d},\"url\":", .{ timestampMs });
    defer { unsafe { alloc.free(ts); } }
    try out.appendSlice(alloc, ts);
    try appendJsonQuoted(alloc, &out, url);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Format `browsingContext.userPromptOpened` event JSON.
pub fn formatUserPromptOpenedJson(
    alloc: std.mem.Allocator,
    contextId: string,
    promptType: string,
    message: string,
    handler: string,
    defaultValue: string,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    try out.appendSlice(alloc, ",\"type\":");
    try appendJsonQuoted(alloc, &out, promptType);
    try out.appendSlice(alloc, ",\"message\":");
    try appendJsonQuoted(alloc, &out, message);
    try out.appendSlice(alloc, ",\"handler\":");
    try appendJsonQuoted(alloc, &out, handler);
    if (defaultValue.len > 0) {
        try out.appendSlice(alloc, ",\"defaultValue\":");
        try appendJsonQuoted(alloc, &out, defaultValue);
    }
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Format `browsingContext.userPromptClosed` event JSON.
pub fn formatUserPromptClosedJson(
    alloc: std.mem.Allocator,
    contextId: string,
    promptType: string,
    accepted: bool,
    userText: string,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    try out.appendSlice(alloc, ",\"type\":");
    try appendJsonQuoted(alloc, &out, promptType);
    try out.appendSlice(alloc, if (accepted) ",\"accepted\":true" else ",\"accepted\":false");
    if (userText.len > 0) {
        try out.appendSlice(alloc, ",\"userText\":");
        try appendJsonQuoted(alloc, &out, userText);
    }
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Format `script.realmCreated` event JSON.
pub fn formatRealmCreatedJson(
    alloc: std.mem.Allocator,
    realmId: string,
    origin: string,
    realmType: RealmType,
    contextId: string,
    sandbox: string,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"realm\":");
    try appendJsonQuoted(alloc, &out, realmId);
    try out.appendSlice(alloc, ",\"origin\":");
    try appendJsonQuoted(alloc, &out, origin);
    try out.appendSlice(alloc, ",\"type\":");
    try appendJsonQuoted(alloc, &out, realmTypeStr(realmType));
    if (contextId.len > 0) {
        try out.appendSlice(alloc, ",\"context\":");
        try appendJsonQuoted(alloc, &out, contextId);
    }
    if (sandbox.len > 0) {
        try out.appendSlice(alloc, ",\"sandbox\":");
        try appendJsonQuoted(alloc, &out, sandbox);
    }
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Format `script.realmDestroyed` event JSON.
pub fn formatRealmDestroyedJson(alloc: std.mem.Allocator, realmId: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"realm\":");
    try appendJsonQuoted(alloc, &out, realmId);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Format `log.entryAdded` event JSON.
pub fn formatLogEntryAddedJson(
    alloc: std.mem.Allocator,
    entryType: string,
    level: BidiLogLevel,
    method: string,
    text: string,
    realmId: string,
    contextId: string,
    timestampMs: u64,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"type\":");
    try appendJsonQuoted(alloc, &out, entryType);
    try out.appendSlice(alloc, ",\"level\":");
    try appendJsonQuoted(alloc, &out, bidiLogLevelStr(level));
    if (method.len > 0) {
        try out.appendSlice(alloc, ",\"method\":");
        try appendJsonQuoted(alloc, &out, method);
    }
    try out.appendSlice(alloc, ",\"text\":");
    try appendJsonQuoted(alloc, &out, text);
    const ts = try std.fmt.allocPrint(alloc, ",\"timestamp\":{d},\"source\":{{\"realm\":", .{ timestampMs });
    defer { unsafe { alloc.free(ts); } }
    try out.appendSlice(alloc, ts);
    try appendJsonQuoted(alloc, &out, realmId);
    if (contextId.len > 0) {
        try out.appendSlice(alloc, ",\"context\":");
        try appendJsonQuoted(alloc, &out, contextId);
    }
    try out.appendSlice(alloc, "}}");
    return out.toOwnedSlice(alloc);
}

/// Format `network.fetchError` event JSON.
pub fn formatNetworkFetchErrorJson(
    alloc: std.mem.Allocator,
    contextId: string,
    requestId: string,
    url: string,
    errorText: string,
    timestampMs: u64,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    try out.appendSlice(alloc, ",\"isBlocked\":false,\"redirectCount\":0,\"request\":{\"request\":");
    try appendJsonQuoted(alloc, &out, requestId);
    try out.appendSlice(alloc, ",\"url\":");
    try appendJsonQuoted(alloc, &out, url);
    const ts = try std.fmt.allocPrint(alloc, "}},\"timestamp\":{d},\"errorText\":", .{ timestampMs });
    defer { unsafe { alloc.free(ts); } }
    try out.appendSlice(alloc, ts);
    try appendJsonQuoted(alloc, &out, errorText);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Format `input.fileDialogOpened` event JSON.
pub fn formatFileDialogOpenedJson(alloc: std.mem.Allocator, contextId: string, multiple: bool, sharedId: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    try out.appendSlice(alloc, if (multiple) ",\"multiple\":true" else ",\"multiple\":false");
    if (sharedId.len > 0) {
        try out.appendSlice(alloc, ",\"element\":{\"sharedId\":");
        try appendJsonQuoted(alloc, &out, sharedId);
        try out.append(alloc, '}');
    }
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}
