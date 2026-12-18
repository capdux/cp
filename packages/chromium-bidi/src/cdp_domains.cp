// packages/chromium-bidi/src/cdp_domains.cp
// Chrome DevTools Protocol (CDP) domain command JSON builders used by chromium-bidi mapper
// to translate WebDriver BiDi commands into CDP Page / Runtime / Network / Fetch / Emulation / Storage calls.

const std = @import("std");

/// Build CDP `Page.navigate` params JSON.
pub fn cdpPageNavigateParams(alloc: std.mem.Allocator, url: string, frameId: string): []u8! {
    if (frameId.len > 0) {
        return std.fmt.allocPrint(alloc, "{{\"url\":\"{s}\",\"frameId\":\"{s}\"}}", .{ url, frameId });
    }
    return std.fmt.allocPrint(alloc, "{{\"url\":\"{s}\"}}", .{ url });
}

/// Build CDP `Page.reload` params JSON.
pub fn cdpPageReloadParams(alloc: std.mem.Allocator, ignoreCache: bool): []u8! {
    return std.fmt.allocPrint(alloc, "{{\"ignoreCache\":{s}}}", .{ if (ignoreCache) "true" else "false" });
}

/// Build CDP `Page.handleJavaScriptDialog` params JSON.
pub fn cdpHandleDialogParams(alloc: std.mem.Allocator, accept: bool, promptText: string): []u8! {
    if (promptText.len > 0) {
        return std.fmt.allocPrint(
            alloc,
            "{{\"accept\":{s},\"promptText\":\"{s}\"}}",
            .{ if (accept) "true" else "false", promptText },
        );
    }
    return std.fmt.allocPrint(alloc, "{{\"accept\":{s}}}", .{ if (accept) "true" else "false" });
}

/// Build CDP `Emulation.setDeviceMetricsOverride` params JSON.
pub fn cdpSetViewportParams(alloc: std.mem.Allocator, width: u32, height: u32, dpr: f64, mobile: bool): []u8! {
    return std.fmt.allocPrint(
        alloc,
        "{{\"width\":{d},\"height\":{d},\"deviceScaleFactor\":{d},\"mobile\":{s}}}",
        .{ width, height, dpr, if (mobile) "true" else "false" },
    );
}

/// Build CDP `Emulation.setGeolocationOverride` params JSON.
pub fn cdpSetGeolocationParams(alloc: std.mem.Allocator, lat: f64, lon: f64, acc: f64): []u8! {
    return std.fmt.allocPrint(alloc, "{{\"latitude\":{d},\"longitude\":{d},\"accuracy\":{d}}}", .{ lat, lon, acc });
}

/// Build CDP `Emulation.setTimezoneOverride` params JSON.
pub fn cdpSetTimezoneParams(alloc: std.mem.Allocator, tzId: string): []u8! {
    return std.fmt.allocPrint(alloc, "{{\"timezoneId\":\"{s}\"}}", .{ tzId });
}

/// Build CDP `Emulation.setUserAgentOverride` params JSON.
pub fn cdpSetUserAgentParams(alloc: std.mem.Allocator, ua: string): []u8! {
    return std.fmt.allocPrint(alloc, "{{\"userAgent\":\"{s}\"}}", .{ ua });
}

/// Build CDP `Network.setCacheDisabled` params JSON.
pub fn cdpSetCacheDisabledParams(alloc: std.mem.Allocator, disabled: bool): []u8! {
    return std.fmt.allocPrint(alloc, "{{\"cacheDisabled\":{s}}}", .{ if (disabled) "true" else "false" });
}

/// Build CDP `Fetch.failRequest` params JSON.
pub fn cdpFetchFailRequestParams(alloc: std.mem.Allocator, requestId: string, errorReason: string): []u8! {
    return std.fmt.allocPrint(alloc, "{{\"requestId\":\"{s}\",\"errorReason\":\"{s}\"}}", .{ requestId, errorReason });
}

/// Build CDP `Fetch.continueRequest` params JSON.
pub fn cdpFetchContinueRequestParams(alloc: std.mem.Allocator, requestId: string, urlOpt: string, methodOpt: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"requestId\":\"");
    try out.appendSlice(alloc, requestId);
    try out.append(alloc, '"');
    if (urlOpt.len > 0) {
        try out.appendSlice(alloc, ",\"url\":\"");
        try out.appendSlice(alloc, urlOpt);
        try out.append(alloc, '"');
    }
    if (methodOpt.len > 0) {
        try out.appendSlice(alloc, ",\"method\":\"");
        try out.appendSlice(alloc, methodOpt);
        try out.append(alloc, '"');
    }
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Build CDP `Runtime.evaluate` params JSON.
pub fn cdpRuntimeEvaluateParams(alloc: std.mem.Allocator, expr: string, contextId: i64, awaitPromise: bool): []u8! {
    return std.fmt.allocPrint(
        alloc,
        "{{\"expression\":\"{s}\",\"contextId\":{d},\"awaitPromise\":{s},\"returnByValue\":false}}",
        .{ expr, contextId, if (awaitPromise) "true" else "false" },
    );
}

/// Build CDP `Target.createTarget` params JSON.
pub fn cdpCreateTargetParams(alloc: std.mem.Allocator, url: string, browserContextId: string): []u8! {
    if (browserContextId.len > 0 && !std.mem.eql(u8, browserContextId, "default")) {
        return std.fmt.allocPrint(
            alloc,
            "{{\"url\":\"{s}\",\"browserContextId\":\"{s}\"}}",
            .{ url, browserContextId },
        );
    }
    return std.fmt.allocPrint(alloc, "{{\"url\":\"{s}\"}}", .{ url });
}

/// Build CDP `Target.closeTarget` params JSON.
pub fn cdpCloseTargetParams(alloc: std.mem.Allocator, targetId: string): []u8! {
    return std.fmt.allocPrint(alloc, "{{\"targetId\":\"{s}\"}}", .{ targetId });
}

/// Build CDP `Page.captureScreenshot` params JSON.
pub fn cdpCaptureScreenshotParams(alloc: std.mem.Allocator, format: string, quality: u8, fromSurface: bool): []u8! {
    return std.fmt.allocPrint(
        alloc,
        "{{\"format\":\"{s}\",\"quality\":{d},\"fromSurface\":{s}}}",
        .{ format, quality, if (fromSurface) "true" else "false" },
    );
}
