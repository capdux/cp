// Source: Pure-CP W3C WebDriver BiDi protocol core types, error codes & command/event registry.
// packages/webdriver-bidi/src/types.cp

import { JsonValue } from "cap:json";

pub const DEFAULT_USER_CONTEXT: []const u8 = "default";
pub const DEFAULT_MOLI_BROWSER_CONTEXT_ID: []const u8 = "BID-default";
pub const MAX_SAFE_INTEGER: i64 = 9007199254740991;

/// W3C WebDriver BiDi standard error codes (20 standard codes aligned with W3C spec & moli).
pub enum BidiErrorCode {
    InvalidArgument,
    InvalidSelector,
    InvalidSessionId,
    NoSuchAlert,
    NoSuchHandle,
    NoSuchHistoryEntry,
    NoSuchNode,
    NoSuchNetworkCollector,
    NoSuchNetworkData,
    NoSuchRequest,
    NoSuchScript,
    NoSuchFrame,
    NoSuchUserContext,
    SessionNotCreated,
    UnableToCaptureScreen,
    UnableToSetFileInput,
    UnableToSetCookie,
    UnsupportedOperation,
    UnknownCommand,
    UnknownError,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .InvalidArgument => "invalid argument",
            .InvalidSelector => "invalid selector",
            .InvalidSessionId => "invalid session id",
            .NoSuchAlert => "no such alert",
            .NoSuchHandle => "no such handle",
            .NoSuchHistoryEntry => "no such history entry",
            .NoSuchNode => "no such node",
            .NoSuchNetworkCollector => "no such network collector",
            .NoSuchNetworkData => "no such network data",
            .NoSuchRequest => "no such request",
            .NoSuchScript => "no such script",
            .NoSuchFrame => "no such frame",
            .NoSuchUserContext => "no such user context",
            .SessionNotCreated => "session not created",
            .UnableToCaptureScreen => "unable to capture screen",
            .UnableToSetFileInput => "unable to set file input",
            .UnableToSetCookie => "unable to set cookie",
            .UnsupportedOperation => "unsupported operation",
            .UnknownCommand => "unknown command",
            .UnknownError => "unknown error",
        };
    }

    pub static fn fromStr(s: []const u8): BidiErrorCode? {
        if (std.mem.eql(u8, s, "invalid argument")) return .InvalidArgument;
        if (std.mem.eql(u8, s, "invalid selector")) return .InvalidSelector;
        if (std.mem.eql(u8, s, "invalid session id")) return .InvalidSessionId;
        if (std.mem.eql(u8, s, "no such alert")) return .NoSuchAlert;
        if (std.mem.eql(u8, s, "no such handle")) return .NoSuchHandle;
        if (std.mem.eql(u8, s, "no such history entry")) return .NoSuchHistoryEntry;
        if (std.mem.eql(u8, s, "no such node")) return .NoSuchNode;
        if (std.mem.eql(u8, s, "no such network collector")) return .NoSuchNetworkCollector;
        if (std.mem.eql(u8, s, "no such network data")) return .NoSuchNetworkData;
        if (std.mem.eql(u8, s, "no such request")) return .NoSuchRequest;
        if (std.mem.eql(u8, s, "no such script")) return .NoSuchScript;
        if (std.mem.eql(u8, s, "no such frame")) return .NoSuchFrame;
        if (std.mem.eql(u8, s, "no such user context")) return .NoSuchUserContext;
        if (std.mem.eql(u8, s, "session not created")) return .SessionNotCreated;
        if (std.mem.eql(u8, s, "unable to capture screen")) return .UnableToCaptureScreen;
        if (std.mem.eql(u8, s, "unable to set file input")) return .UnableToSetFileInput;
        if (std.mem.eql(u8, s, "unable to set cookie")) return .UnableToSetCookie;
        if (std.mem.eql(u8, s, "unsupported operation")) return .UnsupportedOperation;
        if (std.mem.eql(u8, s, "unknown command")) return .UnknownCommand;
        if (std.mem.eql(u8, s, "unknown error")) return .UnknownError;
        return null;
    }
}

/// Protocol-level structured error carrying a W3C error code, message, and optional stacktrace.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiError {
    code: BidiErrorCode = .UnknownError,
    message: []const u8 = "",
    stacktrace: []const u8 = "",

    pub static fn init(code: BidiErrorCode, message: []const u8): BidiError {
        return BidiError{
            code: code,
            message: message,
            stacktrace: "",
        };
    }

    pub static fn withStacktrace(code: BidiErrorCode, message: []const u8, stacktrace: []const u8): BidiError {
        return BidiError{
            code: code,
            message: message,
            stacktrace: stacktrace,
        };
    }
}

/// W3C WebDriver BiDi message envelope discriminant.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BidiMessageKind {
    Command,
    SuccessResponse,
    ErrorResponse,
    Event,
}

/// Incoming BiDi Command frame: { id, method, params, [goog:channel] }.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiCommand {
    id: u64 = 0,
    method: []const u8 = "",
    params: JsonValue = .{},
    channel: ([]const u8)? = null,
}

/// Outgoing BiDi CommandResponse frame: { type: "success", id, result, [goog:channel] }.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiCommandResponse {
    id: u64 = 0,
    result: JsonValue = .{},
    channel: ([]const u8)? = null,
}

/// Outgoing BiDi ErrorResponse frame: { type: "error", [id], error, message, stacktrace, [goog:channel] }.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiErrorResponse {
    id: u64? = null,
    code: BidiErrorCode = .UnknownError,
    message: []const u8 = "",
    stacktrace: []const u8 = "",
    channel: ([]const u8)? = null,
}

/// Outgoing BiDi Event frame: { type: "event", method, params, [goog:channel] }.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiEvent {
    method: []const u8 = "",
    params: JsonValue = .{},
    channel: ([]const u8)? = null,
}

/// Unified parsed WebDriver BiDi wire message.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiMessage {
    kind: BidiMessageKind = .Event,
    command: BidiCommand = .{},
    response: BidiCommandResponse = .{},
    error_response: BidiErrorResponse = .{},
    event: BidiEvent = .{},

    pub fn isCommand(): bool {
        return _.kind == .Command;
    }

    pub fn isSuccess(): bool {
        return _.kind == .SuccessResponse;
    }

    pub fn isError(): bool {
        return _.kind == .ErrorResponse;
    }

    pub fn isEvent(): bool {
        return _.kind == .Event;
    }
}

/// Core 7 WebDriver BiDi domains plus auxiliary browser/emulation/permissions domains.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BidiDomain {
    Session,
    BrowsingContext,
    Script,
    Network,
    Input,
    Storage,
    Log,
    Browser,
    Emulation,
    Permissions,
    Unknown,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Session => "session",
            .BrowsingContext => "browsingContext",
            .Script => "script",
            .Network => "network",
            .Input => "input",
            .Storage => "storage",
            .Log => "log",
            .Browser => "browser",
            .Emulation => "emulation",
            .Permissions => "permissions",
            .Unknown => "unknown",
        };
    }

    pub static fn fromMethod(method: []const u8): BidiDomain {
        if (std.mem.startsWith(u8, method, "session.")) return .Session;
        if (std.mem.startsWith(u8, method, "browsingContext.")) return .BrowsingContext;
        if (std.mem.startsWith(u8, method, "script.")) return .Script;
        if (std.mem.startsWith(u8, method, "network.")) return .Network;
        if (std.mem.startsWith(u8, method, "input.")) return .Input;
        if (std.mem.startsWith(u8, method, "storage.")) return .Storage;
        if (std.mem.startsWith(u8, method, "log.")) return .Log;
        if (std.mem.startsWith(u8, method, "browser.")) return .Browser;
        if (std.mem.startsWith(u8, method, "emulation.")) return .Emulation;
        if (std.mem.startsWith(u8, method, "permissions.")) return .Permissions;
        return .Unknown;
    }
}

/// Route metadata for a registered WebDriver BiDi command.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiCommandSpec {
    method: []const u8 = "",
    domain: BidiDomain = .Unknown,
    requires_session: bool = true,
    is_automation: bool = false,
    is_input: bool = false,
}

/// Static W3C WebDriver BiDi command & event registry covering all 7 core domains and extensions.
pub struct BidiProtocolRegistry {
    /// Checks whether a method name is a known command that requires an active session.
    pub static fn isKnownSessionCommand(method: []const u8): bool {
        if (std.mem.eql(u8, method, "session.end")) return true;
        if (std.mem.eql(u8, method, "session.subscribe")) return true;
        if (std.mem.eql(u8, method, "session.unsubscribe")) return true;
        if (std.mem.eql(u8, method, "browser.close")) return true;
        if (std.mem.eql(u8, method, "browser.createUserContext")) return true;
        if (std.mem.eql(u8, method, "browser.getClientWindows")) return true;
        if (std.mem.eql(u8, method, "browser.getUserContexts")) return true;
        if (std.mem.eql(u8, method, "browser.removeUserContext")) return true;
        if (std.mem.eql(u8, method, "browser.setDownloadBehavior")) return true;
        if (std.mem.eql(u8, method, "browser.setClientWindowState")) return true;
        // browsingContext
        if (std.mem.eql(u8, method, "browsingContext.activate")) return true;
        if (std.mem.eql(u8, method, "browsingContext.captureScreenshot")) return true;
        if (std.mem.eql(u8, method, "browsingContext.close")) return true;
        if (std.mem.eql(u8, method, "browsingContext.create")) return true;
        if (std.mem.eql(u8, method, "browsingContext.getTree")) return true;
        if (std.mem.eql(u8, method, "browsingContext.handleUserPrompt")) return true;
        if (std.mem.eql(u8, method, "browsingContext.locateNodes")) return true;
        if (std.mem.eql(u8, method, "browsingContext.navigate")) return true;
        if (std.mem.eql(u8, method, "browsingContext.print")) return true;
        if (std.mem.eql(u8, method, "browsingContext.reload")) return true;
        if (std.mem.eql(u8, method, "browsingContext.setViewport")) return true;
        if (std.mem.eql(u8, method, "browsingContext.traverseHistory")) return true;
        // script
        if (std.mem.eql(u8, method, "script.addPreloadScript")) return true;
        if (std.mem.eql(u8, method, "script.callFunction")) return true;
        if (std.mem.eql(u8, method, "script.disown")) return true;
        if (std.mem.eql(u8, method, "script.evaluate")) return true;
        if (std.mem.eql(u8, method, "script.getRealms")) return true;
        if (std.mem.eql(u8, method, "script.removePreloadScript")) return true;
        // network
        if (std.mem.eql(u8, method, "network.addIntercept")) return true;
        if (std.mem.eql(u8, method, "network.addDataCollector")) return true;
        if (std.mem.eql(u8, method, "network.continueRequest")) return true;
        if (std.mem.eql(u8, method, "network.continueResponse")) return true;
        if (std.mem.eql(u8, method, "network.continueWithAuth")) return true;
        if (std.mem.eql(u8, method, "network.disownData")) return true;
        if (std.mem.eql(u8, method, "network.failRequest")) return true;
        if (std.mem.eql(u8, method, "network.getData")) return true;
        if (std.mem.eql(u8, method, "network.provideResponse")) return true;
        if (std.mem.eql(u8, method, "network.removeDataCollector")) return true;
        if (std.mem.eql(u8, method, "network.removeIntercept")) return true;
        if (std.mem.eql(u8, method, "network.setCacheBehavior")) return true;
        if (std.mem.eql(u8, method, "network.setExtraHeaders")) return true;
        // input
        if (std.mem.eql(u8, method, "input.performActions")) return true;
        if (std.mem.eql(u8, method, "input.releaseActions")) return true;
        if (std.mem.eql(u8, method, "input.setFiles")) return true;
        // storage
        if (std.mem.eql(u8, method, "storage.deleteCookies")) return true;
        if (std.mem.eql(u8, method, "storage.getCookies")) return true;
        if (std.mem.eql(u8, method, "storage.setCookie")) return true;
        // emulation & permissions
        if (std.mem.eql(u8, method, "emulation.setLocaleOverride")) return true;
        if (std.mem.eql(u8, method, "emulation.setGeolocationOverride")) return true;
        if (std.mem.eql(u8, method, "emulation.setNetworkConditions")) return true;
        if (std.mem.eql(u8, method, "emulation.setTimezoneOverride")) return true;
        if (std.mem.eql(u8, method, "emulation.setUserAgentOverride")) return true;
        if (std.mem.eql(u8, method, "permissions.setPermission")) return true;
        return false;
    }

    /// Checks whether a method name is any known BiDi command (including sessionless status/new).
    pub static fn isKnownCommand(method: []const u8): bool {
        if (std.mem.eql(u8, method, "session.status")) return true;
        if (std.mem.eql(u8, method, "session.new")) return true;
        return BidiProtocolRegistry.isKnownSessionCommand(method);
    }

    /// Checks whether a method routes to the automation backend.
    pub static fn isAutomationCommand(method: []const u8): bool {
        if (!BidiProtocolRegistry.isKnownSessionCommand(method)) return false;
        if (std.mem.eql(u8, method, "session.end")) return false;
        if (std.mem.eql(u8, method, "session.subscribe")) return false;
        if (std.mem.eql(u8, method, "session.unsubscribe")) return false;
        if (std.mem.eql(u8, method, "browser.close")) return false;
        if (BidiProtocolRegistry.isInputCommand(method)) return false;
        return true;
    }

    /// Checks whether a method routes to the input command dispatcher.
    pub static fn isInputCommand(method: []const u8): bool {
        return std.mem.eql(u8, method, "input.performActions")
            || std.mem.eql(u8, method, "input.releaseActions")
            || std.mem.eql(u8, method, "input.setFiles");
    }

    /// Look up full command routing specification.
    pub static fn lookupCommand(method: []const u8): BidiCommandSpec? {
        if (!BidiProtocolRegistry.isKnownCommand(method)) return null;
        const requires_session = !std.mem.eql(u8, method, "session.status")
            && !std.mem.eql(u8, method, "session.new");
        return BidiCommandSpec{
            method: method,
            domain: BidiDomain.fromMethod(method),
            requires_session: requires_session,
            is_automation: BidiProtocolRegistry.isAutomationCommand(method),
            is_input: BidiProtocolRegistry.isInputCommand(method),
        };
    }

    /// Checks whether an event name or module name is valid for `session.subscribe` / `session.unsubscribe`.
    pub static fn isSupportedEventName(event: []const u8): bool {
        // Module-level wildcards
        if (std.mem.eql(u8, event, "script")) return true;
        if (std.mem.eql(u8, event, "browsingContext")) return true;
        if (std.mem.eql(u8, event, "input")) return true;
        if (std.mem.eql(u8, event, "log")) return true;
        if (std.mem.eql(u8, event, "network")) return true;
        // script events
        if (std.mem.eql(u8, event, "script.message")) return true;
        if (std.mem.eql(u8, event, "script.realmCreated")) return true;
        if (std.mem.eql(u8, event, "script.realmDestroyed")) return true;
        // browsingContext events
        if (std.mem.eql(u8, event, "browsingContext.contextCreated")) return true;
        if (std.mem.eql(u8, event, "browsingContext.contextDestroyed")) return true;
        if (std.mem.eql(u8, event, "browsingContext.navigationStarted")) return true;
        if (std.mem.eql(u8, event, "browsingContext.fragmentNavigated")) return true;
        if (std.mem.eql(u8, event, "browsingContext.historyUpdated")) return true;
        if (std.mem.eql(u8, event, "browsingContext.domContentLoaded")) return true;
        if (std.mem.eql(u8, event, "browsingContext.downloadWillBegin")) return true;
        if (std.mem.eql(u8, event, "browsingContext.downloadEnd")) return true;
        if (std.mem.eql(u8, event, "browsingContext.load")) return true;
        if (std.mem.eql(u8, event, "browsingContext.userPromptOpened")) return true;
        if (std.mem.eql(u8, event, "browsingContext.userPromptClosed")) return true;
        // input events
        if (std.mem.eql(u8, event, "input.fileDialogOpened")) return true;
        // log events
        if (std.mem.eql(u8, event, "log.entryAdded")) return true;
        // network events
        if (std.mem.eql(u8, event, "network.beforeRequestSent")) return true;
        if (std.mem.eql(u8, event, "network.responseStarted")) return true;
        if (std.mem.eql(u8, event, "network.authRequired")) return true;
        if (std.mem.eql(u8, event, "network.responseCompleted")) return true;
        if (std.mem.eql(u8, event, "network.fetchError")) return true;
        return false;
    }

    /// Expands a module-level event name into concrete W3C event names.
    pub static fn unrollEventName(allocator: std.mem.Allocator, event: []const u8): ([][]const u8)! {
        if (std.mem.eql(u8, event, "script")) {
            let out = try unsafe { allocator.alloc([]const u8, 3) };
            out[0] = "script.message";
            out[1] = "script.realmCreated";
            out[2] = "script.realmDestroyed";
            return out;
        }
        if (std.mem.eql(u8, event, "browsingContext")) {
            let out = try unsafe { allocator.alloc([]const u8, 11) };
            out[0] = "browsingContext.contextCreated";
            out[1] = "browsingContext.contextDestroyed";
            out[2] = "browsingContext.navigationStarted";
            out[3] = "browsingContext.fragmentNavigated";
            out[4] = "browsingContext.historyUpdated";
            out[5] = "browsingContext.domContentLoaded";
            out[6] = "browsingContext.downloadWillBegin";
            out[7] = "browsingContext.downloadEnd";
            out[8] = "browsingContext.load";
            out[9] = "browsingContext.userPromptOpened";
            out[10] = "browsingContext.userPromptClosed";
            return out;
        }
        if (std.mem.eql(u8, event, "input")) {
            let out = try unsafe { allocator.alloc([]const u8, 1) };
            out[0] = "input.fileDialogOpened";
            return out;
        }
        if (std.mem.eql(u8, event, "log")) {
            let out = try unsafe { allocator.alloc([]const u8, 1) };
            out[0] = "log.entryAdded";
            return out;
        }
        if (std.mem.eql(u8, event, "network")) {
            let out = try unsafe { allocator.alloc([]const u8, 5) };
            out[0] = "network.beforeRequestSent";
            out[1] = "network.responseStarted";
            out[2] = "network.authRequired";
            out[3] = "network.responseCompleted";
            out[4] = "network.fetchError";
            return out;
        }
        let out = try unsafe { allocator.alloc([]const u8, 1) };
        out[0] = event;
        return out;
    }

    pub static fn isRuntimeSourceEvent(event: []const u8): bool {
        return std.mem.eql(u8, event, "log.entryAdded")
            || std.mem.eql(u8, event, "script.realmCreated")
            || std.mem.eql(u8, event, "script.realmDestroyed");
    }

    pub static fn isNetworkEvent(event: []const u8): bool {
        return std.mem.startsWith(u8, event, "network.");
    }

    pub static fn isDownloadEvent(event: []const u8): bool {
        return std.mem.eql(u8, event, "browsingContext.downloadWillBegin")
            || std.mem.eql(u8, event, "browsingContext.downloadEnd");
    }
}

/// Normalizes an internal browser context ID to a W3C BiDi `userContext` string.
pub fn bidiUserContextFromBrowserContextId(browser_context_id: ([]const u8)?): []const u8 {
    const id = browser_context_id orelse return DEFAULT_USER_CONTEXT;
    if (id.len == 0) return DEFAULT_USER_CONTEXT;
    if (std.mem.eql(u8, id, DEFAULT_MOLI_BROWSER_CONTEXT_ID)) return DEFAULT_USER_CONTEXT;
    if (std.mem.startsWith(u8, id, "BID-") && id.len > 4) {
        let all_digits = true;
        let i: usize = 4;
        while (i < id.len) : (i += 1) {
            if (id[i] < '0' || id[i] > '9') {
                all_digits = false;
                break;
            }
        }
        if (all_digits) return DEFAULT_USER_CONTEXT;
    }
    return id;
}

/// Maps a W3C BiDi `userContext` to an optional internal browser context ID (`"default"` -> `null`).
pub fn bidiUserContextToBrowserContextId(user_context: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, user_context, DEFAULT_USER_CONTEXT)) return null;
    return user_context;
}
