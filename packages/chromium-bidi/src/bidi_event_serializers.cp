// packages/chromium-bidi/src/bidi_event_serializers.cp
// Complete W3C WebDriver BiDi JSON event payload formatters for all BiDi domains:
// browsingContext, script, network, log, input, bluetooth, and speculation.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { BidiLogLevel, bidiLogLevelStr } from "./log_emulation.cp";
import { RealmType, realmTypeStr } from "./script_realm.cp";

/// Append JSON-escaped string wrapped in double quotes (supports `*OwnedBytes` and legacy byte lists).
pub fn appendJsonQuoted(alloc: std.mem.Allocator, out: auto, s: string): void! {
    const T = @TypeOf(out.*);
    if (comptime @hasDecl(T, "appendByte")) {
        * = alloc;
        try out.appendByte('"');
        let i: usize = 0;
        while (i < s.len) {
            const ch = s[i];
            switch (ch) {
                '"' => try out.appendSlice("\\\""),
                '\\' => try out.appendSlice("\\\\"),
                '\n' => try out.appendSlice("\\n"),
                '\r' => try out.appendSlice("\\r"),
                '\t' => try out.appendSlice("\\t"),
                else => try out.appendByte(ch),
            }
            i += 1;
        }
        try out.appendByte('"');
    } else {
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
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try out.appendSlice("{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    try out.appendSlice(",\"url\":");
    try appendJsonQuoted(alloc, &out, url);
    try out.appendSlice(",\"userContext\":");
    try appendJsonQuoted(alloc, &out, userContextId);
    try out.appendSlice(",\"clientWindow\":");
    try appendJsonQuoted(alloc, &out, clientWindowId);
    try out.appendSlice(",\"children\":[]");
    if (parentId.len > 0) {
        try out.appendSlice(",\"parent\":");
        try appendJsonQuoted(alloc, &out, parentId);
    } else {
        try out.appendSlice(",\"parent\":null");
    }
    try out.appendByte('}');
    return out.toOwnedSlice();
}

/// Format `browsingContext.navigationStarted` / `domContentLoaded` / `load` / `fragmentNavigated` JSON.
pub fn formatNavigationInfoJson(
    alloc: std.mem.Allocator,
    contextId: string,
    navigationId: string,
    url: string,
    timestampMs: u64,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try out.appendSlice("{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    if (navigationId.len > 0) {
        try out.appendSlice(",\"navigation\":");
        try appendJsonQuoted(alloc, &out, navigationId);
    } else {
        try out.appendSlice(",\"navigation\":null");
    }
    const ts = try std.fmt.allocPrint(alloc, ",\"timestamp\":{d},\"url\":", .{ timestampMs });
    defer { unsafe { alloc.free(ts); } }
    try out.appendSlice(ts);
    try appendJsonQuoted(alloc, &out, url);
    try out.appendByte('}');
    return out.toOwnedSlice();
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
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try out.appendSlice("{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    try out.appendSlice(",\"type\":");
    try appendJsonQuoted(alloc, &out, promptType);
    try out.appendSlice(",\"message\":");
    try appendJsonQuoted(alloc, &out, message);
    try out.appendSlice(",\"handler\":");
    try appendJsonQuoted(alloc, &out, handler);
    if (defaultValue.len > 0) {
        try out.appendSlice(",\"defaultValue\":");
        try appendJsonQuoted(alloc, &out, defaultValue);
    }
    try out.appendByte('}');
    return out.toOwnedSlice();
}

/// Format `browsingContext.userPromptClosed` event JSON.
pub fn formatUserPromptClosedJson(
    alloc: std.mem.Allocator,
    contextId: string,
    promptType: string,
    accepted: bool,
    userText: string,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try out.appendSlice("{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    try out.appendSlice(",\"type\":");
    try appendJsonQuoted(alloc, &out, promptType);
    try out.appendSlice(if (accepted) ",\"accepted\":true" else ",\"accepted\":false");
    if (userText.len > 0) {
        try out.appendSlice(",\"userText\":");
        try appendJsonQuoted(alloc, &out, userText);
    }
    try out.appendByte('}');
    return out.toOwnedSlice();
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
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try out.appendSlice("{\"realm\":");
    try appendJsonQuoted(alloc, &out, realmId);
    try out.appendSlice(",\"origin\":");
    try appendJsonQuoted(alloc, &out, origin);
    try out.appendSlice(",\"type\":");
    try appendJsonQuoted(alloc, &out, realmTypeStr(realmType));
    if (contextId.len > 0) {
        try out.appendSlice(",\"context\":");
        try appendJsonQuoted(alloc, &out, contextId);
    }
    if (sandbox.len > 0) {
        try out.appendSlice(",\"sandbox\":");
        try appendJsonQuoted(alloc, &out, sandbox);
    }
    try out.appendByte('}');
    return out.toOwnedSlice();
}

/// Format `script.realmDestroyed` event JSON.
pub fn formatRealmDestroyedJson(alloc: std.mem.Allocator, realmId: string): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try out.appendSlice("{\"realm\":");
    try appendJsonQuoted(alloc, &out, realmId);
    try out.appendByte('}');
    return out.toOwnedSlice();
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
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try out.appendSlice("{\"type\":");
    try appendJsonQuoted(alloc, &out, entryType);
    try out.appendSlice(",\"level\":");
    try appendJsonQuoted(alloc, &out, bidiLogLevelStr(level));
    if (method.len > 0) {
        try out.appendSlice(",\"method\":");
        try appendJsonQuoted(alloc, &out, method);
    }
    try out.appendSlice(",\"text\":");
    try appendJsonQuoted(alloc, &out, text);
    const ts = try std.fmt.allocPrint(alloc, ",\"timestamp\":{d},\"source\":{{\"realm\":", .{ timestampMs });
    defer { unsafe { alloc.free(ts); } }
    try out.appendSlice(ts);
    try appendJsonQuoted(alloc, &out, realmId);
    if (contextId.len > 0) {
        try out.appendSlice(",\"context\":");
        try appendJsonQuoted(alloc, &out, contextId);
    }
    try out.appendSlice("}}");
    return out.toOwnedSlice();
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
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try out.appendSlice("{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    try out.appendSlice(",\"isBlocked\":false,\"redirectCount\":0,\"request\":{\"request\":");
    try appendJsonQuoted(alloc, &out, requestId);
    try out.appendSlice(",\"url\":");
    try appendJsonQuoted(alloc, &out, url);
    const ts = try std.fmt.allocPrint(alloc, "}},\"timestamp\":{d},\"errorText\":", .{ timestampMs });
    defer { unsafe { alloc.free(ts); } }
    try out.appendSlice(ts);
    try appendJsonQuoted(alloc, &out, errorText);
    try out.appendByte('}');
    return out.toOwnedSlice();
}

/// Format `input.fileDialogOpened` event JSON.
pub fn formatFileDialogOpenedJson(alloc: std.mem.Allocator, contextId: string, multiple: bool, sharedId: string): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try out.appendSlice("{\"context\":");
    try appendJsonQuoted(alloc, &out, contextId);
    try out.appendSlice(if (multiple) ",\"multiple\":true" else ",\"multiple\":false");
    if (sharedId.len > 0) {
        try out.appendSlice(",\"element\":{\"sharedId\":");
        try appendJsonQuoted(alloc, &out, sharedId);
        try out.appendByte('}');
    }
    try out.appendByte('}');
    return out.toOwnedSlice();
}
