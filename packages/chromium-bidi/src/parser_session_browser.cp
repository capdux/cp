// packages/chromium-bidi/src/parser_session_browser.cp
// Pure-CP port of `src/protocol-parser/` & `bidiTab/BidiParser.js` for `session.*` and `browser.*` domains.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase, trim } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";
import { isKnownBidiEvent } from "./protocol_schema.cp";
import { ClientWindowState, DownloadBehaviorKind, DEFAULT_USER_CONTEXT_ID } from "./browser_context.cp";

/// Proxy configuration mode (`session.ProxyConfiguration`).
pub enum ProxyType {
    Direct = 0,
    AutoDetect = 1,
    Pac = 2,
    Manual = 3,
    System = 4,
}

pub fn parseProxyType(raw: string): ProxyType? {
    if (eqIgnoreCase(raw, "direct")) return ProxyType.Direct;
    if (eqIgnoreCase(raw, "autodetect")) return ProxyType.AutoDetect;
    if (eqIgnoreCase(raw, "pac")) return ProxyType.Pac;
    if (eqIgnoreCase(raw, "manual")) return ProxyType.Manual;
    if (eqIgnoreCase(raw, "system")) return ProxyType.System;
    return null;
}

/// `session.ProxyConfiguration` validated struct.
pub struct ProxyConfig {
    pub proxyType: ProxyType = ProxyType.Direct;
    pub proxyAutoconfigUrl: string = "";
    pub httpProxy: string = "";
    pub sslProxy: string = "";
    pub socksProxy: string = "";
    pub socksVersion: u8 = 5;
    pub noProxy: string = "";

    pub fn validate(): BidiException? {
        if (_.proxyType == ProxyType.Pac && _.proxyAutoconfigUrl.len == 0) {
            return BidiException.invalidArgument("PAC proxy requires proxyAutoconfigUrl");
        }
        if (_.proxyType == ProxyType.Manual && _.socksProxy.len > 0 && (_.socksVersion < 4 || _.socksVersion > 5)) {
            return BidiException.invalidArgument("socksVersion must be 4 or 5");
        }
        return null;
    }
}

/// `session.UserPromptHandlerType`.
pub enum PromptHandlerAction {
    Accept = 0,
    Dismiss = 1,
    Ignore = 2,
}

pub fn parsePromptHandlerAction(raw: string): PromptHandlerAction? {
    if (eqIgnoreCase(raw, "accept")) return PromptHandlerAction.Accept;
    if (eqIgnoreCase(raw, "dismiss")) return PromptHandlerAction.Dismiss;
    if (eqIgnoreCase(raw, "ignore")) return PromptHandlerAction.Ignore;
    return null;
}

/// `session.UserPromptHandler` capabilities configuration.
pub struct UserPromptHandlerConfig {
    pub alert: PromptHandlerAction = PromptHandlerAction.Dismiss;
    pub beforeUnload: PromptHandlerAction = PromptHandlerAction.Accept;
    pub confirm: PromptHandlerAction = PromptHandlerAction.Dismiss;
    pub defaultAction: PromptHandlerAction = PromptHandlerAction.Dismiss;
    pub file: PromptHandlerAction = PromptHandlerAction.Dismiss;
    pub prompt: PromptHandlerAction = PromptHandlerAction.Dismiss;
}

/// Validated `session.new` capabilities request (`session.NewParameters`).
pub struct SessionNewParams {
    pub acceptInsecureCerts: bool = false;
    pub browserName: string = "";
    pub browserVersion: string = "";
    pub platformName: string = "";
    pub proxy: ProxyConfig? = null;
    pub unhandledPromptBehavior: UserPromptHandlerConfig = UserPromptHandlerConfig{},

    pub fn validate(): BidiException? {
        if (p := _.proxy) {
            if (err := p.validate()) return err;
        }
        return null;
    }
}

/// Validated `session.subscribe` parameters (`session.SubscriptionRequest`).
pub struct SessionSubscribeParams {
    pub events: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub contexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub userContexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.events.deinit();
        _.contexts.deinit();
        _.userContexts.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.events.items.len == 0) {
            return BidiException.invalidArgument("session.subscribe requires at least one event");
        }
        if (_.contexts.items.len > 0 && _.userContexts.items.len > 0) {
            return BidiException.invalidArgument("session.subscribe cannot specify both contexts and userContexts");
        }
        let i: usize = 0;
        while (i < _.events.items.len) {
            if (!isKnownBidiEvent(_.events.items[i])) {
                return BidiException.invalidArgument("Unknown BiDi event name in session.subscribe");
            }
            i += 1;
        }
        return null;
    }
}

/// Validated `session.unsubscribe` parameters (`session.UnsubscribeParameters`).
pub struct SessionUnsubscribeParams {
    pub subscriptions: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub events: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub contexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.subscriptions.deinit();
        _.events.deinit();
        _.contexts.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.subscriptions.items.len == 0 && _.events.items.len == 0) {
            return BidiException.invalidArgument("session.unsubscribe requires subscriptions or events");
        }
        if (_.subscriptions.items.len > 0 && _.events.items.len > 0) {
            return BidiException.invalidArgument("session.unsubscribe cannot mix subscriptions and events");
        }
        return null;
    }
}

/// Validated `browser.createUserContext` parameters.
pub struct CreateUserContextParams {
    pub acceptInsecureCerts: bool = false;
    pub proxy: ProxyConfig? = null;
    pub unhandledPromptBehavior: UserPromptHandlerConfig? = null;

    pub fn validate(): BidiException? {
        if (p := _.proxy) {
            if (err := p.validate()) return err;
        }
        return null;
    }
}

/// Validated `browser.removeUserContext` parameters.
pub struct RemoveUserContextParams {
    pub userContext: string = "";

    pub fn validate(): BidiException? {
        if (_.userContext.len == 0) {
            return BidiException.invalidArgument("userContext is required");
        }
        if (std.mem.eql(u8, _.userContext, DEFAULT_USER_CONTEXT_ID)) {
            return BidiException.invalidArgument("Cannot remove default userContext");
        }
        return null;
    }
}

/// Validated `browser.setClientWindowState` parameters.
pub struct SetClientWindowStateParams {
    pub clientWindow: string = "";
    pub state: ClientWindowState = ClientWindowState.Normal;
    pub x: i32? = null;
    pub y: i32? = null;
    pub width: u32? = null;
    pub height: u32? = null;

    pub fn validate(): BidiException? {
        if (_.clientWindow.len == 0) {
            return BidiException.invalidArgument("clientWindow ID is required");
        }
        if (_.state != ClientWindowState.Normal && (_.x != null || _.y != null || _.width != null || _.height != null)) {
            return BidiException.invalidArgument("Window geometry can only be set when state is normal");
        }
        if (w := _.width) {
            if (w == 0) return BidiException.invalidArgument("Window width must be positive");
        }
        if (h := _.height) {
            if (h == 0) return BidiException.invalidArgument("Window height must be positive");
        }
        return null;
    }
}

/// Validated `browser.setDownloadBehavior` parameters.
pub struct SetDownloadBehaviorParams {
    pub behavior: DownloadBehaviorKind = DownloadBehaviorKind.Default;
    pub destinationFolder: string = "";
    pub userContexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.userContexts.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.behavior == DownloadBehaviorKind.Allowed && _.destinationFolder.len == 0) {
            return BidiException.invalidArgument("Allowed download behavior requires destinationFolder");
        }
        return null;
    }
}
