// packages/chromium-bidi/src/network_core.cp
// Pure-CP port of `src/bidiMapper/modules/network/`:
// UrlPattern matching, NetworkIntercept, NetworkRequest, NetworkStorage, CollectorsStorage, and NetworkProcessor.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";
import { parseBidiUrl, defaultPortForProtocol } from "./utils_core.cp";

/// Network interception phase (`network.InterceptPhase`).
pub enum InterceptPhase {
    BeforeRequestSent = 0,
    ResponseStarted = 1,
    AuthRequired = 2,
}

pub fn interceptPhaseStr(p: InterceptPhase): string {
    return switch (p) {
        InterceptPhase.BeforeRequestSent => "beforeRequestSent",
        InterceptPhase.ResponseStarted => "responseStarted",
        InterceptPhase.AuthRequired => "authRequired",
    };
}

/// W3C WebDriver BiDi `network.UrlPattern` (`string` exact/prefix or structured `pattern`).
pub struct BidiUrlPattern {
    pub isExactString: bool = false;
    pub exactPattern: string = "";
    pub protocol: string = "";
    pub hostname: string = "";
    pub port: string = "";
    pub pathname: string = "";
    pub search: string = "";

    /// Test whether `url` matches this `BidiUrlPattern` (`NetworkUtils.js` `matchUrlPattern`).
    pub fn matches(url: string): bool {
        if (_.isExactString) {
            return std.mem.eql(u8, _.exactPattern, url);
        }
        const parsed = parseBidiUrl(url);
        if (!parsed.valid) return false;

        if (_.protocol.len > 0 && !eqIgnoreCase(_.protocol, parsed.protocol)) return false;
        if (_.hostname.len > 0 && !eqIgnoreCase(_.hostname, parsed.hostname)) return false;
        if (_.port.len > 0) {
            const effPort = if (parsed.port.len > 0) parsed.port else defaultPortForProtocol(parsed.protocol);
            if (!std.mem.eql(u8, _.port, effPort)) return false;
        }
        if (_.pathname.len > 0) {
            if (std.mem.endsWith(u8, _.pathname, "*")) {
                const pref = _.pathname[0 .. _.pathname.len - 1];
                if (!std.mem.startsWith(u8, parsed.pathname, pref)) return false;
            } else if (!std.mem.eql(u8, _.pathname, parsed.pathname)) {
                return false;
            }
        }
        if (_.search.len > 0 && !std.mem.eql(u8, _.search, parsed.search)) return false;
        return true;
    }
}

/// Registered network intercept (`network.addIntercept`).
pub struct NetworkIntercept {
    pub id: string = "";
    pub onBeforeRequestSent: bool = false;
    pub onResponseStarted: bool = false;
    pub onAuthRequired: bool = false;
    pub contextId: string = ""; // "" = all contexts
    pub pattern: BidiUrlPattern = BidiUrlPattern{},
    pub removed: bool = false;

    pub fn matchesPhase(phase: InterceptPhase): bool {
        return switch (phase) {
            InterceptPhase.BeforeRequestSent => _.onBeforeRequestSent,
            InterceptPhase.ResponseStarted => _.onResponseStarted,
            InterceptPhase.AuthRequired => _.onAuthRequired,
        };
    }
}

/// HTTP header key-value entry (`network.Header`).
pub struct NetworkHeader {
    pub name: string = "";
    pub value: string = "";
}

/// Network request lifecycle record (`NetworkRequest.js`).
pub struct NetworkRequestRecord {
    pub requestId: string = "";
    pub contextId: string = "";
    pub navigationId: string = "";
    pub url: string = "";
    pub method: string = "GET";
    pub statusCode: u16 = 0;
    pub statusText: string = "";
    pub redirectCount: u32 = 0;
    pub isBlocked: bool = false;
    pub blockedPhase: InterceptPhase? = null;
    pub completed: bool = false;
    pub failed: bool = false;
    pub errorText: string = "";
    pub requestBody: string = "";
    pub responseBody: string = "";
}

/// Network cache behavior (`network.setCacheBehavior`).
pub enum CacheBehavior {
    Default = 0,
    Bypass = 1,
}

/// Network data collector (`network.addDataCollector` / `CollectorsStorage.js`).
pub struct DataCollectorEntry {
    pub id: string = "";
    pub collectRequest: bool = false;
    pub collectResponse: bool = true;
    pub maxEncodedDataSize: usize = 10 * 1024 * 1024;
    pub currentStoredBytes: usize = 0;
    pub contextId: string = "";
    pub removed: bool = false;
}

/// Manages active network intercepts, in-flight requests, and data collectors (`NetworkStorage.js`).
pub struct NetworkStorage {
    pub intercepts: ManagedVec<NetworkIntercept>;
    pub requests: ManagedVec<NetworkRequestRecord>;
    pub collectors: ManagedVec<DataCollectorEntry>;
    pub cacheBehavior: CacheBehavior;

    pub static fn init(): NetworkStorage {
        return NetworkStorage{
            intercepts: ManagedVec<NetworkIntercept>.init(std.heap.page_allocator),
            requests: ManagedVec<NetworkRequestRecord>.init(std.heap.page_allocator),
            collectors: ManagedVec<DataCollectorEntry>.init(std.heap.page_allocator),
            cacheBehavior: CacheBehavior.Default,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.intercepts.deinit();
        _.requests.deinit();
        _.collectors.deinit();
    }

    pub fn addIntercept(*_, alloc: std.mem.Allocator, intercept: NetworkIntercept): void! {
        if (_.intercepts.capacity() == 0) _.intercepts.alloc = alloc;
        try _.intercepts.push(intercept);
    }

    pub fn removeIntercept(*_, id: string): BidiException? {
        let i: usize = 0;
        while (i < _.intercepts.items.len) {
            if (!_.intercepts.items[i].removed && std.mem.eql(u8, _.intercepts.items[i].id, id)) {
                _.intercepts.items[i].removed = true;
                return null;
            }
            i += 1;
        }
        return BidiException.noSuchIntercept("Intercept not found");
    }

    /// Return all active intercept IDs matching `(url, phase, contextId)`.
    pub fn matchingIntercepts(
        alloc: std.mem.Allocator,
        url: string,
        phase: InterceptPhase,
        contextId: string,
    ): ManagedVec<string>! {
        let out = ManagedVec<string>.init(alloc);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.intercepts.items.len) {
            const ic = _.intercepts.items[i];
            if (!ic.removed && ic.matchesPhase(phase)) {
                const ctxOk = ic.contextId.len == 0 || std.mem.eql(u8, ic.contextId, contextId);
                if (ctxOk && ic.pattern.matches(url)) {
                    try out.push(ic.id);
                }
            }
            i += 1;
        }
        return out;
    }

    pub fn recordRequest(*_, alloc: std.mem.Allocator, req: NetworkRequestRecord): void! {
        if (_.requests.capacity() == 0) _.requests.alloc = alloc;
        try _.requests.push(req);
    }

    pub fn findRequestIndex(requestId: string): usize? {
        let i: usize = 0;
        while (i < _.requests.items.len) {
            if (std.mem.eql(u8, _.requests.items[i].requestId, requestId)) return i;
            i += 1;
        }
        return null;
    }

    /// Resume a blocked intercepted request (`network.continueRequest` / `provideResponse` / `failRequest`).
    pub fn unblockRequest(*_, requestId: string, failText: string): BidiException? {
        const idx = _.findRequestIndex(requestId) orelse return BidiException.noSuchRequest("Network request not found");
        if (!_.requests.items[idx].isBlocked) {
            return BidiException.invalidArgument("Network request is not currently blocked");
        }
        _.requests.items[idx].isBlocked = false;
        _.requests.items[idx].blockedPhase = null;
        if (failText.len > 0) {
            _.requests.items[idx].failed = true;
            _.requests.items[idx].errorText = failText;
        }
        return null;
    }

    pub fn addCollector(*_, alloc: std.mem.Allocator, col: DataCollectorEntry): void! {
        if (_.collectors.capacity() == 0) _.collectors.alloc = alloc;
        try _.collectors.push(col);
    }

    pub fn removeCollector(*_, id: string): BidiException? {
        let i: usize = 0;
        while (i < _.collectors.items.len) {
            if (!_.collectors.items[i].removed && std.mem.eql(u8, _.collectors.items[i].id, id)) {
                _.collectors.items[i].removed = true;
                return null;
            }
            i += 1;
        }
        return BidiException{ errorCode: .NoSuchNetworkCollector, message: "Network collector not found" };
    }
}
