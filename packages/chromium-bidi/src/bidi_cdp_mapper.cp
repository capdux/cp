// packages/chromium-bidi/src/bidi_cdp_mapper.cp
// Comprehensive WebDriver BiDi -> Chrome DevTools Protocol (CDP) command translator
// covering browsingContext, script, network, storage, emulation, browser, and permissions domains.

const std = @import("std");
import { CdpConnection } from "./cdp_connection.cp";
import { BidiViewport, PrintOptions } from "./browsing_context.cp";
import { GeolocationOverride } from "./log_emulation.cp";
import { BidiCookie, CookieSameSite, sameSiteStr } from "./storage_cookies.cp";
import { NetworkHeader, CacheBehavior } from "./network_core.cp";
import { appendJsonQuoted } from "./bidi_event_serializers.cp";
import { Base64 } from "cap:encoding";

/// Result of translating a BiDi command into one or more CDP commands queued on `CdpConnection`.
pub struct CdpTranslationResult {
    pub commandsQueued: usize = 0;
    pub firstCdpId: u64 = 0;
    pub lastCdpId: u64 = 0;
}

/// High-level BiDi-to-CDP command translator (`CommandProcessor.js` + domain processors).
pub struct BidiCdpTranslator {
    pub conn: *CdpConnection;

    pub static fn init(conn: *CdpConnection): BidiCdpTranslator {
        return BidiCdpTranslator{ conn: conn };
    }

    /// Translate `browsingContext.navigate` -> `Page.navigate`.
    pub fn translateNavigate(*_, alloc: std.mem.Allocator, sessionId: string, frameId: string, url: string): CdpTranslationResult! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        try p.appendSlice(alloc, "{\"url\":");
        try appendJsonQuoted(alloc, &p, url);
        if (frameId.len > 0) {
            try p.appendSlice(alloc, ",\"frameId\":");
            try appendJsonQuoted(alloc, &p, frameId);
        }
        try p.append(alloc, '}');
        const id = try _.conn.sendCommand(alloc, sessionId, "Page.navigate", p.items);
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `browsingContext.reload` -> `Page.reload`.
    pub fn translateReload(*_, alloc: std.mem.Allocator, sessionId: string, ignoreCache: bool): CdpTranslationResult! {
        const params: string = if (ignoreCache) "{\"ignoreCache\":true}" else "{\"ignoreCache\":false}";
        const id = try _.conn.sendCommand(alloc, sessionId, "Page.reload", params);
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `browsingContext.activate` -> `Page.bringToFront`.
    pub fn translateActivate(*_, alloc: std.mem.Allocator, sessionId: string): CdpTranslationResult! {
        const id = try _.conn.sendCommand(alloc, sessionId, "Page.bringToFront", "{}");
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `browsingContext.setViewport` -> `Emulation.setDeviceMetricsOverride` or `clearDeviceMetricsOverride`.
    pub fn translateSetViewport(*_, alloc: std.mem.Allocator, sessionId: string, vpOpt: BidiViewport?): CdpTranslationResult! {
        if (vp := vpOpt) {
            const params = try std.fmt.allocPrint(
                alloc,
                "{{\"width\":{d},\"height\":{d},\"deviceScaleFactor\":{d},\"mobile\":false}}",
                .{ vp.width, vp.height, vp.devicePixelRatio },
            );
            defer { unsafe { alloc.free(params); } }
            const id = try _.conn.sendCommand(alloc, sessionId, "Emulation.setDeviceMetricsOverride", params);
            return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
        }
        const id = try _.conn.sendCommand(alloc, sessionId, "Emulation.clearDeviceMetricsOverride", "{}");
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `browsingContext.print` -> `Page.printToPDF` (converting cm -> inches).
    pub fn translatePrint(*_, alloc: std.mem.Allocator, sessionId: string, opts: PrintOptions): CdpTranslationResult! {
        const params = try std.fmt.allocPrint(
            alloc,
            "{{\"landscape\":{s},\"printBackground\":{s},\"scale\":{d},\"paperWidth\":{d},\"paperHeight\":{d},\"marginTop\":{d},\"marginBottom\":{d},\"marginLeft\":{d},\"marginRight\":{d},\"preferCSSPageSize\":{s}}}",
            .{
                if (opts.landscape) "true" else "false",
                if (opts.background) "true" else "false",
                opts.scale,
                opts.paperWidthInches(),
                opts.paperHeightInches(),
                opts.marginTopCm / 2.54,
                opts.marginBottomCm / 2.54,
                opts.marginLeftCm / 2.54,
                opts.marginRightCm / 2.54,
                if (!opts.shrinkToFit) "true" else "false",
            },
        );
        defer { unsafe { alloc.free(params); } }
        const id = try _.conn.sendCommand(alloc, sessionId, "Page.printToPDF", params);
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `browsingContext.handleUserPrompt` -> `Page.handleJavaScriptDialog`.
    pub fn translateHandleUserPrompt(*_, alloc: std.mem.Allocator, sessionId: string, accept: bool, userText: string): CdpTranslationResult! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        try p.appendSlice(alloc, if (accept) "{\"accept\":true" else "{\"accept\":false");
        if (userText.len > 0) {
            try p.appendSlice(alloc, ",\"promptText\":");
            try appendJsonQuoted(alloc, &p, userText);
        }
        try p.append(alloc, '}');
        const id = try _.conn.sendCommand(alloc, sessionId, "Page.handleJavaScriptDialog", p.items);
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `browsingContext.create` -> `Target.createTarget`.
    pub fn translateCreateContext(*_, alloc: std.mem.Allocator, userContextId: string, background: bool): CdpTranslationResult! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        try p.appendSlice(alloc, "{\"url\":\"about:blank\"");
        if (userContextId.len > 0 && !std.mem.eql(u8, userContextId, "default")) {
            try p.appendSlice(alloc, ",\"browserContextId\":");
            try appendJsonQuoted(alloc, &p, userContextId);
        }
        if (background) {
            try p.appendSlice(alloc, ",\"background\":true");
        }
        try p.append(alloc, '}');
        const id = try _.conn.sendCommand(alloc, "", "Target.createTarget", p.items);
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `browsingContext.close` -> `Page.close` or `Target.closeTarget`.
    pub fn translateCloseContext(*_, alloc: std.mem.Allocator, targetId: string, sessionId: string, promptUnload: bool): CdpTranslationResult! {
        if (promptUnload && sessionId.len > 0) {
            const id = try _.conn.sendCommand(alloc, sessionId, "Page.close", "{}");
            return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
        }
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        try p.appendSlice(alloc, "{\"targetId\":");
        try appendJsonQuoted(alloc, &p, targetId);
        try p.append(alloc, '}');
        const id = try _.conn.sendCommand(alloc, "", "Target.closeTarget", p.items);
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `script.evaluate` -> `Runtime.evaluate`.
    pub fn translateEvaluate(*_, alloc: std.mem.Allocator, sessionId: string, execCtxId: i64, expr: string, awaitPromise: bool, userGesture: bool): CdpTranslationResult! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        try p.appendSlice(alloc, "{\"expression\":");
        try appendJsonQuoted(alloc, &p, expr);
        const tail = try std.fmt.allocPrint(
            alloc,
            ",\"contextId\":{d},\"awaitPromise\":{s},\"userGesture\":{s},\"serializationOptions\":{{\"serialization\":\"deep\"}}}}",
            .{ execCtxId, if (awaitPromise) "true" else "false", if (userGesture) "true" else "false" },
        );
        defer { unsafe { alloc.free(tail); } }
        try p.appendSlice(alloc, tail);
        const id = try _.conn.sendCommand(alloc, sessionId, "Runtime.evaluate", p.items);
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `script.disown` -> `Runtime.releaseObject` for each handle.
    pub fn translateDisown(*_, alloc: std.mem.Allocator, sessionId: string, objectIds: []const string): CdpTranslationResult! {
        let firstId: u64 = 0;
        let lastId: u64 = 0;
        let i: usize = 0;
        while (i < objectIds.len) {
            let p: std.ArrayListUnmanaged(u8) = .empty;
            defer p.deinit(alloc);
            try p.appendSlice(alloc, "{\"objectId\":");
            try appendJsonQuoted(alloc, &p, objectIds[i]);
            try p.append(alloc, '}');
            const cid = try _.conn.sendCommand(alloc, sessionId, "Runtime.releaseObject", p.items);
            if (i == 0) firstId = cid;
            lastId = cid;
            i += 1;
        }
        return CdpTranslationResult{ commandsQueued: objectIds.len, firstCdpId: firstId, lastCdpId: lastId };
    }

    /// Translate `network.provideResponse` -> `Fetch.fulfillRequest` (base64 encoding body).
    pub fn translateProvideResponse(
        *_,
        alloc: std.mem.Allocator,
        sessionId: string,
        fetchId: string,
        statusCode: u16,
        reasonPhrase: string,
        headers: []const NetworkHeader,
        body: []const u8,
    ): CdpTranslationResult! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        try p.appendSlice(alloc, "{\"requestId\":");
        try appendJsonQuoted(alloc, &p, fetchId);
        const sc = try std.fmt.allocPrint(alloc, ",\"responseCode\":{d}", .{ statusCode });
        defer { unsafe { alloc.free(sc); } }
        try p.appendSlice(alloc, sc);
        if (reasonPhrase.len > 0) {
            try p.appendSlice(alloc, ",\"responsePhrase\":");
            try appendJsonQuoted(alloc, &p, reasonPhrase);
        }
        if (headers.len > 0) {
            try p.appendSlice(alloc, ",\"responseHeaders\":[");
            let i: usize = 0;
            while (i < headers.len) {
                if (i > 0) try p.append(alloc, ',');
                try p.appendSlice(alloc, "{\"name\":");
                try appendJsonQuoted(alloc, &p, headers[i].name);
                try p.appendSlice(alloc, ",\"value\":");
                try appendJsonQuoted(alloc, &p, headers[i].value);
                try p.append(alloc, '}');
                i += 1;
            }
            try p.append(alloc, ']');
        }
        if (body.len > 0) {
            const b64 = try Base64.encode(alloc, body);
            defer { unsafe { alloc.free(b64); } }
            try p.appendSlice(alloc, ",\"body\":");
            try appendJsonQuoted(alloc, &p, b64);
        }
        try p.append(alloc, '}');
        const id = try _.conn.sendCommand(alloc, sessionId, "Fetch.fulfillRequest", p.items);
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `network.setCacheBehavior` -> `Network.setCacheDisabled`.
    pub fn translateSetCacheBehavior(*_, alloc: std.mem.Allocator, sessionId: string, behavior: CacheBehavior): CdpTranslationResult! {
        const params: string = if (behavior == CacheBehavior.Bypass) "{\"cacheDisabled\":true}" else "{\"cacheDisabled\":false}";
        const id = try _.conn.sendCommand(alloc, sessionId, "Network.setCacheDisabled", params);
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `storage.setCookie` -> `Storage.setCookies`.
    pub fn translateSetCookie(*_, alloc: std.mem.Allocator, cookie: BidiCookie): CdpTranslationResult! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        try p.appendSlice(alloc, "{\"cookies\":[{\"name\":");
        try appendJsonQuoted(alloc, &p, cookie.name);
        try p.appendSlice(alloc, ",\"value\":");
        try appendJsonQuoted(alloc, &p, cookie.value);
        try p.appendSlice(alloc, ",\"domain\":");
        try appendJsonQuoted(alloc, &p, cookie.domain);
        try p.appendSlice(alloc, ",\"path\":");
        try appendJsonQuoted(alloc, &p, cookie.path);
        try p.appendSlice(alloc, if (cookie.secure) ",\"secure\":true" else ",\"secure\":false");
        try p.appendSlice(alloc, if (cookie.httpOnly) ",\"httpOnly\":true" else ",\"httpOnly\":false");
        try p.appendSlice(alloc, ",\"sameSite\":");
        try appendJsonQuoted(alloc, &p, sameSiteStr(cookie.sameSite));
        try p.appendSlice(alloc, "}]}");
        const id = try _.conn.sendCommand(alloc, "", "Storage.setCookies", p.items);
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `emulation.setGeolocationOverride` -> `Emulation.setGeolocationOverride` or `clearGeolocationOverride`.
    pub fn translateSetGeolocation(*_, alloc: std.mem.Allocator, sessionId: string, geoOpt: GeolocationOverride?): CdpTranslationResult! {
        if (g := geoOpt) {
            const params = try std.fmt.allocPrint(
                alloc,
                "{{\"latitude\":{d},\"longitude\":{d},\"accuracy\":{d}}}",
                .{ g.latitude, g.longitude, g.accuracy },
            );
            defer { unsafe { alloc.free(params); } }
            const id = try _.conn.sendCommand(alloc, sessionId, "Emulation.setGeolocationOverride", params);
            return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
        }
        const id = try _.conn.sendCommand(alloc, sessionId, "Emulation.clearGeolocationOverride", "{}");
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `browser.createUserContext` -> `Target.createBrowserContext`.
    pub fn translateCreateUserContext(*_, alloc: std.mem.Allocator, proxyServer: string): CdpTranslationResult! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        try p.append(alloc, '{');
        if (proxyServer.len > 0) {
            try p.appendSlice(alloc, "\"proxyServer\":");
            try appendJsonQuoted(alloc, &p, proxyServer);
        }
        try p.append(alloc, '}');
        const id = try _.conn.sendCommand(alloc, "", "Target.createBrowserContext", p.items);
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `browser.removeUserContext` -> `Target.disposeBrowserContext`.
    pub fn translateRemoveUserContext(*_, alloc: std.mem.Allocator, browserContextId: string): CdpTranslationResult! {
        let p: std.ArrayListUnmanaged(u8) = .empty;
        defer p.deinit(alloc);
        try p.appendSlice(alloc, "{\"browserContextId\":");
        try appendJsonQuoted(alloc, &p, browserContextId);
        try p.append(alloc, '}');
        const id = try _.conn.sendCommand(alloc, "", "Target.disposeBrowserContext", p.items);
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }

    /// Translate `browser.close` -> `Browser.close`.
    pub fn translateBrowserClose(*_, alloc: std.mem.Allocator): CdpTranslationResult! {
        const id = try _.conn.sendCommand(alloc, "", "Browser.close", "{}");
        return CdpTranslationResult{ commandsQueued: 1, firstCdpId: id, lastCdpId: id };
    }
}
