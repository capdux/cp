// packages/chromium-bidi/src/browser_context.cp
// Pure-CP port of `src/bidiMapper/modules/browser/`:
// BrowserProcessor, ContextConfig, ContextConfigStorage, and UserContextStorage.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiException, ErrorCode } from "./protocol_errors.cp";

pub const DEFAULT_USER_CONTEXT_ID: string = "default";

/// Browser client window state (`browser.ClientWindowState`).
pub enum ClientWindowState {
    Normal = 0,
    Maximized = 1,
    Minimized = 2,
    Fullscreen = 3,
}

pub fn clientWindowStateStr(s: ClientWindowState): string {
    return switch (s) {
        ClientWindowState.Normal => "normal",
        ClientWindowState.Maximized => "maximized",
        ClientWindowState.Minimized => "minimized",
        ClientWindowState.Fullscreen => "fullscreen",
    };
}

pub fn parseClientWindowState(raw: string): ClientWindowState? {
    if (eqIgnoreCase(raw, "normal")) return ClientWindowState.Normal;
    if (eqIgnoreCase(raw, "maximized")) return ClientWindowState.Maximized;
    if (eqIgnoreCase(raw, "minimized")) return ClientWindowState.Minimized;
    if (eqIgnoreCase(raw, "fullscreen")) return ClientWindowState.Fullscreen;
    return null;
}

/// Browser window geometry & state (`browser.ClientWindowInfo`).
pub struct ClientWindowInfo {
    pub clientWindow: string = "";
    pub active: bool = true;
    pub state: ClientWindowState = ClientWindowState.Normal;
    pub x: i32 = 0;
    pub y: i32 = 0;
    pub width: u32 = 1280;
    pub height: u32 = 720;
}

/// Download behavior policy (`browser.setDownloadBehavior`).
pub enum DownloadBehaviorKind {
    Default = 0,
    Allowed = 1,
    Denied = 2,
}

pub struct DownloadBehavior {
    pub kind: DownloadBehaviorKind = DownloadBehaviorKind.Default;
    pub destinationFolder: string = "";
}

/// User context (`browser.UserContextInfo`) representing an isolated cookie/storage profile.
pub struct UserContextInfo {
    pub userContextId: string = DEFAULT_USER_CONTEXT_ID;
    pub acceptInsecureCerts: bool = false;
    pub proxyUrl: string = "";
    pub downloadBehavior: DownloadBehavior = DownloadBehavior{},
    pub removed: bool = false;
}

/// Stores and manages browser user contexts (`UserContextStorage.js`).
pub struct UserContextStorage {
    pub contexts: ManagedVec<UserContextInfo>;
    pub nextId: u64;

    pub static fn init(alloc: std.mem.Allocator): UserContextStorage! {
        let out = UserContextStorage{
            contexts: ManagedVec<UserContextInfo>.init(alloc),
            nextId: 1,
        };
        errdefer out.deinit(alloc);
        try out.contexts.push(UserContextInfo{ userContextId: DEFAULT_USER_CONTEXT_ID });
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.contexts.deinit();
    }

    pub fn createUserContext(*_, alloc: std.mem.Allocator, id: string, acceptInsecureCerts: bool, proxyUrl: string): UserContextInfo! {
        const info = UserContextInfo{
            userContextId: id,
            acceptInsecureCerts: acceptInsecureCerts,
            proxyUrl: proxyUrl,
        };
        if (_.contexts.capacity() == 0) _.contexts.alloc = alloc;
        try _.contexts.push(info);
        return info;
    }

    pub fn removeUserContext(*_, id: string): BidiException? {
        if (std.mem.eql(u8, id, DEFAULT_USER_CONTEXT_ID)) {
            return BidiException.invalidArgument("Default user context cannot be removed");
        }
        let i: usize = 0;
        while (i < _.contexts.items.len) {
            if (!_.contexts.items[i].removed && std.mem.eql(u8, _.contexts.items[i].userContextId, id)) {
                _.contexts.items[i].removed = true;
                return null;
            }
            i += 1;
        }
        return BidiException.noSuchUserContext("User context not found");
    }

    pub fn find(id: string): UserContextInfo? {
        let i: usize = 0;
        while (i < _.contexts.items.len) {
            if (!_.contexts.items[i].removed && std.mem.eql(u8, _.contexts.items[i].userContextId, id)) {
                return _.contexts.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn activeCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.contexts.items.len) {
            if (!_.contexts.items[i].removed) cnt += 1;
            i += 1;
        }
        return cnt;
    }
}

/// Per-context / per-user-context / global emulation & network configuration (`ContextConfig.js`).
pub struct ContextConfig {
    pub scopeKey: string = "global"; // "global", "uc:<id>", or "ctx:<id>"
    pub acceptInsecureCerts: bool? = null;
    pub viewportWidth: u32? = null;
    pub viewportHeight: u32? = null;
    pub devicePixelRatio: f64? = null;
    pub userAgent: string? = null;
    pub timezone: string? = null;
    pub locale: string? = null;
    pub scriptingEnabled: bool? = null;
    pub offline: bool? = null;
    pub maxTouchPoints: u32? = null;
}

/// Hierarchical config storage resolving `browsingContext` > `userContext` > `global` (`ContextConfigStorage.js`).
pub struct ContextConfigStorage {
    pub configs: ManagedVec<ContextConfig>;

    pub static fn init(): ContextConfigStorage {
        return ContextConfigStorage{ configs: ManagedVec<ContextConfig>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.configs.deinit();
    }

    pub fn upsert(*_, alloc: std.mem.Allocator, cfg: ContextConfig): void! {
        let i: usize = 0;
        while (i < _.configs.items.len) {
            if (std.mem.eql(u8, _.configs.items[i].scopeKey, cfg.scopeKey)) {
                _.configs.items[i] = cfg;
                return;
            }
            i += 1;
        }
        if (_.configs.capacity() == 0) _.configs.alloc = alloc;
        try _.configs.push(cfg);
    }

    pub fn getByScope(scopeKey: string): ContextConfig? {
        let i: usize = 0;
        while (i < _.configs.items.len) {
            if (std.mem.eql(u8, _.configs.items[i].scopeKey, scopeKey)) {
                return _.configs.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Resolve effective `userAgent` checking context -> userContext -> global.
    pub fn resolveUserAgent(ctxKey: string, ucKey: string): string? {
        if (c := _.getByScope(ctxKey)) {
            if (ua := c.userAgent) return ua;
        }
        if (uc := _.getByScope(ucKey)) {
            if (ua := uc.userAgent) return ua;
        }
        if (g := _.getByScope("global")) {
            return g.userAgent;
        }
        return null;
    }

    /// Resolve effective `timezone` checking context -> userContext -> global.
    pub fn resolveTimezone(ctxKey: string, ucKey: string): string? {
        if (c := _.getByScope(ctxKey)) {
            if (tz := c.timezone) return tz;
        }
        if (uc := _.getByScope(ucKey)) {
            if (tz := uc.timezone) return tz;
        }
        if (g := _.getByScope("global")) {
            return g.timezone;
        }
        return null;
    }
}
