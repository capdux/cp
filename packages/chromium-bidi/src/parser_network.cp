// packages/chromium-bidi/src/parser_network.cp
// Pure-CP port of `src/protocol-parser/` & `bidiTab/BidiParser.js` for all 13 `network.*` commands.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";
import { InterceptPhase, BidiUrlPattern, NetworkHeader, CacheBehavior } from "./network_core.cp";

/// `network.continueWithAuth` action (`provideCredentials` | `default` | `cancel`).
pub enum ContinueAuthAction {
    ProvideCredentials = 0,
    Default = 1,
    Cancel = 2,
}

pub fn parseContinueAuthAction(raw: string): ContinueAuthAction? {
    if (eqIgnoreCase(raw, "provideCredentials")) return ContinueAuthAction.ProvideCredentials;
    if (eqIgnoreCase(raw, "default")) return ContinueAuthAction.Default;
    if (eqIgnoreCase(raw, "cancel")) return ContinueAuthAction.Cancel;
    return null;
}

/// Validated `network.addIntercept` parameters.
pub struct AddInterceptParams {
    pub onBeforeRequestSent: bool = false;
    pub onResponseStarted: bool = false;
    pub onAuthRequired: bool = false;
    pub contexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub urlPatterns: ManagedVec<BidiUrlPattern> = ManagedVec<BidiUrlPattern>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.contexts.deinit();
        _.urlPatterns.deinit();
    }

    pub fn validate(): BidiException? {
        if (!_.onBeforeRequestSent && !_.onResponseStarted && !_.onAuthRequired) {
            return BidiException.invalidArgument("addIntercept requires at least one phase");
        }
        return null;
    }
}

/// Validated `network.removeIntercept` parameters.
pub struct RemoveInterceptParams {
    pub interceptId: string = "";

    pub fn validate(): BidiException? {
        if (_.interceptId.len == 0) return BidiException.invalidArgument("intercept ID is required");
        return null;
    }
}

/// Validated `network.continueRequest` parameters.
pub struct ContinueRequestParams {
    pub requestId: string = "";
    pub url: string = "";
    pub method: string = "";
    pub body: string = "";
    pub headers: ManagedVec<NetworkHeader> = ManagedVec<NetworkHeader>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.headers.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.requestId.len == 0) return BidiException.invalidArgument("request ID is required");
        return null;
    }
}

/// Validated `network.continueResponse` parameters.
pub struct ContinueResponseParams {
    pub requestId: string = "";
    pub statusCode: u16? = null;
    pub reasonPhrase: string = "";
    pub headers: ManagedVec<NetworkHeader> = ManagedVec<NetworkHeader>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.headers.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.requestId.len == 0) return BidiException.invalidArgument("request ID is required");
        if (sc := _.statusCode) {
            if (sc < 100 || sc > 599) return BidiException.invalidArgument("statusCode must be in 100..599");
        }
        return null;
    }
}

/// Validated `network.continueWithAuth` parameters.
pub struct ContinueWithAuthParams {
    pub requestId: string = "";
    pub action: ContinueAuthAction = ContinueAuthAction.Default;
    pub username: string = "";
    pub password: string = "";

    pub fn validate(): BidiException? {
        if (_.requestId.len == 0) return BidiException.invalidArgument("request ID is required");
        return null;
    }
}

/// Validated `network.failRequest` parameters.
pub struct FailRequestParams {
    pub requestId: string = "";

    pub fn validate(): BidiException? {
        if (_.requestId.len == 0) return BidiException.invalidArgument("request ID is required");
        return null;
    }
}

/// Validated `network.provideResponse` parameters.
pub struct ProvideResponseParams {
    pub requestId: string = "";
    pub statusCode: u16 = 200;
    pub reasonPhrase: string = "OK";
    pub body: string = "";
    pub headers: ManagedVec<NetworkHeader> = ManagedVec<NetworkHeader>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.headers.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.requestId.len == 0) return BidiException.invalidArgument("request ID is required");
        if (_.statusCode < 100 || _.statusCode > 599) {
            return BidiException.invalidArgument("statusCode must be in 100..599");
        }
        return null;
    }
}

/// Validated `network.addDataCollector` parameters.
pub struct AddDataCollectorParams {
    pub collectRequest: bool = false;
    pub collectResponse: bool = true;
    pub maxEncodedDataSize: usize = 10 * 1024 * 1024;
    pub contexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub userContexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.contexts.deinit();
        _.userContexts.deinit();
    }

    pub fn validate(): BidiException? {
        if (!_.collectRequest && !_.collectResponse) {
            return BidiException.invalidArgument("addDataCollector requires request or response data type");
        }
        if (_.maxEncodedDataSize == 0) {
            return BidiException.invalidArgument("maxEncodedDataSize must be > 0");
        }
        if (_.contexts.items.len > 0 && _.userContexts.items.len > 0) {
            return BidiException.invalidArgument("Cannot specify both contexts and userContexts");
        }
        return null;
    }
}

/// Validated `network.getData` parameters.
pub struct GetNetworkDataParams {
    pub requestId: string = "";
    pub isResponse: bool = true;
    pub collectorId: string = "";
    pub disown: bool = false;

    pub fn validate(): BidiException? {
        if (_.requestId.len == 0) return BidiException.invalidArgument("request ID is required");
        if (_.disown && _.collectorId.len == 0) {
            return BidiException.invalidArgument("disown=true requires collector ID");
        }
        return null;
    }
}

/// Validated `network.setCacheBehavior` parameters.
pub struct SetCacheBehaviorParams {
    pub cacheBehavior: CacheBehavior = CacheBehavior.Default;
    pub contexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.contexts.deinit();
    }
}

/// Validated `network.setExtraHeaders` parameters.
pub struct SetExtraHeadersParams {
    pub headers: ManagedVec<NetworkHeader> = ManagedVec<NetworkHeader>.init(std.heap.page_allocator),
    pub contexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub userContexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.headers.deinit();
        _.contexts.deinit();
        _.userContexts.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.contexts.items.len > 0 && _.userContexts.items.len > 0) {
            return BidiException.invalidArgument("setExtraHeaders cannot specify both contexts and userContexts");
        }
        return null;
    }
}
