// packages/chromium-bidi/src/protocol_schema.cp
// Complete W3C WebDriver BiDi method & event schema catalog (`src/protocol-parser/` & `src/protocol/generated/`).

const std = @import("std");
import { extractBidiDomain } from "./protocol_errors.cp";

/// All standard W3C WebDriver BiDi + Chromium-BiDi command methods.
pub const KNOWN_BIDI_METHODS: [64]string = [
    // session
    "session.status",
    "session.new",
    "session.end",
    "session.subscribe",
    "session.unsubscribe",
    // browser
    "browser.close",
    "browser.createUserContext",
    "browser.getClientWindows",
    "browser.getUserContexts",
    "browser.removeUserContext",
    "browser.setClientWindowState",
    "browser.setDownloadBehavior",
    // browsingContext
    "browsingContext.activate",
    "browsingContext.captureScreenshot",
    "browsingContext.close",
    "browsingContext.create",
    "browsingContext.getTree",
    "browsingContext.handleUserPrompt",
    "browsingContext.locateNodes",
    "browsingContext.navigate",
    "browsingContext.print",
    "browsingContext.reload",
    "browsingContext.setViewport",
    "browsingContext.traverseHistory",
    // script
    "script.addPreloadScript",
    "script.callFunction",
    "script.disown",
    "script.evaluate",
    "script.getRealms",
    "script.removePreloadScript",
    // network
    "network.addDataCollector",
    "network.addIntercept",
    "network.continueRequest",
    "network.continueResponse",
    "network.continueWithAuth",
    "network.disownData",
    "network.failRequest",
    "network.getData",
    "network.provideResponse",
    "network.removeDataCollector",
    "network.removeIntercept",
    "network.setCacheBehavior",
    "network.setExtraHeaders",
    // input
    "input.performActions",
    "input.releaseActions",
    "input.setFiles",
    // storage
    "storage.getCookies",
    "storage.setCookie",
    "storage.deleteCookies",
    // emulation
    "emulation.setGeolocationOverride",
    "emulation.setLocaleOverride",
    "emulation.setNetworkConditions",
    "emulation.setScreenOrientationOverride",
    "emulation.setScriptingEnabled",
    "emulation.setTimezoneOverride",
    "emulation.setTouchOverride",
    "emulation.setUserAgentOverride",
    // permissions / bluetooth / webExtension / cdp
    "permissions.setPermission",
    "bluetooth.handleRequestDevicePrompt",
    "bluetooth.simulateAdapter",
    "bluetooth.simulatePreconnectedPeripheral",
    "webExtension.install",
    "webExtension.uninstall",
    "cdp.sendCommand",
];

/// All standard W3C WebDriver BiDi event names.
pub const KNOWN_BIDI_EVENTS: [26]string = [
    "browsingContext.contextCreated",
    "browsingContext.contextDestroyed",
    "browsingContext.navigationStarted",
    "browsingContext.fragmentNavigated",
    "browsingContext.historyUpdated",
    "browsingContext.domContentLoaded",
    "browsingContext.load",
    "browsingContext.downloadWillBegin",
    "browsingContext.downloadEnd",
    "browsingContext.navigationAborted",
    "browsingContext.navigationCommitted",
    "browsingContext.navigationFailed",
    "browsingContext.userPromptClosed",
    "browsingContext.userPromptOpened",
    "network.authRequired",
    "network.beforeRequestSent",
    "network.fetchError",
    "network.responseCompleted",
    "network.responseStarted",
    "script.message",
    "script.realmCreated",
    "script.realmDestroyed",
    "log.entryAdded",
    "input.fileDialogOpened",
    "bluetooth.requestDevicePromptUpdated",
    "speculation.prefetchStatusUpdated",
];

/// Check if `method` is a recognized WebDriver BiDi command method.
pub fn isKnownBidiMethod(method: string): bool {
    let i: usize = 0;
    while (i < KNOWN_BIDI_METHODS.len) {
        if (std.mem.eql(u8, KNOWN_BIDI_METHODS[i], method)) return true;
        i += 1;
    }
    return false;
}

/// Check if `eventName` is a recognized WebDriver BiDi event name (or valid domain wildcard).
pub fn isKnownBidiEvent(eventName: string): bool {
    let i: usize = 0;
    while (i < KNOWN_BIDI_EVENTS.len) {
        if (std.mem.eql(u8, KNOWN_BIDI_EVENTS[i], eventName)) return true;
        i += 1;
    }
    // Check domain-level subscription (e.g. "browsingContext", "network", "script", "log")
    i = 0;
    while (i < KNOWN_BIDI_EVENTS.len) {
        if (std.mem.eql(u8, extractBidiDomain(KNOWN_BIDI_EVENTS[i]), eventName)) return true;
        i += 1;
    }
    return false;
}

/// List all known BiDi methods belonging to a given `domain`.
pub fn listMethodsForDomain(alloc: std.mem.Allocator, domain: string): std.ArrayListUnmanaged(string)! {
    let out: std.ArrayListUnmanaged(string) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < KNOWN_BIDI_METHODS.len) {
        if (std.mem.eql(u8, extractBidiDomain(KNOWN_BIDI_METHODS[i]), domain)) {
            try out.append(alloc, KNOWN_BIDI_METHODS[i]);
        }
        i += 1;
    }
    return out;
}

/// List all known BiDi events belonging to a given `domain`.
pub fn listEventsForDomain(alloc: std.mem.Allocator, domain: string): std.ArrayListUnmanaged(string)! {
    let out: std.ArrayListUnmanaged(string) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < KNOWN_BIDI_EVENTS.len) {
        if (std.mem.eql(u8, extractBidiDomain(KNOWN_BIDI_EVENTS[i]), domain)) {
            try out.append(alloc, KNOWN_BIDI_EVENTS[i]);
        }
        i += 1;
    }
    return out;
}
