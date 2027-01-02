// packages/chromium-bidi/src/script_preload_injector.cp
// PreloadScript JavaScript wrapper generator & target synchronization (`PreloadScript.js`).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { appendJsonQuoted } from "./bidi_event_serializers.cp";

/// Build the wrapped IIFE JavaScript source passed to CDP `Page.addScriptToEvaluateOnNewDocument`
/// that invokes `functionDeclaration` with channel binding arguments (`PreloadScript.js`).
pub fn wrapPreloadScriptSource(
    alloc: std.mem.Allocator,
    functionDeclaration: string,
    channelBindingNames: []const string,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    try out.appendSlice("(() => { const fn = (");
    try out.appendSlice(functionDeclaration);
    try out.appendSlice("); return fn(");

    let i: usize = 0;
    while (i < channelBindingNames.len) {
        if (i > 0) try out.appendSlice(", ");
        try out.appendSlice("(v) => globalThis[");
        try appendJsonQuoted(alloc, &out, channelBindingNames[i]);
        try out.appendSlice("](JSON.stringify(v))");
        i += 1;
    }
    try out.appendSlice("); })();");
    return out.toOwnedSlice();
}

/// Build CDP `Page.addScriptToEvaluateOnNewDocument` params JSON with optional `worldName` sandbox.
pub fn buildCdpAddPreloadParams(
    alloc: std.mem.Allocator,
    wrappedSource: string,
    sandboxName: string,
    runImmediately: bool,
): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try out.appendSlice("{\"source\":");
    try appendJsonQuoted(alloc, &out, wrappedSource);
    if (sandboxName.len > 0) {
        try out.appendSlice(",\"worldName\":");
        try appendJsonQuoted(alloc, &out, sandboxName);
    }
    if (runImmediately) {
        try out.appendSlice(",\"runImmediately\":true");
    }
    try out.appendByte('}');
    return out.toOwnedSlice();
}

/// Build CDP `Page.removeScriptToEvaluateOnNewDocument` params JSON.
pub fn buildCdpRemovePreloadParams(alloc: std.mem.Allocator, cdpIdentifier: string): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try out.appendSlice("{\"identifier\":");
    try appendJsonQuoted(alloc, &out, cdpIdentifier);
    try out.appendByte('}');
    return out.toOwnedSlice();
}

/// Build CDP `Page.createIsolatedWorld` params JSON for a sandboxed BiDi evaluation.
pub fn buildCdpCreateIsolatedWorldParams(alloc: std.mem.Allocator, frameId: string, sandboxName: string): []u8! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    try out.appendSlice("{\"frameId\":");
    try appendJsonQuoted(alloc, &out, frameId);
    try out.appendSlice(",\"worldName\":");
    try appendJsonQuoted(alloc, &out, sandboxName);
    try out.appendSlice(",\"grantUniveralAccess\":true}");
    return out.toOwnedSlice();
}

/// Validate a preload script's `functionDeclaration` starts with a function expression or arrow form.
pub fn looksLikeFunctionDeclaration(src: string): bool {
    let i: usize = 0;
    while (i < src.len && (src[i] == ' ' || src[i] == '\t' || src[i] == '\n' || src[i] == '\r')) i += 1;
    if (i >= src.len) return false;
    const rest = src[i..];
    if (std.mem.startsWith(u8, rest, "function") || std.mem.startsWith(u8, rest, "async") || rest[0] == '(') {
        return true;
    }
    return std.mem.indexOf(u8, rest, "=>") != null;
}
