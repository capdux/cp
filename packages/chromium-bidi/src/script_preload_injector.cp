// packages/chromium-bidi/src/script_preload_injector.cp
// PreloadScript JavaScript wrapper generator & target synchronization (`PreloadScript.js`).

const std = @import("std");
import { appendJsonQuoted } from "./bidi_event_serializers.cp";

/// Build the wrapped IIFE JavaScript source passed to CDP `Page.addScriptToEvaluateOnNewDocument`
/// that invokes `functionDeclaration` with channel binding arguments (`PreloadScript.js`).
pub fn wrapPreloadScriptSource(
    alloc: std.mem.Allocator,
    functionDeclaration: string,
    channelBindingNames: []const string,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    try out.appendSlice(alloc, "(() => { const fn = (");
    try out.appendSlice(alloc, functionDeclaration);
    try out.appendSlice(alloc, "); return fn(");

    let i: usize = 0;
    while (i < channelBindingNames.len) {
        if (i > 0) try out.appendSlice(alloc, ", ");
        try out.appendSlice(alloc, "(v) => globalThis[");
        try appendJsonQuoted(alloc, &out, channelBindingNames[i]);
        try out.appendSlice(alloc, "](JSON.stringify(v))");
        i += 1;
    }
    try out.appendSlice(alloc, "); })();");
    return out.toOwnedSlice(alloc);
}

/// Build CDP `Page.addScriptToEvaluateOnNewDocument` params JSON with optional `worldName` sandbox.
pub fn buildCdpAddPreloadParams(
    alloc: std.mem.Allocator,
    wrappedSource: string,
    sandboxName: string,
    runImmediately: bool,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"source\":");
    try appendJsonQuoted(alloc, &out, wrappedSource);
    if (sandboxName.len > 0) {
        try out.appendSlice(alloc, ",\"worldName\":");
        try appendJsonQuoted(alloc, &out, sandboxName);
    }
    if (runImmediately) {
        try out.appendSlice(alloc, ",\"runImmediately\":true");
    }
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Build CDP `Page.removeScriptToEvaluateOnNewDocument` params JSON.
pub fn buildCdpRemovePreloadParams(alloc: std.mem.Allocator, cdpIdentifier: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"identifier\":");
    try appendJsonQuoted(alloc, &out, cdpIdentifier);
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Build CDP `Page.createIsolatedWorld` params JSON for a sandboxed BiDi evaluation.
pub fn buildCdpCreateIsolatedWorldParams(alloc: std.mem.Allocator, frameId: string, sandboxName: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"frameId\":");
    try appendJsonQuoted(alloc, &out, frameId);
    try out.appendSlice(alloc, ",\"worldName\":");
    try appendJsonQuoted(alloc, &out, sandboxName);
    try out.appendSlice(alloc, ",\"grantUniveralAccess\":true}");
    return out.toOwnedSlice(alloc);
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
